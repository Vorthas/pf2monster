// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include "Model/Changes/Common.h"

// Attributes and items: "attributes", "attributeMin", "attributeSet" and "items"
// (see Model/Changes/Common.h for the parts).
namespace monster::changes
{
    struct Attributes
    {
        // Attributes raised to at least this ("intelligence": -3).
        std::vector<std::pair<QString, int>> attributeMin;
        QStringList items; // added to its Items if missing
        // Attributes set to these (Ghost: Strength -5, Constitution +0).
        std::vector<std::pair<QString, int>> attributeSet;
        // The editor's Attributes lines ("attributes": [{"attribute":
        // "intelligence", "change": -2, "min": -4}, ...]): set to `set`, or
        // changed by `change` (when it has a number), with `min` / `max`
        // stopping a change there; one already past them stays as it is
        // (Intelligence -5, "-2 (min -4)": still -5).
        struct AttributeChange
        {
            QString attribute; // "intelligence"
            std::optional<int> set;
            int change = 0;
            std::optional<int> min, max;
        };
        std::vector<AttributeChange> attributeChanges;
    };

    // Reads its keys from a "changes" object.
    void read(Attributes &part, const QJsonObject &changes);

    // Its steps, in the order apply() calls them (Model/Adjustments.cpp).
    void applyItems(const Attributes &part, Context &c);
    void applyAttributes(const Attributes &part, Context &c);
} // namespace monster::changes
