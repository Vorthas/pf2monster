// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include <QString>

namespace monster
{
    struct Monster;
    class Catalogue;

    // The monster as a Scribe "item( ... )" block: what the preview renders,
    // and what Export / Copy Scribe Markdown hand out for pasting into a
    // Scribe document. Lines in the order of Paizo's statblocks (and the
    // website's): identity and senses, defense, offense. Empty statistics
    // are left out. The description follows the block as ordinary text.
    // `withoutLevel`: GM Core's Proficiency without Level variant, the
    // monster's level taken off Perception, skills, AC, saves, Strike and
    // spell attacks, spell DCs, the DCs typed in its abilities (not flat
    // checks) and Recall Knowledge; nothing below level 1. The applied
    // adjustments are looked up in `catalogue`.
    QString toScribe(const Monster &monster, const Catalogue &catalogue, bool withoutLevel = false);

    // The same Statblock as a code block for the PF2e Statblocks plugin for
    // Obsidian (plan section 14): "```pf2e-stats" (or "```sf2e-stats" with
    // the Starfinder theme) through the closing "```", and nothing after
    // it (no description). Hazards are written too, though the menus offer
    // it for creatures only so far.
    QString toObsidian(const Monster& monster, const Catalogue& catalogue, bool withoutLevel = false);
} // namespace monster
