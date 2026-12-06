// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include "Model/Changes/Common.h"

// Identity: "level", "size", "grow", "reach", "rarity", and the name's prefix ("prefix", top level)
// (see Model/Changes/Common.h for the parts).
namespace monster::changes
{
    struct Identity
    {
        QString prefix; // put before the name in the statblock
        // Whether % and the abilities' text name it with the prefix too
        // (false for Elite and Weak: "the guard").
        bool prefixInText = true;
        std::vector<Step> level; // the level change; first match wins
        QString size; // the size it becomes ("tiny"), or empty
        // Miniature: its lowest-reach melee Strikes get this reach, the
        // others `reachOthers` ("reach 0 feet" / "reach 5 feet" traits).
        std::optional<int> reachLowest;
        std::optional<int> reachOthers;
        // "rare": at least rare (a unique one stays); "raise": common ->
        // uncommon -> rare.
        QString rarity;
        // Sizes it grows by; if that makes it Huge or bigger, its melee
        // Strikes' reach grows by `growReach` feet.
        int grow = 0;
        int growReach = 0;
    };

    // Reads its keys from a "changes" object.
    void read(Identity &part, const QJsonObject &changes);

    // Its steps, in the order apply() calls them (Model/Adjustments.cpp).
    void applyLevel(const Identity &part, Context &c);
    void applyRarity(const Identity &part, Context &c);
    void applySizeAndReach(const Identity &part, Context &c);
    void applyPrefix(const Identity &part, Context &c);
} // namespace monster::changes
