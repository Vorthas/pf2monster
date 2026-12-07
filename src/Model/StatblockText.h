// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include <QString>
#include <QStringList>

#include <functional>
#include <optional>

// The text language users write in a statblock: text placeholders
// ({level}, {=hp / 10}, {dc:hard}, {opt:energy}, ...), worked out from the
// tables and the creature or hazard, and references ([ac], [will], %), which
// copy what the statblock shows. docs/CustomData.md ("Text placeholders",
// "Formulas") is the list users read; keep it in step with this module.
namespace monster
{
    struct Monster;

    // An adjustment's or template's choice, by key, as {opt:key} shows it
    // ("Fire", "A and B"). Unset outside one: {opt:...} then stays as typed.
    using ChoiceText = std::function<QString(const QString &key)>;

    // What text placeholders are worked out from.
    struct PlaceholderContext
    {
        const Monster *monster = nullptr; // its statistics, Strikes and abilities
        int level = 0;
        QString callIt;  // {name}: "the guard", or a proper name
        QString capital; // {Name}
        int halfHp = 0;
        int abilityDc = 0;     // {abilitydc}
        ChoiceText choice;     // {opt:key}
        QString chosenTradition; // the "tradition" choice, for {tradition}
    };

    // What {name} becomes for the name abilities use ("guard" -> "the
    // guard"; a proper name, starting with a capital, as it is).
    QString callItFor(const QString &spokenName);

    // The context for `monster` at `level`: its half HP and the DC
    // {abilitydc} gives (the highest in its abilities, else the high spell
    // DC for the level). No choices.
    PlaceholderContext placeholderContext(const Monster &monster, int level, const QString &callIt,
                                          const QString &capital);

    // `text` with its placeholders worked out. One that can't be (a typo,
    // unbalanced parentheses, a statistic it doesn't have) stays as typed.
    // Doubled spaces and an empty "()" a placeholder leaves are tidied, and
    // the text trimmed.
    QString expandPlaceholders(const QString &text, const PlaceholderContext &context);

    // A creature's or hazard's own text, worked out at the level the
    // statblock shows, {name} from `spokenName`. Text without a "{" comes
    // back exactly as it was.
    QString expandPlaceholders(const Monster &monster, const QString &text, const QString &spokenName);

    // A short text in an adjustment or template (an immunity, a Strike's
    // added damage): only {opt:key}, in lower case, and trimmed.
    QString expandChoices(const QString &text, const ChoiceText &choice);

    // Why the placeholders in a creature's or hazard's own text won't work
    // as meant, one line each (empty: they all will). Uses the same rules
    // as expandPlaceholders(): what it can't work out is a problem here.
    QStringList placeholderProblems(const Monster &monster, const QString &text);

    // A formula: whole-number arithmetic rounded down, parentheses,
    // min(a, b), max(a, b), level, resmin/resmax and (with `monster`) its
    // statistics by key. nullopt if it can't be worked out.
    std::optional<int> evaluateFormula(const QString &formula, int level, const Monster *monster = nullptr);

    // The DC {owndc:benchmark} gives: the highest DC it lists anywhere
    // (abilities, spell DCs), else the spell DC table's at that benchmark.
    int ownDc(const Monster &monster, int level, const QString &benchmark);

    // The website's references in `text`: "[ac]", "[athletics]", "[dex]",
    // "[dc]" ... become what the statblock shows for that statistic (its
    // hint when the value is empty), "%" the monster's name. "\%" is a
    // literal %; an unknown reference stays as typed. `withoutLevel`:
    // Proficiency without Level's level taken off the hints.
    QString expandReferences(const Monster &monster, const QString &text, int withoutLevel = 0);

    // Every text field of the statblock that takes placeholders and
    // references, each given to `fn` to read or change.
    void forEachTextField(Monster &monster, const std::function<void(QString &)> &fn);

    // Works out the placeholders in every text field, from the numbers as
    // they are before any text changes.
    void expandPlaceholdersInFields(Monster &monster, const QString &spokenName);

    // Works out the references in every text field; % is `spokenName`.
    void expandReferencesInFields(Monster &monster, const QString &spokenName, int withoutLevel = 0);

    // "+5" for 5, "-1" for -1; text that isn't a number is kept as is.
    QString withSign(const QString &value);
} // namespace monster
