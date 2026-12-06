// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Model/Changes/Skills.h"

#include "Model/Adjustments.h"
#include "Model/Benchmarks.h"

#include <QJsonArray>

namespace monster::changes
{
    namespace
    {
        // Sets the skills to its highest skill modifier (Lore included);
        // nothing if it has no skills.
        void skillsToHighest(Monster &m, const QStringList &skills)
        {
            std::optional<int> highest;
            QStringList keys;
            for (const char *skill : kSkills)
            {
                keys << QString::fromLatin1(skill);
            }
            keys += m.loreKeys();
            for (const QString &key : keys)
            {
                if (const Stat *stat = m.findStat(key))
                {
                    if (const std::optional<int> n = stat->value.number(); n && (!highest || *n > *highest))
                    {
                        highest = n;
                    }
                }
            }
            if (!highest)
            {
                return;
            }
            for (const QString &key : skills)
            {
                Stat &stat = m.stat(key);
                if (stat.value.number().value_or(*highest - 1) < *highest)
                {
                    stat.value = Value(*highest);
                }
            }
        }

        // Skills raised to a benchmark of the level (see
        // Modifier::skillBenchmarks).
        void raiseSkills(Monster &m, const Modifier &mod, const QJsonObject &options, int level)
        {
            for (const auto &[skill, wanted] : mod.skills.skillBenchmarks)
            {
                QString benchmark = wanted;
                if (wanted == QLatin1String("primary"))
                {
                    benchmark = options.value(QStringLiteral("primaryExtreme")).toBool() && level >= 11
                                    ? QStringLiteral("extreme")
                                    : QStringLiteral("high");
                }
                else if (wanted == QLatin1String("secondary"))
                {
                    benchmark = QStringLiteral("moderate");
                }
                const Hint h = hint(Table::Skill, level, benchmark);
                if (!h.valid || !h.value)
                {
                    continue;
                }
                Stat &stat = m.stat(skill);
                if (stat.value.number().value_or(*h.value - 1) < *h.value)
                {
                    stat.value = Value(*h.value);
                }
            }
        }

        // Its highest skill modifier (Lore included), if it has skills.
        std::optional<int> highestSkill(const Monster &m)
        {
            std::optional<int> highest;
            QStringList keys;
            for (const char *skill : kSkills)
            {
                keys << QString::fromLatin1(skill);
            }
            keys += m.loreKeys();
            for (const QString &key : keys)
            {
                if (const Stat *stat = m.findStat(key))
                {
                    if (const std::optional<int> n = stat->value.number(); n && (!highest || *n > *highest))
                    {
                        highest = n;
                    }
                }
            }
            return highest;
        }

        // A skill's value for a benchmark at the level, if the table has it.
        std::optional<int> skillValue(int level, const QString &benchmark)
        {
            const Hint h = hint(Table::Skill, level, benchmark);
            return h.valid ? h.value : std::nullopt;
        }

        void raiseTo(Stat &stat, std::optional<int> value)
        {
            if (value && stat.value.number().value_or(*value - 1) < *value)
            {
                stat.value = Value(*value);
            }
        }

        // NPC Core's Lore skills (see Modifier::lores); `name` with its
        // choices filled in.
        void addLore(Monster &m, const QString &name, const QString &benchmark, int level)
        {
            if (name.trimmed().isEmpty())
            {
                return;
            }
            const std::optional<int> value =
                benchmark == QLatin1String("highest") ? highestSkill(m) : skillValue(level, benchmark);
            QString key;
            for (const QString &k : m.loreKeys())
            {
                if (m.stat(k).name.trimmed().compare(name.trimmed(), Qt::CaseInsensitive) == 0)
                {
                    key = k;
                    break;
                }
            }
            if (key.isEmpty())
            {
                for (const QString &k : m.loreKeys())
                {
                    if (m.stat(k).value.isEmpty())
                    {
                        key = k;
                        break;
                    }
                }
            }
            if (key.isEmpty())
            {
                key = m.addLore();
            }
            Stat &stat = m.stat(key);
            stat.name = name.trimmed();
            raiseTo(stat, value);
        }
    } // namespace

    void read(Skills &part, const QJsonObject &changes)
    {
        part.skillsToHighest = readStrings(changes.value(QStringLiteral("skillsToHighest")));
        for (const QJsonValue &v : changes.value(QStringLiteral("lores")).toArray())
        {
            const QJsonObject o = v.toObject();
            part.lores.push_back({o.value(QStringLiteral("name")).toString(),
                               o.value(QStringLiteral("benchmark")).toString(QStringLiteral("high"))});
        }
        for (const QJsonValue &v : changes.value(QStringLiteral("newSkills")).toArray())
        {
            const QJsonObject o = v.toObject();
            part.newSkills.push_back({o.value(QStringLiteral("skill")).toString(),
                                   o.value(QStringLiteral("benchmark")).toString(QStringLiteral("moderate")),
                                   o.value(QStringLiteral("ifHigh")).toString(),
                                   o.value(QStringLiteral("better")).toString(QStringLiteral("high")),
                                   o.value(QStringLiteral("note")).toString()});
        }
        const QJsonObject skills = changes.value(QStringLiteral("skillBenchmarks")).toObject();
        for (auto it = skills.begin(); it != skills.end(); ++it)
        {
            part.skillBenchmarks.emplace_back(it.key(), it.value().toString());
        }
    }

    void applySkills(const Skills &part, Context &c)
    {
        Monster &m = c.m;
        const QJsonObject &options = c.options;
        int &level = c.level;
        const Modifier &mod = c.mod;
        skillsToHighest(m, part.skillsToHighest);
        raiseSkills(m, mod, options, level);
    }

    void applyNewSkillsAndLores(const Skills &part, Context &c)
    {
        Monster &m = c.m;
        const QJsonObject &options = c.options;
        int &level = c.level;
        const Modifier &mod = c.mod;
        for (const Skills::NewSkill &skill : part.newSkills)
        {
            Stat &stat = m.stat(skill.skill);
            if (stat.value.isEmpty())
            {
                QString benchmark = skill.benchmark;
                if (!skill.ifHigh.isEmpty())
                {
                    const Hint high = hint(Table::Attribute, level, QStringLiteral("high"));
                    if (const std::optional<int> n = m.stat(skill.ifHigh).value.number();
                        n && high.valid && high.value && *n >= *high.value)
                    {
                        benchmark = skill.better;
                    }
                }
                raiseTo(stat, skillValue(level, benchmark));
            }
            if (!skill.note.isEmpty() && !stat.note.contains(skill.note))
            {
                stat.note = stat.note.trimmed().isEmpty() ? skill.note
                                                          : stat.note.trimmed() + QStringLiteral("; ") + skill.note;
            }
        }
        for (const Skills::Lore &lore : part.lores)
        {
            QString loreName = lore.name;
            if (loreName.startsWith(QLatin1String("{opt:")) && loreName.endsWith(QLatin1Char('}')))
            {
                loreName = choiceText(mod, options, loreName.mid(5, loreName.size() - 6), level);
            }
            addLore(m, loreName, lore.benchmark, level);
        }
    }
} // namespace monster::changes
