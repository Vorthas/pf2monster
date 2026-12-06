// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include "Model/Changes/Common.h"

// Statistics: "bonus" (with "bonusSkip") and "statChanges", added to its numbers
// (see Model/Changes/Common.h for the parts).
namespace monster::changes
{
    struct Statistics
    {
        int bonus = 0;  // AC, attacks, DCs, saves, Perception, skills
        // Statistics changed by an amount when it has them (Will -1,
        // Athletics -2).
        std::vector<std::pair<QString, int>> statChanges;
        // Left out of `bonus`: "perception", "dcs" (several templates list
        // only some of the statistics).
        QStringList bonusSkip;
    };

    // Reads its keys from a "changes" object.
    void read(Statistics &part, const QJsonObject &changes);

    // Its steps, in the order apply() calls them (Model/Adjustments.cpp).
    void applyBonus(const Statistics &part, Context &c);
    void applyStatChanges(const Statistics &part, Context &c);
} // namespace monster::changes
