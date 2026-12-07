// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Model/Changes/Strikes.h"

#include "Model/Adjustments.h"
#include "Model/Benchmarks.h"
#include "Model/Catalogue.h"

#include <QJsonArray>

namespace monster::changes
{
    namespace
    {
        // "3d6+14 piercing plus ..." -> "3d6+16 piercing plus ...": the first
        // roll's modifier; one is added if it has none.
        QString addDamage(const QString &damage, int delta)
        {
            static const QRegularExpression roll(
                QStringLiteral(R"((\d+d\d+)(?:\s*([+-])\s*(\d+)(?!\s*d\d))?)"));
            const QRegularExpressionMatch match = roll.match(damage);
            if (!match.hasMatch() || delta == 0)
            {
                return damage;
            }
            int modifier = match.captured(3).toInt();
            if (match.captured(2) == QLatin1String("-"))
            {
                modifier = -modifier;
            }
            modifier += delta;
            QString text = match.captured(1);
            if (modifier != 0)
            {
                text += (modifier > 0 ? QStringLiteral("+") : QString()) + QString::number(modifier);
            }
            QString out = damage;
            out.replace(match.capturedStart(), match.capturedLength(), text);
            return out;
        }

        // "3d8+15 bludgeoning plus venom" -> "2d8+15 bludgeoning plus 1d8
        // fire plus venom"; "1d6+2 bludgeoning" -> "1d6+2 bludgeoning plus
        // 1 fire". A Strike already of that type: one die gains nothing, a
        // single one deals 1 more. Text without a roll stays.
        QString addStrikeDie(const QString &damage, const QString &type)
        {
            static const QRegularExpression roll(QStringLiteral(
                R"((\d+)d(\d+)(\s*[+-]\s*\d+(?!\s*d\d))?(\s+([A-Za-z]+))?)"));
            const QRegularExpressionMatch match = roll.match(damage);
            if (!match.hasMatch())
            {
                return damage;
            }
            const int dice = match.captured(1).toInt();
            const bool same = match.captured(5).compare(type, Qt::CaseInsensitive) == 0;
            if (same)
            {
                return dice > 1 ? damage : addDamage(damage, 1);
            }
            QString first = match.captured(0);
            // What it gains: "1d8" (the die taken from the first roll) or 1.
            const QString die = QStringLiteral("d") + match.captured(2);
            if (dice > 1)
            {
                first.replace(0, match.captured(1).size(), QString::number(dice - 1));
            }
            QString out = damage;
            out.replace(match.capturedStart(), match.capturedLength(), first);
            const qsizetype after = match.capturedStart() + first.size();
            // Joins damage of that type already there ("plus 1d6 fire" ->
            // "plus 2d6 fire", "plus 1 fire" -> "plus 2 fire").
            const QRegularExpression existing(
                dice > 1 ? QStringLiteral(R"(\bplus (\d+)%1 %2\b)").arg(die, QRegularExpression::escape(type))
                         : QStringLiteral(R"(\bplus (\d+) %1\b)").arg(QRegularExpression::escape(type)),
                QRegularExpression::CaseInsensitiveOption);
            if (const QRegularExpressionMatch found = existing.match(out, after); found.hasMatch())
            {
                out.replace(found.capturedStart(1), found.capturedLength(1),
                            QString::number(found.captured(1).toInt() + 1));
                return out;
            }
            out.insert(after, dice > 1 ? QStringLiteral(" plus 1%1 %2").arg(die, type)
                                       : QStringLiteral(" plus 1 %1").arg(type));
            return out;
        }

        // "plus 2d6 void" onto damage that has "plus 3d6 void" already:
        // "plus 5d6 void" (same die and type). False if it has no such
        // rider.
        bool addToRider(QString &damage, const QString &rider)
        {
            static const QRegularExpression parts(QStringLiteral(R"(^plus (\d+)d(\d+) ([a-z]+)$)"),
                                                  QRegularExpression::CaseInsensitiveOption);
            const QRegularExpressionMatch want = parts.match(rider.trimmed());
            if (!want.hasMatch())
            {
                return false;
            }
            // Anywhere among its riders: "plus 1d6 void", "plus 1d6 fire and
            // 1d6 void", "plus 1d6 fire, 1d6 void, and Grab".
            const QRegularExpression existing(
                QStringLiteral(R"(\bplus\b.*?\b(\d+)d%1 %2\b)").arg(want.captured(2), QRegularExpression::escape(want.captured(3))),
                QRegularExpression::CaseInsensitiveOption);
            const QRegularExpressionMatch found = existing.match(damage);
            if (!found.hasMatch())
            {
                return false;
            }
            damage.replace(found.capturedStart(1), found.capturedLength(1),
                           QString::number(found.captured(1).toInt() + want.captured(1).toInt()));
            return true;
        }

        // A Strike's riders (the text after its first "plus"), split where
        // Paizo joins them: "A, B, and C", "A and B", and "A plus B" as
        // this app once wrote them; commas inside parentheses stay.
        QStringList splitRiders(const QString &text)
        {
            QStringList items;
            QString current;
            int depth = 0;
            auto flush = [&] {
                QString item = current.trimmed();
                if (item.startsWith(QLatin1String("and "), Qt::CaseInsensitive))
                {
                    item = item.mid(4).trimmed();
                }
                if (!item.isEmpty())
                {
                    items << item;
                }
                current.clear();
            };
            for (qsizetype i = 0; i < text.size(); ++i)
            {
                const QChar c = text.at(i);
                if (c == QLatin1Char('('))
                {
                    ++depth;
                }
                else if (c == QLatin1Char(')') && depth > 0)
                {
                    --depth;
                }
                if (depth == 0)
                {
                    if (c == QLatin1Char(','))
                    {
                        flush();
                        continue;
                    }
                    bool split = false;
                    for (const QLatin1String word : {QLatin1String(" and "), QLatin1String(" plus ")})
                    {
                        if (QStringView(text).mid(i, word.size()).compare(word, Qt::CaseInsensitive) == 0)
                        {
                            flush();
                            i += word.size() - 1; // with the loop's ++i: just after the word
                            split = true;
                            break;
                        }
                    }
                    if (split)
                    {
                        continue;
                    }
                }
                current += c;
            }
            flush();
            return items;
        }

        // Riders joined as Paizo writes them: "A", "A and B", "A, B, and C".
        QString joinRiders(const QStringList &items)
        {
            if (items.size() <= 2)
            {
                return items.join(QStringLiteral(" and "));
            }
            return items.mid(0, items.size() - 1).join(QStringLiteral(", ")) + QStringLiteral(", and ") + items.back();
        }

        // A rider ("plus 1d6 void", "plus serpentfolk venom") onto a
        // Strike's damage, joined to the ones it has as Paizo writes them,
        // extra damage before the rest: "plus 1d6 void and Grab", "plus 1d6
        // fire, Grab, and serpentfolk venom". Dice it has of the same size
        // and type are added to instead (addToRider); nothing if it has the
        // rider already. Riders written as sentences (with a full stop)
        // aren't taken apart: the new one goes at the end.
        void joinRider(QString &damage, const QString &rider)
        {
            const QString text = rider.trimmed();
            if (text.isEmpty() || addToRider(damage, text))
            {
                return;
            }
            const bool plus = text.startsWith(QLatin1String("plus "), Qt::CaseInsensitive);
            const QString what = plus ? text.mid(5).trimmed() : text;
            if (damage.contains(what, Qt::CaseInsensitive))
            {
                return;
            }
            static const QRegularExpression hasPlus(QStringLiteral(R"(\bplus\s)"), QRegularExpression::CaseInsensitiveOption);
            const QRegularExpressionMatch found = hasPlus.match(damage);
            const QString out = damage.trimmed();
            if (!plus || !found.hasMatch())
            {
                damage = out + QLatin1Char(' ') + text;
                return;
            }
            const QString riders = out.mid(found.capturedEnd());
            if (riders.contains(QLatin1Char('.')) || what.contains(QLatin1Char('.')))
            {
                damage = out + QStringLiteral(" and ") + what;
                return;
            }
            // Extra damage ("1d6 void", "2 persistent fire") first, in the
            // order they came; then the others (Grab, venom).
            static const QRegularExpression isDamage(QStringLiteral(R"(^\d+(?:d\d+)?\b)"));
            QStringList damageItems, otherItems;
            for (const QString &item : splitRiders(riders) + splitRiders(what))
            {
                (isDamage.match(item).hasMatch() ? damageItems : otherItems) << item;
            }
            damage = out.left(found.capturedEnd()) + joinRiders(damageItems + otherItems);
        }

        // The type of a Strike's damage: the word after its first roll
        // ("1d6+5 piercing plus venom" -> "piercing"), or empty.
        QString damageTypeOf(const QString &damage)
        {
            static const QRegularExpression type(QStringLiteral(R"(\d+d\d+(?:\s*[+-]\s*\d+(?!\s*d\d))?\s+([A-Za-z]+))"));
            return type.match(damage).captured(1).toLower();
        }

        // Mutant's marrowlance: the attack and the first roll of the damage of
        // its best Strike of that type, else the benchmarks for its level.
        Strike makeStrike(const Monster &m, const Strikes::MadeStrike &made, int level)
        {
            Strike strike;
            strike.type = made.type;
            strike.name = made.name;
            strike.traits = made.traits;
            static const QRegularExpression roll(QStringLiteral(R"(\d+d\d+(?:\s*[+-]\s*\d+(?!\s*d\d))?)"));
            // The average of a Strike's first roll ("2d8+14" -> 23).
            auto average = [](const QString &damage) {
                static const QRegularExpression parts(QStringLiteral(R"((\d+)d(\d+)(?:\s*([+-])\s*(\d+)(?!\s*d\d))?)"));
                const QRegularExpressionMatch match = parts.match(damage);
                if (!match.hasMatch())
                {
                    return 0.0;
                }
                const int modifier = match.captured(4).toInt() * (match.captured(3) == QLatin1String("-") ? -1 : 1);
                return match.captured(1).toInt() * (match.captured(2).toInt() + 1) / 2.0 + modifier;
            };
            auto agile = [](const Strike &s) {
                return findItem(splitList(s.traits).first, QStringLiteral("agile")) >= 0;
            };
            // Its Strike of that type (or of `fromType`) that is best
            // (highest attack) or lowest (least damage), among those `keep`
            // allows.
            const QString copyType = made.fromType.isEmpty() ? made.type : made.fromType;
            auto pick = [&](bool lowest, const std::function<bool(const Strike &)> &keep) -> const Strike * {
                const Strike *found = nullptr;
                for (const Strike &s : m.strikes)
                {
                    if (s.type.compare(copyType, Qt::CaseInsensitive) != 0 || !roll.match(s.damage).hasMatch() ||
                        !keep(s))
                    {
                        continue;
                    }
                    if (!found ||
                        (lowest ? average(s.damage) < average(found->damage)
                                : s.attack.number().value_or(-99) > found->attack.number().value_or(-99)))
                    {
                        found = &s;
                    }
                }
                return found;
            };
            auto any = [](const Strike &) { return true; };
            const Strike *source = nullptr;
            QString dice;
            // Its best Strike's attack, and the damage table's entry for its
            // level nearest that Strike's average damage times `scale`.
            auto scaled = [&](double scale) {
                if (const Strike *best = pick(false, any))
                {
                    strike.attack = best->attack;
                    const double wanted = average(best->damage) * scale;
                    double nearest = -1;
                    for (const QString &benchmark : benchmarks(Table::StrikeDamage))
                    {
                        const Hint h = hint(Table::StrikeDamage, level, benchmark);
                        const double avg = average(h.text);
                        if (h.valid && (nearest < 0 || std::abs(avg - wanted) < std::abs(nearest - wanted)))
                        {
                            nearest = avg;
                            dice = roll.match(h.text).captured();
                        }
                    }
                }
            };
            if (made.from == QLatin1String("agile"))
            {
                // Its agile Strike's damage, else three-quarters of its best
                // Strike's.
                source = pick(false, agile);
                if (!source)
                {
                    scaled(0.75);
                }
            }
            else if (made.from == QLatin1String("nonagile"))
            {
                source = pick(false, [&](const Strike &s) { return !agile(s); });
                if (!source && made.fallbackScale > 0)
                {
                    scaled(made.fallbackScale);
                }
            }
            else if (made.from == QLatin1String("best") || made.from == QLatin1String("lowest"))
            {
                source = pick(made.from == QLatin1String("lowest"), any);
            }
            if (source)
            {
                strike.attack = source->attack;
                dice = roll.match(source->damage).captured();
            }
            if (made.attackBenchmark == QLatin1String("best"))
            {
                const Strike *best = pick(false, any);
                strike.attack = best ? best->attack
                                     : Value(hint(Table::StrikeAttack, level, QStringLiteral("moderate")).value.value_or(0));
            }
            else if (strike.attack.isEmpty())
            {
                strike.attack = Value(hint(Table::StrikeAttack, level, made.attackBenchmark).value.value_or(0));
            }
            if (!made.damageText.isEmpty())
            {
                // Written out: "{=max(1, level / 3)}d8 void"; its
                // placeholders are worked out with the abilities'
                // (applyStrikeTraitsAndDamage).
                strike.damage = made.damageText;
            }
            else
            {
                if (dice.isEmpty())
                {
                    // "2d6+6 (13)": the dice without the average.
                    dice = roll.match(hint(Table::StrikeDamage, level, made.damageBenchmark).text).captured();
                }
                if (!made.die.isEmpty())
                {
                    // "2d4+9" with die "d6": "2d6+9".
                    static const QRegularExpression size(QStringLiteral(R"((?<=\d)d\d+)"));
                    const QString die = made.die.startsWith(QLatin1Char('d'), Qt::CaseInsensitive)
                                            ? made.die.toLower()
                                            : QStringLiteral("d") + made.die;
                    if (const QRegularExpressionMatch match = size.match(dice); match.hasMatch())
                    {
                        dice.replace(match.capturedStart(), match.capturedLength(), die);
                    }
                }
                strike.damage = made.damageType.isEmpty() ? dice : dice + QLatin1Char(' ') + made.damageType;
            }
            if (!made.extra.isEmpty())
            {
                strike.damage += QLatin1Char(' ') + made.extra;
            }
            if (made.reachPlus > 0)
            {
                setStrikeReach(strike, reachOf(Strike(), m.size) + made.reachPlus);
            }
            return strike;
        }

        // Its best melee Strike made into another (Ghost's ghostly hand).
        void convertStrike(Monster &m, const Strikes::ConvertStrike &c)
        {
            Strike *best = nullptr;
            for (Strike &s : m.strikes)
            {
                if (isMelee(s) && (!best || s.attack.number().value_or(-99) > best->attack.number().value_or(-99)))
                {
                    best = &s;
                }
            }
            if (!best)
            {
                return;
            }
            best->name = c.name;
            best->attack = add(best->attack, c.attack);
            best->traits = c.traits;
            if (!c.damageType.isEmpty())
            {
                // "2d8+14 slashing plus Grab" -> "2d8+14 void plus Grab".
                static const QRegularExpression type(
                    QStringLiteral(R"(^(\s*\d+d\d+(?:\s*[+-]\s*\d+(?!\s*d\d))?)(\s+[A-Za-z]+)?)"));
                const QRegularExpressionMatch match = type.match(best->damage);
                if (match.hasMatch())
                {
                    best->damage.replace(match.capturedStart(), match.capturedLength(),
                                         match.captured(1) + QLatin1Char(' ') + c.damageType);
                }
            }
        }
    } // namespace

    void read(Strikes &part, const QJsonObject &changes)
    {
        part.strikeDamage = changes.value(QStringLiteral("strikeDamage")).toInt();
        part.strikeDie = changes.value(QStringLiteral("strikeDie")).toString();
        for (const QJsonValue &v : changes.value(QStringLiteral("renameStrikes")).toArray())
        {
            const QJsonObject o = v.toObject();
            part.renameStrikes.push_back({o.value(QStringLiteral("from")).toString(),
                                       o.value(QStringLiteral("name")).toString(),
                                       o.value(QStringLiteral("damageFrom")).toString(),
                                       o.value(QStringLiteral("damageTo")).toString()});
        }
        const QJsonObject strikeTraits = changes.value(QStringLiteral("strikeTraits")).toObject();
        part.strikeTraitsAll = readStrings(strikeTraits.value(QStringLiteral("all")));
        part.strikeTraitsMelee = readStrings(strikeTraits.value(QStringLiteral("melee")));
        const QJsonObject damageAdd = changes.value(QStringLiteral("strikeDamageAdd")).toObject();
        part.strikeDamageAll = damageAdd.value(QStringLiteral("all")).toString();
        part.strikeDamageMelee = damageAdd.value(QStringLiteral("melee")).toString();
        // Any other key is a damage type ("piercing").
        for (auto it = damageAdd.begin(); it != damageAdd.end(); ++it)
        {
            if (it.key() != QLatin1String("all") && it.key() != QLatin1String("melee"))
            {
                part.strikeDamageByType.emplace_back(it.key(), it.value().toString());
            }
        }
        if (const QJsonObject o = changes.value(QStringLiteral("convertStrike")).toObject(); !o.isEmpty())
        {
            part.convertStrike = Strikes::ConvertStrike{o.value(QStringLiteral("name")).toString(),
                                                      o.value(QStringLiteral("traits")).toString(),
                                                      o.value(QStringLiteral("damageType")).toString(),
                                                      o.value(QStringLiteral("attack")).toInt()};
        }
    }

    void applyStrikeDamage(const Strikes &part, Context &c)
    {
        Monster &m = c.m;
        for (Strike &strike : m.strikes)
        {
            strike.damage = addDamage(strike.damage, part.strikeDamage);
        }
    }

    void applyRenameStrikes(const Strikes &part, Context &c)
    {
        Monster &m = c.m;
        for (const Strikes::Rename &r : part.renameStrikes)
        {
            for (Strike &strike : m.strikes)
            {
                if (strike.name.trimmed().compare(r.from, Qt::CaseInsensitive) != 0)
                {
                    continue;
                }
                strike.name = r.name;
                if (!r.damageFrom.isEmpty())
                {
                    const QRegularExpression word(
                        QStringLiteral(R"(\b%1\b)").arg(QRegularExpression::escape(r.damageFrom)),
                        QRegularExpression::CaseInsensitiveOption);
                    strike.damage.replace(word, r.damageTo);
                }
            }
        }
    }

    void applyStrikeDieAndMadeStrikes(const Strikes &part, Context &c)
    {
        Monster &m = c.m;
        const QJsonObject &options = c.options;
        int &level = c.level;
        const ChoiceText &choice = c.choice;
        if (!part.strikeDie.isEmpty())
        {
            for (Strike &strike : m.strikes)
            {
                strike.damage = addStrikeDie(strike.damage, part.strikeDie);
            }
        }
        if (part.convertStrike)
        {
            convertStrike(m, *part.convertStrike);
        }
        for (const Strikes::MadeStrike &listed : part.strikes)
        {
            Strikes::MadeStrike made = listed;
            made.extra = expandChoices(listed.extra, choice);
            if (made.replace && chosen(options, made.when))
            {
                std::erase_if(m.strikes, [&](const Strike &s) {
                    return s.name.trimmed().compare(made.name, Qt::CaseInsensitive) == 0;
                });
            }
            const auto existing = std::find_if(m.strikes.begin(), m.strikes.end(), [&](const Strike &s) {
                return s.name.trimmed().compare(made.name, Qt::CaseInsensitive) == 0;
            });
            if (!chosen(options, made.when))
            {
                continue;
            }
            if (existing == m.strikes.end())
            {
                // Melee before ranged, as Paizo prints them.
                Strike strike = makeStrike(m, made, level);
                if (!made.damageText.isEmpty())
                {
                    c.writtenDamage << strike.name;
                }
                const auto at = isMelee(strike) ? std::find_if(m.strikes.begin(), m.strikes.end(),
                                                               [](const Strike &s) { return !isMelee(s); })
                                                : m.strikes.end();
                m.strikes.insert(at, strike);
            }
            else if (made.mergeExtra)
            {
                // Its own fangs get the venom (and finesse) instead.
                joinRider(existing->damage, made.extra);
                for (const QString &trait : splitList(made.traits).first)
                {
                    if (findItem(splitList(existing->traits).first, trait) < 0)
                    {
                        addMissing(existing->traits, trait);
                    }
                }
            }
        }
    }

    void applyStrikeTraitsAndDamage(const Strikes &part, Context &c)
    {
        Monster &m = c.m;
        const ChoiceText &choice = c.choice;
        PlaceholderContext &context = *c.text;
        // The damage its new Strikes have written out: "{=max(1, level /
        // 3)}d8 void", "{=strength + 2}d6", "{opt:energy}".
        for (Strike &strike : m.strikes)
        {
            if (c.writtenDamage.contains(strike.name))
            {
                strike.damage = expandPlaceholders(expandChoices(strike.damage, choice), context);
            }
        }
        // Its Strikes, its own new ones included, gain traits and damage.
        for (Strike &strike : m.strikes)
        {
            QStringList gained = part.strikeTraitsAll;
            if (isMelee(strike))
            {
                gained += part.strikeTraitsMelee;
            }
            for (const QString &trait : gained)
            {
                if (findItem(splitList(strike.traits).first, trait) < 0)
                {
                    addMissing(strike.traits, trait);
                }
            }
            for (const QString &plus : {part.strikeDamageAll, isMelee(strike) ? part.strikeDamageMelee : QString()})
            {
                if (!plus.isEmpty())
                {
                    // {opt:...} in lower case, as before; then the rest
                    // ({steps|...}, {=...}) at its new level.
                    const QString text = expandPlaceholders(expandChoices(plus, choice), context);
                    joinRider(strike.damage, text);
                }
            }
            for (const auto &[type, plus] : part.strikeDamageByType)
            {
                if (damageTypeOf(strike.damage) == type.trimmed().toLower())
                {
                    joinRider(strike.damage, expandPlaceholders(expandChoices(plus, choice), context));
                }
            }
        }
    }
} // namespace monster::changes
