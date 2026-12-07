// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

// The Spoken name ({name}, {Name}) in what adjustments and templates add:
// their abilities' names, traits and descriptions, their Strikes' damage,
// Mythic's abilities (with "Called" and the name prefix), and a made
// Strike's written-out damage.

#include "Model/Adjustments.h"
#include "Model/Catalogue.h"
#include "Model/Monster.h"
#include "Model/StatblockText.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

using namespace monster;

namespace
{
    // A level 9 "ogre boss" (a common name: "the ogre boss" in text),
    // Strength +6, with a fist.
    Monster ogreBoss()
    {
        Monster m;
        m.name = QStringLiteral("ogre boss");
        m.level = Value(9);
        m.traits = QStringLiteral("giant, humanoid");
        m.stat(QStringLiteral("strength")).value = Value(6);
        Strike fist;
        fist.type = QStringLiteral("Melee");
        fist.name = QStringLiteral("fist");
        fist.attack = Value(20);
        fist.damage = QStringLiteral("2d8+10 bludgeoning");
        m.strikes = {fist};
        return m;
    }

    const Catalogue &builtIns()
    {
        static const Catalogue catalogue = builtInCatalogue();
        return catalogue;
    }

    Catalogue builtInsWith(const QJsonObject &adjustment)
    {
        Modifier draft = modifierFromJson(adjustment, builtIns().domains());
        draft.id = kPreviewModifierId;
        return builtIns().withDraft(std::move(draft));
    }

    // `m` with these applied in order (id, options), adjusted.
    // Mythic gets its full text, which names the creature.
    Monster with(Monster m, const Catalogue &catalogue, const QList<QPair<QString, QJsonObject>> &applied)
    {
        setAppliedModifiers(m, {}, catalogue);
        for (auto [id, options] : applied)
        {
            if (id == QLatin1String("mythic"))
            {
                options.insert(QStringLiteral("fullText"), true);
            }
            addAppliedModifier(m, id, catalogue, options);
        }
        return adjusted(m, catalogue);
    }

    // Every text of the abilities an entry made (Mythic's: a generated key
    // without a colon), joined.
    QString madeText(const Monster &m, bool mythic)
    {
        QStringList out;
        for (const Special &s : m.specials)
        {
            if (s.generated.isEmpty() || s.generated.contains(QLatin1Char(':')) == mythic)
            {
                continue;
            }
            out << s.name << s.traits << s.description;
        }
        return out.join(QLatin1Char('\n'));
    }

    const Strike *strikeNamed(const Monster &m, const QString &name)
    {
        for (const Strike &s : m.strikes)
        {
            if (s.name == name)
            {
                return &s;
            }
        }
        return nullptr;
    }

    QJsonObject namingAdjustment()
    {
        return QJsonDocument::fromJson(R"({
            "format": 1, "kind": "adjustment", "id": "test-naming", "name": "Naming",
            "changes": {
                "strikeDamageAdd": {"all": "plus {name}'s doom"}
            },
            "abilities": [
                {"key": "roar", "name": "{Name}'s Roar", "type": "offense", "actions": "two",
                 "traits": "auditory, {name}", "description": "{Name} roars."}
            ],
            "strikes": [
                {"key": "slam", "name": "slam", "type": "Melee", "from": "none",
                 "damageText": "{=strength + 2}d6 bludgeoning, {=max(1, level / 3)}d4 fire"}
            ]
        })")
            .object();
    }
} // namespace

class SpokenNameTests : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("PF2eMonsterBuilderTest"));
        QCoreApplication::setApplicationName(QStringLiteral("pf2monster-test"));
    }

    // A homebrew ability's name, traits and description and a Strike's
    // extra damage all name the creature.
    void homebrewEverywhere()
    {
        const Monster a = with(ogreBoss(), builtInsWith(namingAdjustment()), {{kPreviewModifierId, {}}});
        const QString text = madeText(a, false);
        QVERIFY2(text.contains(QStringLiteral("The ogre boss roars.")), qPrintable(text));
        // Until 2026-12-06 only the description had the name; the rest
        // kept a marker that showed in the Statblock.
        QVERIFY2(text.contains(QStringLiteral("The ogre boss's Roar")), qPrintable(text));
        QVERIFY2(text.contains(QStringLiteral("auditory, the ogre boss")), qPrintable(text));
        QVERIFY2(!text.contains(QChar(1)), qPrintable(text));
        const Strike *fist = strikeNamed(a, QStringLiteral("fist"));
        QVERIFY(fist);
        QCOMPARE(fist->damage, QStringLiteral("2d8+10 bludgeoning plus the ogre boss's doom"));
        forEachTextField(const_cast<Monster &>(a), [](QString &field) { QVERIFY2(!field.contains(QChar(1)), qPrintable(field)); });
    }

    // A made Strike's written-out damage: every placeholder, statistics
    // included (Strength +6: 8d6).
    void madeStrikeDamage()
    {
        const Monster a = with(ogreBoss(), builtInsWith(namingAdjustment()), {{kPreviewModifierId, {}}});
        const Strike *slam = strikeNamed(a, QStringLiteral("slam"));
        QVERIFY(slam);
        QCOMPARE(slam->damage, QStringLiteral("8d6 bludgeoning, 3d4 fire plus the ogre boss's doom"));
    }

    // The built-in Lich's hand: "{=max(1, level / 3)}d8 void".
    void lichHand()
    {
        const Monster a = with(ogreBoss(), builtIns(), {{QStringLiteral("lich"), {}}});
        const Strike *hand = strikeNamed(a, QStringLiteral("hand"));
        QVERIFY(hand);
        QVERIFY2(hand->damage.startsWith(QStringLiteral("3d8 void")), qPrintable(hand->damage));
    }

    // Mythic's abilities: "the mythic ogre boss".
    void mythicAlone()
    {
        const Monster a = with(ogreBoss(), builtIns(), {{QStringLiteral("mythic"), {}}});
        QCOMPARE(a.name, QStringLiteral("Mythic ogre boss"));
        const QString text = madeText(a, true);
        QVERIFY2(text.contains(QStringLiteral("the mythic ogre boss"), Qt::CaseInsensitive), qPrintable(text));
    }

    // Vampire then Mythic: every ability names it with both prefixes (one
    // Spoken name; until 2026-12-06 Mythic's said "the mythic ogre boss").
    void vampireAndMythic()
    {
        const Monster a = with(ogreBoss(), builtIns(), {{QStringLiteral("vampire"), {}}, {QStringLiteral("mythic"), {}}});
        QCOMPARE(a.name, QStringLiteral("Mythic Vampire ogre boss"));
        const QString vampire = madeText(a, false);
        QVERIFY2(vampire.contains(QStringLiteral("the mythic vampire ogre boss"), Qt::CaseInsensitive),
                 qPrintable(vampire));
        const QString mythic = madeText(a, true);
        QVERIFY2(mythic.contains(QStringLiteral("the mythic vampire ogre boss"), Qt::CaseInsensitive),
                 qPrintable(mythic));
        QVERIFY2(!mythic.contains(QStringLiteral("the mythic ogre boss"), Qt::CaseInsensitive), qPrintable(mythic));
    }

    // Mythic without its prefix on the name: "the ogre boss", as the name
    // shows (until 2026-12-06: "the mythic ogre boss").
    void mythicWithoutPrefix()
    {
        const Monster a = with(ogreBoss(), builtIns(),
                               {{QStringLiteral("mythic"), {{QStringLiteral("prefixName"), false}}}});
        QCOMPARE(a.name, QStringLiteral("ogre boss"));
        const QString text = madeText(a, true);
        QVERIFY2(text.contains(QStringLiteral("the ogre boss"), Qt::CaseInsensitive), qPrintable(text));
        QVERIFY2(!text.contains(QStringLiteral("mythic ogre boss"), Qt::CaseInsensitive), qPrintable(text));
    }

    // "Called": Mythic's abilities only.
    void mythicCalled()
    {
        const Monster a = with(ogreBoss(), builtIns(),
                               {{QStringLiteral("vampire"), {}},
                                {QStringLiteral("mythic"), {{QStringLiteral("callIt"), QStringLiteral("Grak")}}}});
        const QString mythic = madeText(a, true);
        QVERIFY2(mythic.contains(QStringLiteral("Grak")), qPrintable(mythic));
        QVERIFY2(!mythic.contains(QStringLiteral("ogre boss"), Qt::CaseInsensitive), qPrintable(mythic));
        const QString vampire = madeText(a, false);
        QVERIFY2(!vampire.contains(QStringLiteral("Grak")), qPrintable(vampire));
    }
};

QTEST_GUILESS_MAIN(SpokenNameTests)
#include "SpokenNameTests.moc"
