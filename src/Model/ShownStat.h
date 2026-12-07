// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include <QString>

#include <optional>

// The number a statistic stands for: what the statblock shows for it, and
// what formulas, placeholders and references use. The statblock
// (ScribeExport), the text placeholders and references (StatblockText),
// Mythic, and the values adjustments add to (fillHints) all ask here, so
// they agree (tests/ModelTests/ShownStatTests).
//
// The rule, in short:
//   - A typed value is shown as typed; its number is the value's, else the
//     first number in it ("50 (head)" -> 50).
//   - An empty value shows its Benchmark hint where the statblock fills it
//     (showsHint()); anywhere else it shows nothing (an empty skill is
//     untrained).
//   - Formulas and references fall back to the hint for any statistic with
//     one, even where the statblock shows nothing, so "athletics - 2" or
//     "spelldc - 2" works on any creature (the user, 2026-12-06).

namespace monster
{
    struct Monster;

    // The first number in `text` ("fly 30 feet" -> 30), if any.
    std::optional<int> firstNumber(const QString &text);

    // The number in a typed value: the whole text as a number ("-1"), else
    // its first number ("50 (head)" -> 50); nullopt without one.
    std::optional<int> numberIn(const QString &text);

    // Half of `number`, rounded down (the rounding rule).
    int halfOf(int number);

    // Whether it has spells (a spell at some rank, or constant spells).
    bool hasSpells(const Monster &monster);

    // Whether an empty value of this statistic shows its Benchmark hint in
    // the statblock: Perception, the attributes, AC, saves and HP (see
    // usesHint()), the spell DC and attack while it has spells; a hazard's
    // Stealth and the defenses it shows.
    bool showsHint(const Monster &monster, const QString &statKey);

    // What the statblock shows for the statistic: its value as typed, else
    // its hint's number where showsHint(); empty when it shows nothing.
    // `withoutLevel` (here and below): Proficiency without Level's level
    // taken off the hints (statHint()); 0 at full level.
    QString shownText(const Monster &monster, const QString &statKey, int withoutLevel = 0);
    // The number in shownText(), if any.
    std::optional<int> shownNumber(const Monster &monster, const QString &statKey, int withoutLevel = 0);

    // What formulas ({=...}, {statdc:...}) and references ([ac]) use: the
    // value as typed, else the statistic's hint whether the statblock shows
    // it or not; empty when it has neither.
    QString formulaText(const Monster &monster, const QString &statKey, int withoutLevel = 0);
    // The number in formulaText(), if any.
    std::optional<int> formulaNumber(const Monster &monster, const QString &statKey, int withoutLevel = 0);

    // {halfHp}: half the HP formulas use, rounded down; 0 without one.
    int halfHp(const Monster &monster);
} // namespace monster
