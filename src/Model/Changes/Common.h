// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include "Model/Monster.h"
#include "Model/ShownStat.h"
#include "Model/StatblockText.h"

#include <QJsonObject>
#include <QJsonValue>
#include <QRegularExpression>
#include <QString>
#include <QStringList>

#include <optional>
#include <utility>
#include <vector>

// What an adjustment or template changes ("changes" in its file), in parts
// that follow the statblock. Each part (Changes/<Part>.h) owns its keys'
// fields, their reading from the file, and their steps of apply(), which
// calls the steps in a fixed order (Model/Adjustments.cpp). This file has
// what several parts share. docs/CustomData.md groups its Changes tables the
// same way, for users.
//
//   Part                    Keys
//   Identity                level, size, grow, reach, rarity; prefix (top level)
//   Traits                  traits, removeTraits, replaceTraits, replaceOrAdd,
//                           removeLiving, livingType
//   Statistics              bonus, bonusSkip, statChanges
//   Perception and senses   senses, senseUpgrades
//   Languages               languages, languageExtras, languagesAlways,
//                           removeLanguages
//   Skills                  skillBenchmarks, skillsToHighest, newSkills, lores
//   Attributes and items    attributes, attributeMin, attributeSet, items
//   Defenses                hp, hpAbilities, immunities, removeImmunities,
//                           resistances, weaknesses, saveNote
//   Speeds                  speeds, landSpeed, derivedSpeeds, landToFly
//   Strikes                 strikeDamage, strikeDie, strikeTraits,
//                           strikeDamageAdd, convertStrike, renameStrikes;
//                           strikes (top level)
//   Spells                  spellBonus, innateSpells, domainSpells
//   Abilities               abilityDcs, editAbilities, splitAreaDamage;
//                           abilities (top level)
//   Recall Knowledge        recallKnowledge
//
// Choices and conditions ("when") belong to the adjustment as a whole
// (Model/Adjustments.h).
namespace monster
{
    struct Modifier;
    class Catalogue;
} // namespace monster

namespace monster::changes
{
    // A range of levels (the level before the change) and what it gets.
    struct Step
    {
        std::optional<int> min, max;
        int change = 0;
    };

    // A statistic of some kind ("fly" Speed, "fire" resistance) whose
    // amount depends on the level before the change (0: none).
    struct Typed
    {
        QString type;
        std::vector<Step> steps;
        // Instead of the steps: the amount from its new level, as in
        // {=...} text, with `resmin` / `resmax` the resistance table's
        // ends ("max(1, level)", "resmin").
        QString expr;
        // After the amount: "all damage 5 (except force, ghost touch,
        // spirit, or vitality; double resistance to non-magical)".
        QString suffix;
        // Only when this choice is made (see Modifier::Ability::when).
        QString when;
        // Neither steps nor expr: an entry without an amount, added as
        // written ("strigoi weaknesses").
        bool plain() const { return steps.empty() && expr.isEmpty(); }
    };

    // What a step of apply() works on and with.
    struct Context
    {
        Monster &m;
        // The adjustment or template applied (or the changes of one of its
        // choices).
        const Modifier &mod;
        // Its choices as made (and reachable at its level).
        const QJsonObject &options;
        // The level so far: after its own level change.
        int &level;
        // The level before it.
        int before;
        // The base creature's name, without the prefixes.
        const QString &name;
        const Catalogue &catalogue;
        // {opt:key} in its short texts.
        const ChoiceText &choice;
        // Its text placeholders' context, once its Strikes are made (the
        // steps after that).
        PlaceholderContext *text = nullptr;
        // The Strikes it made with their damage written out ("damageText"),
        // by name: their placeholders are worked out once `text` exists.
        QStringList writtenDamage;
    };

    std::vector<Step> readSteps(const QJsonValue &json);

    QStringList readStrings(const QJsonValue &json);

    // [{"type": "fly", "steps": [...]}, ...]
    std::vector<Typed> readTyped(const QJsonValue &json);

    int stepFor(const std::vector<Step> &steps, int level);

    // `value` with `delta` added to its number: a number stays a
    // number; in text ("+12 (+14 with ...)", "250 (regeneration)") the
    // leading number changes and the rest stays. Text without one is
    // kept.
    Value add(const Value &value, int delta);

    // "DC 34" in text, flat checks ("DC 5 flat check") excepted.
    QString addTextDcs(const QString &text, int delta);

    // A comma-separated list split at its first ';' ("Aklo, Common;
    // telepathy 100 feet"): the items before it, and the rest.
    std::pair<QStringList, QString> splitList(const QString &text);

    QString joinList(const QStringList &items, const QString &rest);

    // The index of the item that starts with the word `word` ("fire" in
    // "fire 10", "fly" in "fly 30 feet"), or -1.
    qsizetype findItem(const QStringList &items, const QString &word);

    // Adds `item` to the list unless an item starting with its first
    // word is there.
    void addMissing(QString &list, const QString &item);

    // Adds "`type` `amount``unit`" to the list, or raises the amount of
    // the `type` item there if it is smaller ("fire 5" -> "fire 10",
    // "fly 20 feet" -> "fly 25 feet"); the rest of that item stays.
    void raiseItem(QString &list, const QString &type, int amount, const QString &unit);

    // Miniature: the lowest-reach melee Strikes get `lowest` reach, the
    // others `others`, as "reach N feet" traits. A Strike without one
    // has its size's reach.
    // "reach 10 feet" among a Strike's traits.
    const QRegularExpression &reachTrait();

    bool isMelee(const Strike &s);

    // A Strike's reach: its "reach N feet" trait, else its size's (tall
    // creatures').
    int reachOf(const Strike &s, const QString &size);

    // Gives the Strike a "reach N feet" trait, in place of the one it has.
    void setStrikeReach(Strike &s, int feet);

    // Whether an ability, Strike or change that is only made "when" a
    // choice is made has it ("abilities:stench", "primaryExtreme").
    bool chosen(const QJsonObject &options, const QString &when);

    // A choice's text for {opt:key}: the picked items' labels ("A and
    // B", "A, B and C"), the chosen one's, or the typed text (else the
    // choice's default).
    QString choiceText(const Modifier &mod, const QJsonObject &options, const QString &key, int level);

    // A typed statistic's amount: its formula at the new level, else its
    // step for the level before.
    int typedAmount(const Typed &t, int before, int level);

    // Adds an innate spell to the spell list of its name (the main one
    // if that's what it's called), made with the DC from the spell DC
    // table if it has none (see Modifier::InnateSpell).
    // A made spell list's DC: "high" (the spell DC table at its level)
    // or "own:moderate" (the highest DC it lists, else the table's).
    int listDc(const Monster &m, const QString &dc, int level);
} // namespace monster::changes
