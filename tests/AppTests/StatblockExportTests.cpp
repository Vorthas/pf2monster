// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

// monster::StatblockExport without a window: the one recipe the preview and
// every export follow (the catalogue given, the options, the theme), the
// files it writes, and the file name exports suggest. Here with the app's
// fonts (run from the project's folder), so PDFs and images are real.

#include "Export/StatblockExport.h"

#include "Model/Adjustments.h"
#include "Model/Catalogue.h"
#include "Model/Monster.h"
#include "Model/ScribeExport.h"
#include "Rendering/Fonts.h"
#include "Rendering/PageLayout.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtMath>
#include <QtTest>

#include <memory>

using monster::ExportOptions;
using monster::Monster;
using monster::PdfPage;
using monster::StatblockExport;

namespace
{
    Monster imp()
    {
        Monster m;
        m.name = QStringLiteral("Lantern Imp");
        m.level = 3;
        m.stat(QStringLiteral("perception")).value = QStringLiteral("12");
        for (int i = 0; i < 6; ++i)
        {
            m.description += QStringLiteral("A paragraph of description with words enough to wrap over "
                                            "several lines of the statblock, number %1.\n\n")
                                 .arg(i);
        }
        return m;
    }

    ExportOptions options(bool compact, bool withoutLevel)
    {
        ExportOptions o;
        o.compactSpacing = compact;
        o.withoutLevel = withoutLevel;
        return o;
    }

    // pdfinfo's output for `pdf`, or a null string without it.
    QString pdfinfo(const QString &pdf)
    {
        if (QStandardPaths::findExecutable(QStringLiteral("pdfinfo")).isEmpty())
        {
            return QString();
        }
        QProcess process;
        process.start(QStringLiteral("pdfinfo"), {pdf});
        process.waitForFinished(30000);
        return QString::fromUtf8(process.readAllStandardOutput());
    }

    QSizeF pageSize(const QString &info)
    {
        static const QRegularExpression size(QStringLiteral(R"(Page size:\s+([\d.]+) x ([\d.]+) pts)"));
        const auto m = size.match(info);
        return m.hasMatch() ? QSizeF(m.captured(1).toDouble(), m.captured(2).toDouble()) : QSizeF();
    }
} // namespace

class StatblockExportTests : public QObject
{
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> folder; // fresh per test
    QString file(const QString &name) const { return QDir(folder->path()).filePath(name); }

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("PF2eMonsterBuilderTest"));
        QCoreApplication::setApplicationName(QStringLiteral("StatblockExportTests"));
        scribe::loadFonts();
    }
    void init()
    {
        folder = std::make_unique<QTemporaryDir>();
        QVERIFY(folder->isValid());
    }

    void markdownIsToScribe();
    void catalogueGivenIsUsed();
    void themeIsThePresetWithTheSpacing();
    void writesMarkdown();
    void writesStatblockPdf();
    void writesA4Pdf();
    void writesPng();
    void compactIsShorter();
    void writeFailuresSayWhy();
    void exportFileNames();
};

void StatblockExportTests::markdownIsToScribe()
{
    const monster::Catalogue catalogue = monster::builtInCatalogue();
    const Monster m = imp();
    QCOMPARE(StatblockExport(m, catalogue, options(false, false)).markdown(), monster::toScribe(m, catalogue, false));
    QCOMPARE(StatblockExport(m, catalogue, options(true, true)).markdown(), monster::toScribe(m, catalogue, true));
    QVERIFY(StatblockExport(m, catalogue, options(false, false)).markdown().contains(QStringLiteral("+12")));
    QVERIFY(StatblockExport(m, catalogue, options(false, true)).markdown().contains(QStringLiteral("+9")));
}

void StatblockExportTests::catalogueGivenIsUsed()
{
    const monster::Catalogue catalogue = monster::builtInCatalogue();
    Monster m = imp();
    monster::addAppliedModifier(m, QStringLiteral("elite"), catalogue);
    QVERIFY(StatblockExport(m, catalogue, ExportOptions()).markdown().contains(QStringLiteral("+14")));
}

void StatblockExportTests::themeIsThePresetWithTheSpacing()
{
    Monster m = imp();
    m.theme = QStringLiteral("starfinder");
    const monster::Catalogue catalogue = monster::builtInCatalogue();
    const scribe::Theme preset = scribe::Theme::preset(m.theme);
    const StatblockExport loose(m, catalogue, options(false, false));
    const StatblockExport compact(m, catalogue, options(true, false));
    QCOMPARE(loose.theme().pageBg, preset.pageBg);
    QCOMPARE(loose.theme().compactSpacing, false);
    QCOMPARE(compact.theme().compactSpacing, true);
    QVERIFY(loose.theme().pageBg != scribe::Theme::preset(QString()).pageBg ||
            loose.theme().bodyFamilies != scribe::Theme::preset(QString()).bodyFamilies);
}

void StatblockExportTests::writesMarkdown()
{
    const StatblockExport shown(imp(), monster::builtInCatalogue(), ExportOptions());
    QVERIFY(shown.writeMarkdown(file(QStringLiteral("imp.md"))));
    QFile md(file(QStringLiteral("imp.md")));
    QVERIFY(md.open(QIODevice::ReadOnly));
    QCOMPARE(QString::fromUtf8(md.readAll()), shown.markdown());
}

void StatblockExportTests::writesStatblockPdf()
{
    const StatblockExport shown(imp(), monster::builtInCatalogue(), ExportOptions());
    const QString pdf = file(QStringLiteral("imp.pdf"));
    QVERIFY(shown.writePdf(pdf, PdfPage::Statblock));
    QVERIFY(QFileInfo(pdf).size() > 0);
    const QString info = pdfinfo(pdf);
    if (info.isNull())
    {
        QSKIP("pdfinfo isn't installed");
    }
    QVERIFY2(info.contains(QRegularExpression(QStringLiteral("Title:\\s+Lantern Imp"))), qPrintable(info));
    QVERIFY(info.contains(QRegularExpression(QStringLiteral("Pages:\\s+1\\b"))));
    const QSizeF size = pageSize(info);
    QVERIFY(qAbs(size.width() - scribe::PageSpec().contentWidth()) < 1);
    QVERIFY(size.height() > 100 && size.height() < 841);
}

void StatblockExportTests::writesA4Pdf()
{
    const StatblockExport shown(imp(), monster::builtInCatalogue(), ExportOptions());
    const QString pdf = file(QStringLiteral("imp.pdf"));
    QVERIFY(shown.writePdf(pdf, PdfPage::A4));
    const QString info = pdfinfo(pdf);
    if (info.isNull())
    {
        QSKIP("pdfinfo isn't installed");
    }
    const QSizeF size = pageSize(info);
    QVERIFY(qAbs(size.width() - 595.28) < 1);
    QVERIFY(qAbs(size.height() - 841.89) < 1);
}

void StatblockExportTests::writesPng()
{
    const StatblockExport shown(imp(), monster::builtInCatalogue(), ExportOptions());
    const QString png = file(QStringLiteral("imp.png"));
    QVERIFY(shown.writePng(png));
    const QImage image(png);
    QVERIFY(!image.isNull());
    QCOMPARE(image.width(), qCeil(scribe::PageSpec().contentWidth() * StatblockExport::kPngDpi / 72.0));
    QCOMPARE(image.dotsPerMeterX(), qRound(StatblockExport::kPngDpi / 0.0254));
    QCOMPARE(image.pixelColor(0, 0), QColor(Qt::white)); // on white, whatever the theme
}

void StatblockExportTests::compactIsShorter()
{
    const monster::Catalogue catalogue = monster::builtInCatalogue();
    QVERIFY(StatblockExport(imp(), catalogue, options(false, false)).writePng(file(QStringLiteral("loose.png"))));
    QVERIFY(StatblockExport(imp(), catalogue, options(true, false)).writePng(file(QStringLiteral("compact.png"))));
    QVERIFY(QImage(file(QStringLiteral("compact.png"))).height() < QImage(file(QStringLiteral("loose.png"))).height());
}

void StatblockExportTests::writeFailuresSayWhy()
{
    const StatblockExport shown(imp(), monster::builtInCatalogue(), ExportOptions());
    const QString nowhere = file(QStringLiteral("no/such/folder/imp"));
    QString error;
    QVERIFY(!shown.writeMarkdown(nowhere + QStringLiteral(".md"), &error));
    QVERIFY2(error.startsWith(QStringLiteral("Couldn't write ")) && error.contains(QLatin1Char('\n')), qPrintable(error));
    error.clear();
    QVERIFY(!shown.writePng(nowhere + QStringLiteral(".png"), &error));
    QVERIFY2(error.startsWith(QStringLiteral("Couldn't write ")), qPrintable(error));
    error.clear();
    QVERIFY(!shown.writePdf(nowhere + QStringLiteral(".pdf"), PdfPage::Statblock, &error));
    QVERIFY2(error.startsWith(QStringLiteral("Couldn't write ")), qPrintable(error));
}

void StatblockExportTests::exportFileNames()
{
    QCOMPARE(monster::exportFileName(QStringLiteral("Imp: the/Lantern?"), QStringLiteral(".pdf")),
             QStringLiteral("Imp_ the_Lantern_.pdf"));
    QCOMPARE(monster::exportFileName(QStringLiteral("  "), QStringLiteral(".png")), QStringLiteral("monster.png"));
    QCOMPARE(monster::exportFileName(QStringLiteral(" ..Dots  and   spaces "), QStringLiteral(".md")),
             QStringLiteral("Dots and spaces.md"));
}

QTEST_MAIN(StatblockExportTests)
#include "StatblockExportTests.moc"
