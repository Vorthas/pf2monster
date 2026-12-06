// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Model/Changes/Recall.h"

#include "Model/Adjustments.h"

namespace monster::changes
{
    void read(Recall &part, const QJsonObject &changes)
    {
        if (const QJsonObject o = changes.value(QStringLiteral("recallKnowledge")).toObject(); !o.isEmpty())
        {
            part.recallDifficulty = o.value(QStringLiteral("difficulty")).toString();
            part.recallSkills = readStrings(o.value(QStringLiteral("skills")));
            part.recallWhen = o.value(QStringLiteral("when")).toString();
        }
    }

    void applyRecallKnowledge(const Recall &part, Context &c)
    {
        Monster &m = c.m;
        const QJsonObject &options = c.options;
        if ((!part.recallDifficulty.isEmpty() || !part.recallSkills.isEmpty()) && chosen(options, part.recallWhen))
        {
            if (!part.recallDifficulty.isEmpty())
            {
                m.recallDifficulty = part.recallDifficulty;
            }
            for (const QString &skill : part.recallSkills)
            {
                if (!m.recallSkills.contains(skill))
                {
                    m.recallSkills << skill;
                }
            }
        }
    }
} // namespace monster::changes
