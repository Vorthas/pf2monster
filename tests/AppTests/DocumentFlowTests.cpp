// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

// The open document as the main window shows it, seen from outside (written
// before the document moved out of MainWindow, and passing on both):
//   - typing in a burst undoes as one step; a pause starts the next;
//   - modified means "differs from the file": undoing back to it is
//     unmodified, redoing is modified again;
//   - saving after a rename renames the file, and the undo history goes
//     with it; each file keeps its own history while the app runs;
//   - a new creature is saved in the collection, named after it, keeping
//     its history;
//   - Discard in the unsaved-changes prompt drops the history, Cancel keeps
//     everything; New starts with no history;
//   - a menu change (theme, Clear Roadmap Notes) is one undo step, and one
//     that changes nothing adds none.

#include "MainWindow.h"

#include "Model/Homebrew.h"
#include "Model/Monster.h"

#include <QAction>
#include <QAbstractButton>
#include <QApplication>
#include <QDir>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPointer>
#include <QRegularExpression>
#include <QSettings>
#include <QTimer>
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

    // Clicks `button` in the next message box that opens.
    void answerNextPrompt(QMessageBox::StandardButton button)
    {
        auto *timer = new QTimer;
        timer->setInterval(20);
        QObject::connect(timer, &QTimer::timeout, timer, [timer, button] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (box && box->button(button))
            {
                timer->deleteLater();
                box->button(button)->click();
            }
        });
        timer->start();
    }

    // Longer than the window's edit burst (0.7 s): the next edit is a new
    // undo step.
    constexpr int kPause = 1000;
} // namespace

class DocumentFlowTests : public QObject
{
    Q_OBJECT

    QString home;
    QString collection; // a fresh folder per test
    std::unique_ptr<MainWindow> window;
    QPointer<QLineEdit> nameEdit;

    QString writeMonster(const QString &name, const QString &roadmap = QString())
    {
        monster::Monster m;
        m.name = name;
        m.level = 3;
        m.roadmap = roadmap;
        const QString path = QDir(collection).filePath(name + QStringLiteral(".json"));
        [[maybe_unused]] const bool saved = m.save(path);
        return path;
    }

    // A fresh window with the collection in a fresh folder, and the file
    // `path` open (none: a new creature).
    void start(const QString &path = QString())
    {
        window = std::make_unique<MainWindow>();
        window->resize(1600, 900);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
        if (!path.isEmpty())
        {
            QVERIFY(window->openFile(path));
        }
        nameEdit = nameField();
        QVERIFY(nameEdit);
    }

    // The creature form's Name field: beside the label "Name".
    QLineEdit *nameField()
    {
        for (QLabel *label : window->findChildren<QLabel *>())
        {
            if (label->text() != QStringLiteral("Name") || !label->isVisible())
            {
                continue;
            }
            auto *grid = qobject_cast<QGridLayout *>(label->parentWidget()->layout());
            const int at = grid ? grid->indexOf(label) : -1;
            if (at < 0)
            {
                continue;
            }
            int row = 0;
            int column = 0;
            int rows = 0;
            int columns = 0;
            grid->getItemPosition(at, &row, &column, &rows, &columns);
            QLayoutItem *item = grid->itemAtPosition(row, column + 1);
            if (auto *edit = item ? qobject_cast<QLineEdit *>(item->widget()) : nullptr)
            {
                return edit;
            }
        }
        return nullptr;
    }

    void type(const QString &text)
    {
        nameEdit->setFocus();
        nameEdit->end(false);
        for (const QChar c : text)
        {
            QTest::keyClick(nameEdit, c.toLatin1());
            QTest::qWait(20);
        }
    }

    void trigger(const QString &text)
    {
        QAction *a = action(window.get(), text);
        QVERIFY2(a, qPrintable(text));
        a->trigger();
    }

    bool canUndo() { return action(window.get(), QStringLiteral("Undo"))->isEnabled(); }
    bool canRedo() { return action(window.get(), QStringLiteral("Redo"))->isEnabled(); }

    // The theme the Themes menu shows as the open creature's.
    QString checkedTheme()
    {
        for (QMenu *menu : window->findChildren<QMenu *>())
        {
            if (menu->title().remove(QLatin1Char('&')) == QStringLiteral("Themes"))
            {
                emit menu->aboutToShow();
                for (QAction *a : menu->actions())
                {
                    if (a->isChecked())
                    {
                        return a->text();
                    }
                }
            }
        }
        return QString();
    }

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("PF2eMonsterBuilderTest"));
        QCoreApplication::setApplicationName(QStringLiteral("DocumentFlowTests"));
        // ctest points HOME and the XDG folders into the build directory;
        // refuse to run anywhere else.
        home = QDir::homePath();
        QVERIFY2(home.contains(QStringLiteral("AppTests")), qPrintable(home));
    }
    void init()
    {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("^QBasicTimer::start")));
        collection = QDir(home).filePath(QStringLiteral("collection-%1").arg(QString::fromLatin1(QTest::currentTestFunction())));
        QDir(collection).removeRecursively(); // only ever the test's own scratch folder
        QVERIFY(QDir().mkpath(collection));
        QSettings().clear();
        QSettings().setValue(QStringLiteral("collection/folder"), collection);
        monster::setHomebrewLogFolder(collection);
    }
    void cleanup()
    {
        window.reset(); // no closeEvent: nothing asks to save
    }
    void cleanupTestCase() { QSettings().clear(); }

    void burstUndoesAsOne();
    void modifiedMeansDiffersFromFile();
    void renameOnSaveKeepsHistory();
    void eachFileKeepsItsHistory();
    void newIsSavedInTheCollection();
    void discardDropsHistory();
    void cancelKeepsEverything();
    void newStartsWithNoHistory();
    void themeIsOneStep();
    void clearRoadmapIsOneStep();
};

void DocumentFlowTests::burstUndoesAsOne()
{
    start(writeMonster(QStringLiteral("Burst")));
    QVERIFY(!canUndo());
    type(QStringLiteral("abc"));
    QTest::qWait(kPause);
    type(QStringLiteral("def"));
    QTest::qWait(kPause);
    QCOMPARE(nameEdit->text(), QStringLiteral("Burstabcdef"));

    trigger(QStringLiteral("Undo"));
    QCOMPARE(nameEdit->text(), QStringLiteral("Burstabc"));
    trigger(QStringLiteral("Undo"));
    QCOMPARE(nameEdit->text(), QStringLiteral("Burst"));
    QVERIFY(!canUndo());
    QVERIFY(canRedo());
    trigger(QStringLiteral("Redo"));
    QCOMPARE(nameEdit->text(), QStringLiteral("Burstabc"));

    // An edit after an undo drops the redo steps.
    type(QStringLiteral("x"));
    QVERIFY(!canRedo());
}

void DocumentFlowTests::modifiedMeansDiffersFromFile()
{
    start(writeMonster(QStringLiteral("Plain")));
    QVERIFY(!window->isWindowModified());
    QCOMPARE(window->windowTitle(), QStringLiteral("Plain.json[*]"));
    type(QStringLiteral("q"));
    QVERIFY(window->isWindowModified());
    trigger(QStringLiteral("Undo"));
    QVERIFY(!window->isWindowModified());
    trigger(QStringLiteral("Redo"));
    QVERIFY(window->isWindowModified());

    // Typed back to what the file has: unmodified too.
    nameEdit->setFocus();
    QTest::keyClick(nameEdit, Qt::Key_Backspace);
    QVERIFY(!window->isWindowModified());
}

void DocumentFlowTests::renameOnSaveKeepsHistory()
{
    const QString old = writeMonster(QStringLiteral("Old"));
    start(old);
    type(QStringLiteral("er"));
    trigger(QStringLiteral("Save"));

    const QString renamed = QDir(collection).filePath(QStringLiteral("Older.json"));
    QVERIFY(QFileInfo::exists(renamed));
    QVERIFY(!QFileInfo::exists(old));
    QVERIFY(!window->isWindowModified());
    QCOMPARE(window->windowTitle(), QStringLiteral("Older.json[*]"));
    QCOMPARE(monster::Monster::load(renamed)->name, QStringLiteral("Older"));

    // The history came along: undo is back to the old name, now unsaved.
    QVERIFY(canUndo());
    trigger(QStringLiteral("Undo"));
    QCOMPARE(nameEdit->text(), QStringLiteral("Old"));
    QVERIFY(window->isWindowModified());

    // A name another file has: the next free one.
    writeMonster(QStringLiteral("Taken"));
    nameEdit->selectAll();
    QTest::keyClicks(nameEdit, QStringLiteral("Taken"));
    trigger(QStringLiteral("Save"));
    QVERIFY(QFileInfo::exists(QDir(collection).filePath(QStringLiteral("Taken 2.json"))));
    QVERIFY(!QFileInfo::exists(renamed));
    QCOMPARE(window->windowTitle(), QStringLiteral("Taken 2.json[*]"));
}

void DocumentFlowTests::eachFileKeepsItsHistory()
{
    const QString first = writeMonster(QStringLiteral("First"));
    const QString second = writeMonster(QStringLiteral("Second"));
    start(first);
    QTest::keyClick(nameEdit, Qt::Key_Home);
    type(QStringLiteral("X"));
    QCOMPARE(nameEdit->text(), QStringLiteral("FirstX"));
    trigger(QStringLiteral("Save")); // renamed to FirstX.json

    QVERIFY(window->openFile(second));
    QVERIFY(!canUndo());
    QVERIFY(window->openFile(QDir(collection).filePath(QStringLiteral("FirstX.json"))));
    QVERIFY(canUndo());
    trigger(QStringLiteral("Undo"));
    QCOMPARE(nameEdit->text(), QStringLiteral("First"));
}

void DocumentFlowTests::newIsSavedInTheCollection()
{
    start();
    QCOMPARE(window->windowTitle(), QStringLiteral("Untitled[*]"));
    QVERIFY(!window->isWindowModified());
    type(QStringLiteral("Fresh"));
    QVERIFY(window->isWindowModified());
    trigger(QStringLiteral("Save"));

    const QString path = QDir(collection).filePath(QStringLiteral("Fresh.json"));
    QVERIFY(QFileInfo::exists(path));
    QCOMPARE(window->windowTitle(), QStringLiteral("Fresh.json[*]"));
    QVERIFY(!window->isWindowModified());
    QVERIFY(canUndo()); // the history went with it
    trigger(QStringLiteral("Undo"));
    QCOMPARE(nameEdit->text(), QString());
}

void DocumentFlowTests::discardDropsHistory()
{
    const QString path = writeMonster(QStringLiteral("Kept"));
    start(path);
    type(QStringLiteral("zz"));
    answerNextPrompt(QMessageBox::Discard);
    trigger(QStringLiteral("New Creature"));
    QCOMPARE(nameEdit->text(), QString());
    QVERIFY(!window->isWindowModified());
    QVERIFY(!canUndo());

    // The file is as it was, with no history.
    QVERIFY(window->openFile(path));
    QCOMPARE(nameEdit->text(), QStringLiteral("Kept"));
    QVERIFY(!canUndo());
    QVERIFY(!window->isWindowModified());
}

void DocumentFlowTests::cancelKeepsEverything()
{
    start(writeMonster(QStringLiteral("Stay")));
    type(QStringLiteral("ing"));
    answerNextPrompt(QMessageBox::Cancel);
    trigger(QStringLiteral("New Creature"));
    QCOMPARE(nameEdit->text(), QStringLiteral("Staying"));
    QVERIFY(window->isWindowModified());
    QVERIFY(canUndo());
}

void DocumentFlowTests::newStartsWithNoHistory()
{
    start();
    type(QStringLiteral("abc"));
    QVERIFY(canUndo());
    answerNextPrompt(QMessageBox::Discard);
    trigger(QStringLiteral("New Hazard"));
    QVERIFY(!canUndo());
    QVERIFY(!window->isWindowModified());
    QCOMPARE(window->windowTitle(), QStringLiteral("Untitled[*]"));
}

void DocumentFlowTests::themeIsOneStep()
{
    start(writeMonster(QStringLiteral("Themed")));
    QCOMPARE(checkedTheme(), QStringLiteral("Pathfinder 2e"));
    trigger(QStringLiteral("Starfinder 2e"));
    QCOMPARE(checkedTheme(), QStringLiteral("Starfinder 2e"));
    QVERIFY(window->isWindowModified());
    QVERIFY(canUndo());

    // The same theme again: no step.
    trigger(QStringLiteral("Starfinder 2e"));
    trigger(QStringLiteral("Undo"));
    QCOMPARE(checkedTheme(), QStringLiteral("Pathfinder 2e"));
    QVERIFY(!canUndo());
    QVERIFY(!window->isWindowModified());
}

void DocumentFlowTests::clearRoadmapIsOneStep()
{
    start(writeMonster(QStringLiteral("Mapped"), QStringLiteral("brute")));
    trigger(QStringLiteral("Clear Roadmap Notes"));
    QVERIFY(window->isWindowModified());
    QVERIFY(canUndo());

    // None left: no step.
    trigger(QStringLiteral("Clear Roadmap Notes"));
    trigger(QStringLiteral("Undo"));
    QVERIFY(!canUndo());
    QVERIFY(!window->isWindowModified());
}

QTEST_MAIN(DocumentFlowTests)
#include "DocumentFlowTests.moc"
