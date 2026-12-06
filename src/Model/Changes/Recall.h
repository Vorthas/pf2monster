// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include "Model/Changes/Common.h"

// Recall Knowledge: "recallKnowledge", the DC and skills of its Recall Knowledge
// (see Model/Changes/Common.h for the parts).
namespace monster::changes
{
    struct Recall
    {
        // Recall Knowledge (when its choice is made): the DC at this
        // difficulty instead of its rarity's, and more skills (Rumored
        // Cryptid's Creature Obscura: incredibly hard, Society or a Lore).
        QString recallDifficulty;
        QStringList recallSkills;
        QString recallWhen;
    };

    // Reads its keys from a "changes" object.
    void read(Recall &part, const QJsonObject &changes);

    // Its steps, in the order apply() calls them (Model/Adjustments.cpp).
    void applyRecallKnowledge(const Recall &part, Context &c);
} // namespace monster::changes
