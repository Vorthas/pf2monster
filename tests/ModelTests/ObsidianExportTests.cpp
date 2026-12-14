// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

// The Obsidian export (toObsidian, plan section 14): the code block for the
// PF2e Statblocks plugin. A creature with most of what a statblock holds
// (spells, rituals, a reaction, degrees of success, typed Scribe action
// icons, Mythic's listed actions) and the guard fixture are written to
// expected/obsidian.md; the other tests check single rules. Run with
// PF2MONSTER_WRITE_EXPECTED=1 to rewrite the expected file, and check its
// diff.

#include "Model/Adjustments.h"
#include "Model/Catalogue.h"
#include "Model/Monster.h"
#include "Model/ScribeExport.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QtTest>

using namespace monster;

namespace
{
    QString expectedPath()
    {
        return QStringLiteral(PF2MONSTER_TEST_DIR "/expected/obsidian.md");
    }

    const Catalogue& builtIns()
    {
        static const Catalogue catalogue = builtInCatalogue();
        return catalogue;
    }

    Special special(const QString& name, const QString& type, const QString& actions, const QString& description)
    {
        Special s;
        s.name = name;
        s.type = type;
        s.actions = actions;
        s.description = description;
        return s;
    }

    Monster caster()
    {
        Monster m;
        m.name = QStringLiteral("Test Caster");
        m.level = Value(6);
        m.size = QStringLiteral("medium");
        m.type = QStringLiteral("Aberration");
        m.traits = QStringLiteral("uncommon, half-elf, aquatic");
        m.stat(QStringLiteral("perception")).value = Value(14);
        m.stat(QStringLiteral("perception")).note = QStringLiteral("darkvision");
        m.languages = QStringLiteral("Aklo; telepathy 100 feet");
        m.stat(QStringLiteral("occultism")).value = Value(15);
        m.stat(QStringLiteral("ac")).value = Value(23);
        m.stat(QStringLiteral("fortitude")).value = Value(12);
        m.stat(QStringLiteral("reflex")).value = Value(11);
        m.stat(QStringLiteral("will")).value = Value(15);
        m.stat(QStringLiteral("hp")).value = Value(95);
        m.stat(QStringLiteral("resistance")).value = QStringLiteral("mental 5");
        m.speed = QStringLiteral("25 feet, swim 30 feet");
        Strike tentacle;
        tentacle.type = QStringLiteral("melee");
        tentacle.name = QStringLiteral("tentacle");
        tentacle.attack = Value(16);
        tentacle.traits = QStringLiteral("agile, reach 10 feet");
        tentacle.damage = QStringLiteral("2d8+6 bludgeoning");
        m.strikes = {tentacle};
        m.spelltype = QStringLiteral("occult innate");
        m.stat(QStringLiteral("spelldc")).value = Value(24);
        m.stat(QStringLiteral("spellattack")).value = Value(16);
        m.spells[kSpellRanks - 1 - 3] = QStringLiteral("fireball, slow (x2)");
        m.spells[kCantrips] = QStringLiteral("daze");
        m.ritualtype = QStringLiteral("occult");
        m.rituals = QStringLiteral("inveigle");
        m.specials = {
            special(QStringLiteral("Slime Shield"), QStringLiteral("defense"), QStringLiteral("reaction"),
                    QStringLiteral("**Trigger** A creature hits it; **Effect** It hardens.")),
            special(QStringLiteral("Mind Blast"), QStringLiteral("offense"), QStringLiteral("two"),
                    QStringLiteral("Creatures in a 30-foot cone attempt a DC 24 Will save.\n"
                                   "Critical Success The creature is unaffected.\n"
                                   "Success The creature is stupefied 1.\n\n"
                                   "Failure The creature is stupefied 2.\n"
                                   "Critical Failure The creature is stunned 1.")),
            special(QStringLiteral("Thrash"), QStringLiteral("offense"), QStringLiteral("one to three"),
                    QStringLiteral("It thrashes about.\n:a: one target\n:AA: two targets")),
        };
        m.description = QStringLiteral("Lore that stays out of the block.");
        return m;
    }

    Monster withMythic(Monster m)
    {
        setAppliedModifiers(m, {}, builtIns());
        addAppliedModifier(m, QStringLiteral("mythic"), builtIns(), QJsonObject());
        return m;
    }

    // The lines of one ability's description, from its first line on.
    QString descriptionLine(const QString& text, const QString& start)
    {
        for (const QString& line : text.split(QLatin1Char('\n')))
        {
            if (line.trimmed().startsWith(start))
            {
                return line;
            }
        }
        return {};
    }
} // namespace

class ObsidianExportTests : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("PF2eMonsterBuilderTest"));
        QCoreApplication::setApplicationName(QStringLiteral("pf2monster-test"));
    }

    void expectedOutput()
    {
        QString actual;
        actual += QStringLiteral("## Test Caster\n\n") + toObsidian(caster(), builtIns());
        actual += QStringLiteral("\n## Test Caster, Mythic\n\n") + toObsidian(withMythic(caster()), builtIns());
        actual += QStringLiteral("\n## Test Caster, Proficiency without Level\n\n") +
                  toObsidian(caster(), builtIns(), true);
        QString error;
        const std::optional<Monster> guard =
            Monster::load(QStringLiteral(PF2MONSTER_TEST_DIR "/creatures/test-guard.json"), &error);
        QVERIFY2(guard, qPrintable(error));
        actual += QStringLiteral("\n## test-guard.json\n\n") + toObsidian(*guard, builtIns());

        if (qEnvironmentVariableIsSet("PF2MONSTER_WRITE_EXPECTED"))
        {
            QDir().mkpath(QFileInfo(expectedPath()).path());
            QFile file(expectedPath());
            QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
            file.write(actual.toUtf8());
            QSKIP("expected/obsidian.md rewritten; check its diff");
        }
        QFile file(expectedPath());
        QVERIFY2(file.open(QIODevice::ReadOnly), qPrintable(expectedPath()));
        QCOMPARE(actual, QString::fromUtf8(file.readAll()));
    }

    // The fence follows the theme: Starfinder's for the Starfinder theme.
    void fenceFollowsTheme()
    {
        Monster m = caster();
        QVERIFY(toObsidian(m, builtIns()).startsWith(QStringLiteral("```pf2e-stats\n# Test Caster\n## Creature 6\n")));
        QVERIFY(toObsidian(m, builtIns()).endsWith(QStringLiteral("\n```\n")));
        m.theme = QStringLiteral("starfinder");
        QVERIFY(toObsidian(m, builtIns()).startsWith(QStringLiteral("```sf2e-stats\n")));
    }

    // Traits each marked and title-cased: rarity, size, then the rest in
    // alphabetical order.
    void traitRow()
    {
        QVERIFY2(toObsidian(caster(), builtIns())
                     .contains(QStringLiteral("\n\n==Uncommon== ==Medium== ==Aberration== ==Aquatic== "
                                              "==Half-Elf==\n\n")),
                 qPrintable(toObsidian(caster(), builtIns())));
    }

    // Degrees of success and other extra lines indented a tab, blank lines
    // dropped, every line but the last ending in a hard line break.
    void indentedLines()
    {
        const QString text = toObsidian(caster(), builtIns());
        QVERIFY2(text.contains(QStringLiteral(
                     "**Mind Blast** `[two-actions]` Creatures in a 30-foot cone attempt a DC 24 Will save.  \n"
                     "\t**Critical Success** The creature is unaffected.  \n"
                     "\t**Success** The creature is stupefied 1.  \n"
                     "\t**Failure** The creature is stupefied 2.  \n"
                     "\t**Critical Failure** The creature is stunned 1.\n\n")),
                 qPrintable(text));
        QVERIFY2(text.contains(QStringLiteral("**Thrash** `[one-action]` to `[three-actions]` It thrashes about.  \n"
                                              "\t`[one-action]` one target  \n"
                                              "\t`[two-actions]` two targets\n")),
                 qPrintable(text));
    }

    // Mythic's actions listed under Mythic Power as indented list items
    // (Mythic Skill; Recharge Spell comes with prepared spells only).
    void listedUnder()
    {
        const QString text = toObsidian(withMythic(caster()), builtIns());
        QVERIFY2(text.contains(QStringLiteral("**Mythic Power** 3 Mythic Points  \n"
                                              "\t- *Mythic Skill* `[free-action]` **Cost** 1 Mythic Point; Occultism\n")),
                 qPrintable(text));
    }

    // Recall Knowledge above Perception when it's in the statblock, left
    // out when it goes with the description (or is off); the description
    // itself never.
    void recallKnowledge()
    {
        Monster m = caster();
        const QString shown = toObsidian(m, builtIns());
        const qsizetype recall = shown.indexOf(QStringLiteral("\n**Recall Knowledge** "));
        QVERIFY2(recall >= 0 && recall < shown.indexOf(QStringLiteral("\n**Perception** ")), qPrintable(shown));
        QVERIFY(!shown.contains(QStringLiteral("Lore that stays")));
        for (const char* place : {"above", "below", "off"})
        {
            m.recallKnowledge = QLatin1String(place);
            const QString text = toObsidian(m, builtIns());
            QVERIFY2(!text.contains(QStringLiteral("Recall Knowledge")), place);
            QVERIFY2(!text.contains(QStringLiteral("Lore that stays")), place);
        }
    }

    // What Obsidian would read as something else is escaped; Scribe's own
    // escapes aren't used. ("\%" is how a percent sign is typed; a lone "%"
    // is the creature's name.)
    void escapes()
    {
        Monster m = caster();
        m.specials = {special(QStringLiteral("Odd"), QStringLiteral("offense"), QStringLiteral("none"),
                              QStringLiteral("A ==mark== and [[link]] and \\%\\%hidden\\%\\% and #tag, # not a tag.\n"
                                             "```\n"
                                             "# heading\n"
                                             "---\n"
                                             "-\n"
                                             ";semicolon"))};
        const QString text = toObsidian(m, builtIns());
        QVERIFY2(text.contains(QStringLiteral(
                     "**Odd** A \\=\\=mark\\=\\= and \\[\\[link]] and \\%\\%hidden\\%\\% and \\#tag, # not a tag.  \n"
                     "\t\\```  \n"
                     "\t\\# heading  \n"
                     "\t\\---  \n"
                     "\t\\-  \n"
                     "\t;semicolon\n")),
                 qPrintable(text));
        // Only the closing fence is a fence.
        QCOMPARE(text.count(QStringLiteral("\n```")), 1);
    }

    // The same content as the Scribe export: Proficiency without Level
    // lowers the same numbers.
    void withoutLevel()
    {
        const QString text = toObsidian(caster(), builtIns(), true);
        QVERIFY2(descriptionLine(text, QStringLiteral("**Perception**")) == QStringLiteral("**Perception** +8; darkvision"),
                 qPrintable(text));
    }
};

QTEST_GUILESS_MAIN(ObsidianExportTests)
#include "ObsidianExportTests.moc"
