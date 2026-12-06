// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Model/Changes/Spells.h"

#include "Model/Adjustments.h"
#include "Model/Benchmarks.h"
#include "Model/Catalogue.h"

#include <QJsonArray>

namespace monster::changes
{
    namespace
    {
        void addInnateSpell(Monster &m, const Spells::InnateSpell &spell, int level)
        {
            // Index 0 is 10th rank, 9 is 1st, 10 the cantrips.
            const int index = spell.rank == QLatin1String("cantrip")
                                  ? kCantrips
                                  : 10 - std::clamp(evaluateFormula(spell.rank, level).value_or(1), 1, 10);
            QString *ranks = nullptr;
            if (m.spelltype.trimmed().compare(spell.list, Qt::CaseInsensitive) == 0)
            {
                ranks = m.spells.data();
            }
            for (SpellList &list : m.morespells)
            {
                if (!ranks && list.name.trimmed().compare(spell.list, Qt::CaseInsensitive) == 0)
                {
                    ranks = list.spells.data();
                }
            }
            if (!ranks)
            {
                SpellList list;
                list.name = spell.list;
                list.spelldc.benchmark = spell.dc.section(QLatin1Char(':'), -1);
                const int dc = listDc(m, spell.dc, level);
                list.spelldc.value = Value(dc);
                if (spell.attack)
                {
                    list.spellattack.value = Value(dc - 8);
                }
                // Its cantrips at its new level's rank (the statblock would
                // use the level the benchmarks are built from).
                list.cantriplevel = Value(std::clamp((level + 1) / 2, 1, 10));
                m.morespells.push_back(list);
                ranks = m.morespells.back().spells.data();
            }
            QString &at = ranks[index];
            if (!at.contains(spell.spell, Qt::CaseInsensitive))
            {
                at = at.trimmed().isEmpty() ? spell.spell : at.trimmed() + QStringLiteral(", ") + spell.spell;
            }
        }

        // Domain spells for the chosen domains (see Spells::DomainSpells).
        void addDomainSpells(Monster &m, const Spells::DomainSpells &d, const QJsonObject &options, int level, const Catalogue &catalogue)
        {
            QStringList spells;
            for (const QString &key : d.choices)
            {
                const QString chosenOne = options.value(key).toString();
                for (const Domain &domain : catalogue.domains())
                {
                    if (!chosenOne.isEmpty() && domain.key == chosenOne)
                    {
                        spells << domain.spell;
                        if (level >= d.advancedLevel)
                        {
                            spells << domain.advanced;
                        }
                    }
                }
            }
            spells.removeDuplicates();
            if (spells.isEmpty())
            {
                return;
            }
            SpellList list;
            list.name = d.list;
            list.spelldc.benchmark = d.dc.section(QLatin1Char(':'), -1);
            list.spelldc.value = Value(listDc(m, d.dc, level));
            list.focuspoints = Value(stepFor(d.points, level));
            const int rank = std::clamp((level + 1) / 2, 1, 10);
            list.spells[static_cast<size_t>(10 - rank)] = spells.join(QStringLiteral(", "));
            m.morespells.push_back(list);
        }
    } // namespace

    void read(Spells &part, const QJsonObject &changes)
    {
        part.spellBonus = changes.value(QStringLiteral("spellBonus")).toInt();
        for (const QJsonValue &v : changes.value(QStringLiteral("innateSpells")).toArray())
        {
            const QJsonObject o = v.toObject();
            Spells::InnateSpell spell;
            spell.list = o.value(QStringLiteral("list")).toString(QStringLiteral("Divine Innate"));
            spell.spell = o.value(QStringLiteral("spell")).toString();
            spell.rank = o.value(QStringLiteral("rank")).toString();
            spell.dc = o.value(QStringLiteral("dc")).toString(spell.dc);
            spell.when = o.value(QStringLiteral("when")).toString();
            spell.attack = o.value(QStringLiteral("attack")).toBool();
            part.innateSpells.push_back(spell);
        }
        if (const QJsonObject o = changes.value(QStringLiteral("domainSpells")).toObject(); !o.isEmpty())
        {
            Spells::DomainSpells d;
            d.choices = readStrings(o.value(QStringLiteral("choices")));
            d.list = o.value(QStringLiteral("list")).toString();
            d.advancedLevel = o.value(QStringLiteral("advancedLevel")).toInt();
            d.points = readSteps(o.value(QStringLiteral("points")));
            d.dc = o.value(QStringLiteral("dc")).toString(QStringLiteral("moderate"));
            part.domainSpells = d;
        }
    }

    void applySpellBonus(const Spells &part, Context &c)
    {
        Monster &m = c.m;
        if (part.spellBonus != 0)
        {
            for (auto &[key, stat] : m.stats)
            {
                if ((key == QLatin1String("spelldc") || key == QLatin1String("spellattack")) &&
                    !stat.value.isEmpty())
                {
                    stat.value = add(stat.value, part.spellBonus);
                }
            }
            for (SpellList &list : m.morespells)
            {
                for (Stat *stat : {&list.spelldc, &list.spellattack})
                {
                    if (!stat->value.isEmpty())
                    {
                        stat->value = add(stat->value, part.spellBonus);
                    }
                }
            }
        }
    }

    void applyInnateAndDomainSpells(const Spells &part, Context &c)
    {
        Monster &m = c.m;
        const QJsonObject &options = c.options;
        int &level = c.level;
        const Catalogue &catalogue = c.catalogue;
        for (const Spells::InnateSpell &spell : part.innateSpells)
        {
            if (chosen(options, spell.when))
            {
                addInnateSpell(m, spell, level);
            }
        }
        if (part.domainSpells)
        {
            addDomainSpells(m, *part.domainSpells, options, level, catalogue);
        }
    }
} // namespace monster::changes
