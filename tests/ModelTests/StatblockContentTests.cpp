// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

// Proficiency without Level on the text: every text field of a creature and
// a hazard gets a numbered marker with a typed DC, a DC from a placeholder
// and a flat check ("F07 DC 30; F07p DC {dc:standard}; F07f DC 5 flat
// check"), and the statblock's lines for them are written to
// expected/typed-dcs.txt: which DCs were lowered, in which line. Run with
// PF2MONSTER_WRITE_EXPECTED=1 to rewrite the expected file, and check its
// diff.

#include "Model/Adjustments.h"
#include "Model/Benchmarks.h"
#include "Model/Catalogue.h"
#include "Model/Monster.h"
#include "Model/ScribeExport.h"
#include "Model/StatblockContent.h"
#include "Model/StatblockText.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QtTest>

using namespace monster;

namespace
{
    QString expectedPath()
    {
        return QStringLiteral(PF2MONSTER_TEST_DIR "/expected/typed-dcs.txt");
    }

    const Catalogue &builtIns()
    {
        static const Catalogue catalogue = builtInCatalogue();
        return catalogue;
    }

    // Something in every list the text fields come from, so each is
    // visited: a Strike, an ability, an HP part, an extra spell list,
    // spells, rituals.
    void fillParts(Monster &m)
    {
        m.level = Value(5);
        Strike strike;
        strike.type = QStringLiteral("Melee");
        strike.attack = Value(15);
        m.strikes = {strike};
        Special special;
        special.type = QStringLiteral("offense");
        special.actions = QStringLiteral("one");
        m.specials = {special};
        m.hpParts = {HpPart()};
        m.morespells = {SpellList()};
        m.spelltype = QStringLiteral("arcane innate");
        m.ritualtype = QStringLiteral("arcane");
        m.stat(QStringLiteral("hp")).value = Value(80);
        m.stat(QStringLiteral("immunity")).value = Value(QStringLiteral("x"));
        m.stat(QStringLiteral("resistance")).value = Value(QStringLiteral("x"));
        m.stat(QStringLiteral("weakness")).value = Value(QStringLiteral("x"));
    }

    // Each text field: "F07 DC 30; F07p DC {dc:standard}; F07f DC 5 flat
    // check". Returns how many.
    int markFields(Monster &m)
    {
        int n = 0;
        forEachTextField(m, [&n](QString &field) {
            const QString f = QStringLiteral("F%1").arg(++n, 2, 10, QLatin1Char('0'));
            field = QStringLiteral("%1 DC 30; %1p DC {dc:standard}; %1f DC 5 flat check").arg(f);
        });
        return n;
    }

    // For each marker: the DCs after it in the statblock, and what comes
    // just before it in its line.
    QString report(const QString &title, const QString &scribe, int fields)
    {
        QString out = QStringLiteral("## %1\n").arg(title);
        const QStringList lines = scribe.split(QLatin1Char('\n'));
        for (int i = 1; i <= fields; ++i)
        {
            const QString f = QStringLiteral("F%1").arg(i, 2, 10, QLatin1Char('0'));
            QStringList dcs;
            for (const QString &suffix : {QString(), QStringLiteral("p"), QStringLiteral("f")})
            {
                const QRegularExpression dc(QStringLiteral("\\b%1%2 DC (\\d+)").arg(f, suffix));
                const QRegularExpressionMatch match = dc.match(scribe);
                dcs << (match.hasMatch() ? match.captured(1) : QStringLiteral("-"));
            }
            QString where = QStringLiteral("(not shown)");
            for (const QString &line : lines)
            {
                if (const qsizetype at = line.indexOf(f + QLatin1Char(' ')); at >= 0)
                {
                    // What comes just before it: the label, or the marker
                    // of the field it follows.
                    where = line.mid(std::max<qsizetype>(0, at - 32), std::min<qsizetype>(at, 32)).trimmed();
                    break;
                }
            }
            out += QStringLiteral("%1  %2  in: %3\n").arg(f, dcs.join(QLatin1Char(' ')), where);
        }
        return out;
    }
} // namespace

class StatblockContentTests : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("PF2eMonsterBuilderTest"));
        QCoreApplication::setApplicationName(QStringLiteral("pf2monster-test"));
    }

    // Level 5: a typed DC 30 becomes 25 when lowered, {dc:standard} (20)
    // becomes 15, the flat check stays 5.
    void typedDcs()
    {
        Monster creature;
        creature.name = QStringLiteral("test creature");
        fillParts(creature);
        const int creatureFields = markFields(creature);

        Monster hazard = Monster::newHazard();
        hazard.name = QStringLiteral("test hazard");
        fillParts(hazard);
        hazard.hazard.complex = true;
        hazard.hazard.defenses << QStringLiteral("will");
        const int hazardFields = markFields(hazard);

        QString actual = QStringLiteral("Columns: typed DC 30, DC {dc:standard} (20), DC 5 flat check; "
                                        "25 / 15 / 5 is lowered.\n\n");
        actual += report(QStringLiteral("Creature"), toScribe(creature, builtIns(), true), creatureFields);
        actual += QLatin1Char('\n');
        actual += report(QStringLiteral("Hazard"), toScribe(hazard, builtIns(), true), hazardFields);

        if (qEnvironmentVariableIsSet("PF2MONSTER_WRITE_EXPECTED"))
        {
            QDir().mkpath(QFileInfo(expectedPath()).path());
            QFile file(expectedPath());
            QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
            file.write(actual.toUtf8());
            QSKIP("expected/typed-dcs.txt rewritten; check its diff");
        }
        QFile file(expectedPath());
        QVERIFY2(file.open(QIODevice::ReadOnly), qPrintable(expectedPath()));
        QCOMPARE(actual, QString::fromUtf8(file.readAll()));
    }

    // A statistic's note with Proficiency without Level (level 5): its
    // other values lowered as well (until 2026-12-06 only its DCs were).
    void statNotes_data()
    {
        QTest::addColumn<QString>("key");
        QTest::addColumn<QString>("note");
        QTest::addColumn<QString>("expected");
        QTest::newRow("AC, Reactive Barrier") << "ac" << "27 with Reactive Barrier active"
                                              << "22 with Reactive Barrier active";
        QTest::newRow("AC vs. ranged") << "ac" << "30 vs. ranged" << "25 vs. ranged";
        QTest::newRow("AC, two alternates") << "ac" << "27 with shield raised (29 with greater cover)"
                                            << "22 with shield raised (24 with greater cover)";
        QTest::newRow("skill to Grapple") << "athletics" << "+17 to Grapple" << "+12 to Grapple";
        QTest::newRow("Stealth in forests") << "stealth" << "+14 in forests" << "+9 in forests";
        QTest::newRow("Perception, then senses") << "perception" << "+22 to find traps; darkvision 60 feet"
                                                 << "+17 to find traps; darkvision 60 feet";
        QTest::newRow("save vs. mental") << "will" << "+17 vs. mental" << "+12 vs. mental";
        QTest::newRow("status bonus") << "fortitude" << "+2 status to all saves vs. magic"
                                      << "+2 status to all saves vs. magic";
        QTest::newRow("circumstance bonus") << "reflex" << "+1 circumstance bonus vs. traps"
                                            << "+1 circumstance bonus vs. traps";
        QTest::newRow("item penalty") << "acrobatics" << "-2 item penalty in armor" << "-2 item penalty in armor";
        QTest::newRow("a duration") << "athletics" << "+17 to Grapple (1 round)" << "+12 to Grapple (1 round)";
        QTest::newRow("a DC") << "stealth" << "DC 22 (expert) to notice" << "DC 17 (expert) to notice";
        QTest::newRow("a DC in parentheses") << "deception" << "(DC 20 to lie)" << "(DC 15 to lie)";
        QTest::newRow("0: no check") << "stealth" << "(0 to notice the mirror)" << "(0 to notice the mirror)";
        QTest::newRow("DC 0: no check") << "stealth" << "DC 0 to spot it" << "DC 0 to spot it";
        QTest::newRow("a number later on") << "diplomacy" << "to Request, 2 allies" << "to Request, 2 allies";
    }

    void statNotes()
    {
        QFETCH(QString, key);
        QFETCH(QString, note);
        QFETCH(QString, expected);
        Monster m;
        m.name = QStringLiteral("test creature");
        m.level = Value(5);
        m.stat(key).value = Value(15);
        m.stat(key).note = note;
        QCOMPARE(statblockContent(m, builtIns(), true).monster.stat(key).note, expected);
    }

    // The save note holds bonuses: only its DCs are lowered.
    void saveNote()
    {
        Monster m;
        m.name = QStringLiteral("test creature");
        m.level = Value(5);
        m.savenote = QStringLiteral("+1 status to all saves vs. magic; 25 vs. poison (DC 20 to resist)");
        QCOMPARE(statblockContent(m, builtIns(), true).monster.savenote,
                 QStringLiteral("+1 status to all saves vs. magic; 25 vs. poison (DC 15 to resist)"));
    }

    // The level taken off travels with the content (not saved on the
    // creature): the hints the statblock shows, references to statistics
    // left empty, Recall Knowledge and an extra spell list's empty DC.
    void withoutLevelAmount()
    {
        Monster m;
        m.name = QStringLiteral("test creature");
        m.level = Value(5);
        m.info = QStringLiteral("[athletics] [perception]");
        m.morespells = {SpellList()};
        const int perception = *statHint(m, QStringLiteral("perception")).value;
        const int athletics = *statHint(m, QStringLiteral("athletics")).value;
        const int spellDc = *hint(Table::SpellDc, 5, m.morespells[0].spelldc.benchmark).value;

        const StatblockContent full = statblockContent(m, builtIns(), false);
        QCOMPARE(full.withoutLevel, 0);
        const StatblockContent lowered = statblockContent(m, builtIns(), true);
        QCOMPARE(lowered.withoutLevel, 5);
        QCOMPARE(lowered.monster.info, QStringLiteral("+%1 +%2").arg(athletics - 5).arg(perception - 5));

        const QString scribe = toScribe(m, builtIns(), true);
        QVERIFY2(scribe.contains(QStringLiteral("**Perception** +%1").arg(perception - 5)), qPrintable(scribe));
        QVERIFY2(scribe.contains(QStringLiteral("DC %1").arg(spellDc - 5)), qPrintable(scribe));
        const QString recall = QStringLiteral("**Recall Knowledge** DC %1").arg(levelDc(5) - 5);
        Monster withRecall = m;
        withRecall.recallKnowledge = QStringLiteral("above");
        const QString withRecallText = toScribe(withRecall, builtIns(), true);
        QVERIFY2(withRecallText.contains(recall), qPrintable(withRecallText));
    }
};

QTEST_GUILESS_MAIN(StatblockContentTests)
#include "StatblockContentTests.moc"
