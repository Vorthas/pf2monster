// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include "Model/Changes/Common.h"
#include "Model/Changes/Identity.h"
#include "Model/Changes/Strikes.h"
#include "Model/Changes/Abilities.h"
#include "Model/Changes/Traits.h"
#include "Model/Changes/Spells.h"
#include "Model/Changes/Speeds.h"
#include "Model/Changes/Defenses.h"
#include "Model/Changes/Skills.h"
#include "Model/Changes/Attributes.h"
#include "Model/Changes/Senses.h"
#include "Model/Changes/Languages.h"
#include "Model/Changes/Statistics.h"
#include "Model/Changes/Recall.h"

#include <QJsonObject>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

#include <memory>
#include <optional>
#include <vector>

// Adjustments (Elite, Weak, ...) and later templates: changes applied on top
// of the creature the form edits (resources/adjustments/*.json, one file
// each). The monster keeps the ids of those applied, in order, under its
// "pf2monster" key; the statblock shows the result, worked out again from
// the base creature each time. They stack, repeats included.
namespace monster
{
    struct Monster;

    struct Modifier
    {
        // Model/Changes/Common.h's.
        using Step = changes::Step;
        using Typed = changes::Typed;

        // A choice the options dialog offers (resources/adjustments: "dialog":
        // "options"). Kept in the applied entry's options under `key`: a
        // list of item keys ("pick"), one item key ("choice"), a bool
        // ("check") or text ("text").
        struct Choice
        {
            struct Item
            {
                QString key;
                QString label;
                QString tip;
                bool on = false;              // picked by default ("pick")
                std::optional<int> minLevel;  // offered from this level
                // Changes made only when it is picked or chosen.
                std::shared_ptr<const Modifier> changes;
            };
            QString key;
            QString type; // pick, choice, check, text
            QString label;
            QString note; // "Two to three of these", under the label
            QString placeholder;
            QJsonValue defaultValue; // check, text, choice
            // A "check" offered from this level (after the change): below
            // it, hidden and not ticked.
            std::optional<int> minLevel;
            // Offered only when this choice is made ("extras:hybrid-form").
            QString when;
            std::vector<Item> items;
            // "domains": the items are the domains in resources/domains.json
            // (after a "(none)" item).
            QString itemsFrom;
        };

        QString id;     // "elite"; a homebrew one "homebrew:custom-stonekin"
        // A homebrew one's file (empty: built in).
        QString file;
        int order = 1000; // menu order among the built-in ones
        QString kind;   // "adjustment" or "template"
        QString name;   // "Elite"
        QString rules;  // a summary of the rules, for the menu's status tip
        // The submenu it is in ("Elemental"), or empty; submenus can nest
        // ("Undead/Vampire").
        QString group;
        // What the rules leave to the GM ("you can ..."), shown under it in
        // the form; not applied.
        QString optional;
        // "mythic": chosen in a dialog (the choices are kept with it, see
        // Model/Mythic.h); "options": the general options dialog, from
        // `choices`; empty: added as it is.
        QString dialog;
        // The levels it can be applied at (the level so far); outside them it
        // changes nothing (Weak: level 1 and up).
        std::optional<int> minLevel, maxLevel;
        // Only for creatures with one of these traits, its creature type
        // included ("elemental", "dragon"; "appliesTo": {"traits": [...]}),
        // and none of those starting with "!" ("!construct"); others it
        // changes nothing for. Empty: any creature.
        QStringList onlyTraits;

        // What it changes, by part of the statblock (Model/Changes/Common.h
        // has the table; each part its keys of "changes").
        changes::Identity identity; // Model/Changes/Identity.h
        changes::Traits traits; // Model/Changes/Traits.h
        changes::Statistics statistics; // Model/Changes/Statistics.h
        changes::Senses senses; // Model/Changes/Senses.h
        changes::Languages languages; // Model/Changes/Languages.h
        changes::Skills skills; // Model/Changes/Skills.h
        changes::Attributes attributes; // Model/Changes/Attributes.h
        changes::Defenses defenses; // Model/Changes/Defenses.h
        changes::Speeds speeds; // Model/Changes/Speeds.h
        changes::Strikes strikes; // Model/Changes/Strikes.h
        changes::Spells spells; // Model/Changes/Spells.h
        changes::Abilities abilities; // Model/Changes/Abilities.h
        changes::Recall recall; // Model/Changes/Recall.h

        // Its choices (the options dialog's).
        std::vector<Choice> choices;
    };

    // A domain from resources/domains.json: its domain spell and advanced
    // domain spell.
    struct Domain
    {
        QString name, spell, advanced;
        // What a choice stores: the name in lower case ("death"), a
        // homebrew one's with the prefix ("homebrew:storm").
        QString key;
        QString file; // a homebrew one's file (empty: built in)
    };
    // The adjustments, templates and domains the app knows (Model/
    // Catalogue.h).
    class Catalogue;

    // Starts reading homebrew again (Homebrew > Reload Homebrew, or after an
    // editor saved): clears homebrewProblems(), reads the trait notes and
    // road maps again. The adjustments, templates and domains are then read
    // by loadCatalogue() (Model/Catalogue.h).
    void reloadHomebrew();

    // What % and the adjustments' abilities call the creature: the name
    // typed with the prefixes before it lower-cased ("Experimental flame
    // drake" -> "experimental flame drake"), leaving out those of
    // adjustments with prefixInText off (Elite, Weak); a proper name
    // (capitalized, "Sziskazha") as typed.
    QString spokenName(const QString &adjustedName, const QString &baseName, const Catalogue &catalogue);

    // The applied entry's choices with each one not made yet at its
    // default (an options dialog's adjustment).
    QJsonObject optionsWithDefaults(const Modifier &modifier, const QJsonObject &options);

    // What an ability an adjustment makes (Special::generated) is called
    // after: the adjustment's name ("Amphibious", "Mythic").
    QString generatedSource(const QString &generatedKey, const Catalogue &catalogue);

    // The name the form's applied adjustments list shows: a homebrew one's
    // with " (homebrew)" ("Goron (homebrew)"), so it's told apart from a
    // built-in, even one of the same name (the user, 2026-10-26). The
    // menus mark homebrew their own way (MainWindow's markHomebrew()).
    QString shownName(const Modifier &modifier);

    // An adjustment or template from a file's object (its id as written;
    // `domains` for a choice of domains); no checks.
    Modifier modifierFromJson(const QJsonObject &root, const std::vector<Domain> &domains);
    // The id of the homebrew entry being edited, in the editor's preview
    // (Catalogue::withDraft()).
    inline const QString kPreviewModifierId = QStringLiteral("homebrew-preview:entry");
    // A submenu path tidied: "Undead / Vampire/" is "Undead/Vampire".
    QString groupPath(const QString &group);
    // In replaceOrAdd, the trait it has: every ancestry trait the creature
    // has ({"any ancestry": "stonekin"}).
    inline const QString kAnyAncestry = QStringLiteral("any ancestry");

    // The ids applied to the monster, in order.
    QStringList appliedModifiers(const Monster &monster);
    // Replaces them with these, without options (their kinds from
    // `catalogue`).
    void setAppliedModifiers(Monster &monster, const QStringList &ids, const Catalogue &catalogue);
    // The choices kept with the applied one at `index` (a dialog's).
    QJsonObject modifierOptions(const Monster &monster, int index);
    // Applies the one with `id` last (its kind, from `catalogue`, is kept
    // with it).
    void addAppliedModifier(Monster &monster, const QString &id, const Catalogue &catalogue,
                            const QJsonObject &options = QJsonObject());
    void setModifierOptions(Monster &monster, int index, const QJsonObject &options);
    void moveAppliedModifier(Monster &monster, int from, int to);
    // The applied entry with id `from` gets id `to` instead, its options
    // kept (the homebrew editor's preview); false if none has `from`.
    bool replaceAppliedModifier(Monster &monster, const QString &from, const QString &to);
    void removeAppliedModifier(Monster &monster, int index);

    // Everything below looks the applied ids up in `catalogue`; an id it
    // doesn't know is skipped.

    // For each applied one, whether it changes anything at the level it
    // comes to (false: outside its levels, or not in the catalogue).
    QList<bool> modifiersInEffect(const Monster &monster, const Catalogue &catalogue);

    // The level shown after the applied ones (the display level when one is
    // set), or nullopt if none changes it.
    std::optional<int> adjustedLevel(const Monster &monster, const Catalogue &catalogue);

    // The monster with its applied adjustments worked in: numbers, level
    // (as the display level), DCs in ability text, the name's prefix. The
    // base monster when none are applied.
    Monster adjusted(const Monster &monster, const Catalogue &catalogue);
    // Makes the monster's places for the abilities its adjustments make
    // (Special::generated) match them: places for ones no longer made go,
    // new ones get a place at the end. True if anything changed.
    bool syncGeneratedSpecials(Monster &monster, const Catalogue &catalogue);

    // The same with only the first `count` applied; `level` gets the level
    // they come to (what the next one would see).
    Monster adjustedUpTo(const Monster &monster, const Catalogue &catalogue, int count, int *level = nullptr);
} // namespace monster
