// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include "Model/Changes/Common.h"

// Strikes: "strikeDamage", "strikeDie", "strikeTraits", "strikeDamageAdd", "convertStrike", "renameStrikes", and the Strikes it makes ("strikes", top level)
// (see Model/Changes/Common.h for the parts).
namespace monster::changes
{
    struct Strikes
    {
        // A Strike it adds (Mutant's marrowlance): the attack and damage of
        // the creature's best Strike of that type, else the benchmarks for
        // its level; the damage gets `damageType`.
        struct MadeStrike
        {
            QString key;
            QString name;
            // Copied from its "best" Strike of that type (the highest
            // attack), or its "lowest" one (the least damage: NPC Core's
            // jaws "deal damage equal to the creature's lowest melee
            // Strike").
            QString from = QStringLiteral("best");
            QString type = QStringLiteral("Ranged");
            // The type of Strike its numbers are copied from, when not its
            // own ("Melee": a guardian's laser deals "damage equal to the
            // creature's lowest melee Strike"). Empty: its own type.
            QString fromType;
            QString traits;
            QString damageType;
            QString attackBenchmark = QStringLiteral("moderate");
            QString damageBenchmark = QStringLiteral("low");
            QString when;
            // Templates' Strikes:
            //  from "agile": its agile Strike's damage, else the damage
            //    table's entry nearest three-quarters of its best Strike's
            //    (claws); "nonagile": its best non-agile Strike's (jaws);
            //  attack "best": its best melee Strike's attack (else the
            //    benchmark).
            //  `damage`: the damage written out, with {=...} ("{=max(1,
            //    level / 3)}d8 void"), instead of copying it.
            //  `extra`: after the damage ("plus Grab"), with {opt:...}.
            QString damageText;
            QString extra;
            // from "nonagile" without one: the damage table's entry nearest
            // its best Strike's average times this (Werecreature's jaws:
            // one-third more than its agile Strikes).
            double fallbackScale = 0;
            // A reach trait this much longer than its size's (Failed
            // Prophet's fist: 5).
            int reachPlus = 0;
            // Takes the place of its Strike of that name (Failed Prophet's
            // fist), instead of leaving it be.
            bool replace = false;
            // The die its damage uses ("d8"): a copied "2d4+9" becomes
            // "2d8+9" (serpentfolk fangs from their best Strike).
            QString die;
            // If it has a Strike of that name already, that one gets
            // `extra` and `traits` instead of it being left be.
            bool mergeExtra = false;
        };
        int strikeDamage = 0;
        // A damage type its Strikes gain (Fire): one die of a Strike with
        // several becomes this type; one with a single die deals 1 more.
        QString strikeDie;
        std::vector<MadeStrike> strikes;
        // Strikes renamed and retyped (Lizardfolk: fist -> claw, slashing
        // instead of bludgeoning).
        struct Rename
        {
            QString from, name, damageFrom, damageTo;
        };
        std::vector<Rename> renameStrikes;
        // Traits its Strikes gain: all of them, melee ones (its own new
        // Strikes too).
        QStringList strikeTraitsAll;
        QStringList strikeTraitsMelee;
        // Added to each Strike's damage ("plus 1d6 {opt:energy}"), its own
        // new Strikes' too. The text can hold what an ability's can, worked
        // out at its new level: "plus {steps|1d6|10=2d6|16=3d6} void".
        QString strikeDamageAll;
        QString strikeDamageMelee;
        // Added to the Strikes whose damage is of that type ("piercing" ->
        // "plus serpentfolk venom"); joined to a rider it has already
        // ("plus Grab and serpentfolk venom").
        std::vector<std::pair<QString, QString>> strikeDamageByType;
        // Its best melee Strike made into another (Ghost's ghostly hand):
        // renamed, `attack` more, these traits instead of its own, and
        // its damage type `damageType`.
        struct ConvertStrike
        {
            QString name, traits, damageType;
            int attack = 0;
        };
        std::optional<ConvertStrike> convertStrike;
    };

    // Reads its keys from a "changes" object.
    void read(Strikes &part, const QJsonObject &changes);

    // Its steps, in the order apply() calls them (Model/Adjustments.cpp).
    void applyStrikeDamage(const Strikes &part, Context &c);
    void applyRenameStrikes(const Strikes &part, Context &c);
    void applyStrikeDieAndMadeStrikes(const Strikes &part, Context &c);
    void applyStrikeTraitsAndDamage(const Strikes &part, Context &c);
} // namespace monster::changes
