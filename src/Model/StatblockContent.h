// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include "Model/Monster.h"

namespace monster
{
    class Catalogue;

    // What the Statblock shows for a creature or hazard, before it's written
    // as Scribe markdown (toScribe): its adjustments and templates applied
    // (looked up in `catalogue`), then its text placeholders worked out at
    // the adjusted level, then (with `withoutLevel`) GM Core's Proficiency
    // without Level, then its references and % from the numbers that leaves.
    struct StatblockContent
    {
        Monster monster;
        // Proficiency without Level: the level taken off (0: off, or a
        // level of 0 or below, which it leaves as it is).
        int withoutLevel = 0;
    };

    StatblockContent statblockContent(const Monster &monster, const Catalogue &catalogue, bool withoutLevel);
} // namespace monster
