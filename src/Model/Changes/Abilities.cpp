// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Model/Changes/Abilities.h"

#include "Model/Adjustments.h"
#include "Model/Benchmarks.h"
#include "Model/Catalogue.h"

#include <QJsonArray>

namespace monster::changes
{
    namespace
    {
        // "death, , primal" -> "death, primal".
        QString withoutEmptyItems(const QString &list)
        {
            QStringList items;
            for (const QString &item : list.split(QLatin1Char(',')))
            {
                if (!item.trimmed().isEmpty())
                {
                    items << item.trimmed();
                }
            }
            return items.join(QStringLiteral(", "));
        }

        // Whether an ability fits an abilityDcs entry's words: one is among
        // its traits, or starts a word of its name ("spore": Emit Spores).
        // No words: every ability fits.
        bool abilityFits(const Special &special, const QStringList &match)
        {
            if (match.isEmpty())
            {
                return true;
            }
            static const QRegularExpression nonWord(QStringLiteral(R"([^\w']+)"));
            const QStringList nameWords = special.name.split(nonWord, Qt::SkipEmptyParts);
            QStringList traits;
            for (const QString &trait : special.traits.split(QLatin1Char(',')))
            {
                traits << trait.trimmed().toLower();
            }
            for (const QString &word : match)
            {
                if (traits.contains(word))
                {
                    return true;
                }
                for (const QString &nameWord : nameWords)
                {
                    if (nameWord.startsWith(word, Qt::CaseInsensitive))
                    {
                        return true;
                    }
                }
            }
            return false;
        }

        // Its aura and area abilities' damage half `into` (see
        // Modifier::splitAreaDamage).
        void splitAreaDamage(Monster &m, const QString &into)
        {
            // Every damage type but void and vitality (and `into` itself).
            static const QStringList types{"acid",   "bleed",    "bludgeoning", "cold",     "electricity",
                                           "fire",   "force",    "mental",      "piercing", "poison",
                                           "slashing", "sonic",  "spirit"};
            static const QRegularExpression area(
                QStringLiteral(R"(\b\d+-(?:foot|feet)[- ](?:emanation|cone|line|burst|cylinder|wall)\b)"),
                QRegularExpression::CaseInsensitiveOption);
            // "9d6 electricity damage", "2d6+4 persistent fire damage",
            // "7 fire damage".
            static const QRegularExpression amount(
                QStringLiteral(R"(\b(\d+)(?:d(\d+)(?:\s*([+-])\s*(\d+))?)?(\s+persistent)?\s+([a-z]+)\s+damage\b)"),
                QRegularExpression::CaseInsensitiveOption);
            for (Special &s : m.specials)
            {
                const QStringList traits = splitList(s.traits).first;
                const bool aura = std::any_of(traits.begin(), traits.end(), [](const QString &t) {
                    return t.compare(QLatin1String("aura"), Qt::CaseInsensitive) == 0;
                });
                if (s.placeholder || !(aura || area.match(s.description).hasMatch()))
                {
                    continue;
                }
                QString out;
                qsizetype at = 0;
                for (auto it = amount.globalMatch(s.description); it.hasNext();)
                {
                    const QRegularExpressionMatch match = it.next();
                    const QString type = match.captured(6).toLower();
                    const int count = match.captured(1).toInt();
                    const bool dice = !match.captured(2).isEmpty();
                    // One die, or a flat 1: the void half would be nothing.
                    if (!types.contains(type) || type == into || count < 2)
                    {
                        continue;
                    }
                    // The greater half keeps its type: 9 -> 5 and 4.
                    auto part = [&](bool greater) {
                        const int n = greater ? (count + 1) / 2 : count / 2;
                        QString text = QString::number(n);
                        if (dice)
                        {
                            text += QLatin1Char('d') + match.captured(2);
                            if (!match.captured(4).isEmpty())
                            {
                                const int modifier = match.captured(4).toInt();
                                const int half = greater ? (modifier + 1) / 2 : modifier / 2;
                                if (half > 0)
                                {
                                    text += match.captured(3) + QString::number(half);
                                }
                            }
                        }
                        return text + match.captured(5); // " persistent"
                    };
                    out += QStringView(s.description).mid(at, match.capturedStart() - at);
                    out += part(true) + QLatin1Char(' ') + match.captured(6) + QStringLiteral(" and ") + part(false) +
                           QLatin1Char(' ') + into + QStringLiteral(" damage");
                    at = match.capturedEnd();
                }
                if (at > 0)
                {
                    s.description = out + QStringView(s.description).mid(at);
                }
            }
        }

        // Its abilities that `edit` matches, changed (see
        // Abilities::EditAbility).
        void editAbilities(Monster &m, const Abilities::EditAbility &edit, const PlaceholderContext &context)
        {
            // Its damage: "8d8 cold damage", and any joined to it ("and 8d8
            // void damage", "plus 2d6 fire damage").
            static const QRegularExpression damage(QStringLiteral(
                R"(\b\d+d\d+(?:\s*[+-]\s*\d+)?\s+[a-z]+\s+damage\b)"
                R"((?:,?\s+(?:and|plus)\s+\d+d\d+(?:\s*[+-]\s*\d+)?\s+(?:persistent\s+)?[a-z]+\s+damage\b)*)"));
            for (Special &s : m.specials)
            {
                if (s.placeholder || !s.name.contains(edit.match, Qt::CaseInsensitive))
                {
                    continue;
                }
                if (!edit.rename.isEmpty() && !s.name.contains(edit.rename, Qt::CaseInsensitive))
                {
                    // Its old name in any text that names it ("can't use
                    // Frost Breath again", "recharges its Frost Breath").
                    const QString old = s.name.trimmed();
                    const QRegularExpression named(QStringLiteral(R"(\b%1\b)").arg(QRegularExpression::escape(old)));
                    for (Special &other : m.specials)
                    {
                        other.description.replace(named, edit.rename);
                    }
                    s.name = edit.rename;
                }
                if (!edit.addDamage.isEmpty() && !s.description.contains(edit.addDamage, Qt::CaseInsensitive))
                {
                    if (const QRegularExpressionMatch match = damage.match(s.description); match.hasMatch())
                    {
                        s.description.insert(match.capturedEnd(), QStringLiteral(" plus ") + edit.addDamage);
                    }
                    else
                    {
                        s.description = s.description.trimmed() +
                                        QStringLiteral(" It deals an additional %1.").arg(edit.addDamage);
                    }
                }
                const QString append = expandPlaceholders(edit.append, context);
                if (!append.isEmpty() && !s.description.contains(append))
                {
                    s.description = s.description.trimmed() + QLatin1Char(' ') + append;
                }
                for (const QString &trait : withoutEmptyItems(expandPlaceholders(edit.traits, context)).split(
                         QStringLiteral(", "), Qt::SkipEmptyParts))
                {
                    if (findItem(splitList(s.traits).first, trait) < 0)
                    {
                        addMissing(s.traits, trait);
                    }
                }
            }
        }

        // Puts an ability an adjustment makes in the place the user gave
        // it, else at the end.
        void placeGenerated(Monster &m, const Special &made)
        {
            const auto place = std::find_if(m.specials.begin(), m.specials.end(), [&](const Special &s) {
                return s.placeholder && s.generated == made.generated;
            });
            if (place != m.specials.end())
            {
                *place = made;
            }
            else
            {
                m.specials.push_back(made);
            }
        }
    } // namespace

    void read(Abilities &part, const QJsonObject &changes)
    {
        for (const QJsonValue &v : changes.value(QStringLiteral("abilityDcs")).toArray())
        {
            const QJsonObject o = v.toObject();
            Abilities::AbilityDcs entry;
            entry.change = o.value(QStringLiteral("change")).toInt();
            // "poison, spore" or ["poison", "spore"].
            const QJsonValue match = o.value(QStringLiteral("match"));
            const QStringList words =
                match.isArray() ? readStrings(match) : match.toString().split(QLatin1Char(','));
            for (const QString &word : words)
            {
                if (!word.trimmed().isEmpty())
                {
                    entry.match << word.trimmed().toLower();
                }
            }
            entry.when = o.value(QStringLiteral("when")).toString();
            part.abilityDcs.push_back(entry);
        }
        part.splitAreaDamage = changes.value(QStringLiteral("splitAreaDamage")).toString().trimmed().toLower();
        for (const QJsonValue &v : changes.value(QStringLiteral("editAbilities")).toArray())
        {
            const QJsonObject o = v.toObject();
            part.editAbilities.push_back({o.value(QStringLiteral("match")).toString(),
                                       o.value(QStringLiteral("rename")).toString(),
                                       o.value(QStringLiteral("addDamage")).toString(),
                                       o.value(QStringLiteral("append")).toString(),
                                       o.value(QStringLiteral("traits")).toString()});
        }
    }

    void applyAbilityDcs(const Abilities &part, Context &c)
    {
        Monster &m = c.m;
        const QJsonObject &options = c.options;
        if (!part.abilityDcs.empty())
        {
            for (Special &special : m.specials)
            {
                for (const Abilities::AbilityDcs &entry : part.abilityDcs)
                {
                    if (chosen(options, entry.when) && abilityFits(special, entry.match))
                    {
                        special.description = addTextDcs(special.description, entry.change);
                        break;
                    }
                }
            }
        }
    }

    void applyAbilities(const Abilities &part, Context &c)
    {
        Monster &m = c.m;
        const QJsonObject &options = c.options;
        const Modifier &mod = c.mod;
        PlaceholderContext &context = *c.text;
        for (const Abilities::EditAbility &edit : part.editAbilities)
        {
            editAbilities(m, edit, context);
        }
        // Before its own abilities are added (they're its own type).
        if (!part.splitAreaDamage.isEmpty())
        {
            splitAreaDamage(m, part.splitAreaDamage);
        }
        for (const Abilities::Ability &a : part.abilities)
        {
            if (!chosen(options, a.when))
            {
                continue;
            }
            const QString abilityName = expandPlaceholders(a.name, context);
            // One it has already (its own Reactive Strike) isn't added again.
            const bool has = std::any_of(m.specials.begin(), m.specials.end(), [&](const Special &s) {
                return !s.placeholder && s.name.trimmed().compare(abilityName, Qt::CaseInsensitive) == 0;
            });
            if (has)
            {
                continue;
            }
            Special made;
            made.name = abilityName;
            made.type = a.type;
            made.actions = a.actions;
            made.traits = withoutEmptyItems(expandPlaceholders(a.traits, context));
            made.description = expandPlaceholders(a.description, context);
            made.generated = mod.id + QLatin1Char(':') + a.key;
            placeGenerated(m, made);
        }
    }
} // namespace monster::changes
