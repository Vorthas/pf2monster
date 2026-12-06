// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Model/Changes/Statistics.h"

#include "Model/Adjustments.h"

namespace monster::changes
{
    namespace
    {
        // The statistics that take the bonus (attributes, HP and the
        // resistances don't).
        bool takesBonus(const QString &key)
        {
            static const QStringList keys = [] {
                QStringList list{"perception", "ac", "fortitude", "reflex", "will",
                                 "spelldc", "spellattack"};
                for (const char *skill : kSkills)
                {
                    list << QString::fromLatin1(skill);
                }
                return list;
            }();
            return keys.contains(key) || isLoreKey(key);
        }
    } // namespace

    void read(Statistics &part, const QJsonObject &changes)
    {
        part.bonus = changes.value(QStringLiteral("bonus")).toInt();
        const QJsonObject statChanges = changes.value(QStringLiteral("statChanges")).toObject();
        for (auto it = statChanges.begin(); it != statChanges.end(); ++it)
        {
            part.statChanges.emplace_back(it.key(), it.value().toInt());
        }
        part.bonusSkip = readStrings(changes.value(QStringLiteral("bonusSkip")));
    }

    void applyBonus(const Statistics &part, Context &c)
    {
        Monster &m = c.m;
        if (part.bonus != 0)
        {
            const bool dcs = !part.bonusSkip.contains(QStringLiteral("dcs"));
            for (auto &[key, stat] : m.stats)
            {
                if (takesBonus(key) && !stat.value.isEmpty() && !part.bonusSkip.contains(key) &&
                    (dcs || key != QLatin1String("spelldc")))
                {
                    stat.value = add(stat.value, part.bonus);
                }
            }
            for (SpellList &list : m.morespells)
            {
                for (Stat *stat : {&list.spelldc, &list.spellattack})
                {
                    if (!stat->value.isEmpty() && (dcs || stat != &list.spelldc))
                    {
                        stat->value = add(stat->value, part.bonus);
                    }
                }
            }
            for (Strike &strike : m.strikes)
            {
                strike.attack = add(strike.attack, part.bonus);
            }
            if (dcs)
            {
                for (Special &special : m.specials)
                {
                    special.description = addTextDcs(special.description, part.bonus);
                }
            }
        }
    }

    void applyStatChanges(const Statistics &part, Context &c)
    {
        Monster &m = c.m;
        for (const auto &[key, delta] : part.statChanges)
        {
            if (m.findStat(key) && !m.stat(key).value.isEmpty())
            {
                Stat &stat = m.stat(key);
                stat.value = add(stat.value, delta);
            }
        }
    }
} // namespace monster::changes
