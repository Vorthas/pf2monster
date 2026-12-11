// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

// monster::Document without a window: the open creature or hazard, its
// file, its modified state and its undo history per file.

#include "Model/Document.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

using monster::Document;
using monster::Monster;

namespace
{
    // A short burst, so the tests don't wait 0.7 s for each pause.
    constexpr int kBurst = 50;

    // What the form does: changes the creature in place, then tells.
    void type(Document &document, const QString &text)
    {
        document.editable()->name += text;
        document.edited();
    }

    void pause() { QTest::qWait(kBurst * 3); }
} // namespace

class DocumentTests : public QObject
{
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> folder; // fresh per test

    QString writeMonster(const QString &name)
    {
        Monster m;
        m.name = name;
        m.level = 2;
        const QString path = QDir(folder->path()).filePath(name + QStringLiteral(".json"));
        [[maybe_unused]] const bool saved = m.save(path);
        return path;
    }
    QString file(const QString &name) const { return QDir(folder->path()).filePath(name); }

private slots:
    void init()
    {
        folder = std::make_unique<QTemporaryDir>();
        QVERIFY(folder->isValid());
    }

    void startsNew();
    void burstIsOneStep();
    void modifiedMeansDiffersFromFile();
    void changeIsOneStep();
    void changeThatChangesNothingIsNoStep();
    void undoRedo();
    void undoIsCapped();
    void loadFailureKeepsTheDocument();
    void loadPrepareIsNoChange();
    void saveNewIntoFolder();
    void saveNewFolderFails();
    void saveRenamesWithTheName();
    void saveRenameSkipsTakenNames();
    void saveToMovesTheHistory();
    void eachFileKeepsItsHistory();
    void discardRevertsAndDropsHistory();
    void forgetFileDropsItsHistory();
    void startNewDropsTheNewHistory();
    void displayName();
    void fileForNames();
};

void DocumentTests::startsNew()
{
    Document d;
    QVERIFY(d.path().isEmpty());
    QVERIFY(!d.modified());
    QVERIFY(!d.canUndo());
    QVERIFY(!d.canRedo());
}

void DocumentTests::burstIsOneStep()
{
    Document d;
    d.setEditBurst(kBurst);
    d.load(writeMonster(QStringLiteral("Burst")));
    type(d, QStringLiteral("a"));
    type(d, QStringLiteral("b"));
    pause();
    type(d, QStringLiteral("c"));
    d.finishEdit(); // ends a burst at once too
    type(d, QStringLiteral("d"));

    d.undo();
    QCOMPARE(d.monster().name, QStringLiteral("Burstabc"));
    d.undo();
    QCOMPARE(d.monster().name, QStringLiteral("Burstab"));
    d.undo();
    QCOMPARE(d.monster().name, QStringLiteral("Burst"));
    QVERIFY(!d.canUndo());
}

void DocumentTests::modifiedMeansDiffersFromFile()
{
    Document d;
    QSignalSpy state(&d, &Document::stateChanged);
    d.load(writeMonster(QStringLiteral("Plain")));
    QVERIFY(!d.modified());
    type(d, QStringLiteral("x"));
    QVERIFY(d.modified());
    QVERIFY(state.count() >= 2);
    d.editable()->name = QStringLiteral("Plain");
    d.edited();
    QVERIFY(!d.modified()); // typed back to the file
    d.change([](Monster &m) { m.level = 9; });
    QVERIFY(d.modified());
    d.undo();
    QVERIFY(!d.modified()); // undone back to the file
    d.redo();
    QVERIFY(d.modified());
}

void DocumentTests::changeIsOneStep()
{
    Document d;
    d.load(writeMonster(QStringLiteral("Changed")));
    QSignalSpy replaced(&d, &Document::replaced);
    QVERIFY(d.change([](Monster &m) { m.level = 7; }));
    QCOMPARE(replaced.count(), 1);
    QVERIFY(d.modified());
    QVERIFY(d.canUndo());
    d.undo();
    QCOMPARE(d.monster().level.number(), std::optional<int>(2));
    QVERIFY(!d.modified());
}

// One rule for every menu change (the user, 2026-12-10): one that leaves
// the creature as it was adds no undo step (re-applying the same road map
// once left an empty one).
void DocumentTests::changeThatChangesNothingIsNoStep()
{
    Document d;
    d.load(writeMonster(QStringLiteral("Same")));
    QSignalSpy replaced(&d, &Document::replaced);
    QVERIFY(!d.change([](Monster &m) { m.level = 2; }));
    QCOMPARE(replaced.count(), 0);
    QVERIFY(!d.canUndo());
    QVERIFY(!d.modified());
}

void DocumentTests::undoRedo()
{
    Document d;
    d.load(writeMonster(QStringLiteral("Steps")));
    d.change([](Monster &m) { m.level = 3; });
    d.change([](Monster &m) { m.level = 4; });
    d.undo();
    QCOMPARE(d.monster().level.number(), std::optional<int>(3));
    QVERIFY(d.canRedo());
    d.redo();
    QCOMPARE(d.monster().level.number(), std::optional<int>(4));
    d.undo();
    d.undo();
    QCOMPARE(d.monster().level.number(), std::optional<int>(2));
    d.undo(); // nothing left: no harm
    QCOMPARE(d.monster().level.number(), std::optional<int>(2));

    // A new change drops what could be redone; an edit too.
    d.change([](Monster &m) { m.level = 9; });
    QVERIFY(!d.canRedo());
    d.undo();
    QVERIFY(d.canRedo());
    type(d, QStringLiteral("!"));
    QVERIFY(!d.canRedo());
}

void DocumentTests::undoIsCapped()
{
    Document d;
    for (int level = 1; level <= static_cast<int>(Document::kMaxUndo) + 5; ++level)
    {
        d.change([level](Monster &m) { m.level = level; });
    }
    int steps = 0;
    while (d.canUndo())
    {
        d.undo();
        ++steps;
    }
    QCOMPARE(steps, static_cast<int>(Document::kMaxUndo));
    QCOMPARE(d.monster().level.number(), std::optional<int>(5)); // the oldest steps went
}

void DocumentTests::loadFailureKeepsTheDocument()
{
    Document d;
    const QString path = writeMonster(QStringLiteral("Kept"));
    d.load(path);
    type(d, QStringLiteral("x"));
    QString error;
    QVERIFY(!d.load(file(QStringLiteral("missing.json")), &error));
    QVERIFY(!error.isEmpty());
    QCOMPARE(d.path(), QFileInfo(path).absoluteFilePath());
    QCOMPARE(d.monster().name, QStringLiteral("Keptx"));
    QVERIFY(d.modified());
}

void DocumentTests::loadPrepareIsNoChange()
{
    Document d;
    d.load(writeMonster(QStringLiteral("Prepared")), nullptr, [](Monster &m) { m.level = 5; });
    QCOMPARE(d.monster().level.number(), std::optional<int>(5));
    QVERIFY(!d.modified());
    QVERIFY(!d.canUndo());
}

void DocumentTests::saveNewIntoFolder()
{
    Document d;
    type(d, QStringLiteral("Fresh"));
    const QString into = file(QStringLiteral("made/here"));
    QVERIFY(d.save(into));
    const QString path = QDir(into).filePath(QStringLiteral("Fresh.json"));
    QCOMPARE(d.path(), path);
    QVERIFY(QFileInfo::exists(path));
    QVERIFY(!d.modified());
    QVERIFY(d.canUndo()); // the history went with it
    QCOMPARE(Monster::load(path)->name, QStringLiteral("Fresh"));
}

void DocumentTests::saveNewFolderFails()
{
    Document d;
    // A file where the folder should be.
    const QString blocker = file(QStringLiteral("blocker"));
    QFile f(blocker);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.close();
    QString error;
    QVERIFY(!d.save(QDir(blocker).filePath(QStringLiteral("inside")), &error));
    QVERIFY2(error.startsWith(QStringLiteral("Couldn't create the folder")), qPrintable(error));
    QVERIFY(d.path().isEmpty());
}

void DocumentTests::saveRenamesWithTheName()
{
    Document d;
    const QString old = writeMonster(QStringLiteral("Old"));
    d.load(old);
    type(d, QStringLiteral("er"));
    QVERIFY(d.save(QString()));
    QCOMPARE(d.path(), file(QStringLiteral("Older.json")));
    QVERIFY(!QFileInfo::exists(old));
    QVERIFY(d.canUndo());

    // Saved again under the same name: no rename.
    d.change([](Monster &m) { m.level = 4; });
    QVERIFY(d.save(QString()));
    QCOMPARE(d.path(), file(QStringLiteral("Older.json")));

    // Only spaces around it changed: the file keeps its name.
    d.change([](Monster &m) { m.name = QStringLiteral(" Older "); });
    QVERIFY(d.save(QString()));
    QCOMPARE(d.path(), file(QStringLiteral("Older.json")));
}

void DocumentTests::saveRenameSkipsTakenNames()
{
    Document d;
    writeMonster(QStringLiteral("Taken"));
    d.load(writeMonster(QStringLiteral("Mine")));
    d.change([](Monster &m) { m.name = QStringLiteral("Taken"); });
    QVERIFY(d.save(QString()));
    QCOMPARE(d.path(), file(QStringLiteral("Taken 2.json")));
    QCOMPARE(Monster::load(file(QStringLiteral("Taken.json")))->level.number(), std::optional<int>(2)); // untouched
}

void DocumentTests::saveToMovesTheHistory()
{
    Document d;
    d.load(writeMonster(QStringLiteral("Here")));
    d.change([](Monster &m) { m.level = 6; });
    const QString there = file(QStringLiteral("There.json"));
    QVERIFY(d.saveTo(there));
    QCOMPARE(d.path(), there);
    QVERIFY(QFileInfo::exists(file(QStringLiteral("Here.json")))); // a copy, not a move
    QVERIFY(d.canUndo());
    QVERIFY(!d.modified());

    QString error;
    QVERIFY(!d.saveTo(file(QStringLiteral("no/such/folder/x.json")), &error));
    QVERIFY2(error.startsWith(QStringLiteral("Couldn't save")), qPrintable(error));
    QCOMPARE(d.path(), there);
}

void DocumentTests::eachFileKeepsItsHistory()
{
    Document d;
    const QString first = writeMonster(QStringLiteral("First"));
    const QString second = writeMonster(QStringLiteral("Second"));
    d.load(first);
    d.change([](Monster &m) { m.level = 8; });
    QVERIFY(d.save(QString()));
    d.load(second);
    QVERIFY(!d.canUndo());
    d.load(first);
    QVERIFY(d.canUndo());
    d.undo();
    QCOMPARE(d.monster().level.number(), std::optional<int>(2));
}

void DocumentTests::discardRevertsAndDropsHistory()
{
    Document d;
    const QString path = writeMonster(QStringLiteral("Gone"));
    d.load(path);
    type(d, QStringLiteral("x"));
    QSignalSpy replaced(&d, &Document::replaced);
    d.discard();
    QCOMPARE(replaced.count(), 1);
    QCOMPARE(d.monster().name, QStringLiteral("Gone"));
    QVERIFY(!d.modified());
    QVERIFY(!d.canUndo());
    QCOMPARE(d.path(), QFileInfo(path).absoluteFilePath());
}

void DocumentTests::forgetFileDropsItsHistory()
{
    Document d;
    const QString path = writeMonster(QStringLiteral("Trashed"));
    d.load(path);
    d.change([](Monster &m) { m.level = 3; });
    QVERIFY(d.save(QString()));
    d.forgetFile(Monster::newHazard());
    QVERIFY(d.path().isEmpty());
    QVERIFY(d.monster().isHazard());
    QVERIFY(!d.canUndo());
    d.load(path); // back again (as if restored): no history
    QVERIFY(!d.canUndo());
}

void DocumentTests::startNewDropsTheNewHistory()
{
    Document d;
    type(d, QStringLiteral("abc"));
    QVERIFY(d.canUndo());
    d.startNew(Monster());
    QVERIFY(!d.canUndo());
    QVERIFY(!d.modified());
}

void DocumentTests::displayName()
{
    Document d;
    QCOMPARE(d.displayName(), QStringLiteral("this creature"));
    QCOMPARE(d.displayName(true), QStringLiteral("This creature"));
    d.startNew(Monster::newHazard());
    QCOMPARE(d.displayName(), QStringLiteral("this hazard"));
    QCOMPARE(d.displayName(true), QStringLiteral("This hazard"));
    type(d, QStringLiteral("  Pit  "));
    QCOMPARE(d.displayName(true), QStringLiteral("Pit"));
}

void DocumentTests::fileForNames()
{
    const QString dir = folder->path();
    QCOMPARE(monster::fileFor(dir, QStringLiteral("Temple Guard")), file(QStringLiteral("Temple Guard.json")));
    QCOMPARE(monster::fileFor(dir, QStringLiteral("a/b:c?")), file(QStringLiteral("a_b_c_.json")));
    QCOMPARE(monster::fileFor(dir, QStringLiteral("..hidden")), file(QStringLiteral("hidden.json")));
    QCOMPARE(monster::fileFor(dir, QStringLiteral("  ")), file(QStringLiteral("Unnamed.json")));
    const QString taken = writeMonster(QStringLiteral("Taken"));
    QCOMPARE(monster::fileFor(dir, QStringLiteral("Taken")), file(QStringLiteral("Taken 2.json")));
    QCOMPARE(monster::fileFor(dir, QStringLiteral("Taken"), taken), taken); // its own file
}

QTEST_MAIN(DocumentTests)
#include "DocumentTests.moc"
