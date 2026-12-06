// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include "Model/Changes/Common.h"

// Spells: "spellBonus", "innateSpells" and "domainSpells"
// (see Model/Changes/Common.h for the parts).
namespace monster::changes
{
    struct Spells
    {
        int spellBonus = 0; // spell DCs and spell attacks (Lich)
        // Innate spells added to a spell list of that name ("Divine
        // Innate"), made if it has none, with the DC from the spell DC
        // table at `dc` for its level: "telekinetic haul (x3)" at the rank
        // "(level + 1) / 2" works out to (as {=...}).
        struct InnateSpell
        {
            QString list;
            QString spell;
            QString rank;
            QString dc = QStringLiteral("high");
            QString when;
            // Gets a spell attack too (DC - 8: Divine Warden's divine lance).
            bool attack = false;
        };
        std::vector<InnateSpell> innateSpells;
        // Rank "cantrip" puts it among the cantrips; dc "own:moderate" is
        // the highest DC it lists, else the table's.
        // Domain spells for the domains chosen in `choices` (keys of
        // "itemsFrom": "domains" choices): each domain's spell, and its
        // advanced spell from `advancedLevel`, in a focus spell list
        // `list` with `points` Focus Points (steps by its new level) and
        // the DC `dc` (as InnateSpell's).
        struct DomainSpells
        {
            QStringList choices;
            QString list;
            int advancedLevel = 0;
            std::vector<Step> points;
            QString dc;
        };
        std::optional<DomainSpells> domainSpells;
    };

    // Reads its keys from a "changes" object.
    void read(Spells &part, const QJsonObject &changes);

    // Its steps, in the order apply() calls them (Model/Adjustments.cpp).
    void applySpellBonus(const Spells &part, Context &c);
    void applyInnateAndDomainSpells(const Spells &part, Context &c);
} // namespace monster::changes
