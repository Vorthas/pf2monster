// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

// The creature form's benchmark boxes with a benchmark from a file that the
// table doesn't have (an "extreme" Hit Points: GM Core's Hit Points table has
// only High, Moderate and Low). The box keeps it, outlined in red, and a
// warning names it, until another benchmark is chosen; a creature opened
// after it doesn't inherit the stray entry.

#include "Model/Catalogue.h"
#include "Model/Monster.h"
#include "Widgets/BenchmarkBox.h"
#include "Widgets/MonsterEditor.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QtTest>

namespace
{
    const monster::Catalogue &builtIns()
    {
        static const monster::Catalogue catalogue = monster::builtInCatalogue();
        return catalogue;
    }

    monster::Monster creature(const QString &hpBenchmark)
    {
        const QByteArray json = QStringLiteral(R"({"name": "Test", "level": 5,
            "hp": {"benchmark": "%1", "value": "", "note": ""}})")
                                    .arg(hpBenchmark)
                                    .toUtf8();
        return monster::Monster::fromJson(QJsonDocument::fromJson(json).object());
    }

    // The form's boxes showing a benchmark their table doesn't have.
    QList<BenchmarkBox *> unknownBoxes(const MonsterEditor &editor)
    {
        QList<BenchmarkBox *> found;
        for (BenchmarkBox *box : editor.findChildren<BenchmarkBox *>())
        {
            if (box->unknown())
            {
                found << box;
            }
        }
        return found;
    }

    QLabel *warning(const MonsterEditor &editor)
    {
        return editor.findChild<QLabel *>(QStringLiteral("benchmarkWarning"));
    }
}

class BenchmarkBoxTests : public QObject
{
    Q_OBJECT

private slots:
    void knownIgnoresCase()
    {
        QVERIFY(BenchmarkBox::known(monster::Table::HitPoints, QStringLiteral("High")));
        QVERIFY(!BenchmarkBox::known(monster::Table::HitPoints, QStringLiteral("extreme")));
        QVERIFY(BenchmarkBox::known(monster::Table::ArmorClass, QStringLiteral("extreme")));
    }

    void unknownBenchmarkIsFlaggedUntilChanged()
    {
        MonsterEditor editor(builtIns());
        monster::Monster wrong = creature(QStringLiteral("extreme"));
        editor.setMonster(&wrong);

        const QList<BenchmarkBox *> flagged = unknownBoxes(editor);
        QCOMPARE(flagged.size(), 1);
        BenchmarkBox *box = flagged.first();
        QCOMPARE(box->currentText(), QStringLiteral("extreme"));
        QCOMPARE(box->count(), 4); // High, Moderate, Low and the file's
        QVERIFY(!box->toolTip().isEmpty());
        QVERIFY(!warning(editor)->isHidden());
        QVERIFY(warning(editor)->text().contains(QStringLiteral("Hit Points")));
        QVERIFY(warning(editor)->text().contains(QStringLiteral("extreme")));
        // Loading doesn't change the file's value.
        QCOMPARE(wrong.stat(QStringLiteral("hp")).benchmark, QStringLiteral("extreme"));

        // Choosing High, as the user would.
        const int high = box->findData(QStringLiteral("high"));
        box->setCurrentIndex(high);
        emit box->activated(high);
        QCOMPARE(wrong.stat(QStringLiteral("hp")).benchmark, QStringLiteral("high"));
        QVERIFY(!box->unknown());
        QCOMPARE(box->count(), 3);
        QVERIFY(box->toolTip().isEmpty());
        QVERIFY(warning(editor)->isHidden());
    }

    void nextCreatureDropsTheStrayEntry()
    {
        MonsterEditor editor(builtIns());
        monster::Monster wrong = creature(QStringLiteral("extreme"));
        monster::Monster right = creature(QStringLiteral("low"));
        editor.setMonster(&wrong);
        QCOMPARE(unknownBoxes(editor).size(), 1);
        BenchmarkBox *box = unknownBoxes(editor).first();

        editor.setMonster(&right);
        QVERIFY(unknownBoxes(editor).isEmpty());
        QCOMPARE(box->count(), 3);
        QCOMPARE(box->currentData().toString(), QStringLiteral("low"));
        QVERIFY(warning(editor)->isHidden());
    }
};

QTEST_MAIN(BenchmarkBoxTests)
#include "BenchmarkBoxTests.moc"
