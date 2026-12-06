// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include "Model/Changes/Common.h"

// Defenses: "hp", "hpAbilities", "immunities", "removeImmunities", "resistances", "weaknesses" and "saveNote"
// (see Model/Changes/Common.h for the parts).
namespace monster::changes
{
    struct Defenses
    {
        std::vector<Step> hp;    // HP change by the level before it
        // Added if missing: immunities.
        QStringList immunities;
        // Added, or raised to this amount if it has a smaller one.
        std::vector<Typed> resistances;
        // Added, or raised to this amount if it has a smaller one.
        std::vector<Typed> weaknesses;
        // After its HP, as Paizo prints them: "void healing", or a typed
        // amount ("fast healing" 7).
        QStringList hpAbilities;
        std::vector<Typed> hpAmounts;
        QString saveNote; // added to the saves' note
        // Immunities it loses ("fire"; "fire" also takes "fire (except
        // magical)"), each only when its `when` is made; before this one's
        // immunities, resistances and weaknesses, so a weakness to fire can
        // replace an immunity to it.
        std::vector<Typed> removeImmunities;
    };

    // Reads its keys from a "changes" object.
    void read(Defenses &part, const QJsonObject &changes);

    // Its steps, in the order apply() calls them (Model/Adjustments.cpp).
    void applyHp(const Defenses &part, Context &c);
    void applyHpAbilitiesAndSaveNote(const Defenses &part, Context &c);
    void applyImmunitiesResistancesWeaknesses(const Defenses &part, Context &c);
} // namespace monster::changes
