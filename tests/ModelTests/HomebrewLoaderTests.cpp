// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

// Loading hand-written Homebrew adjustments and templates
// (homebrew-fixtures/adjustments): which files load, and the Problems the
// Homebrew problems message and log show, word for word
// (expected/loader-problems.txt).
//
// The before/after regression test for moving the Change line checks into
// the model (Todo, 2026-12-05), with AdjustmentEditorTests.
//
// When a change to the Problems is meant: run with
// PF2MONSTER_WRITE_EXPECTED=1 to rewrite the expected file, and check its
// diff.

#include "Model/Adjustments.h"
#include "Model/Catalogue.h"
#include "Model/Homebrew.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QtTest>

using namespace monster;

namespace
{
    QString fixtures()
    {
        return QStringLiteral(PF2MONSTER_TEST_DIR "/homebrew-fixtures/adjustments");
    }

    QString expectedPath()
    {
        return QStringLiteral(PF2MONSTER_TEST_DIR "/expected/loader-problems.txt");
    }
} // namespace

class HomebrewLoaderTests : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        // Never the user's settings or homebrew (ctest also points
        // XDG_CONFIG_HOME and XDG_DATA_HOME at scratch folders).
        QCoreApplication::setOrganizationName(QStringLiteral("PF2eMonsterBuilderTest"));
        QCoreApplication::setApplicationName(QStringLiteral("pf2monster-test"));
        QVERIFY2(qEnvironmentVariableIsSet("XDG_DATA_HOME"), "run it through ctest (scratch XDG_DATA_HOME)");
    }

    void loaderProblems()
    {
        // The fixtures, as the Homebrew data folder's adjustments.
        const QDir target(QDir(homebrewDataFolder()).filePath(QStringLiteral("adjustments")));
        QVERIFY(QDir().mkpath(target.path()));
        for (const QString &old : target.entryList({QStringLiteral("*.json")}, QDir::Files))
        {
            QVERIFY(QFile::remove(target.filePath(old)));
        }
        const QDir source(fixtures());
        const QStringList names = source.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
        QVERIFY(!names.isEmpty());
        for (const QString &name : names)
        {
            QVERIFY(QFile::copy(source.filePath(name), target.filePath(name)));
        }

        reloadHomebrew();
        const Catalogue catalogue = loadCatalogue();

        QStringList out;
        out << QStringLiteral("== loaded");
        QStringList loaded;
        for (const Modifier &m : catalogue.modifiers())
        {
            if (!m.file.isEmpty())
            {
                // With its dialog, when it has one (only "options" is kept).
                loaded << (m.dialog.isEmpty()
                               ? QStringLiteral("  %1").arg(QFileInfo(m.file).fileName())
                               : QStringLiteral("  %1 (dialog: %2)").arg(QFileInfo(m.file).fileName(), m.dialog));
            }
        }
        loaded.sort();
        out << loaded;
        out << QStringLiteral("== problems");
        const QString folder = QDir(homebrewDataFolder()).absolutePath();
        for (const HomebrewProblem &p : homebrewProblems())
        {
            QString line = p.text();
            line.replace(folder, QStringLiteral("<homebrew>"));
            out << QStringLiteral("  ") + line;
        }
        const QString actual = out.join(QLatin1Char('\n')) + QLatin1Char('\n');

        if (qEnvironmentVariableIsSet("PF2MONSTER_WRITE_EXPECTED"))
        {
            QDir().mkpath(QFileInfo(expectedPath()).path());
            QFile file(expectedPath());
            QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
            file.write(actual.toUtf8());
            QSKIP("expected/loader-problems.txt rewritten; check its diff");
        }
        QFile file(expectedPath());
        QVERIFY2(file.open(QIODevice::ReadOnly), qPrintable(expectedPath()));
        const QString expected = QString::fromUtf8(file.readAll());
        if (actual != expected)
        {
            const QString got = QDir::current().filePath(QStringLiteral("loader-problems.actual.txt"));
            QFile written(got);
            if (written.open(QIODevice::WriteOnly | QIODevice::Truncate))
            {
                written.write(actual.toUtf8());
            }
            QFAIL(qPrintable(QStringLiteral("the Problems differ: diff %1 %2").arg(expectedPath(), got)));
        }
    }
};

QTEST_GUILESS_MAIN(HomebrewLoaderTests)
#include "HomebrewLoaderTests.moc"
