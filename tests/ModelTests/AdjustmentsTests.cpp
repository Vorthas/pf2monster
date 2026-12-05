// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

// Every built-in adjustment and template, with its choices at their
// defaults, applied to each test creature (creatures/), plus a few stacked
// pairs: the Scribe text of each, as a hash per line
// (expected/adjusted-hashes.txt).
//
// The before/after regression test for passing the catalogue in explicitly
// (Todo item 2, 2026-12-05): the statblocks must stay exactly the same.
// Every run also writes the full texts to AdjustmentsTests-texts/ in the
// build folder, so a changed hash can be diffed against a copy taken before.
//
// When a change to the statblocks is meant: run with
// PF2MONSTER_WRITE_EXPECTED=1 to rewrite the expected file, and check its
// diff.

#include "Model/Adjustments.h"
#include "Model/Catalogue.h"
#include "Model/Monster.h"
#include "Model/ScribeExport.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QtTest>

using namespace monster;

namespace
{
    QString expectedPath()
    {
        return QStringLiteral(PF2MONSTER_TEST_DIR "/expected/adjusted-hashes.txt");
    }

    // The test creatures, by file name.
    QList<std::pair<QString, Monster>> testCreatures()
    {
        QList<std::pair<QString, Monster>> out;
        const QDir dir(QStringLiteral(PF2MONSTER_TEST_DIR "/creatures"));
        for (const QString &name : dir.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name))
        {
            QFile file(dir.filePath(name));
            if (file.open(QIODevice::ReadOnly))
            {
                out.push_back({QFileInfo(name).baseName(), Monster::fromJson(QJsonDocument::fromJson(file.readAll()).object())});
            }
        }
        return out;
    }

    // `base` with the adjustments `ids` applied in order, each with its
    // choices at their defaults, as the statblock's Scribe text.
    QString applied(const Monster &base, const QStringList &ids, const Catalogue &catalogue)
    {
        Monster m = base;
        setAppliedModifiers(m, {}, catalogue);
        for (const QString &id : ids)
        {
            const Modifier *mod = catalogue.find(id);
            addAppliedModifier(m, id, catalogue, mod ? optionsWithDefaults(*mod, QJsonObject()) : QJsonObject());
        }
        syncGeneratedSpecials(m, catalogue);
        return toScribe(m, catalogue); // applies the adjustments itself
    }

    QString hashOf(const QString &text)
    {
        return QString::fromLatin1(QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha1).toHex().left(16));
    }
} // namespace

class AdjustmentsTests : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        // Never the user's settings or homebrew (ctest also points
        // XDG_CONFIG_HOME and XDG_DATA_HOME at scratch folders, which hold
        // no homebrew: only the built-in ones load).
        QCoreApplication::setOrganizationName(QStringLiteral("PF2eMonsterBuilderTest"));
        QCoreApplication::setApplicationName(QStringLiteral("pf2monster-test"));
        QVERIFY2(qEnvironmentVariableIsSet("XDG_DATA_HOME"), "run it through ctest (scratch XDG_DATA_HOME)");
    }

    void adjustedStatblocks()
    {
        const QList<std::pair<QString, Monster>> creatures = testCreatures();
        QVERIFY2(creatures.size() >= 5, "the test creatures weren't found");

        // Each built-in one alone, then a few stacked: the order matters.
        const Catalogue catalogue = builtInCatalogue();
        QList<QStringList> runs{{}};
        for (const Modifier &m : catalogue.modifiers())
        {
            QVERIFY2(m.file.isEmpty(), "homebrew loaded in a test");
            runs.push_back({m.id});
        }
        QVERIFY2(runs.size() > 50, "the built-in adjustments weren't found");
        runs.push_back({QStringLiteral("elite"), QStringLiteral("elite")});
        runs.push_back({QStringLiteral("weak"), QStringLiteral("elite")});
        runs.push_back({QStringLiteral("lich"), QStringLiteral("elite")});
        runs.push_back({QStringLiteral("elite"), QStringLiteral("lich")});
        runs.push_back({QStringLiteral("ghost"), QStringLiteral("dwarf")});
        runs.push_back({QStringLiteral("vampire"), QStringLiteral("mythic")});

        QDir texts(QDir::current().filePath(QStringLiteral("AdjustmentsTests-texts")));
        QVERIFY(texts.removeRecursively() || !texts.exists());
        QVERIFY(QDir().mkpath(texts.path()));

        QStringList out;
        for (const QStringList &ids : runs)
        {
            for (const auto &[name, creature] : creatures)
            {
                const QString label = (ids.isEmpty() ? QStringLiteral("(none)") : ids.join(QLatin1Char('+')));
                const QString text = applied(creature, ids, catalogue);
                out << QStringLiteral("%1 | %2 | %3").arg(label, name, hashOf(text));
                QFile file(texts.filePath(QStringLiteral("%1__%2.md").arg(label, name)));
                QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
                file.write(text.toUtf8());
            }
        }
        const QString actual = out.join(QLatin1Char('\n')) + QLatin1Char('\n');

        if (qEnvironmentVariableIsSet("PF2MONSTER_WRITE_EXPECTED"))
        {
            QDir().mkpath(QFileInfo(expectedPath()).path());
            QFile file(expectedPath());
            QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
            file.write(actual.toUtf8());
            QSKIP("expected/adjusted-hashes.txt rewritten; check its diff");
        }
        QFile file(expectedPath());
        QVERIFY2(file.open(QIODevice::ReadOnly), qPrintable(expectedPath()));
        const QString expected = QString::fromUtf8(file.readAll());
        if (actual != expected)
        {
            const QString got = QDir::current().filePath(QStringLiteral("adjusted-hashes.actual.txt"));
            QFile written(got);
            if (written.open(QIODevice::WriteOnly | QIODevice::Truncate))
            {
                written.write(actual.toUtf8());
            }
            QFAIL(qPrintable(QStringLiteral("statblocks differ: diff %1 %2 (texts in %3)")
                                 .arg(expectedPath(), got, texts.path())));
        }
    }
};

QTEST_GUILESS_MAIN(AdjustmentsTests)
#include "AdjustmentsTests.moc"
