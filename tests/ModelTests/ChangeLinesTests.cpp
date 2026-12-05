// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

// Change lines (Model/ChangeLines.h): every Change line form round-trips
// over the built-in adjustments and templates and the homebrew examples,
// a few lines read as expected, each meaning check gives its Problem, and
// no built-in one or example has any.

#include "Model/ChangeLines.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QtTest>

using namespace monster;

namespace
{
    QJsonObject readJson(const QString &path)
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
        {
            return {};
        }
        return QJsonDocument::fromJson(file.readAll()).object();
    }

    // The built-in adjustments and templates and the homebrew examples.
    QStringList dataFiles()
    {
        QStringList files;
        for (const char *folder : {PF2MONSTER_SOURCE_DIR "/resources/adjustments",
                                   PF2MONSTER_SOURCE_DIR "/docs/examples/homebrew/adjustments"})
        {
            const QDir dir(QString::fromUtf8(folder));
            for (const QString &name : dir.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name))
            {
                files << dir.filePath(name);
            }
        }
        return files;
    }

    QString compact(const QJsonValue &v)
    {
        return QString::fromUtf8(QJsonDocument(QJsonArray{v}).toJson(QJsonDocument::Compact)).mid(1).chopped(1);
    }

    // An abilityDcs "match" list reads back as one comma-separated text,
    // which the rules read the same way (readChanges()).
    QJsonObject withMatchText(QJsonObject o)
    {
        if (const QJsonValue match = o.value(QStringLiteral("match")); match.isArray())
        {
            QStringList words;
            for (const QJsonValue &w : match.toArray())
            {
                words << w.toString().trimmed();
            }
            o.insert(QStringLiteral("match"), words.join(QStringLiteral(", ")));
        }
        return o;
    }

    // In the messages: "<key#index>".
    QString testPlace(const QString &key, int index)
    {
        return QStringLiteral("<%1#%2>").arg(key).arg(index);
    }

    QStringList messages(const QJsonObject &entry)
    {
        QStringList out;
        for (const ChangeProblem &p : changeProblems(entry, testPlace))
        {
            out << QStringLiteral("%1 %2 %3: %4")
                       .arg(p.blocking ? QStringLiteral("[to fix]") : QStringLiteral("[worth checking]"), p.key)
                       .arg(p.index)
                       .arg(p.message);
        }
        return out;
    }
} // namespace

class ChangeLinesTests : public QObject
{
    Q_OBJECT

private slots:
    // ---- Round trips over the real data ----

    void roundTrips_data()
    {
        QTest::addColumn<QString>("path");
        const QStringList files = dataFiles();
        QVERIFY2(files.size() > 50, "the built-in adjustments and examples weren't found");
        for (const QString &path : files)
        {
            QTest::newRow(qPrintable(QFileInfo(path).baseName())) << path;
        }
    }

    // Each value with a Change line reads back from it to the same value.
    void roundTrips()
    {
        QFETCH(QString, path);
        const QJsonObject entry = readJson(path);
        QVERIFY(!entry.isEmpty());
        QStringList wrong;
        auto check = [&](const QString &what, const QJsonValue &want, const QJsonValue &got, const QString &line) {
            ++roundTripped_;
            if (want != got)
            {
                wrong << QStringLiteral("%1: %2 -> \"%3\" -> %4").arg(what, compact(want), line, compact(got));
            }
        };

        // The changes, and each choice item's.
        QList<std::pair<QString, QJsonObject>> changeSets{
            {QStringLiteral("changes"), entry.value(QStringLiteral("changes")).toObject()}};
        for (const QJsonValue &choice : entry.value(QStringLiteral("choices")).toArray())
        {
            for (const QJsonValue &item : choice.toObject().value(QStringLiteral("items")).toArray())
            {
                const QJsonObject o = item.toObject();
                if (o.contains(QStringLiteral("changes")))
                {
                    changeSets.push_back({QStringLiteral("item %1").arg(o.value(QStringLiteral("key")).toString()),
                                          o.value(QStringLiteral("changes")).toObject()});

                    // The item's line: its label and changes.
                    const QJsonObject changes = o.value(QStringLiteral("changes")).toObject();
                    if (const std::optional<QString> text = itemChangesText(changes))
                    {
                        const QString line = QStringLiteral("Label") + *text;
                        const std::optional<QJsonObject> back = itemChanges(splitItemLine(line));
                        check(QStringLiteral("item line"), changes, back ? QJsonValue(*back) : QJsonValue(), line);
                    }
                }
            }
        }

        for (const auto &[where, changes] : changeSets)
        {
            if (const QJsonValue hp = changes.value(QStringLiteral("hp")); hp.isArray())
            {
                if (const std::optional<QString> line = stepsText(hp))
                {
                    const std::optional<QJsonArray> back = stepsFromText(*line);
                    check(where + QStringLiteral("/hp"), hp, back ? QJsonValue(*back) : QJsonValue(), *line);
                }
            }
            for (const char *key : {"speeds", "resistances", "weaknesses", "hpAbilities"})
            {
                for (const QJsonValue &v : changes.value(QLatin1String(key)).toArray())
                {
                    if (const std::optional<QString> line = typedLine(v))
                    {
                        std::optional<QJsonObject> back = typedFromLine(*line, QLatin1String(key) == QLatin1String("speeds"));
                        // An HP ability without an amount is plain text.
                        QJsonValue got = back ? QJsonValue(*back) : QJsonValue();
                        if (v.isString() && back && back->size() == 1)
                        {
                            got = back->value(QStringLiteral("type"));
                        }
                        check(where + QLatin1Char('/') + QLatin1String(key), v, got, *line);
                    }
                }
            }
            for (const QJsonValue &v : changes.value(QStringLiteral("abilityDcs")).toArray())
            {
                if (const std::optional<QString> line = abilityDcLine(v))
                {
                    const std::optional<QJsonObject> back = abilityDcFromLine(*line);
                    check(where + QStringLiteral("/abilityDcs"), withMatchText(v.toObject()),
                          back ? QJsonValue(*back) : QJsonValue(), *line);
                }
            }
            for (const QJsonValue &v : changes.value(QStringLiteral("attributes")).toArray())
            {
                if (const std::optional<QString> line = attributeLine(v))
                {
                    const std::optional<QJsonObject> back = attributeFromLine(*line);
                    check(where + QStringLiteral("/attributes"), v, back ? QJsonValue(*back) : QJsonValue(), *line);
                }
            }
            if (const QJsonValue removed = changes.value(QStringLiteral("removeImmunities")); removed.isArray())
            {
                if (const std::optional<QString> line = removeImmunitiesLine(removed))
                {
                    check(where + QStringLiteral("/removeImmunities"), removed, removeImmunitiesFromLine(*line), *line);
                }
            }
        }
        QVERIFY2(wrong.isEmpty(), qPrintable(wrong.join(QLatin1Char('\n'))));
    }

    // The round trips above checked a real number of values (not none
    // because the files' layout changed).
    void roundTripsCoverTheData()
    {
        qInfo("%d values round-tripped", roundTripped_);
        QVERIFY(roundTripped_ >= 60); // 67 on 2026-12-05
    }

    // ---- Lines read as the editor's hints say ----

    void readsLines()
    {
        QCOMPARE(stepsFromText(QStringLiteral("5 | 6=10 | 12=15")),
                 std::optional<QJsonArray>(QJsonDocument::fromJson(
                                               R"([{"max": 5, "change": 5}, {"max": 11, "change": 10}, {"change": 15}])")
                                               .array()));
        QCOMPARE(stepsFromText(QStringLiteral("0")), std::optional<QJsonArray>(QJsonArray()));
        QVERIFY(!stepsFromText(QStringLiteral("5 | 12=10 | 6=15"))); // levels going down
        QVERIFY(!stepsFromText(QStringLiteral("abc")));

        QCOMPARE(typedFromLine(QStringLiteral("fire 5 when !a & b"), false),
                 std::optional<QJsonObject>(QJsonDocument::fromJson(
                                                R"({"type": "fire", "steps": [{"change": 5}], "when": "!a&b"})")
                                                .object()));
        QCOMPARE(typedFromLine(QStringLiteral("physical {=max(3, resmin)} (except silver)"), false),
                 std::optional<QJsonObject>(QJsonDocument::fromJson(
                                                R"j({"type": "physical", "expr": "max(3, resmin)", "suffix": "(except silver)"})j")
                                                .object()));
        QVERIFY(!typedFromLine(QStringLiteral("fly"), true)); // a Speed needs an amount
        QCOMPARE(typedFromLine(QStringLiteral("fly -10"), true)->value(QStringLiteral("steps")),
                 QJsonValue(stepsOf(-10)));

        QCOMPARE(attributeFromLine(QStringLiteral("int -2 (min -4)")),
                 std::optional<QJsonObject>(QJsonDocument::fromJson(
                                                R"({"attribute": "intelligence", "change": -2, "min": -4})")
                                                .object()));
        QVERIFY(!attributeFromLine(QStringLiteral("strong +1")));

        QCOMPARE(abilityDcFromLine(QStringLiteral("+2 poison, spore when x")),
                 std::optional<QJsonObject>(QJsonDocument::fromJson(
                                                R"({"change": 2, "match": "poison, spore", "when": "x"})")
                                                .object()));
        QVERIFY(!abilityDcFromLine(QStringLiteral("poison")));

        QCOMPARE(removeImmunitiesFromLine(QStringLiteral("fire, cold when burnable")),
                 QJsonDocument::fromJson(R"(["fire", {"type": "cold", "when": "burnable"}])").array());

        QCOMPARE(splitItemLine(QStringLiteral("Wings | size large | all plus {steps|1d6|10=2d6} fire")),
                 (QStringList{"Wings", "size large", "all plus {steps|1d6|10=2d6} fire"}));

        QVERIFY(isSkillBenchmark(QStringLiteral("Primary")));
        QVERIFY(!isSkillBenchmark(QStringLiteral("highest")));
        QVERIFY(isLoreBenchmark(QStringLiteral("highest")));
    }

    // ---- What an adjustment or template means ----

    void meaningProblems_data()
    {
        QTest::addColumn<QString>("entry");
        QTest::addColumn<QStringList>("expected");

        QTest::newRow("nothing") << R"({"changes": {"speeds": [{"type": "all", "steps": [{"change": -10}]}]}})"
                                 << QStringList();
        QTest::newRow("all raises Speeds")
            << R"({"changes": {"speeds": [{"type": "fly", "steps": [{"change": 30}]},
                                          {"type": "All", "steps": [{"change": 10}]}]}})"
            << QStringList{R"([worth checking] speeds 1: <speeds#1>: "all" can only lower its Speeds ("all -10"); it can't raise them.)"};
        QTest::newRow("choice without a key")
            << R"({"choices": [{"key": "a", "type": "check"}, {"type": "check", "label": "B"}]})"
            << QStringList{R"([to fix] /choices 1: A choice needs a key (what "Only when" names).)"};
        QTest::newRow("choice Only when")
            << R"({"choices": [{"key": "a", "type": "check", "label": "A", "when": "b:x"}]})"
            << QStringList{R"([worth checking] /choices 0: "b:x" (A's Only when) names no choice of this one; it would never be shown.)"};
        QTest::newRow("ability and Strike")
            << R"({"abilities": [{"type": "general", "when": "x"}], "strikes": [{"name": "claw", "when": "y"}]})"
            << QStringList{R"([to fix] /abilities 0: Each ability needs a name.)",
                           R"([worth checking] /abilities 0: "x" ('s Only when) names no choice of this one; it would never be made.)",
                           R"([worth checking] /strikes 0: "y" (claw's Only when) names no choice of this one; it would never be made.)"};
        QTest::newRow("! and & with one missing")
            << R"({"choices": [{"key": "a", "type": "check", "label": "A"}],
                   "changes": {"weaknesses": [{"type": "fire", "steps": [{"change": 5}], "when": "!a&b"}]}})"
            << QStringList{R"([worth checking] weaknesses 0: "!a&b" (in <weaknesses#0>) names no choice of this one; it would never be made.)"};
        QTest::newRow("every change list")
            << R"({"changes": {"speeds": [{"type": "fly", "steps": [{"change": 5}], "when": "s"}],
                               "resistances": [{"type": "fire", "when": "r"}],
                               "hpAbilities": ["regeneration", {"type": "fast healing", "when": "h"}],
                               "abilityDcs": [{"change": 2, "when": "d"}],
                               "replaceOrAdd": {"elf": "orc", "dwarf": {"to": "orc", "when": "t"}},
                               "removeImmunities": ["fire", {"type": "cold", "when": "i"}]}})"
            << QStringList{R"([worth checking] speeds 0: "s" (in <speeds#0>) names no choice of this one; it would never be made.)",
                           R"([worth checking] resistances 0: "r" (in <resistances#0>) names no choice of this one; it would never be made.)",
                           R"([worth checking] hpAbilities 1: "h" (in <hpAbilities#1>) names no choice of this one; it would never be made.)",
                           R"([worth checking] abilityDcs 0: "d" (in <abilityDcs#0>) names no choice of this one; it would never be made.)",
                           R"([worth checking] replaceOrAdd -1: "t" (in <replaceOrAdd#-1>) names no choice of this one; it would never be made.)",
                           R"([worth checking] removeImmunities 1: "i" (in <removeImmunities#1>) names no choice of this one; it would never be made.)"};
        QTest::newRow("a choice item's key counts")
            << R"({"choices": [{"key": "heritage", "type": "pick", "items": [{"key": "skywatcher"}]}],
                   "changes": {"speeds": [{"type": "fly", "steps": [{"change": 25}], "when": "heritage:skywatcher"}]}})"
            << QStringList();
        QTest::newRow("benchmarks")
            << R"({"changes": {"skillBenchmarks": {"stealth": "great", "flying": "high", "athletics": "primary"},
                               "lores": [{"name": "Cave Lore", "benchmark": "highest"},
                                         {"name": "Stonekin Lore", "benchmark": "best"}]}})"
            << QStringList{R"([to fix] skillBenchmarks -1: "great" for stealth (in <skillBenchmarks#-1>) isn't a benchmark; use extreme, high, moderate, low, terrible, primary or secondary.)",
                           R"([to fix] lores 1: "best" for Stonekin Lore (in <lores#1>) isn't a benchmark; use extreme, high, moderate, low, terrible, primary, secondary or highest.)"};
        QTest::newRow("HP steps in order") << R"({"changes": {"hp": [{"max": 5, "change": 5}, {"max": 11, "change": 10}, {"change": 15}]}})"
                                           << QStringList();
        QTest::newRow("HP steps going down")
            << R"({"changes": {"hp": [{"max": 12, "change": 10}, {"max": 6, "change": 15}, {"change": 20}]}})"
            << QStringList{R"([to fix] hp 1: <hp#1>: the step for levels up to 6 comes after the one for levels up to 12, so it's never used.)"};
        QTest::newRow("HP step without max too early")
            << R"({"changes": {"hp": [{"change": 10}, {"max": 6, "change": 15}]}})"
            << QStringList{R"([to fix] hp 0: <hp#0>: a step without "max" fits every level, so the steps after it are never used.)"};
    }

    void meaningProblems()
    {
        QFETCH(QString, entry);
        QFETCH(QStringList, expected);
        QJsonParseError error;
        const QJsonObject o = QJsonDocument::fromJson(entry.toUtf8(), &error).object();
        QVERIFY2(error.error == QJsonParseError::NoError, qPrintable(error.errorString()));
        QCOMPARE(messages(o), expected);
    }

    // ---- The built-in ones and the examples are fine ----

    void builtInsHaveNoProblems()
    {
        QStringList found;
        for (const QString &path : dataFiles())
        {
            for (const QString &m : messages(readJson(path)))
            {
                found << QFileInfo(path).fileName() + QStringLiteral(": ") + m;
            }
        }
        QVERIFY2(found.isEmpty(), qPrintable(found.join(QLatin1Char('\n'))));
    }

private:
    int roundTripped_ = 0;
};

QTEST_GUILESS_MAIN(ChangeLinesTests)
#include "ChangeLinesTests.moc"
