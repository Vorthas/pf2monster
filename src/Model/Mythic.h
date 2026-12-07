// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <vector>

// The Mythic adjustment (War of Immortals, resources/adjustments/
// mythic.json): the basic mythic abilities by level, and optionally one of
// the Ambusher, Brute, Caster and Striker templates. What the user picked in
// the Mythic dialog is kept as the applied entry's options:
//   {"template": "brute", "tradition": "arcane",
//    "slots": {"1": "resilience:fortitude", "4": "skill", ...},
//    "skills": ["athletics"], "abilities": {"titanic-might": false},
//    "fullText": false, "callIt": "the mythic medusa head", "earlyPoints": false,
//    "prefixName": true}
// Slots and skills not chosen (or no longer allowed) take their defaults.
namespace monster
{
    struct Monster;
    struct Modifier;

    // What the rest of the app asks about Mythic, so only this module knows
    // its id, its own dialog, its abilities' keys and their order.

    // The Mythic entry's id: one per creature.
    QString mythicId();
    // Whether this adjustment is Mythic (chosen in its own dialog, worked
    // in by applyMythic(), not by the Changes parts). Only the built-in one
    // is: a homebrew file's "dialog" can only be "options" (Catalogue).
    bool isMythic(const Modifier &modifier);
    // Whether Mythic made the special ability with this generated key
    // ("mythic-power"); the others' keys are "<adjustment>:<ability>".
    bool madeByMythic(const QString &generatedKey);
    // Whether this ability leads its section of the statblock: Mythic Power,
    // with the actions that use its points under it, comes first among the
    // offensive abilities, as War of Immortals prints it.
    bool leadsItsSection(const QString &generatedKey);

    struct MythicTemplate
    {
        QString id, name, summary, weakness;
        QStringList noResilience; // saves it can't gain resilience in
        QStringList noImmunity;   // "strikes" and/or "spells"
        bool noResistance = false;
        bool fullResistance = false;    // resistance equal to its level, any level
        bool noRemoveCondition = false;
        QString firstResilience;        // the 1st-level slot is fixed to this save
        QStringList abilities;          // keys into the abilities
    };

    struct MythicAbility
    {
        QString key, name;
        QString type, actions, traits, description; // as a special ability
        // Paizo's short form (Mythic Ogre Boss, Mythic Lich): `compact`, or
        // the name alone when it has none, or left out (`compactOmit`: shown
        // only in the save line or a list).
        QString compact;
        bool compactOmit = false;
        QString summary; // for those that only change numbers
        QString skill;   // a skill set to extreme ("tradition": the tradition's)
        bool spells = false;      // spell DC and attack set to high/extreme
        bool costsPoints = false; // needs the Mythic Points pool
    };

    // A row of the basic abilities' table at or below the creature's level.
    struct MythicSlot
    {
        int level = 0;
        QStringList choices; // what may be picked ("resilience:will", ...)
        QString choice;      // what is (stored, else the default); empty: nothing
    };

    const std::vector<MythicTemplate> &mythicTemplates();
    const MythicTemplate *findMythicTemplate(const QString &id);
    const MythicAbility *findMythicAbility(const QString &key);

    // `monster` as it is when Mythic applies (after the adjustments before
    // it), at `level`.
    std::vector<MythicSlot> mythicSlots(const Monster &monster, int level,
                                        const QJsonObject &options);
    // The skills Mythic Skill applies to (one, two from 12th level).
    QStringList mythicSkills(const Monster &monster, int level, const QJsonObject &options);
    // "arcane", "divine", "occult" or "primal" (chosen, else read from the
    // spellcasting, else arcane), and the skill it goes with.
    QString mythicTradition(const Monster &monster, const QJsonObject &options);
    QString traditionSkill(const QString &tradition);
    // Whether a template ability is ticked. Default: yes, except those that
    // cost Mythic Points below 4th level (no Mythic Points yet).
    bool mythicAbilityOn(const QJsonObject &options, const QString &key, int level);
    // "Called": how Mythic's own abilities name the creature, if the user
    // typed one; empty means its Spoken name, as everywhere else (the user,
    // 2026-12-06).
    QString mythicCalled(const QJsonObject &options);
    // Whether the statblock's name gets "Mythic" before it (chosen, else
    // yes for a name in lower case, no for a proper name).
    bool mythicPrefixName(const QString &name, const QJsonObject &options);
    // "Resilience: Fortitude", "Mythic Skill", ... for a slot choice.
    QString mythicChoiceLabel(const QString &choice);

    // Works the choices into the monster (see Adjustments.cpp). `callIt`
    // and `capital`: what {name} and {Name} become in its abilities unless
    // "Called" is set (the Spoken name, or what stands for it until every
    // adjustment is applied).
    void applyMythic(Monster &monster, const QJsonObject &options, int level, const QString &callIt,
                     const QString &capital);
} // namespace monster
