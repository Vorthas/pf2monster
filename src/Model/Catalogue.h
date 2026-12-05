// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include "Model/Adjustments.h"

#include <QSet>
#include <QString>

#include <memory>
#include <vector>

// The Catalogue (GLOSSARY.md): every adjustment or template and domain the
// app knows at the moment, the built-in ones and the homebrew ones loaded
// from the switched-on homebrew folders. adjusted(), toScribe() and the rest
// take one, so what a creature becomes depends only on what it's given:
// the app's (loadCatalogue(), made again when homebrew is reloaded), the
// homebrew editor's preview (that one plus the entry being edited:
// withDraft()), or a test's (builtInCatalogue(), with a draft of its own).
//
// A Catalogue is a value and cheap to copy (the loaded entries are shared).
// An entry found in one stays valid as long as that Catalogue, or a copy of
// it, does; not after the app's is replaced by a reload.
namespace monster
{
    class Catalogue
    {
    public:
        // Knows nothing: adjusted() then changes nothing.
        Catalogue();

        // Every adjustment and template, in menu order: the built-in ones,
        // then the homebrew ones (Model/Homebrew.h). Without the draft.
        const std::vector<Modifier> &modifiers() const;

        // The one with that id (the draft first), or nullptr.
        const Modifier *find(const QString &id) const;

        // The built-in domains and the homebrew ones (domains/ folders), in
        // alphabetical order.
        const std::vector<Domain> &domains() const;

        // The ancestry traits, in lower case: the built-in ones (resources/
        // ancestry-traits.json, from tools/scripts/aon_ancestries.py),
        // homebrew traits marked "ancestry" when it was loaded, and every
        // trait an "any ancestry" replacement gives, the draft's too (so a
        // homebrew ancestry replaces another).
        QSet<QString> ancestryTraits() const;

        // This one plus `draft`, which find() gives under its id (the
        // homebrew editor's preview: kPreviewModifierId).
        Catalogue withDraft(Modifier draft) const;

    private:
        struct Data;
        explicit Catalogue(std::shared_ptr<const Data> data);
        // From the resources and, `withHomebrew`, the switched-on homebrew
        // folders.
        static Catalogue loaded(bool withHomebrew);

        std::shared_ptr<const Data> data_;
        std::shared_ptr<const Modifier> draft_;

        friend Catalogue builtInCatalogue();
        friend Catalogue loadCatalogue();
    };

    // The built-in ones only, from the resources: no files read, no
    // problems recorded (tests).
    Catalogue builtInCatalogue();

    // The built-in ones and the homebrew ones of the switched-on folders,
    // their problems going to homebrewProblems() (not cleared first; see
    // reloadHomebrew()). Domains are read before the adjustments, whose
    // domain choices list them; homebrew traits come from the trait notes
    // as they are loaded.
    Catalogue loadCatalogue();

    // The keys an adjustment/template file can have at its top level and in
    // "changes" (for the editor's checks).
    const QSet<QString> &modifierTopKeys();
    const QSet<QString> &modifierChangeKeys();
} // namespace monster
