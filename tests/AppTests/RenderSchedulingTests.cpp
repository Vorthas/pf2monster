// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

// How the main window schedules statblock builds, as seen from outside
// (written before the scheduling moved out of MainWindow, and passing on
// both):
//   - a burst of edits in the form builds once, after the edits pause, and
//     shows the newest monster;
//   - a build is shown as soon as it's done: no quiet spell after the last
//     edit (unlike pf2scribe's editor);
//   - the View and Creature or Hazard options rebuild at once, and an edit
//     just before one is built with it;
//   - opening a file shows it;
//   - closing the window mid-build, or with a finished build not yet shown,
//     returns promptly and frees everything (run this suite under
//     AddressSanitizer after touching the scheduling);
//   - with PF2MONSTER_IDLE_TEST=1 (skipped otherwise: it takes 40 s), the
//     preview still paints, scrolls and zooms after the build thread has
//     sat idle for over 30 s (a thread pool once retired it, freeing the
//     font engines under the shown layout).

#include "MainWindow.h"

#include "Model/Homebrew.h"
#include "Model/Monster.h"
#include "Rendering/Fonts.h"
#include "Widgets/PreviewWidget.h"

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QRegularExpression>
#include <QLineEdit>
#include <QScrollBar>
#include <QSettings>
#include <QStandardPaths>
#include <QtTest>

#include <chrono>
#include <memory>
#include <thread>

namespace
{
    QString shownText(const PreviewWidget *preview)
    {
        const auto layout = preview->pageLayout();
        return layout ? layout->plainText().text : QString();
    }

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
} // namespace

class RenderSchedulingTests : public QObject
{
    Q_OBJECT

    QString scratch; // the collection and the homebrew log go here
    std::unique_ptr<MainWindow> window;
    PreviewWidget *preview = nullptr;
    QLineEdit *nameEdit = nullptr;
    int swaps = 0;          // layouts shown since the last reset
    QElapsedTimer lastSwap; // when the last one was shown

    // A creature file in the collection; `paragraphs` of description make
    // its statblock slow to lay out.
    QString writeMonster(const QString &name, int paragraphs = 0)
    {
        monster::Monster m;
        m.name = name;
        m.level = 3;
        m.stat(QStringLiteral("perception")).value = QStringLiteral("12");
        for (int i = 0; i < paragraphs; ++i)
        {
            m.description += QStringLiteral(
                                 "Paragraph %1 of a long description, with enough words in it that "
                                 "the layout has real lines to break and a tall page to fill.\n\n")
                                 .arg(i);
        }
        const QString path = QDir(scratch).filePath(name + QStringLiteral(".json"));
        QString error;
        [[maybe_unused]] const bool saved = m.save(path, &error);
        return path;
    }

    // A fresh window with `name` open and shown in the preview.
    void open(const QString &name, int paragraphs = 0)
    {
        window.reset();
        QSettings().clear();
        QSettings().setValue(QStringLiteral("collection/folder"), scratch);
        monster::setHomebrewLogFolder(scratch);
        const QString path = writeMonster(name, paragraphs);

        window = std::make_unique<MainWindow>();
        window->resize(1600, 900);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        preview = window->findChild<PreviewWidget *>();
        QVERIFY(preview);
        QVERIFY(window->openFile(path));
        QTRY_VERIFY_WITH_TIMEOUT(shownText(preview).contains(name), 20000);
        QTest::qWait(300); // anything left over settles

        nameEdit = nullptr;
        for (QLineEdit *edit : window->findChildren<QLineEdit *>())
        {
            if (edit->isVisible() && edit->text() == name)
            {
                nameEdit = edit;
            }
        }
        QVERIFY(nameEdit);
        nameEdit->setFocus();
        nameEdit->end(false);

        swaps = 0;
        connect(preview, &PreviewWidget::layoutChanged, this, [this] {
            ++swaps;
            lastSwap.start();
        });
    }
    void close()
    {
        if (preview)
        {
            // Only what's shown while the window is open counts.
            disconnect(preview, nullptr, this, nullptr);
        }
        window.reset(); // no closeEvent: nothing asks to save
        preview = nullptr;
        nameEdit = nullptr;
    }

    private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("PF2eMonsterBuilderTest"));
        QCoreApplication::setApplicationName(QStringLiteral("RenderSchedulingTests"));
        // ctest points HOME and the XDG folders into the build directory;
        // refuse to run anywhere else.
        const QString home = QDir::homePath();
        QVERIFY2(home.contains(QStringLiteral("AppTests")), qPrintable(home));
        scratch = QDir(home).filePath(QStringLiteral("collection"));
        QVERIFY(QDir().mkpath(scratch));
    }
    // Qt's warning about the lazy layout timer the build thread can't
    // start (it has no event dispatcher) is dropped, not printed.
    void init() { QTest::failOnWarning(QRegularExpression(QStringLiteral("^QBasicTimer::start"))); }
    void cleanup() { close(); }
    void cleanupTestCase() { QSettings().clear(); }

    void burstOfEditsShowsOnce();
    void shownAsSoonAsBuilt();
    void newestEditWins();
    void optionsRebuildAtOnce();
    void editBeforeAnOptionIsBuiltWithIt();
    void openingAFileShowsIt();
    void closeDuringABuild();
    void closeWithAFinishedBuildNotShown();
    void idleThenScrollAndZoom();
};

// Keys closer together than the build delay start no build; the pause
// after them shows the whole name, once.
void RenderSchedulingTests::burstOfEditsShowsOnce()
{
    open(QStringLiteral("Burst Beast"));
    const QString typed = QStringLiteral("abcdefghijklmnop");
    for (const QChar c : typed)
    {
        QTest::keyClick(nameEdit, c.toLatin1());
        QTest::qWait(30);
    }
    QCOMPARE(swaps, 0);
    QTRY_VERIFY_WITH_TIMEOUT(shownText(preview).contains(QStringLiteral("Burst Beast") + typed, Qt::CaseInsensitive),
                             5000);
    QTest::qWait(500);
    QCOMPARE(swaps, 1);
}

// pf2monster shows each build when it's done: the build delay after the
// last key, then the build, and no quiet spell on top.
void RenderSchedulingTests::shownAsSoonAsBuilt()
{
    open(QStringLiteral("Quick Beast"));
    QElapsedTimer sinceKey;
    QTest::keyClick(nameEdit, 'z');
    sinceKey.start();
    QTRY_COMPARE_WITH_TIMEOUT(swaps, 1, 5000);
    const qint64 waited = sinceKey.elapsed() - lastSwap.elapsed();
    QVERIFY2(waited >= 80, qPrintable(QStringLiteral("shown %1 ms after the key").arg(waited)));
    QVERIFY2(waited < 1000, qPrintable(QStringLiteral("shown %1 ms after the key").arg(waited)));
    QVERIFY(shownText(preview).contains(QStringLiteral("Quick Beastz"), Qt::CaseInsensitive));
}

// Two edits, the second while the first one's build is under way: the
// newest name ends up shown, and stays.
void RenderSchedulingTests::newestEditWins()
{
    open(QStringLiteral("Slow Beast"), 400);
    QTest::keyClicks(nameEdit, QStringLiteral("SECOND"));
    QTest::qWait(150); // its build has started (100 ms delay)
    QTest::keyClicks(nameEdit, QStringLiteral("THIRD"));
    QTRY_VERIFY_WITH_TIMEOUT(shownText(preview).contains(QStringLiteral("THIRD"), Qt::CaseInsensitive), 20000);
    QTest::qWait(1000);
    QVERIFY(shownText(preview).contains(QStringLiteral("Slow BeastSECONDTHIRD"), Qt::CaseInsensitive));
}

// View > Compact Line Spacing and Proficiency without Level rebuild at
// once, without waiting for the build delay.
void RenderSchedulingTests::optionsRebuildAtOnce()
{
    open(QStringLiteral("Option Beast"));
    QVERIFY(shownText(preview).contains(QStringLiteral("+12")));

    QAction *compact = action(window.get(), QStringLiteral("Compact Line Spacing"));
    QVERIFY(compact);
    const auto before = preview->pageLayout();
    compact->trigger();
    QTRY_COMPARE_WITH_TIMEOUT(swaps, 1, 5000);
    QVERIFY(preview->pageLayout() != before);

    QAction *withoutLevel = action(window.get(), QStringLiteral("Proficiency without Level"));
    QVERIFY(withoutLevel);
    withoutLevel->trigger(); // Perception +12 at level 3 becomes +9
    QTRY_COMPARE_WITH_TIMEOUT(swaps, 2, 5000);
    QVERIFY(shownText(preview).contains(QStringLiteral("+9")));
    QVERIFY(!shownText(preview).contains(QStringLiteral("+12")));
    QTest::qWait(300);
    QCOMPARE(swaps, 2);
}

// An option changed just after a key: one build, with both.
void RenderSchedulingTests::editBeforeAnOptionIsBuiltWithIt()
{
    open(QStringLiteral("Mixed Beast"));
    QTest::keyClick(nameEdit, 'q');
    action(window.get(), QStringLiteral("Proficiency without Level"))->trigger();
    QTRY_COMPARE_WITH_TIMEOUT(swaps, 1, 5000);
    QVERIFY(shownText(preview).contains(QStringLiteral("Mixed Beastq"), Qt::CaseInsensitive));
    QVERIFY(shownText(preview).contains(QStringLiteral("+9")));
    QTest::qWait(400);
    QCOMPARE(swaps, 1);
}

void RenderSchedulingTests::openingAFileShowsIt()
{
    open(QStringLiteral("First Beast"));
    const QString other = writeMonster(QStringLiteral("Second Beast"));
    QVERIFY(window->openFile(other));
    QTRY_VERIFY_WITH_TIMEOUT(shownText(preview).contains(QStringLiteral("Second Beast"), Qt::CaseInsensitive),
                             10000);
    QVERIFY(!shownText(preview).contains(QStringLiteral("First Beast"), Qt::CaseInsensitive));
}

void RenderSchedulingTests::closeDuringABuild()
{
    open(QStringLiteral("Closing Beast"), 400);
    QTest::keyClick(nameEdit, 'x');
    QTest::qWait(130); // the build has started
    QElapsedTimer closing;
    closing.start();
    close(); // cancels and waits for the build
    QVERIFY2(closing.elapsed() < 3000, qPrintable(QStringLiteral("%1 ms").arg(closing.elapsed())));
}

// A build that finishes while the event loop isn't running: its result is
// queued for the window when the window goes away.
void RenderSchedulingTests::closeWithAFinishedBuildNotShown()
{
    open(QStringLiteral("Queued Beast"));
    action(window.get(), QStringLiteral("Compact Line Spacing"))->trigger();
    std::this_thread::sleep_for(std::chrono::milliseconds(1500));
    close();
    QTest::qWait(100); // anything still queued runs or is dropped here
    QCOMPARE(swaps, 0);
}

void RenderSchedulingTests::idleThenScrollAndZoom()
{
    if (qEnvironmentVariableIntValue("PF2MONSTER_IDLE_TEST") != 1)
    {
        QSKIP("set PF2MONSTER_IDLE_TEST=1 to run (40 s)");
    }
    open(QStringLiteral("Idle Beast"), 60);
    QTest::qWait(35000); // the event loop runs; nothing is built
    for (const qreal zoom : {0.5, 1.5, 2.5, 1.0})
    {
        preview->setZoom(zoom);
        for (const int at : {0, preview->verticalScrollBar()->maximum() / 2,
                             preview->verticalScrollBar()->maximum()})
        {
            preview->verticalScrollBar()->setValue(at);
            QVERIFY(!preview->grab().isNull()); // paints the shown layout
        }
    }
    QTest::keyClicks(nameEdit, QStringLiteral("AWAKE"));
    QTRY_VERIFY_WITH_TIMEOUT(shownText(preview).contains(QStringLiteral("Idle BeastAWAKE"), Qt::CaseInsensitive),
                             10000);
    QVERIFY(!preview->grab().isNull());
}

// Like the app: broken installed fonts hidden before Qt starts, then
// ./fonts (ctest runs this from the project's folder).
int main(int argc, char **argv)
{
    scribe::hideBrokenInstalledFonts();
    QApplication app(argc, argv);
    scribe::loadFonts();
    RenderSchedulingTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "RenderSchedulingTests.moc"
