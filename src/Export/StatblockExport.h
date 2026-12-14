// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include "Rendering/Theme.h"

#include <QCoreApplication>
#include <QString>

namespace monster
{
    class Catalogue;
    struct Monster;

    // The View and Creature or Hazard menu options every Statblock output
    // follows: the preview and each export alike.
    struct ExportOptions
    {
        bool compactSpacing = false; // View > Compact Line Spacing
        bool withoutLevel = false;   // Proficiency without Level
    };

    // The page a PDF export puts the Statblock on.
    enum class PdfPage
    {
        Statblock, // a page the Statblock's size
        A4,        // the Statblock at the top of an A4 page
    };

    // One creature or hazard's Statblock as every output makes it: the
    // Scribe markdown (adjusted, with or without Level) and the theme (its
    // preset, with the line spacing chosen). The preview lays these out;
    // the exports write them. No window: the caller brings the dialogs.
    class StatblockExport
    {
        Q_DECLARE_TR_FUNCTIONS(StatblockExport)

    public:
        // PNG exports' resolution.
        static constexpr qreal kPngDpi = 300;

        // `catalogue` is the one the Statblock shows (with a homebrew draft
        // while one is previewed); only read here.
        StatblockExport(const Monster &monster, const Catalogue &catalogue, ExportOptions options);

        const QString &markdown() const { return markdown_; }
        const scribe::Theme &theme() const { return theme_; }

        // Each writes to `path`; false, with a message for the user in
        // `error`, if it can't. PDF and PNG lay the Statblock out on this
        // thread (see scribe::writePdf).
        bool writeMarkdown(const QString &path, QString *error = nullptr) const;
        bool writePdf(const QString &path, PdfPage page, QString *error = nullptr) const;
        bool writePng(const QString &path, QString *error = nullptr) const;

    private:
        QString markdown_;
        scribe::Theme theme_;
        QString title_; // the PDF's title: the name
    };

    // Writes `text` (UTF-8) to `path`; false, with a message for the user
    // in `error`, if it can't. The markdown exports use it.
    bool writeTextFile(const QString& path, const QString& text, QString* error = nullptr);

    // The file name an export suggests for a creature or hazard called
    // `name`: "Imp_ the_Lantern_.pdf" for "Imp: the/Lantern" and ".pdf".
    QString exportFileName(const QString &name, const QString &suffix);
} // namespace monster
