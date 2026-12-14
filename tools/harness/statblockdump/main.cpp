// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

// statblockdump <output folder> <file.json>...
//
// For each creature or hazard file: writes its Scribe text (as the app
// exports it, and with Proficiency without Level) to
// <output>/<n>-<file name>.txt and its Obsidian code block (Export Obsidian
// Markdown) to <output>/<n>-<file name>.obsidian.md, renders its statblock as the preview does
// (monster::StatblockExport, the app's options off) and writes a hash of
// the image to <output>/hashes.txt. Run it before and
// after a change and diff the two output folders: the text shows what
// changed, the hashes whether the picture did. Files that aren't a creature
// or hazard (adjustments, templates) are skipped.

#include "Export/StatblockExport.h"
#include "Model/Catalogue.h"
#include "Model/Monster.h"
#include "Model/ScribeExport.h"
#include "Rendering/Fonts.h"
#include "Rendering/PageOutput.h"
#include "Rendering/Statblock.h"

#include <QApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>

#include <cstdio>

namespace
{
    bool writeText(const QString &path, const QString &text)
    {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        {
            return false;
        }
        file.write(text.toUtf8());
        return true;
    }

    // Adjustment and template files have a "kind"; creature files don't.
    bool isCreatureOrHazard(const QString &path)
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
        {
            return false;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        return doc.isObject() && !doc.object().contains(QStringLiteral("kind"));
    }
} // namespace

int main(int argc, char **argv)
{
    scribe::hideBrokenInstalledFonts();
    QApplication::setOrganizationName(QStringLiteral("PF2eMonsterBuilderTest"));
    QApplication::setApplicationName(QStringLiteral("pf2monster-test"));
    QApplication app(argc, argv);
    scribe::loadFonts();

    const QStringList args = QCoreApplication::arguments();
    if (args.size() < 3)
    {
        std::fprintf(stderr, "usage: statblockdump <output folder> <file.json>...\n");
        return 2;
    }
    const QDir out(args.at(1));
    if (!QDir().mkpath(out.path()))
    {
        std::fprintf(stderr, "can't make %s\n", qPrintable(out.path()));
        return 1;
    }

    QString hashes;
    int done = 0;
    // As the app reads it (homebrew from the scratch folders run.sh gives).
    const monster::Catalogue catalogue = monster::loadCatalogue();
    for (int i = 2; i < args.size(); ++i)
    {
        const QString path = args.at(i);
        if (!isCreatureOrHazard(path))
        {
            continue;
        }
        QString error;
        const std::optional<monster::Monster> m = monster::Monster::load(path, &error);
        if (!m)
        {
            std::fprintf(stderr, "skipped %s: %s\n", qPrintable(path), qPrintable(error));
            continue;
        }
        // The number keeps two files with the same name in different
        // folders apart; the order is the order given.
        const QString stem = QStringLiteral("%1-%2").arg(i - 1, 3, 10, QLatin1Char('0')).arg(QFileInfo(path).completeBaseName());
        const monster::StatblockExport shown(*m, catalogue, monster::ExportOptions());
        monster::ExportOptions lowered;
        lowered.withoutLevel = true;
        const QString &text = shown.markdown();
        const QString withoutLevel = monster::StatblockExport(*m, catalogue, lowered).markdown();
        writeText(out.filePath(stem + QStringLiteral(".txt")),
                  QStringLiteral("# %1\n\n%2\n# Proficiency without Level\n\n%3").arg(path, text, withoutLevel));
        writeText(out.filePath(stem + QStringLiteral(".obsidian.md")), monster::toObsidian(*m, catalogue));

        const std::shared_ptr<scribe::PageLayout> layout =
            monster::layoutStatblock(text, shown.theme());
        QByteArray digest = "no layout";
        if (layout)
        {
            const QImage image = scribe::renderPage(*layout, 0, 96).convertToFormat(QImage::Format_ARGB32);
            QCryptographicHash hash(QCryptographicHash::Sha256);
            hash.addData(QByteArrayView(reinterpret_cast<const char *>(image.constBits()), image.sizeInBytes()));
            digest = hash.result().toHex() + ' ' + QByteArray::number(image.width()) + 'x' +
                     QByteArray::number(image.height());
        }
        hashes += QStringLiteral("%1  %2\n").arg(QString::fromLatin1(digest), path);
        ++done;
    }
    writeText(out.filePath(QStringLiteral("hashes.txt")), hashes);
    std::printf("%d creatures or hazards written to %s\n", done, qPrintable(out.path()));
    return 0;
}
