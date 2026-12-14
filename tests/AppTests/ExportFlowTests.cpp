// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

// The File menu's exports as the main window does them, seen from outside
// (written before the export recipe moved out of MainWindow):
//   - Export Scribe Markdown writes what Copy Scribe Markdown copies;
//   - Export Obsidian Markdown writes what Copy Obsidian Markdown copies:
//     the code block alone, with Proficiency without Level; both are
//     greyed for a hazard (added 2026-12-13, plan 14);
//   - Proficiency without Level reaches the markdown, the PDF and the PNG;
//     Compact Line Spacing reaches the PDF and the PNG;
//   - the statblock-size PDF is one page as wide as a Scribe page's text,
//     the A4 one an A4 page; both hold the statblock's text;
//   - the PNG is 300 dpi, as wide as the statblock-size PDF;
//   - every export starts in the last export folder, with the name cleaned
//     of characters file systems refuse (Scribe markdown too since
//     2026-12-10, the user's rule; it started next to the creature's file).
// The file dialogs are Qt's own here (offscreen): the test fills them in.

#include "MainWindow.h"

#include "Model/Homebrew.h"
#include "Model/Monster.h"
#include "Rendering/PageLayout.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QImage>
#include <QLineEdit>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QtMath>
#include <QtTest>

#include <memory>

namespace
{
    // The menu action whose text (without "&") is `text`.
    QAction *action(QWidget *window, const QString &text)
    {
        for (QAction *a : window->findChildren<QAction *>())
        {
            if (a->text().remove(QLatin1Char('&')) == text)
            {
                return a;
            }
        }
        return nullptr;
    }

    // Where the next save dialog started: its folder and suggested file.
    struct Started
    {
        QString folder;
        QString file;
    };

    // Fills in the next file dialog with `path` (empty: cancels it), noting
    // where it started in `started`.
    void answerSaveDialog(const QString &path, std::shared_ptr<Started> started)
    {
        auto *timer = new QTimer;
        timer->setInterval(20);
        QObject::connect(timer, &QTimer::timeout, timer, [timer, path, started] {
            auto *dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
            if (!dialog)
            {
                return;
            }
            timer->deleteLater();
            started->folder = dialog->directory().absolutePath();
            const QStringList selected = dialog->selectedFiles();
            started->file = selected.isEmpty() ? QString() : QFileInfo(selected.first()).fileName();
            if (path.isEmpty())
            {
                dialog->reject();
                return;
            }
            // The folder, then the name typed in its box, as a user would:
            // selectFile() keeps the suggested name here.
            dialog->setDirectory(QFileInfo(path).absolutePath());
            auto *name = dialog->findChild<QLineEdit *>(QStringLiteral("fileNameEdit"));
            if (name)
            {
                name->setText(QFileInfo(path).fileName());
            }
            QMetaObject::invokeMethod(dialog, "accept");
        });
        timer->start();
    }

    // pdftotext / pdfinfo output for `pdf`, or a null string without them.
    QString poppler(const QString &tool, const QStringList &args)
    {
        if (QStandardPaths::findExecutable(tool).isEmpty())
        {
            return QString();
        }
        QProcess process;
        process.start(tool, args);
        process.waitForFinished(30000);
        return QString::fromUtf8(process.readAllStandardOutput());
    }

    // pdfinfo's "Page size: W x H pts" and "Pages: N".
    struct PdfInfo
    {
        qreal width = 0;
        qreal height = 0;
        int pages = 0;
    };
    PdfInfo pdfInfo(const QString &pdf)
    {
        PdfInfo info;
        const QString text = poppler(QStringLiteral("pdfinfo"), {pdf});
        static const QRegularExpression size(QStringLiteral(R"(Page size:\s+([\d.]+) x ([\d.]+) pts)"));
        static const QRegularExpression pages(QStringLiteral(R"(Pages:\s+(\d+))"));
        const auto s = size.match(text);
        if (s.hasMatch())
        {
            info.width = s.captured(1).toDouble();
            info.height = s.captured(2).toDouble();
        }
        const auto p = pages.match(text);
        if (p.hasMatch())
        {
            info.pages = p.captured(1).toInt();
        }
        return info;
    }

    QString readText(const QString &path)
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
    }
} // namespace

class ExportFlowTests : public QObject
{
    Q_OBJECT

    QString home;
    QString collection; // fresh per test
    QString exports;    // fresh per test: where the files go
    std::unique_ptr<MainWindow> window;

    // A level 3 creature with Perception +12 (+9 without Level) and a
    // description long enough for Compact Line Spacing to show.
    QString writeMonster(const QString &name)
    {
        monster::Monster m;
        m.name = name;
        m.level = 3;
        m.stat(QStringLiteral("perception")).value = QStringLiteral("12");
        for (int i = 0; i < 6; ++i)
        {
            m.description += QStringLiteral("A paragraph of description with words enough to wrap over "
                                            "several lines of the statblock, number %1.\n\n")
                                 .arg(i);
        }
        const QString path = QDir(collection).filePath(QStringLiteral("creature.json"));
        [[maybe_unused]] const bool saved = m.save(path);
        return path;
    }

    void start(const QString &name = QStringLiteral("Lantern Imp"))
    {
        window = std::make_unique<MainWindow>();
        window->resize(1600, 900);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        QVERIFY(window->openFile(writeMonster(name)));
    }

    void trigger(const QString &text)
    {
        QAction *a = action(window.get(), text);
        QVERIFY2(a, qPrintable(text));
        a->trigger();
    }

    // Runs the menu entry `menu`, answering its save dialog with
    // exports/`file`; where the dialog started goes to `started`.
    QString exportTo(const QString &menu, const QString &file, Started *started = nullptr)
    {
        const QString path = QDir(exports).filePath(file);
        auto where = std::make_shared<Started>();
        answerSaveDialog(path, where);
        trigger(menu);
        if (started)
        {
            *started = *where;
        }
        return path;
    }

    void setOption(const QString &menu, bool on)
    {
        QAction *a = action(window.get(), menu);
        QVERIFY2(a, qPrintable(menu));
        a->setChecked(on);
    }

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("PF2eMonsterBuilderTest"));
        QCoreApplication::setApplicationName(QStringLiteral("ExportFlowTests"));
        // ctest points HOME and the XDG folders into the build directory;
        // refuse to run anywhere else.
        home = QDir::homePath();
        QVERIFY2(home.contains(QStringLiteral("AppTests")), qPrintable(home));
    }
    void init()
    {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("^QBasicTimer::start")));
        const QString name = QString::fromLatin1(QTest::currentTestFunction());
        collection = QDir(home).filePath(QStringLiteral("collection-%1").arg(name));
        exports = QDir(home).filePath(QStringLiteral("exports-%1").arg(name));
        for (const QString &folder : {collection, exports})
        {
            QDir(folder).removeRecursively(); // only ever the test's own scratch folders
            QVERIFY(QDir().mkpath(folder));
        }
        QSettings().clear();
        QSettings().setValue(QStringLiteral("collection/folder"), collection);
        // Where file dialogs start before any export: an existing folder,
        // or Qt's dialog would fall back to the last one it showed.
        QSettings().setValue(QStringLiteral("files/lastFolder"), collection);
        monster::setHomebrewLogFolder(collection);
    }
    void cleanup() { window.reset(); }
    void cleanupTestCase() { QSettings().clear(); }

    void markdownIsWhatCopyCopies();
    void withoutLevelReachesEveryExport();
    void statblockPdf();
    void a4Pdf();
    void pngAt300Dpi();
    void compactReachesPdfAndPng();
    void everyExportStartsInTheLastExportFolder();
    void obsidianIsWhatCopyCopies();
    void obsidianGreyedForHazards();
};

void ExportFlowTests::obsidianIsWhatCopyCopies()
{
    start();
    const QString md = exportTo(QStringLiteral("Export Obsidian Markdown..."), QStringLiteral("imp.md"));
    const QString exported = readText(md);
    QVERIFY2(exported.startsWith(QStringLiteral("```pf2e-stats\n# Lantern Imp\n## Creature 3\n")),
             qPrintable(exported));
    QVERIFY(exported.endsWith(QStringLiteral("\n```\n")));
    QVERIFY(exported.contains(QStringLiteral("**Perception** +12")));
    QVERIFY(!exported.contains(QStringLiteral("A paragraph of description"))); // the block only
    trigger(QStringLiteral("Copy Obsidian Markdown"));
    QCOMPARE(QApplication::clipboard()->text(), exported);

    setOption(QStringLiteral("Proficiency without Level"), true);
    trigger(QStringLiteral("Copy Obsidian Markdown"));
    QVERIFY(QApplication::clipboard()->text().contains(QStringLiteral("**Perception** +9")));
}

void ExportFlowTests::obsidianGreyedForHazards()
{
    start();
    QAction *exportAction = action(window.get(), QStringLiteral("Export Obsidian Markdown..."));
    QAction *copyAction = action(window.get(), QStringLiteral("Copy Obsidian Markdown"));
    QVERIFY(exportAction && copyAction);
    QVERIFY(exportAction->isEnabled() && copyAction->isEnabled());

    monster::Monster hazard = monster::Monster::newHazard();
    hazard.name = QStringLiteral("Pit");
    const QString path = QDir(collection).filePath(QStringLiteral("pit.json"));
    QVERIFY(hazard.save(path));
    QVERIFY(window->openFile(path));
    QVERIFY(!exportAction->isEnabled() && !copyAction->isEnabled());

    QVERIFY(window->openFile(QDir(collection).filePath(QStringLiteral("creature.json"))));
    QVERIFY(exportAction->isEnabled() && copyAction->isEnabled());
}

void ExportFlowTests::markdownIsWhatCopyCopies()
{
    start();
    const QString md = exportTo(QStringLiteral("Export Scribe Markdown..."), QStringLiteral("imp.md"));
    QVERIFY(QFileInfo::exists(md));
    trigger(QStringLiteral("Copy Scribe Markdown"));
    const QString copied = QApplication::clipboard()->text();
    QVERIFY(copied.contains(QStringLiteral("Lantern Imp")));
    QCOMPARE(readText(md), copied);
}

void ExportFlowTests::withoutLevelReachesEveryExport()
{
    start();
    const QString with = exportTo(QStringLiteral("Export Scribe Markdown..."), QStringLiteral("with.md"));
    QVERIFY(readText(with).contains(QStringLiteral("+12")));
    const QString withPdf = exportTo(QStringLiteral("Export PDF (Statblock Size)..."), QStringLiteral("with.pdf"));
    const QString withPng = exportTo(QStringLiteral("Export PNG..."), QStringLiteral("with.png"));

    setOption(QStringLiteral("Proficiency without Level"), true);
    const QString without = exportTo(QStringLiteral("Export Scribe Markdown..."), QStringLiteral("without.md"));
    QVERIFY(readText(without).contains(QStringLiteral("+9")));
    QVERIFY(!readText(without).contains(QStringLiteral("+12")));
    trigger(QStringLiteral("Copy Scribe Markdown"));
    QCOMPARE(QApplication::clipboard()->text(), readText(without));

    const QString withoutPdf =
        exportTo(QStringLiteral("Export PDF (Statblock Size)..."), QStringLiteral("without.pdf"));
    const QString text = poppler(QStringLiteral("pdftotext"), {withoutPdf, QStringLiteral("-")});
    if (!text.isNull())
    {
        QVERIFY2(text.contains(QStringLiteral("+9")), qPrintable(text));
        QVERIFY(poppler(QStringLiteral("pdftotext"), {withPdf, QStringLiteral("-")}).contains(QStringLiteral("+12")));
    }
    const QString withoutPng = exportTo(QStringLiteral("Export PNG..."), QStringLiteral("without.png"));
    QVERIFY(QImage(withPng) != QImage(withoutPng));
}

void ExportFlowTests::statblockPdf()
{
    start();
    const QString pdf = exportTo(QStringLiteral("Export PDF (Statblock Size)..."), QStringLiteral("imp.pdf"));
    QVERIFY(QFileInfo(pdf).size() > 0);
    QVERIFY(readText(pdf).startsWith(QStringLiteral("%PDF")));
    const PdfInfo info = pdfInfo(pdf);
    if (info.pages == 0)
    {
        QSKIP("pdfinfo isn't installed");
    }
    QCOMPARE(info.pages, 1);
    QVERIFY2(qAbs(info.width - scribe::PageSpec().contentWidth()) < 1, qPrintable(QString::number(info.width)));
    QVERIFY(info.height > 100 && info.height < 841); // the statblock's height
    const QString text = poppler(QStringLiteral("pdftotext"), {pdf, QStringLiteral("-")});
    QVERIFY(text.contains(QStringLiteral("LANTERN IMP"), Qt::CaseInsensitive));
    QVERIFY(text.contains(QStringLiteral("number 5")));
}

void ExportFlowTests::a4Pdf()
{
    start();
    const QString pdf = exportTo(QStringLiteral("Export PDF (A4 Page)..."), QStringLiteral("imp.pdf"));
    const PdfInfo info = pdfInfo(pdf);
    if (info.pages == 0)
    {
        QSKIP("pdfinfo isn't installed");
    }
    QCOMPARE(info.pages, 1);
    QVERIFY(qAbs(info.width - 595.28) < 1);
    QVERIFY(qAbs(info.height - 841.89) < 1);
    const QString text = poppler(QStringLiteral("pdftotext"), {pdf, QStringLiteral("-")});
    QVERIFY(text.contains(QStringLiteral("LANTERN IMP"), Qt::CaseInsensitive));
}

void ExportFlowTests::pngAt300Dpi()
{
    start();
    const QString png = exportTo(QStringLiteral("Export PNG..."), QStringLiteral("imp.png"));
    const QImage image(png);
    QVERIFY(!image.isNull());
    QCOMPARE(image.width(), qCeil(scribe::PageSpec().contentWidth() * 300 / 72.0));
    QCOMPARE(image.dotsPerMeterX(), qRound(300 / 0.0254));
    QCOMPARE(image.pixelColor(0, 0), QColor(Qt::white));

    // As tall as the statblock-size PDF, at 300 dpi.
    const QString pdf = exportTo(QStringLiteral("Export PDF (Statblock Size)..."), QStringLiteral("imp.pdf"));
    const PdfInfo info = pdfInfo(pdf);
    if (info.pages != 0)
    {
        QVERIFY(qAbs(image.height() - info.height * 300 / 72.0) < 3);
    }
}

void ExportFlowTests::compactReachesPdfAndPng()
{
    start();
    setOption(QStringLiteral("Compact Line Spacing"), false);
    const QImage loose(exportTo(QStringLiteral("Export PNG..."), QStringLiteral("loose.png")));
    const PdfInfo loosePdf =
        pdfInfo(exportTo(QStringLiteral("Export PDF (Statblock Size)..."), QStringLiteral("loose.pdf")));
    setOption(QStringLiteral("Compact Line Spacing"), true);
    const QImage compact(exportTo(QStringLiteral("Export PNG..."), QStringLiteral("compact.png")));
    const PdfInfo compactPdf =
        pdfInfo(exportTo(QStringLiteral("Export PDF (Statblock Size)..."), QStringLiteral("compact.pdf")));
    QVERIFY2(compact.height() < loose.height(),
             qPrintable(QStringLiteral("%1 vs %2").arg(compact.height()).arg(loose.height())));
    if (loosePdf.pages != 0)
    {
        QVERIFY(compactPdf.height < loosePdf.height);
    }
}

void ExportFlowTests::everyExportStartsInTheLastExportFolder()
{
    start(QStringLiteral("Imp: the/Lantern?"));
    Started started;
    exportTo(QStringLiteral("Export PDF (Statblock Size)..."), QStringLiteral("first.pdf"), &started);
    QCOMPARE(started.folder, collection); // no export yet: where file dialogs start
    QCOMPARE(started.file, QStringLiteral("Imp_ the_Lantern_.pdf"));

    // The folder exported to last time.
    exportTo(QStringLiteral("Export PNG..."), QStringLiteral("second.png"), &started);
    QCOMPARE(started.folder, exports);
    QCOMPARE(started.file, QStringLiteral("Imp_ the_Lantern_.png"));
    exportTo(QStringLiteral("Export PDF (A4 Page)..."), QStringLiteral("third.pdf"), &started);
    QCOMPARE(started.folder, exports);
    exportTo(QStringLiteral("Export Scribe Markdown..."), QStringLiteral("fourth.md"), &started);
    QCOMPARE(started.folder, exports);
    QCOMPARE(started.file, QStringLiteral("Imp_ the_Lantern_.md"));

    // And the markdown export's folder is remembered too.
    const QString elsewhere = QDir(home).filePath(QStringLiteral("exports-elsewhere"));
    QDir(elsewhere).removeRecursively();
    QVERIFY(QDir().mkpath(elsewhere));
    auto where = std::make_shared<Started>();
    answerSaveDialog(QDir(elsewhere).filePath(QStringLiteral("fifth.md")), where);
    trigger(QStringLiteral("Export Scribe Markdown..."));
    QVERIFY(QFileInfo::exists(QDir(elsewhere).filePath(QStringLiteral("fifth.md"))));
    exportTo(QStringLiteral("Export PNG..."), QStringLiteral("sixth.png"), &started);
    QCOMPARE(started.folder, elsewhere);
}

QTEST_MAIN(ExportFlowTests)
#include "ExportFlowTests.moc"
