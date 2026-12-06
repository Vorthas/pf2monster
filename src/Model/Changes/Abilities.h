// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include "Model/Changes/Common.h"

// Abilities: "abilityDcs", "editAbilities", "splitAreaDamage", and the abilities it makes ("abilities", top level)
// (see Model/Changes/Common.h for the parts).
namespace monster::changes
{
    struct Abilities
    {
        // An ability it adds to the statblock. Its text can hold text
        // placeholders ({Name}, {level}, {=level / 2}, {opt:key}, ...): see
        // Model/StatblockText.h, and docs/CustomData.md ("Text
        // placeholders") for the full list users read.
        // The traits and name can hold them too ("arcane,
        // {opt:energy|lower}", "Curse of the Were{opt:animal|lower}"); a
        // trait that comes out empty is left out.
        // Not added if the creature has an ability of that name already
        // (Reactive Strike, or the user's own Energy Wave).
        struct Ability
        {
            QString key; // unique within the adjustment
            QString name;
            QString type;    // general, defense, offense
            QString actions; // none, one, two, three, "one to three", ..., free, reaction
            QString traits;
            QString description;
            // Only when this choice is made: "abilities:stench" (picked),
            // "skills:diplomacy" (chosen), "primaryExtreme" (ticked); "a&b"
            // for both; "!fullText" when it isn't.
            QString when;
        };
        std::vector<Ability> abilities;
        // DCs in the texts of the abilities it already has, raised or
        // lowered (Sporeborn: -2). For each ability the first entry that
        // fits wins: its `when` is made and, with `match`, one of those
        // words is among the ability's traits or starts a word of its name
        // ("spore" fits Emit Spores). Spell DCs are spellBonus's.
        struct AbilityDcs
        {
            int change = 0;
            QStringList match;
            QString when;
        };
        std::vector<AbilityDcs> abilityDcs;
        // Its abilities whose name holds `match` ("breath"): renamed (if
        // the name lacks `rename`), `addDamage` after their first damage
        // ("plus 4d6 void damage"), `append` after their text, `traits`
        // added (Ravener's Void Breath). Text can hold {name}, {opt:...}.
        struct EditAbility
        {
            QString match, rename, addDamage, append, traits;
        };
        std::vector<EditAbility> editAbilities;
        // The damage in its aura and area abilities (the aura trait, or
        // "10-foot emanation", cone, line, burst, cylinder, wall in the
        // text) half this type (Necromental: "void"): the greater half
        // keeps its type, "9d6 electricity damage" -> "5d6 electricity and
        // 4d6 void damage"; "7 fire damage" -> "4 fire and 3 void damage".
        // Every type but void and vitality; one die, or a flat 1, stays.
        QString splitAreaDamage;
    };

    // Reads its keys from a "changes" object.
    void read(Abilities &part, const QJsonObject &changes);

    // Its steps, in the order apply() calls them (Model/Adjustments.cpp).
    void applyAbilityDcs(const Abilities &part, Context &c);
    void applyAbilities(const Abilities &part, Context &c);
} // namespace monster::changes
