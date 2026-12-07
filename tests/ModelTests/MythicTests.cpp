// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

// What the rest of the app asks about Mythic: which entry made a generated
// ability, Mythic Power leading its section, the mythic trait in the trait
// row, and a homebrew file's "dialog".

#include "Model/Adjustments.h"
#include "Model/Catalogue.h"
#include "Model/Monster.h"
#include "Model/ScribeExport.h"

#include <QCoreApplication>
#include <QJsonObject>
#include <QtTest>

using namespace monster;

namespace
{
    // A level 9 "ogre boss" (giant, humanoid) with an offensive ability
    // whose name sorts before Mythic Power.
    Monster ogreBoss()
    {
        Monster m;
        m.name = QStringLiteral("ogre boss");
        m.level = Value(9);
        m.type = QStringLiteral("Humanoid");
        m.traits = QStringLiteral("giant");
        Special aardvark;
        aardvark.name = QStringLiteral("Aardvark Smash");
        aardvark.type = QStringLiteral("offense");
        aardvark.actions = QStringLiteral("two");
        aardvark.description = QStringLiteral("It smashes.");
        m.specials = {aardvark};
        return m;
    }

    const Catalogue &builtIns()
    {
        static const Catalogue catalogue = builtInCatalogue();
        return catalogue;
    }

    QString withMythic(Monster m)
    {
        setAppliedModifiers(m, {}, builtIns());
        addAppliedModifier(m, QStringLiteral("mythic"), builtIns(), QJsonObject());
        return toScribe(m, builtIns());
    }

    QString traitRow(const QString &scribe)
    {
        for (const QString &line : scribe.split(QLatin1Char('\n')))
        {
            if (line.startsWith(QLatin1Char(';')))
            {
                return line;
            }
        }
        return {};
    }
} // namespace

class MythicTests : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("PF2eMonsterBuilderTest"));
        QCoreApplication::setApplicationName(QStringLiteral("pf2monster-test"));
    }

    // Which entry made an ability, from its generated key.
    void generatedSourceOf()
    {
        QCOMPARE(generatedSource(QStringLiteral("mythic-power"), builtIns()), QStringLiteral("Mythic"));
        QCOMPARE(generatedSource(QStringLiteral("vampire:drink-blood"), builtIns()), QStringLiteral("Vampire"));
    }

    // Mythic Power first among the offensive abilities, before ones whose
    // names sort earlier.
    void mythicPowerFirst()
    {
        const QString scribe = withMythic(ogreBoss());
        const qsizetype power = scribe.indexOf(QStringLiteral("**Mythic Power**"));
        const qsizetype aardvark = scribe.indexOf(QStringLiteral("**Aardvark Smash**"));
        QVERIFY2(power >= 0 && aardvark >= 0, qPrintable(scribe));
        QVERIFY2(power < aardvark, qPrintable(scribe));
    }

    // The trait row: Mythic's trait capitalized and sorted with the rest.
    void traitRowWithMythic()
    {
        QCOMPARE(traitRow(withMythic(ogreBoss())), QStringLiteral(";Medium,giant,Humanoid,Mythic"));
    }

    // A typed "mythic" (no Mythic applied): sorted the same way, kept as
    // typed like any typed trait (until 2026-12-06 it was capitalized as
    // if Mythic had added it; the badge shows "MYTHIC" either way).
    void typedMythicTrait()
    {
        Monster m = ogreBoss();
        m.traits = QStringLiteral("giant, mythic");
        QCOMPARE(traitRow(toScribe(m, builtIns())), QStringLiteral(";Medium,giant,Humanoid,mythic"));
    }
};

QTEST_GUILESS_MAIN(MythicTests)
#include "MythicTests.moc"
