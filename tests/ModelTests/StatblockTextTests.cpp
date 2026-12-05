// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

// Text placeholders ({level}, {=hp / 10}, {opt:energy}, ...) and references
// ([ac], %): how they are worked out, the problems check, and which
// statblock fields get them. The expected numbers come from the Benchmarks
// tables, which these tests don't cover.

#include "Model/Adjustments.h"
#include "Model/Benchmarks.h"
#include "Model/Catalogue.h"
#include "Model/Monster.h"
#include "Model/ScribeExport.h"
#include "Model/StatblockText.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

using namespace monster;

namespace
{
    constexpr int kLevel = 5;

    // A level 5 creature with known numbers: 80 HP, Will +12, AC 22, a claw
    // (+15, 2d8+9 slashing) and jaws (+13, 1d10+7 piercing), the arcane
    // trait.
    Monster testCreature()
    {
        Monster m;
        m.name = QStringLiteral("Goblin Warrior");
        m.level = Value(kLevel);
        m.traits = QStringLiteral("goblin, arcane");
        m.stat(QStringLiteral("hp")).value = Value(80);
        m.stat(QStringLiteral("will")).value = Value(12);
        m.stat(QStringLiteral("ac")).value = Value(22);
        Strike claw;
        claw.type = QStringLiteral("Melee");
        claw.name = QStringLiteral("claw");
        claw.attack = Value(15);
        claw.damage = QStringLiteral("2d8+9 slashing");
        Strike jaws;
        jaws.type = QStringLiteral("Melee");
        jaws.name = QStringLiteral("jaws");
        jaws.attack = Value(13);
        jaws.damage = QStringLiteral("1d10+7 piercing");
        m.strikes = {claw, jaws};
        return m;
    }

    QString spellDc(const QString &benchmark)
    {
        return QString::number(*hint(Table::SpellDc, kLevel, benchmark).value);
    }

    QString expand(const QString &text, const Monster &m = testCreature())
    {
        return expandPlaceholders(m, text, QStringLiteral("goblin warrior"));
    }

    // The built-in adjustments and templates (read once).
    const Catalogue &builtIns()
    {
        static const Catalogue catalogue = builtInCatalogue();
        return catalogue;
    }

    // The built-in ones plus an adjustment written as homebrew JSON.
    Catalogue builtInsWith(const QJsonObject &adjustment)
    {
        Modifier draft = modifierFromJson(adjustment, builtIns().domains());
        draft.id = kPreviewModifierId;
        return builtIns().withDraft(std::move(draft));
    }

    // `m` with that adjustment applied (the only one), with these choices.
    Monster withAdjustment(Monster m, const Catalogue &catalogue, const QJsonObject &options)
    {
        setAppliedModifiers(m, {}, catalogue);
        addAppliedModifier(m, kPreviewModifierId, catalogue, options);
        syncGeneratedSpecials(m, catalogue);
        return m;
    }

    QJsonObject energyAdjustment()
    {
        return QJsonDocument::fromJson(R"({
            "format": 1, "kind": "adjustment", "id": "test-energy", "name": "Energised",
            "dialog": "options",
            "changes": {
                "immunities": ["{opt:energy}"],
                "strikeDamageAdd": {"melee": "plus {steps|1d6|5=2d6} {opt:energy}"}
            },
            "choices": [
                {"key": "energy", "type": "choice", "label": "Energy", "default": "fire",
                 "items": [{"key": "fire", "label": "Fire"}, {"key": "cold", "label": "Cold"}]}
            ],
            "abilities": [
                {"key": "burst", "name": "{opt:energy|cap} Burst", "type": "offense", "actions": "two",
                 "description": "{Name} releases {opt:energy|lower} energy: {=level}d6 damage, DC {spelldc:high}."}
            ]
        })")
            .object();
    }
} // namespace

class StatblockTextTests : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        // Never the user's settings (ctest also points XDG_CONFIG_HOME at
        // a scratch folder).
        QCoreApplication::setOrganizationName(QStringLiteral("PF2eMonsterBuilderTest"));
        QCoreApplication::setApplicationName(QStringLiteral("pf2monster-test"));
    }

    // ---- Filling in a creature's own text ----

    void fillsInPlaceholders_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("expected");

        QTest::newRow("name") << "{name} attacks" << "the goblin warrior attacks";
        QTest::newRow("Name") << "{Name} attacks" << "The goblin warrior attacks";
        QTest::newRow("level") << "level {level}" << "level 5";
        QTest::newRow("halfHp") << "{halfHp} HP" << "40 HP";
        QTest::newRow("formula") << "{=level / 2}" << "2";
        QTest::newRow("formula rounds down") << "{=(level + 1) / 4}" << "1";
        QTest::newRow("formula min max") << "{=max(1, level - 10)} and {=min(3, level)}" << "1 and 3";
        QTest::newRow("formula statistic") << "{=hp / 10}" << "8";
        QTest::newRow("formula save") << "{=will + 1}" << "13";
        QTest::newRow("dc") << "DC {dc:hard}" << QStringLiteral("DC %1").arg(levelDc(kLevel, QStringLiteral("hard")));
        QTest::newRow("spelldc") << "{spelldc:high}" << spellDc(QStringLiteral("high"));
        QTest::newRow("skill") << "{skill:high}"
                               << QStringLiteral("+%1").arg(*hint(Table::Skill, kLevel, QStringLiteral("high")).value);
        QTest::newRow("spellattack")
            << "{spellattack:moderate}"
            << QStringLiteral("+%1").arg(*hint(Table::SpellAttack, kLevel, QStringLiteral("moderate")).value);
        QTest::newRow("area") << "{area:limited}"
                              << hint(Table::AreaDamage, kLevel, QStringLiteral("limited")).text.section(QLatin1Char(' '), 0, 0);
        QTest::newRow("statdc") << "DC {statdc:will}" << "DC 22";
        QTest::newRow("strikeattack best") << "{strikeattack:best}" << "+15";
        QTest::newRow("strikeattack named") << "{strikeattack:jaws}" << "+13";
        QTest::newRow("strikedice") << "{strikedice:claw}" << "2d8+9";
        QTest::newRow("strikedice best") << "{strikedice:best}" << "2d8+9";
        QTest::newRow("owndc falls back to table") << "{owndc:moderate}" << spellDc(QStringLiteral("moderate"));
        QTest::newRow("abilitydc falls back to high") << "{abilitydc}" << spellDc(QStringLiteral("high"));
        QTest::newRow("steps") << "{steps|1d6|5=2d6|15=3d6}" << "2d6";
        QTest::newRow("steps below first") << "{steps|1d6|7=2d6}" << "1d6";
        QTest::newRow("tradition from trait") << "{tradition}" << "arcane";
        QTest::newRow("several") << "{Name} hits for {=level * 2}." << "The goblin warrior hits for 10.";
        QTest::newRow("no placeholders") << "plain text, 50% off" << "plain text, 50% off";
        QTest::newRow("unknown kept") << "{foo} stays" << "{foo} stays";
        QTest::newRow("opt kept outside adjustments") << "{opt:energy}" << "{opt:energy}";
        QTest::newRow("bad formula kept") << "{=(level}" << "{=(level}";
        QTest::newRow("unknown statistic kept") << "{=nothing + 1}" << "{=nothing + 1}";
        QTest::newRow("lone brace kept") << "a } b {" << "a } b {";
    }

    void fillsInPlaceholders()
    {
        QFETCH(QString, text);
        QFETCH(QString, expected);
        QCOMPARE(expand(text), expected);
    }

    void properNameIsNotLowered()
    {
        QCOMPARE(expandPlaceholders(testCreature(), QStringLiteral("{name} and {Name}"), QStringLiteral("Sziskazha")),
                 QStringLiteral("Sziskazha and Sziskazha"));
    }

    void abilityDcUsesItsOtherAbilities()
    {
        Monster m = testCreature();
        Special breath;
        breath.name = QStringLiteral("Breath Weapon");
        breath.description = QStringLiteral("5d6 fire damage (DC 27 basic Reflex save); DC 30 flat check is ignored");
        m.specials.push_back(breath);
        QCOMPARE(expand(QStringLiteral("{abilitydc} {owndc:moderate}"), m), QStringLiteral("27 27"));
    }

    // ---- The problems check ----

    void findsProblems_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("problem"); // part of the one problem expected; empty: none

        QTest::newRow("fine") << "{Name} deals {=level}d6, DC {spelldc:high}, {strikeattack:claw}" << QString();
        QTest::newRow("tradition is fine") << "{tradition}" << QString();
        QTest::newRow("parentheses") << "{=(level}" << "the parentheses don't match";
        QTest::newRow("bad formula") << "{=nothing + 1}" << "can't be worked out";
        QTest::newRow("dc difficulty") << "{dc:wild}" << "isn't a DC difficulty";
        QTest::newRow("benchmark") << "{spelldc:mega}" << "isn't a benchmark for that table";
        QTest::newRow("skill benchmark") << "{skill:mega}" << "isn't a benchmark for that table";
        QTest::newRow("area column") << "{area:wide}" << "isn't an area damage column";
        QTest::newRow("missing =") << "{level / 2}" << "it may be missing an \"=\"";
        QTest::newRow("formula-like") << "{foo + 1}" << "needs an \"=\" at the start";
        QTest::newRow("unknown") << "{foo}" << "isn't a placeholder the app knows, so it shows as typed";
        QTest::newRow("opt") << "{opt:energy}" << "only works in an adjustment's text";
        QTest::newRow("no such strike") << "{strikeattack:bite}" << "it has no Strike called \"bite\"";
        QTest::newRow("no statistic") << "{statdc:nothing}" << "it has no number for \"nothing\"";
        QTest::newRow("steps") << "{steps|1d6|two=2d6}" << "should be a level";
        QTest::newRow("lone brace") << "a } b" << "without its partner";
        QTest::newRow("same twice") << "{foo} and {foo}" << "isn't a placeholder the app knows";
    }

    void findsProblems()
    {
        QFETCH(QString, text);
        QFETCH(QString, problem);
        const QStringList problems = placeholderProblems(testCreature(), text);
        if (problem.isEmpty())
        {
            QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QLatin1Char('\n'))));
        }
        else
        {
            QCOMPARE(problems.size(), 1);
            QVERIFY2(problems.first().contains(problem), qPrintable(problems.first()));
        }
    }

    void noMeleeStrikeIsAProblem()
    {
        Monster m = testCreature();
        m.strikes.clear();
        const QStringList problems = placeholderProblems(m, QStringLiteral("{strikedice:best}"));
        QCOMPARE(problems.size(), 1);
        QVERIFY(problems.first().contains(QStringLiteral("no melee Strike")));
    }

    // Each placeholder the check accepts is filled in, and each it flags as
    // unknown or broken stays as typed.
    void checkAgreesWithFillIn_data()
    {
        QTest::addColumn<QString>("text");
        for (const char *text : {"{name}", "{Name}", "{level}", "{halfHp}", "{abilitydc}", "{=level + 1}",
                                 "{dc:standard}", "{spelldc:moderate}", "{owndc:high}", "{skill:low}",
                                 "{spellattack:high}", "{area:unlimited}", "{statdc:will}", "{strikeattack:best}",
                                 "{strikedice:jaws}", "{steps|a|3=b}", "{foo}", "{level / 2}", "{=(level}",
                                 "{=nothing}", "{foo + 1}"})
        {
            QTest::newRow(text) << QString::fromLatin1(text);
        }
    }

    void checkAgreesWithFillIn()
    {
        QFETCH(QString, text);
        const bool keptAsTyped = expand(text) == text;
        const bool flagged = !placeholderProblems(testCreature(), text).isEmpty();
        QCOMPARE(flagged, keptAsTyped);
    }

    // ---- References ----

    void fillsInReferences_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("expected");

        QTest::newRow("ac") << "AC [ac]" << "AC 22";
        QTest::newRow("save with sign") << "Will [will]" << "Will +12";
        // An empty statistic gives its benchmark's value, as the statblock
        // shows it.
        QTest::newRow("website short name and empty statistic")
            << "[Will] and [ref]"
            << QStringLiteral("+12 and +%1").arg(*hint(Table::Save, kLevel, QStringLiteral("moderate")).value);
        QTest::newRow("name") << "% bites" << "Goblin Warrior bites";
        QTest::newRow("escaped percent") << "50\\% off" << "50% off";
        QTest::newRow("escaped bracket") << "\\[ac]" << "\\[ac]";
        QTest::newRow("markdown link") << "[ac](page)" << "[ac](page)";
        QTest::newRow("unknown") << "[nothing]" << "[nothing]";
    }

    void fillsInReferences()
    {
        QFETCH(QString, text);
        QFETCH(QString, expected);
        QCOMPARE(expandReferences(testCreature(), text), expected);
    }

    // ---- The statblock: which fields get them ----

    void statblockFillsInItsTextFields()
    {
        Monster m = testCreature();
        m.description = QStringLiteral("Description at level {level}, AC [ac].");
        m.items = QStringLiteral("+{=level / 5} weapon");
        m.languages = QStringLiteral("Common; telepathy {=level * 10} feet");
        Special special;
        special.name = QStringLiteral("Fury");
        special.description = QStringLiteral("{Name} deals {=level}d6 (DC {statdc:will}).");
        m.specials.push_back(special);
        m.strikes[0].name = QStringLiteral("claw {=level}");

        const QString text = toScribe(m, builtIns());
        QVERIFY2(text.contains(QStringLiteral("Description at level 5, AC 22.")), qPrintable(text));
        QVERIFY2(text.contains(QStringLiteral("+1 weapon")), qPrintable(text));
        QVERIFY2(text.contains(QStringLiteral("telepathy 50 feet")), qPrintable(text));
        // A capitalised name is a proper name: "Goblin Warrior deals", not
        // "the goblin warrior".
        QVERIFY2(text.contains(QStringLiteral("Goblin Warrior deals 5d6 (DC 22).")), qPrintable(text));
        QVERIFY2(text.contains(QStringLiteral("claw 5")), qPrintable(text));
    }

    // The fix of 2026-12-05: regeneration, hardness and thresholds (and the
    // other prose fields) showed their placeholders as typed.
    void statblockFillsInEveryTextField()
    {
        Monster m = testCreature();
        m.traits = QStringLiteral("goblin, troop");
        m.regeneration = QStringLiteral("{=level * 2} (deactivated by fire)");
        m.hardness = QStringLiteral("{=level + 1}");
        m.thresholds = QStringLiteral("{halfHp} (2 segments)");
        m.speed = QStringLiteral("25 feet, climb {=level * 5} feet");
        m.savenote = QStringLiteral("+{=level / 5} status to all saves vs. magic");
        m.info = QStringLiteral("Info at level {level}.");
        m.stat(QStringLiteral("will")).note = QStringLiteral("+{=level - 3} vs. fear");
        m.stat(QStringLiteral("resistance")).value = Value(QStringLiteral("fire {=level}"));
        m.strikes[0].damage = QStringLiteral("2d8+9 slashing plus {=level}d4 fire");
        m.strikes[0].traits = QStringLiteral("reach {=level * 2} feet");
        Special special;
        special.name = QStringLiteral("Fury {level}");
        special.traits = QStringLiteral("{tradition}");
        special.description = QStringLiteral("Rages.");
        m.specials.push_back(special);
        HpPart head;
        head.name = QStringLiteral("head {level}");
        head.hp = QStringLiteral("{=hp / 4}");
        head.note = QStringLiteral("regrows in {=level} rounds");
        m.hpParts.push_back(head);
        m.spells[1] = QStringLiteral("magic missile ({=level} missiles)");
        m.ritualtype = QStringLiteral("arcane"); // rituals show only with a tradition
        m.rituals = QStringLiteral("rite of {level}");

        const QString text = toScribe(m, builtIns());
        for (const char *expected : {"regeneration 10 (deactivated by fire)", "**Hardness** 6", "40 (2 segments)",
                                     "climb 25 feet", "+1 status to all saves vs. magic", "Info at level 5.",
                                     "+2 vs. fear", "fire 5", "plus 5d4 fire", "reach 10 feet", "Fury 5",
                                     "head 5", "20", "regrows in 5 rounds", "(5 missiles)", "rite of 5"})
        {
            QVERIFY2(text.contains(QString::fromUtf8(expected)),
                     qPrintable(QStringLiteral("missing \"%1\" in:\n%2").arg(QString::fromUtf8(expected), text)));
        }
        QVERIFY2(!text.contains(QLatin1Char('{')), qPrintable(text));
    }

    // Labels and the numbers Proficiency without Level changes keep what
    // was typed.
    void statblockLeavesNamesAndNumbersAlone()
    {
        Monster m = testCreature();
        m.name = QStringLiteral("Goblin {level}");
        m.stat(QStringLiteral("ac")).value = Value(QStringLiteral("{=level + 17}"));
        const QString text = toScribe(m, builtIns());
        QVERIFY2(text.contains(QStringLiteral("Goblin {level}")), qPrintable(text));
        QVERIFY2(text.contains(QStringLiteral("{=level + 17}")), qPrintable(text));
    }

    void hazardFillsInItsNewTextFields()
    {
        Monster m = Monster::newHazard();
        m.name = QStringLiteral("Spike Trap");
        m.level = Value(kLevel);
        m.hazard.complex = true;
        m.hazard.routineTraits = QStringLiteral("{tradition}, trap");
        m.hazard.routine = QStringLiteral("It attacks {=level} times.");
        m.stat(QStringLiteral("stealth")).note = QStringLiteral("(expert) to notice from {=level * 10} feet");
        const QString text = toScribe(m, builtIns());
        QVERIFY2(text.contains(QStringLiteral("It attacks 5 times.")), qPrintable(text));
        QVERIFY2(text.contains(QStringLiteral("to notice from 50 feet")), qPrintable(text));
        QVERIFY2(!text.contains(QLatin1Char('{')), qPrintable(text));
    }

    void hazardFillsInItsTextFields()
    {
        Monster m = Monster::newHazard();
        m.name = QStringLiteral("Spike Trap");
        m.level = Value(kLevel);
        m.hazard.disable = QStringLiteral("DC {dc:hard} Thievery");
        m.hazard.reset = QStringLiteral("Resets after {=level} minutes.");
        const QString text = toScribe(m, builtIns());
        QVERIFY2(text.contains(QStringLiteral("DC %1 Thievery").arg(levelDc(kLevel, QStringLiteral("hard")))),
                 qPrintable(text));
        QVERIFY2(text.contains(QStringLiteral("Resets after 5 minutes.")), qPrintable(text));
    }

    // Placeholders see the level; references the numbers the statblock
    // shows, after Proficiency without Level takes it off.
    void placeholdersBeforeReferencesWithoutLevel()
    {
        Monster m = testCreature();
        m.description = QStringLiteral("{level}; AC [ac]");
        const QString text = toScribe(m, builtIns(), true);
        QVERIFY2(text.contains(QStringLiteral("5; AC 17")), qPrintable(text));
    }

    // ---- Adjustments and templates ----

    void adjustmentFillsInChoicesAndPlaceholders()
    {
        const Catalogue catalogue = builtInsWith(energyAdjustment());
        const Monster m = withAdjustment(testCreature(), catalogue,
                                         QJsonObject{{QStringLiteral("energy"), QStringLiteral("cold")}});
        const QString text = toScribe(m, catalogue);
        QVERIFY2(text.contains(QStringLiteral("Cold Burst")), qPrintable(text));
        QVERIFY2(text.contains(QStringLiteral("Goblin Warrior releases cold energy: 5d6 damage, DC %1.")
                                   .arg(spellDc(QStringLiteral("high")))),
                 qPrintable(text));
        // Short texts take {opt:...} in lower case.
        QVERIFY2(text.contains(QStringLiteral("**Immunities** cold")), qPrintable(text));
        QVERIFY2(text.contains(QStringLiteral("2d8+9 slashing plus 2d6 cold")), qPrintable(text));
    }
};

QTEST_GUILESS_MAIN(StatblockTextTests)
#include "StatblockTextTests.moc"
