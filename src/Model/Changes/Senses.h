// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include "Model/Changes/Common.h"

// Perception and senses: "senses" and "senseUpgrades", after its Perception
// (see Model/Changes/Common.h for the parts).
namespace monster::changes
{
    struct Senses
    {
        // Added if missing: senses ("tremorsense (imprecise) 60 feet",
        // after Perception).
        QStringList senses;
        // A sense it has that becomes another (darkvision -> greater
        // darkvision); `senses` it lacks are added as usual.
        std::vector<std::pair<QString, QString>> senseUpgrades;
    };

    // Reads its keys from a "changes" object.
    void read(Senses &part, const QJsonObject &changes);

    // Its steps, in the order apply() calls them (Model/Adjustments.cpp).
    void applySenses(const Senses &part, Context &c);
} // namespace monster::changes
