// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>

#include <QList>

#include <functional>
#include <optional>

// Change lines: the lines of text the adjustment and template editor shows
// for an adjustment's or template's changes ("fire 10 when burnable",
// "5 | 6=10 | 12=15", "constitution +1"), read from and written back to its
// JSON. Each pair round-trips: a value whose line function gives a line
// reads back from that line to the same value (one exception: an
// "abilityDcs" "match" list comes back as one comma-separated text, which
// the rules read the same way); one it can't write as a line gives nullopt
// (the editor then keeps it in the Advanced box). tests/ModelTests/
// ChangeLinesTests checks this over the built-in files and the examples.
namespace monster
{
    // ---- Small text helpers ----

    // "a, b, c" <-> ["a", "b", "c"].
    QJsonArray commaList(const QString &text);
    QString joinList(const QJsonValue &value);

    // The lines of `text` that aren't blank, trimmed.
    QStringList nonEmptyLines(const QString &text);

    // ---- Steps ----

    // A list of steps that is a single change for every level
    // ([{"change": 2}]), as a number; nullopt otherwise.
    std::optional<int> singleChange(const QJsonValue &steps);

    // [{"change": change}].
    QJsonArray stepsOf(int change);

    // HP steps as the form writes them: "15", or "5 | 6=10 | 12=15" (5 at
    // first, 10 from level 6, 15 from level 12; levels before the change,
    // like Paizo's tables by starting level). Only steps with a "max" in
    // rising order and a last one without it can be shown; nullopt
    // otherwise. No steps: empty text.
    std::optional<QString> stepsText(const QJsonValue &steps);

    // The steps typed as stepsText writes them; nullopt if they can't be
    // read. Empty text or "0": no steps.
    std::optional<QJsonArray> stepsFromText(const QString &text);

    // ---- A choice's items ----

    // An item line split at its "|"s (trimmed): the item, then what it
    // changes. A "|" inside braces ("{steps|1d6|10=2d6}") isn't a split.
    QStringList splitItemLine(const QString &line);

    // An item line's changes, from its parts after the first: "size large"
    // (the size it becomes), "grow 1" or "grow 1 reach 5" (sizes larger,
    // and reach at Huge or bigger), "traits holy, fire" (traits it gains),
    // "melee plus brood fever" and "all plus 1d6 fire" (Strike damage, as
    // strikeDamageAdd), any case. nullopt without any, or if one can't be
    // read (it then stays in the label, for the editor's checks to point
    // out).
    std::optional<QJsonObject> itemChanges(const QStringList &parts);

    // An item's changes as the Items box shows them after its label ("|
    // size large | melee plus brood fever"); nullopt if it can't show them
    // (they're then in the Advanced box).
    std::optional<QString> itemChangesText(const QJsonObject &changes);

    // ---- Typed entries (Speeds, resistances, weaknesses, HP abilities) ----

    // A typed entry ("fire" resistance, "fly" Speed) as one line: "fire 5",
    // "fire {=max(1, level / 2)}", "physical 5 (except silver)", or "strigoi
    // weaknesses" without an amount, each with " when ..." at the end if
    // it depends on a choice; nullopt if it can't be one line.
    std::optional<QString> typedLine(const QJsonValue &value);

    // The other way: a line to a typed entry; `amountNeeded` (Speeds):
    // nullopt without one.
    std::optional<QJsonObject> typedFromLine(const QString &typed, bool amountNeeded);

    // Whether every entry of a list of typed entries can be a line.
    bool linesShow(const QJsonValue &value);

    // A list of typed entries, one line each.
    QString linesOf(const QJsonValue &value);

    // ---- Ability DCs ----

    // An "abilityDcs" entry as a line of the form ("-2", "+2 poison, spore
    // when abilities:potent-poison"); nullopt if the line can't say it.
    std::optional<QString> abilityDcLine(const QJsonValue &value);

    // The other way: nullopt for a line without a change ("+2", "-2").
    std::optional<QJsonObject> abilityDcFromLine(const QString &text);

    // ---- Attributes ----

    // An "attributes" entry as the form's line: "intelligence = -4",
    // "constitution +1", "intelligence -2 (min -4)". nullopt if it can't
    // be written so.
    std::optional<QString> attributeLine(const QJsonValue &value);

    // The other way: nullopt if the line isn't an attribute and a change.
    std::optional<QJsonObject> attributeFromLine(const QString &text);

    // ---- Remove immunities ----

    // "removeImmunities" as the form's line: "fire, cold when burnable".
    // nullopt if an entry can't be written so.
    std::optional<QString> removeImmunitiesLine(const QJsonValue &value);

    // The other way: each comma-separated item, with "when ..." at its end
    // made its condition.
    QJsonArray removeImmunitiesFromLine(const QString &line);

    // ---- Skills and Lores ----

    // The benchmarks "skillBenchmarks" takes: extreme, high, moderate, low,
    // terrible, primary and secondary (any case).
    bool isSkillBenchmark(const QString &benchmark);

    // The benchmarks "lores" takes: the skill ones and "highest".
    bool isLoreBenchmark(const QString &benchmark);

    // ---- Problems with what an adjustment or template means ----

    // A Problem with what an adjustment or template says, whether it was
    // typed in the editor or written in a file by hand.
    struct ChangeProblem
    {
        // Where it is: a key of "changes" ("speeds"), or a top-level key
        // after a "/" ("/choices").
        QString key;
        // The entry of that list, or -1.
        int index = -1;
        QString message;
        // To fix before saving (the editor won't save it); otherwise worth
        // checking.
        bool blocking = false;
    };

    // How the caller names a place in its messages, from a ChangeProblem's
    // key and index: the editor gives the line as typed ("\"fly 25 when
    // wings\"") or the box's name ("Remove immunities"); a file's check
    // gives the key ("\"speeds\"").
    using ChangePlace = std::function<QString(const QString &key, int index)>;

    // What's wrong with what `entry` (an adjustment or template as JSON)
    // means: "all" raising Speeds, an "Only when" naming no choice of this
    // one (choices, abilities, Strikes and the changes' lines), a choice
    // without a key, an ability or Strike without a name, skill and Lore
    // benchmarks it doesn't know, HP steps that are never reached. In the
    // order of the entry's parts; empty when there's nothing.
    QList<ChangeProblem> changeProblems(const QJsonObject &entry, const ChangePlace &placeOf);
} // namespace monster
