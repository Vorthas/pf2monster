// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

// Adjustments and templates applied to each test creature (creatures/): the
// Scribe text of each, as a hash per line (expected/adjusted-hashes.txt).
//
//   1. Every built-in one with its choices at their defaults, and a few
//      stacked pairs.
//   2. Every option of every choice, one at a time (the others at their
//      defaults), of the built-in ones, the homebrew examples
//      (docs/examples/homebrew/adjustments) and the test adjustments
//      (adjustments/, for change keys nothing else uses).
//   3. Every change key is used by at least one of them, and every one is in
//      docs/CustomData.md.
//
// The before/after regression test for architecture changes to adjustments
// (Todo items 2 and 4, 2026-12-05): the statblocks must stay exactly the
// same. Every run also writes the full texts to AdjustmentsTests-texts/ in
// the build folder, so a changed hash can be diffed against a copy taken
// before.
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
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QtTest>

#include <memory>

using namespace monster;

namespace
{
    QString expectedPath()
    {
        return QStringLiteral(PF2MONSTER_TEST_DIR "/expected/adjusted-hashes.txt");
    }

    QJsonObject readJson(const QString &path)
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
        {
            return {};
        }
        return QJsonDocument::fromJson(file.readAll()).object();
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

    // One run: these applied in order (id, the choices made; the others at
    // their defaults), looked up in `catalogue`.
    struct Run
    {
        QString label;
        std::shared_ptr<const Catalogue> catalogue;
        QList<std::pair<QString, QJsonObject>> applied;
    };

    // The base creature with the run's adjustments applied; `inEffect` gets
    // whether each changed anything.
    Monster appliedTo(const Monster &base, const Run &run, QList<bool> *inEffect = nullptr)
    {
        Monster m = base;
        setAppliedModifiers(m, {}, *run.catalogue);
        for (const auto &[id, options] : run.applied)
        {
            const Modifier *mod = run.catalogue->find(id);
            addAppliedModifier(m, id, *run.catalogue, mod ? optionsWithDefaults(*mod, options) : options);
        }
        syncGeneratedSpecials(m, *run.catalogue);
        if (inEffect)
        {
            *inEffect = modifiersInEffect(m, *run.catalogue);
        }
        return m;
    }

    QString hashOf(const QString &text)
    {
        return QString::fromLatin1(QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha1).toHex().left(16));
    }

    // A label as a file name: as it is when it's safe, else tidied, with a
    // short hash so two labels can't end up the same.
    QString fileNameOf(const QString &label)
    {
        static const QRegularExpression unsafe(QStringLiteral("[^A-Za-z0-9+._-]"));
        if (!label.contains(unsafe))
        {
            return label;
        }
        QString tidy = label;
        tidy.replace(unsafe, QStringLiteral("_"));
        return tidy.left(80) + QLatin1Char('_') + hashOf(label).left(6);
    }

    // Each option of each choice of `mod`, one at a time: a "pick" with each
    // item alone and with all of them, a "choice" with each item, a "check"
    // the other way from its default, a "text" with a sample.
    QList<std::pair<QString, QJsonObject>> eachOption(const Modifier &mod)
    {
        QList<std::pair<QString, QJsonObject>> out;
        for (const Modifier::Choice &c : mod.choices)
        {
            if (c.type == QLatin1String("pick"))
            {
                QJsonArray all;
                for (const Modifier::Choice::Item &item : c.items)
                {
                    out.push_back({QStringLiteral("%1=%2").arg(c.key, item.key), {{c.key, QJsonArray{item.key}}}});
                    all.append(item.key);
                }
                out.push_back({QStringLiteral("%1=all").arg(c.key), {{c.key, all}}});
            }
            else if (c.type == QLatin1String("choice"))
            {
                for (const Modifier::Choice::Item &item : c.items)
                {
                    out.push_back({QStringLiteral("%1=%2").arg(c.key, item.key), {{c.key, item.key}}});
                }
            }
            else if (c.type == QLatin1String("check"))
            {
                const bool other = !c.defaultValue.toBool();
                out.push_back({QStringLiteral("%1=%2").arg(c.key, other ? QStringLiteral("on") : QStringLiteral("off")),
                               {{c.key, other}}});
            }
            else
            {
                out.push_back({QStringLiteral("%1=text").arg(c.key), {{c.key, QStringLiteral("Sample")}}});
            }
        }
        return out;
    }

    // The change keys of an adjustment's JSON, with the choices made in
    // `options`: its own, and those of the items picked or chosen.
    QSet<QString> changeKeysUsed(const QJsonObject &root, const QJsonObject &options)
    {
        QSet<QString> keys;
        const QJsonObject changes = root.value(QStringLiteral("changes")).toObject();
        for (auto it = changes.begin(); it != changes.end(); ++it)
        {
            keys.insert(it.key());
        }
        for (const QJsonValue &v : root.value(QStringLiteral("choices")).toArray())
        {
            const QJsonObject choice = v.toObject();
            const QJsonValue made = options.value(choice.value(QStringLiteral("key")).toString());
            for (const QJsonValue &iv : choice.value(QStringLiteral("items")).toArray())
            {
                const QJsonObject item = iv.toObject();
                const QString key = item.value(QStringLiteral("key")).toString();
                const bool chosen = made.isArray() ? made.toArray().contains(key) : made.toString() == key;
                if (chosen)
                {
                    const QJsonObject itemChanges = item.value(QStringLiteral("changes")).toObject();
                    for (auto it = itemChanges.begin(); it != itemChanges.end(); ++it)
                    {
                        keys.insert(it.key());
                    }
                }
            }
        }
        return keys;
    }

    // The adjustments' JSON by id: the built-in ones (from the resources)
    // and the ones given as drafts.
    QHash<QString, QJsonObject> &sources()
    {
        static QHash<QString, QJsonObject> byId;
        return byId;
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

        const auto builtIns = std::make_shared<const Catalogue>(builtInCatalogue());
        const QDir resources(QStringLiteral(":/data/adjustments"));
        for (const QString &name : resources.entryList({QStringLiteral("*.json")}, QDir::Files))
        {
            const QJsonObject root = readJson(resources.filePath(name));
            sources().insert(root.value(QStringLiteral("id")).toString(), root);
        }

        // 1. Each built-in one alone, then a few stacked: the order matters.
        QList<Run> runs{{QStringLiteral("(none)"), builtIns, {}}};
        for (const Modifier &m : builtIns->modifiers())
        {
            QVERIFY2(m.file.isEmpty(), "homebrew loaded in a test");
            runs.push_back({m.id, builtIns, {{m.id, QJsonObject()}}});
        }
        QVERIFY2(runs.size() > 50, "the built-in adjustments weren't found");
        for (const auto &[first, second] : {std::pair{"elite", "elite"}, std::pair{"weak", "elite"},
                                            std::pair{"lich", "elite"}, std::pair{"elite", "lich"},
                                            std::pair{"ghost", "dwarf"}, std::pair{"vampire", "mythic"}})
        {
            runs.push_back({QStringLiteral("%1+%2").arg(QLatin1String(first), QLatin1String(second)), builtIns,
                            {{QLatin1String(first), QJsonObject()}, {QLatin1String(second), QJsonObject()}}});
        }

        // 2. Every option of every choice: the built-in ones...
        for (const Modifier &m : builtIns->modifiers())
        {
            for (const auto &[label, options] : eachOption(m))
            {
                runs.push_back({QStringLiteral("%1 {%2}").arg(m.id, label), builtIns, {{m.id, options}}});
            }
        }
        // ...the homebrew examples and the test adjustments, each as a draft
        // (alone with its defaults first).
        for (const char *folder : {PF2MONSTER_SOURCE_DIR "/docs/examples/homebrew/adjustments",
                                   PF2MONSTER_TEST_DIR "/adjustments"})
        {
            const QDir dir(QString::fromUtf8(folder));
            const QStringList names = dir.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
            for (const QString &name : names)
            {
                const QJsonObject root = readJson(dir.filePath(name));
                QVERIFY2(!root.isEmpty(), qPrintable(dir.filePath(name)));
                Modifier draft = modifierFromJson(root, builtIns->domains());
                draft.id = QStringLiteral("draft:") + root.value(QStringLiteral("id")).toString();
                sources().insert(draft.id, root);
                const auto catalogue = std::make_shared<const Catalogue>(builtIns->withDraft(draft));
                runs.push_back({draft.id, catalogue, {{draft.id, QJsonObject()}}});
                for (const auto &[label, options] : eachOption(draft))
                {
                    runs.push_back({QStringLiteral("%1 {%2}").arg(draft.id, label), catalogue, {{draft.id, options}}});
                }
            }
        }

        QDir texts(QDir::current().filePath(QStringLiteral("AdjustmentsTests-texts")));
        QVERIFY(texts.removeRecursively() || !texts.exists());
        QVERIFY(QDir().mkpath(texts.path()));

        QStringList out;
        QSet<QString> keysUsed;
        for (const Run &run : runs)
        {
            for (const auto &[name, creature] : creatures)
            {
                QList<bool> inEffect;
                const Monster m = appliedTo(creature, run, &inEffect);
                const QString text = toScribe(m, *run.catalogue); // applies the adjustments itself
                out << QStringLiteral("%1 | %2 | %3").arg(run.label, name, hashOf(text));
                QFile file(texts.filePath(QStringLiteral("%1__%2.md").arg(fileNameOf(run.label), name)));
                QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
                file.write(text.toUtf8());
                // The change keys of the ones in effect, with the choices made.
                for (qsizetype i = 0; i < run.applied.size(); ++i)
                {
                    const auto &[id, options] = run.applied.at(i);
                    const Modifier *mod = run.catalogue->find(id);
                    if (mod && inEffect.value(i))
                    {
                        keysUsed.unite(changeKeysUsed(sources().value(id), optionsWithDefaults(*mod, options)));
                    }
                }
            }
        }
        const QString actual = out.join(QLatin1Char('\n')) + QLatin1Char('\n');

        // 3. Every change key is used, and documented.
        QStringList unused;
        QStringList undocumented;
        QFile docs(QStringLiteral(PF2MONSTER_SOURCE_DIR "/docs/CustomData.md"));
        QVERIFY(docs.open(QIODevice::ReadOnly));
        const QString doc = QString::fromUtf8(docs.readAll());
        for (const QString &key : modifierChangeKeys())
        {
            if (!keysUsed.contains(key))
            {
                unused << key;
            }
            // A table row: "| `key` |" or "| `key`, `other` |".
            if (!QRegularExpression(QStringLiteral(R"(\n\| (`[A-Za-z]+`, )*`%1`[,| ])").arg(key)).match(doc).hasMatch())
            {
                undocumented << key;
            }
        }
        unused.sort();
        undocumented.sort();
        QVERIFY2(unused.isEmpty(), qPrintable(QStringLiteral("change keys no run uses (add a test adjustment): ") +
                                              unused.join(QStringLiteral(", "))));
        QVERIFY2(undocumented.isEmpty(), qPrintable(QStringLiteral("change keys not in docs/CustomData.md's tables: ") +
                                                    undocumented.join(QStringLiteral(", "))));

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
