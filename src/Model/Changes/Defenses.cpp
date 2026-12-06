// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Model/Changes/Defenses.h"

#include "Model/Adjustments.h"
#include "Model/Benchmarks.h"

#include <QJsonArray>

namespace monster::changes
{
    namespace
    {
        // The amount of the `type` item in a list ("fire 10" -> 10), if it
        // has one with a number.
        std::optional<int> itemAmount(const QString &list, const QString &type)
        {
            const QStringList items = splitList(list).first;
            const qsizetype at = findItem(items, type);
            return at < 0 ? std::nullopt : firstNumber(items[at]);
        }

        // Sets the amount of the `type` item in a list, in its place ("fire
        // 12" -> "fire 2"); the rest of the item stays.
        void setItemAmount(QString &list, const QString &type, int amount)
        {
            auto [items, rest] = splitList(list);
            static const QRegularExpression number(QStringLiteral(R"(\d+)"));
            if (const qsizetype at = findItem(items, type); at >= 0)
            {
                if (const QRegularExpressionMatch match = number.match(items[at]); match.hasMatch())
                {
                    items[at].replace(match.capturedStart(), match.capturedLength(), QString::number(amount));
                    list = joinList(items, rest);
                }
            }
        }

        // Removes the `type` item from a list.
        void removeItem(QString &list, const QString &type)
        {
            auto [items, rest] = splitList(list);
            if (const qsizetype at = findItem(items, type); at >= 0)
            {
                items.removeAt(at);
                list = joinList(items, rest);
            }
        }
    } // namespace

    void read(Defenses &part, const QJsonObject &changes)
    {
        part.hp = readSteps(changes.value(QStringLiteral("hp")));
        part.immunities = readStrings(changes.value(QStringLiteral("immunities")));
        part.resistances = readTyped(changes.value(QStringLiteral("resistances")));
        part.weaknesses = readTyped(changes.value(QStringLiteral("weaknesses")));
        // ["fire"] or [{"type": "fire", "when": "burnable"}].
        for (const QJsonValue &v : changes.value(QStringLiteral("removeImmunities")).toArray())
        {
            if (v.isString())
            {
                Modifier::Typed t;
                t.type = v.toString().trimmed();
                part.removeImmunities.push_back(t);
            }
            else
            {
                const std::vector<Modifier::Typed> one = readTyped(QJsonArray{v});
                part.removeImmunities.insert(part.removeImmunities.end(), one.begin(), one.end());
            }
        }
        for (const QJsonValue &v : changes.value(QStringLiteral("hpAbilities")).toArray())
        {
            if (v.isString())
            {
                part.hpAbilities << v.toString();
            }
            else
            {
                const std::vector<Modifier::Typed> one = readTyped(QJsonArray{v});
                part.hpAmounts.insert(part.hpAmounts.end(), one.begin(), one.end());
            }
        }
        part.saveNote = changes.value(QStringLiteral("saveNote")).toString();
    }

    void applyHp(const Defenses &part, Context &c)
    {
        Monster &m = c.m;
        const int before = c.before;
        if (const int change = stepFor(part.hp, before); change != 0)
        {
            Stat &hp = m.stat(QStringLiteral("hp"));
            hp.value = add(hp.value, change);
            if (const std::optional<int> n = hp.value.number(); n && *n < 1)
            {
                hp.value = add(hp.value, 1 - *n);
            }
        }
    }

    void applyHpAbilitiesAndSaveNote(const Defenses &part, Context &c)
    {
        Monster &m = c.m;
        const QJsonObject &options = c.options;
        int &level = c.level;
        const int before = c.before;
        for (const QString &ability : part.hpAbilities)
        {
            if (!m.hpAbilities.contains(ability, Qt::CaseInsensitive))
            {
                m.hpAbilities << ability;
            }
        }
        for (const Modifier::Typed &t : part.hpAmounts)
        {
            // Without an amount: added as written, when chosen
            // ({"type": "void healing", "when": "undead"}).
            if (t.plain())
            {
                const QString ability = t.suffix.isEmpty() ? t.type : t.type + QLatin1Char(' ') + t.suffix;
                if (chosen(options, t.when) && !m.hpAbilities.contains(ability, Qt::CaseInsensitive))
                {
                    m.hpAbilities << ability;
                }
                continue;
            }
            if (const int amount = typedAmount(t, before, level); amount > 0 && chosen(options, t.when))
            {
                QString list = m.hpAbilities.join(QStringLiteral(", "));
                raiseItem(list, t.type, amount, QString());
                m.hpAbilities = list.split(QStringLiteral(", "), Qt::SkipEmptyParts);
            }
        }
        // In alphabetical order, as Paizo prints them ("coffin
        // restoration, fast healing 7, void healing").
        std::sort(m.hpAbilities.begin(), m.hpAbilities.end(), [](const QString &a, const QString &b) {
            return a.compare(b, Qt::CaseInsensitive) < 0;
        });
        if (!part.saveNote.isEmpty() && !m.savenote.contains(part.saveNote))
        {
            m.savenote = m.savenote.trimmed().isEmpty() ? part.saveNote
                                                        : m.savenote.trimmed() + QStringLiteral("; ") + part.saveNote;
        }
    }

    void applyImmunitiesResistancesWeaknesses(const Defenses &part, Context &c)
    {
        Monster &m = c.m;
        const QJsonObject &options = c.options;
        int &level = c.level;
        const int before = c.before;
        const ChoiceText &choice = c.choice;
        // Removed first, so a weakness this one adds isn't skipped for
        // an immunity it takes away.
        for (const Modifier::Typed &t : part.removeImmunities)
        {
            const QString type = expandChoices(t.type, choice);
            if (type.isEmpty() || !chosen(options, t.when))
            {
                continue;
            }
            Stat &stat = m.stat(QStringLiteral("immunity"));
            QString list = stat.value.text();
            auto [items, rest] = splitList(list);
            for (qsizetype at = findItem(items, type); at >= 0; at = findItem(items, type))
            {
                items.removeAt(at);
            }
            stat.value = Value(joinList(items, rest));
        }
        for (const QString &listed : part.immunities)
        {
            const QString immunity = expandChoices(listed, choice);
            if (immunity.isEmpty())
            {
                continue;
            }
            Stat &stat = m.stat(QStringLiteral("immunity"));
            QString list = stat.value.text();
            addMissing(list, immunity);
            stat.value = Value(list);
            // Immunity wins: a resistance or weakness to it goes.
            for (const char *key : {"resistance", "weakness"})
            {
                Stat &other = m.stat(QString::fromLatin1(key));
                QString text = other.value.text();
                removeItem(text, immunity);
                other.value = Value(text);
            }
        }
        for (const auto &[typed, key, opposite] :
             {std::tuple{&part.resistances, "resistance", "weakness"},
              std::tuple{&part.weaknesses, "weakness", "resistance"}})
        {
            for (const Modifier::Typed &t : *typed)
            {
                if (!chosen(options, t.when))
                {
                    continue;
                }
                if (t.plain())
                {
                    Stat &stat = m.stat(QString::fromLatin1(key));
                    QString list = stat.value.text();
                    addMissing(list, t.suffix.isEmpty() ? t.type : t.type + QLatin1Char(' ') + t.suffix);
                    stat.value = Value(list);
                    continue;
                }
                int amount = typedAmount(t, before, level);
                // Nothing against a type it is immune to.
                if (amount <= 0 ||
                    findItem(splitList(m.stat(QStringLiteral("immunity")).value.text()).first, t.type) >= 0)
                {
                    continue;
                }
                // A resistance and a weakness to the same type cancel
                // out up to the smaller one (weakness 10 + resistance 5
                // = weakness 5).
                Stat &against = m.stat(QString::fromLatin1(opposite));
                QString otherList = against.value.text();
                if (const std::optional<int> existing = itemAmount(otherList, t.type))
                {
                    if (*existing > amount)
                    {
                        setItemAmount(otherList, t.type, *existing - amount);
                    }
                    else
                    {
                        removeItem(otherList, t.type);
                    }
                    against.value = Value(otherList);
                    amount -= *existing;
                    if (amount <= 0)
                    {
                        continue;
                    }
                }
                Stat &stat = m.stat(QString::fromLatin1(key));
                QString list = stat.value.text();
                raiseItem(list, t.type, amount,
                          t.suffix.isEmpty() ? QString() : QLatin1Char(' ') + t.suffix);
                stat.value = Value(list);
            }
        }
    }
} // namespace monster::changes
