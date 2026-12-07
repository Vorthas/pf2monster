// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

// The number a statistic stands for, wherever it's used: the statblock
// (toScribe), formulas and placeholders ({=...}, {statdc:...}, {halfHp}),
// references ([ac]), Mythic (which saves and skills come first, {halfHp}),
// the values adjustments add to, and a hazard's default Broken Threshold.
// One table per question, so a change to the rule shows as a changed row.
// The expected hint numbers come from statHint(), which these tests don't
// cover.

#include "Model/Adjustments.h"
#include "Model/Benchmarks.h"
#include "Model/Catalogue.h"
#include "Model/Monster.h"
#include "Model/Mythic.h"
#include "Model/ScribeExport.h"
#include "Model/StatblockText.h"

#include <QCoreApplication>
#include <QJsonObject>
#include <QtTest>

using namespace monster;

namespace
{
    constexpr int kLevel = 5;

    // A level 5 creature: Will +20 and Reflex +5 typed, Fortitude,
    // Perception, AC, HP and the skills empty.
    Monster creature()
    {
        Monster m;
        m.name = QStringLiteral("Test Creature");
        m.level = Value(kLevel);
        m.stat(QStringLiteral("will")).value = Value(20);
        m.stat(QStringLiteral("reflex")).value = Value(5);
        return m;
    }

    // A level 3 simple hazard (AC, Fortitude, Reflex and HP shown; no
    // Will), everything empty.
    Monster hazard()
    {
        Monster m = Monster::newHazard();
        m.name = QStringLiteral("Test Trap");
        m.level = Value(3);
        return m;
    }

    int hintOf(const Monster &m, const char *key)
    {
        const Hint h = statHint(m, QString::fromLatin1(key));
        return h.valid && h.value ? *h.value : -999;
    }

    QString expand(const Monster &m, const QString &text)
    {
        return expandPlaceholders(m, text, QStringLiteral("test creature"));
    }

    const Catalogue &builtIns()
    {
        static const Catalogue catalogue = builtInCatalogue();
        return catalogue;
    }

    Monster withApplied(Monster m, const QString &id, const QJsonObject &options = {})
    {
        setAppliedModifiers(m, {}, builtIns());
        addAppliedModifier(m, id, builtIns(), options);
        return adjusted(m, builtIns());
    }

    QString line(const QString &scribe, const QString &start)
    {
        for (const QString &l : scribe.split(QLatin1Char('\n')))
        {
            if (l.trimmed().startsWith(start))
            {
                return l.trimmed();
            }
        }
        return {};
    }
} // namespace

class ShownStatTests : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("PF2eMonsterBuilderTest"));
        QCoreApplication::setApplicationName(QStringLiteral("pf2monster-test"));
    }

    // What the statblock prints.
    void statblock()
    {
        Monster m = creature();
        const QString plain = toScribe(m, builtIns());
        // Empty core statistics show their hint.
        QCOMPARE(line(plain, QStringLiteral("**Perception**")),
                 QStringLiteral("**Perception** +%1").arg(hintOf(m, "perception")));
        QVERIFY(line(plain, QStringLiteral("**AC**")).startsWith(QStringLiteral("**AC** %1;").arg(hintOf(m, "ac"))));
        QCOMPARE(line(plain, QStringLiteral("**HP**")), QStringLiteral("**HP** %1").arg(hintOf(m, "hp")));
        // Empty skills are untrained: no Skills line.
        QCOMPARE(line(plain, QStringLiteral("**Skills**")), QString());
        // No spells: no spell line.
        QVERIFY(!plain.contains(QStringLiteral("Spells**")));

        // Spells: an empty DC and attack show their hints.
        m.spells[0] = QStringLiteral("light");
        const QString withSpells = toScribe(m, builtIns());
        QVERIFY2(withSpells.contains(QStringLiteral("DC %1, attack +%2")
                                         .arg(hintOf(m, "spelldc"))
                                         .arg(hintOf(m, "spellattack"))),
                 qPrintable(withSpells));

        // Text with a number in it is shown as typed.
        m.stat(QStringLiteral("hp")).value = Value(QStringLiteral("50 (head)"));
        QCOMPARE(line(toScribe(m, builtIns()), QStringLiteral("**HP**")), QStringLiteral("**HP** 50 (head)"));
    }

    // Formulas and placeholders: an empty statistic uses its hint, even
    // one the statblock doesn't show (the user, 2026-12-06).
    void formulas_data()
    {
        QTest::addColumn<QString>("hp");
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("expected");

        const Monster m = creature();
        const QString n = QString::number(hintOf(m, "perception"));
        QTest::newRow("empty core stat") << QString() << "{=perception}" << n;
        QTest::newRow("typed") << QString() << "{=will - 2}" << "18";
        QTest::newRow("empty skill: its hint")
            << QString() << "{=athletics}" << QString::number(hintOf(m, "athletics"));
        QTest::newRow("statdc of an empty skill")
            << QString() << "{statdc:athletics}" << QString::number(10 + hintOf(m, "athletics"));
        QTest::newRow("spell DC without spells: its hint")
            << QString() << "{=spelldc}" << QString::number(hintOf(m, "spelldc"));
        QTest::newRow("halfHp of the hint") << QString() << "{halfHp}" << QString::number(hintOf(m, "hp") / 2);
        QTest::newRow("hp '50 (head)'") << "50 (head)" << "{=hp / 2}" << "25";
        QTest::newRow("halfHp '50 (head)'") << "50 (head)" << "{halfHp}" << "25";
        QTest::newRow("halfHp '50, head'") << "50, head" << "{halfHp}" << "25";
        QTest::newRow("halfHp 'about 50'") << "about 50" << "{halfHp}" << "25";
    }

    void formulas()
    {
        QFETCH(QString, hp);
        QFETCH(QString, text);
        QFETCH(QString, expected);
        Monster m = creature();
        if (!hp.isEmpty())
        {
            m.stat(QStringLiteral("hp")).value = Value(hp);
        }
        QCOMPARE(expand(m, text), expected);
    }

    // References: as typed, else the hint (with its sign for bonuses).
    void references()
    {
        Monster m = creature();
        QCOMPARE(expandReferences(m, QStringLiteral("[will]")), QStringLiteral("+20"));
        QCOMPARE(expandReferences(m, QStringLiteral("[perception]")),
                 QStringLiteral("+%1").arg(hintOf(m, "perception")));
        QCOMPARE(expandReferences(m, QStringLiteral("[athletics]")),
                 QStringLiteral("+%1").arg(hintOf(m, "athletics")));
        QCOMPARE(expandReferences(m, QStringLiteral("[dc]")), QString::number(hintOf(m, "spelldc")));
        m.stat(QStringLiteral("hp")).value = Value(QStringLiteral("50 (head)"));
        QCOMPARE(expandReferences(m, QStringLiteral("[hp]")), QStringLiteral("50 (head)"));
    }

    // A hazard: formulas use the hint of a defense it doesn't show.
    void hazardFormulas()
    {
        const Monster h = hazard();
        QCOMPARE(expand(h, QStringLiteral("{=ac}")), QString::number(hintOf(h, "ac")));
        QCOMPARE(expand(h, QStringLiteral("{=will}")), QString::number(hintOf(h, "will")));
    }

    // A hazard's empty Broken Threshold: half its HP.
    void hazardBrokenThreshold_data()
    {
        QTest::addColumn<QString>("hp");
        QTest::addColumn<QString>("expected");
        QTest::newRow("typed") << "40" << "**HP** 40 (BT 20)";
        QTest::newRow("odd") << "41" << "**HP** 41 (BT 20)";
        QTest::newRow("with a note") << "40 (panel)" << "**HP** 40 (panel) (BT 20)";
    }

    void hazardBrokenThreshold()
    {
        QFETCH(QString, hp);
        QFETCH(QString, expected);
        Monster h = hazard();
        h.stat(QStringLiteral("hp")).value = Value(hp);
        const QString scribe = toScribe(h, builtIns());
        QVERIFY2(scribe.contains(expected), qPrintable(scribe));
    }

    void hazardBrokenThresholdFromHint()
    {
        const Monster h = hazard();
        const int hp = hintOf(h, "hp");
        const QString scribe = toScribe(h, builtIns());
        QVERIFY2(scribe.contains(QStringLiteral("**HP** %1 (BT %2)").arg(hp).arg(hp / 2)), qPrintable(scribe));
    }

    // Mythic: saves and skills by the number the statblock shows (an
    // empty save its hint, an empty skill untrained, after any typed one).
    void mythicOrder()
    {
        Monster m = creature();
        const int fortitude = hintOf(m, "fortitude");
        QVERIFY(fortitude > 5 && fortitude < 20);
        const std::vector<MythicSlot> mythic = mythicSlots(m, kLevel, QJsonObject());
        QVERIFY(!mythic.empty());
        const QStringList expected{QStringLiteral("resilience:will"), QStringLiteral("resilience:fortitude"),
                                   QStringLiteral("resilience:reflex")};
        QCOMPARE(mythic.front().choices.mid(0, 3), expected);

        m.stat(QStringLiteral("stealth")).value = Value(1);
        const QStringList skills = mythicSkills(m, kLevel, QJsonObject());
        QVERIFY2(skills.contains(QStringLiteral("stealth")), qPrintable(skills.join(QLatin1Char(','))));
    }

    // Mythic Ferocity's short text (the brute template): half the HP.
    void mythicHalfHp_data()
    {
        QTest::addColumn<QString>("hp");
        QTest::addColumn<QString>("expected");
        QTest::newRow("typed") << "80" << "40 HP";
        QTest::newRow("'50 (head)'") << "50 (head)" << "25 HP";
        QTest::newRow("'50, head'") << "50, head" << "25 HP";
    }

    void mythicHalfHp()
    {
        QFETCH(QString, hp);
        QFETCH(QString, expected);
        Monster m = creature();
        m.stat(QStringLiteral("hp")).value = Value(hp);
        const Monster a = withApplied(m, QStringLiteral("mythic"), {{QStringLiteral("template"), QStringLiteral("brute")}});
        QString ferocity;
        for (const Special &s : a.specials)
        {
            if (s.name == QLatin1String("Mythic Ferocity"))
            {
                ferocity = s.description;
            }
        }
        QVERIFY2(!ferocity.isEmpty(), "no Mythic Ferocity");
        QVERIFY2(ferocity.endsWith(expected), qPrintable(ferocity));
    }

    // Adjustments add to the number the statblock shows: an empty core
    // statistic's hint; an empty skill stays untrained; an empty spell DC
    // only while it has spells.
    void adjustmentsAddToShown()
    {
        Monster m = creature();
        const int perception = hintOf(m, "perception");
        Monster elite = withApplied(m, QStringLiteral("elite"));
        QCOMPARE(elite.stat(QStringLiteral("perception")).value.number(), std::optional<int>(perception + 2));
        QVERIFY(elite.stat(QStringLiteral("athletics")).value.isEmpty());
        QVERIFY(elite.stat(QStringLiteral("spelldc")).value.isEmpty());

        m.spells[0] = QStringLiteral("light");
        const int dc = hintOf(m, "spelldc");
        Monster eliteCaster = withApplied(m, QStringLiteral("elite"));
        QCOMPARE(eliteCaster.stat(QStringLiteral("spelldc")).value.number(), std::optional<int>(dc + 2));
    }
};

QTEST_GUILESS_MAIN(ShownStatTests)
#include "ShownStatTests.moc"
