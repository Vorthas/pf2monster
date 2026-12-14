// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Export/StatblockExport.h"

#include "Model/Document.h"
#include "Model/Monster.h"
#include "Model/ScribeExport.h"
#include "Rendering/PageOutput.h"
#include "Rendering/Statblock.h"

#include <QDir>
#include <QSaveFile>

namespace monster
{
    StatblockExport::StatblockExport(const Monster &monster, const Catalogue &catalogue, ExportOptions options)
        : markdown_(toScribe(monster, catalogue, options.withoutLevel)),
          theme_(scribe::Theme::preset(monster.theme)),
          title_(monster.name.trimmed())
    {
        theme_.compactSpacing = options.compactSpacing;
    }

    bool StatblockExport::writeMarkdown(const QString &path, QString *error) const
    {
        return writeTextFile(path, markdown_, error);
    }

    bool writeTextFile(const QString& path, const QString& text, QString* error)
    {
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || file.write(text.toUtf8()) < 0 || !file.commit())
        {
            if (error)
            {
                *error = QCoreApplication::translate("StatblockExport", "Couldn't write %1:\n%2")
                             .arg(QDir::toNativeSeparators(path), file.errorString());
            }
            return false;
        }
        return true;
    }

    bool StatblockExport::writePdf(const QString &path, PdfPage page, QString *error) const
    {
        const std::shared_ptr<scribe::PageLayout> layout =
            page == PdfPage::A4 ? layoutStatblockOnA4(markdown_, theme_) : layoutStatblock(markdown_, theme_);
        if (!layout || !scribe::writePdf(*layout, path, title_))
        {
            if (error)
            {
                *error = tr("Couldn't write %1.").arg(QDir::toNativeSeparators(path));
            }
            return false;
        }
        return true;
    }

    bool StatblockExport::writePng(const QString &path, QString *error) const
    {
        const std::shared_ptr<scribe::PageLayout> layout = layoutStatblock(markdown_, theme_);
        if (!layout || layout->pages().empty() || !scribe::renderPage(*layout, 0, kPngDpi).save(path, "PNG"))
        {
            if (error)
            {
                *error = tr("Couldn't write %1.").arg(QDir::toNativeSeparators(path));
            }
            return false;
        }
        return true;
    }

    QString exportFileName(const QString &name, const QString &suffix)
    {
        return safeFileName(name, StatblockExport::tr("monster")) + suffix;
    }
} // namespace monster
