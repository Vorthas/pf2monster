// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include "Model/Changes/Common.h"

// Skills: "skillBenchmarks", "skillsToHighest", "newSkills" and "lores"
// (see Model/Changes/Common.h for the parts).
namespace monster::changes
{
    struct Skills
    {
        // Skills set to its highest skill modifier (left out if it has no
        // skills).
        QStringList skillsToHighest;
        // Skills raised to a benchmark for the new level: "high", ..., or
        // "primary" (high; extreme at 11th level and up when the
        // "primaryExtreme" choice is ticked) and "secondary" (moderate).
        std::vector<std::pair<QString, QString>> skillBenchmarks;
        // A Lore skill by name ("Labor Lore", or "{opt:lore}"): raised to a
        // benchmark of the new level, or to its highest skill modifier
        // ("highest"). Uses a Lore row of that name, else an empty one,
        // else a new one.
        struct Lore
        {
            QString name;
            QString benchmark;
        };
        std::vector<Lore> lores;
        // A skill it gains if it has none: at `benchmark` for the new level,
        // or `better` when the attribute `ifHigh` is high or extreme for it
        // (Retired: Deception moderate, high with high Charisma). `note`
        // goes in the skill's note, with {+N} for its modifier plus N
        // ("+16 to hide its identity").
        struct NewSkill
        {
            QString skill;
            QString benchmark;
            QString ifHigh;
            QString better;
            QString note;
        };
        std::vector<NewSkill> newSkills;
    };

    // Reads its keys from a "changes" object.
    void read(Skills &part, const QJsonObject &changes);

    // Its steps, in the order apply() calls them (Model/Adjustments.cpp).
    void applySkills(const Skills &part, Context &c);
    void applyNewSkillsAndLores(const Skills &part, Context &c);
} // namespace monster::changes
