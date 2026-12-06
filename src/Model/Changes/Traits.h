// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include "Model/Changes/Common.h"

// Traits: "traits", "removeTraits", "replaceTraits", "replaceOrAdd", "removeLiving" and "livingType"
// (see Model/Changes/Common.h for the parts).
namespace monster::changes
{
    struct Traits
    {
        // Added if missing: traits.
        QStringList traits;
        QStringList removeTraits;
        // A trait (or the creature type) that becomes another: animal ->
        // beast.
        std::vector<std::pair<QString, QString>> replaceTraits;
        // A trait replaced by another, or the other added if it's missing
        // (an ancestry's: any ancestry -> dwarf, on any NPC); the creature
        // type too (humanoid -> plant). kAnyAncestry replaces all its
        // ancestry traits. {"any ancestry": "dwarf"}, or with a condition
        // {"any ancestry": {"to": "mutant", "when": "mutant"}}: only when
        // that choice is made (see Ability::when).
        struct ReplaceOrAdd
        {
            QString from, to, when;
        };
        std::vector<ReplaceOrAdd> replaceOrAdd;
        // Loses the traits of its life: human, humanoid and the ancestry
        // traits; a creature type among them becomes `livingType`.
        bool removeLiving = false;
        QString livingType;
    };

    // Reads its keys from a "changes" object.
    void read(Traits &part, const QJsonObject &changes);

    // Its steps, in the order apply() calls them (Model/Adjustments.cpp).
    void applyTraits(const Traits &part, Context &c);
    void applyRemoveTraits(const Traits &part, Context &c);
    void applyReplaceTraits(const Traits &part, Context &c);
} // namespace monster::changes
