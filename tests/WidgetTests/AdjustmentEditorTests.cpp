// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

// The Homebrew adjustment and template editor, driven offscreen: every
// built-in adjustment or template and every Homebrew example goes through
// the form and comes back as the same JSON Save would write, and broken
// entries give the same Problems, word for word (expected/form-problems.txt).
//
// These are the before/after regression tests for moving the Change line
// code out of the editor (Todo, 2026-12-05): they only use what the editor
// already had, so they pass on the code before the move and after it.
//
// When a change to the Problems is meant: run with
// PF2MONSTER_WRITE_EXPECTED=1 to rewrite the expected file, and check its
// diff.

#include "Model/Catalogue.h"
#include "Widgets/AdjustmentEditor.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFormLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QtTest>

namespace
{
    // The built-in adjustments and templates (read once).
    const monster::Catalogue &builtIns()
    {
        static const monster::Catalogue catalogue = monster::builtInCatalogue();
        return catalogue;
    }

    // The editor's own steps, as the dialog runs them.
    class Probe : public AdjustmentEditor
    {
    public:
        Probe() : AdjustmentEditor(builtIns())
        {
        }

        using AdjustmentEditor::advancedPart;
        using AdjustmentEditor::checkForm;
        using AdjustmentEditor::currentEntry;
        using AdjustmentEditor::fillForm;
        using AdjustmentEditor::setAdvanced;

        // Opening a file's entry (HomebrewEditor::showEntry): the form,
        // and what it doesn't edit in the Advanced box.
        void openEntry(const QJsonObject &entry)
        {
            fillForm(entry.value(QStringLiteral("id")).toString(), entry);
            setAdvanced(advancedPart(entry));
        }

        // The form's field after the label `label` ("Other Speeds").
        QWidget *field(const QString &label) const
        {
            for (QFormLayout *form : findChildren<QFormLayout *>())
            {
                for (int row = 0; row < form->rowCount(); ++row)
                {
                    QLayoutItem *labelItem = form->itemAt(row, QFormLayout::LabelRole);
                    QLayoutItem *fieldItem = form->itemAt(row, QFormLayout::FieldRole);
                    auto *shown = labelItem ? qobject_cast<QLabel *>(labelItem->widget()) : nullptr;
                    if (shown && fieldItem && fieldItem->widget() && shown->text() == label)
                    {
                        return fieldItem->widget();
                    }
                }
            }
            return nullptr;
        }

        // The label of the form's row that holds `widget` (or is it).
        QString labelOf(const QWidget *widget) const
        {
            for (QFormLayout *form : findChildren<QFormLayout *>())
            {
                for (int row = 0; row < form->rowCount(); ++row)
                {
                    QLayoutItem *labelItem = form->itemAt(row, QFormLayout::LabelRole);
                    QLayoutItem *fieldItem = form->itemAt(row, QFormLayout::FieldRole);
                    if (!labelItem || !fieldItem || !fieldItem->widget() || !widget)
                    {
                        continue;
                    }
                    if (fieldItem->widget() == widget || fieldItem->widget()->isAncestorOf(widget))
                    {
                        if (auto *shown = qobject_cast<QLabel *>(labelItem->widget()))
                        {
                            return shown->text();
                        }
                    }
                }
            }
            return widget ? QStringLiteral("(no label)") : QStringLiteral("(no field)");
        }

        // Types `text` into the field after `label`.
        bool type(const QString &label, const QString &text)
        {
            QWidget *w = field(label);
            if (auto *edit = qobject_cast<QPlainTextEdit *>(w))
            {
                edit->setPlainText(text);
                return true;
            }
            if (auto *edit = qobject_cast<QLineEdit *>(w))
            {
                edit->setText(text);
                return true;
            }
            return false;
        }

        // Each Problem as one line: "[to fix] Label: message".
        QStringList problemLines() const
        {
            QStringList lines;
            for (const auto &p : checkForm())
            {
                lines << QStringLiteral("  [%1] %2: %3")
                             .arg(p.blocking ? QStringLiteral("to fix") : QStringLiteral("worth checking"),
                                  labelOf(p.field), p.message);
            }
            return lines;
        }
    };

    QJsonObject readJson(const QString &path)
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
        {
            return {};
        }
        return QJsonDocument::fromJson(file.readAll()).object();
    }

    QJsonObject parse(const char *json)
    {
        return QJsonDocument::fromJson(QByteArray(json)).object();
    }

    // Where two JSON values differ ("changes/hp: [...] became [...]").
    void differences(const QString &path, const QJsonValue &want, const QJsonValue &got, QStringList *out)
    {
        if (want == got)
        {
            return;
        }
        if (want.isObject() && got.isObject())
        {
            const QJsonObject w = want.toObject();
            const QJsonObject g = got.toObject();
            QStringList keys = w.keys() + g.keys();
            keys.removeDuplicates();
            for (const QString &key : keys)
            {
                differences(path + QLatin1Char('/') + key, w.value(key), g.value(key), out);
            }
            return;
        }
        auto compact = [](const QJsonValue &v) {
            if (v.isUndefined())
            {
                return QStringLiteral("(missing)");
            }
            return QString::fromUtf8(QJsonDocument(QJsonArray{v}).toJson(QJsonDocument::Compact)).mid(1).chopped(1);
        };
        *out << QStringLiteral("%1: %2 became %3").arg(path, compact(want), compact(got));
    }

    // A broken entry for the Problems check: the entry the form opens,
    // then lines typed into fields by their label.
    struct ProblemCase
    {
        const char *name;
        const char *entry;
        QList<std::pair<QString, QString>> typed;
    };

    const char *kBase = R"({"kind": "adjustment", "id": "probe", "name": "Probe"})";

    QList<ProblemCase> problemCases()
    {
        return {
            {"clean", kBase, {}},
            {"no name", R"({"kind": "adjustment", "id": "probe", "name": ""})", {}},
            {"HP change unreadable", kBase, {{"HP change", "abc"}}},
            {"HP steps going down", kBase, {{"HP change", "5 | 12=10 | 6=15"}}},
            {"Speed without an amount", kBase, {{"Other Speeds", "fly"}}},
            {"all raises Speeds", kBase, {{"Other Speeds", "all 10"}}},
            {"all lowers Speeds", kBase, {{"Other Speeds", "all -10"}}},
            {"resistance without an amount", kBase, {{"Resistances", "fire"}}},
            {"attribute unreadable", kBase, {{"Attributes", "strong +1"}}},
            {"ability DC unreadable", kBase, {{"Ability DCs", "poison"}}},
            {"skill benchmark unknown", kBase, {{"Skills", "stealth great"}}},
            {"skill unknown", kBase, {{"Skills", "flying high"}}},
            {"Lore without a benchmark", kBase, {{"Lore skills", "Stonekin Lore"}}},
            {"choice without a key",
             R"({"kind": "adjustment", "id": "probe", "name": "Probe",
                 "choices": [{"type": "check", "label": "A"}]})",
             {}},
            {"choice Only when names nothing",
             R"({"kind": "adjustment", "id": "probe", "name": "Probe",
                 "choices": [{"key": "a", "type": "check", "label": "A", "when": "b"}]})",
             {}},
            {"choice item with an unreadable |",
             R"({"kind": "adjustment", "id": "probe", "name": "Probe",
                 "choices": [{"key": "k", "type": "pick", "label": "K",
                              "items": [{"key": "i", "label": "Item | wings"}]}]})",
             {}},
            {"ability without a name",
             R"({"kind": "adjustment", "id": "probe", "name": "Probe",
                 "abilities": [{"type": "general", "description": "x"}]})",
             {}},
            {"ability Only when names nothing",
             R"({"kind": "adjustment", "id": "probe", "name": "Probe",
                 "abilities": [{"name": "X", "type": "general", "description": "y", "when": "missing"}]})",
             {}},
            {"Strike Only when names nothing",
             R"({"kind": "adjustment", "id": "probe", "name": "Probe",
                 "strikes": [{"name": "claw", "type": "melee", "when": "missing"}]})",
             {}},
            {"resistance when names nothing", kBase, {{"Resistances", "fire 5 when heritage:none"}}},
            {"when with ! and &",
             R"({"kind": "adjustment", "id": "probe", "name": "Probe",
                 "choices": [{"key": "a", "type": "check", "label": "A"}]})",
             {{"Weaknesses", "fire 5 when !a & b"}}},
            {"ability DC when names nothing", kBase, {{"Ability DCs", "+2 poison when x"}}},
            {"HP ability when names nothing", kBase, {{"HP abilities", "fast healing 5 when x"}}},
            {"remove immunities when names nothing",
             R"({"kind": "adjustment", "id": "probe", "name": "Probe",
                 "changes": {"removeImmunities": [{"type": "fire", "when": "x"}]}})",
             {}},
            {"replace traits when names nothing",
             R"({"kind": "adjustment", "id": "probe", "name": "Probe",
                 "changes": {"replaceOrAdd": {"elf": {"to": "orc", "when": "x"}}}})",
             {}},
        };
    }

    QString expectedPath()
    {
        return QStringLiteral(PF2MONSTER_TEST_DIR "/expected/form-problems.txt");
    }
} // namespace

class AdjustmentEditorTests : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        // Never the user's settings (ctest also points XDG_CONFIG_HOME and
        // XDG_DATA_HOME at scratch folders).
        QCoreApplication::setOrganizationName(QStringLiteral("PF2eMonsterBuilderTest"));
        QCoreApplication::setApplicationName(QStringLiteral("pf2monster-test"));
    }

    // ---- (a) Every built-in and example, through the form and back ----

    void roundTrips_data()
    {
        QTest::addColumn<QString>("path");
        const QStringList folders{QStringLiteral(PF2MONSTER_SOURCE_DIR "/resources/adjustments"),
                                  QStringLiteral(PF2MONSTER_SOURCE_DIR "/docs/examples/homebrew/adjustments")};
        int rows = 0;
        for (const QString &folder : folders)
        {
            const QDir dir(folder);
            for (const QString &name : dir.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name))
            {
                // Mythic has its own dialog, which the form can't edit (its
                // "abilities" are a catalogue, not a list), so the editor
                // never offers it (AdjustmentEditor::builtInNames()).
                if (readJson(dir.filePath(name)).value(QStringLiteral("dialog")).toString() == QLatin1String("mythic"))
                {
                    continue;
                }
                QTest::newRow(qPrintable(QFileInfo(name).baseName())) << dir.filePath(name);
                ++rows;
            }
        }
        QVERIFY2(rows > 50, "the built-in adjustments and examples weren't found");    }

    void roundTrips()
    {
        QFETCH(QString, path);
        const QJsonObject entry = readJson(path);
        QVERIFY2(!entry.isEmpty(), qPrintable(path));

        Probe editor;
        editor.openEntry(entry);
        const std::optional<QJsonObject> back = editor.currentEntry();
        QVERIFY(back);

        // Save adds "format": 1 (HomebrewEditor::save()).
        QJsonObject saved = *back;
        saved.insert(QStringLiteral("format"), 1);
        QJsonObject want = entry;
        want.insert(QStringLiteral("format"), 1);
        // An empty "changes" and none at all mean the same.
        if (want.value(QStringLiteral("changes")).toObject().isEmpty())
        {
            want.remove(QStringLiteral("changes"));
        }

        QStringList diff;
        differences(QString(), want, saved, &diff);
        QVERIFY2(diff.isEmpty(), qPrintable(diff.join(QStringLiteral("\n"))));
    }

    // ---- (b) Broken entries: the Problems, word for word ----

    void formProblems()
    {
        QStringList out;
        for (const ProblemCase &c : problemCases())
        {
            const QJsonObject entry = parse(c.entry);
            QVERIFY2(!entry.isEmpty(), c.name);
            Probe editor;
            editor.openEntry(entry);
            for (const auto &[label, text] : c.typed)
            {
                QVERIFY2(editor.type(label, text), qPrintable(QStringLiteral("%1: no field \"%2\"").arg(c.name, label)));
            }
            out << QStringLiteral("== %1").arg(QLatin1String(c.name));
            out << editor.problemLines();
        }
        const QString actual = out.join(QLatin1Char('\n')) + QLatin1Char('\n');

        if (qEnvironmentVariableIsSet("PF2MONSTER_WRITE_EXPECTED"))
        {
            QDir().mkpath(QFileInfo(expectedPath()).path());
            QFile file(expectedPath());
            QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
            file.write(actual.toUtf8());
            QSKIP("expected/form-problems.txt rewritten; check its diff");
        }
        QFile file(expectedPath());
        QVERIFY2(file.open(QIODevice::ReadOnly), qPrintable(expectedPath()));
        const QString expected = QString::fromUtf8(file.readAll());
        if (actual != expected)
        {
            const QString got = QDir::current().filePath(QStringLiteral("form-problems.actual.txt"));
            QFile written(got);
            if (written.open(QIODevice::WriteOnly | QIODevice::Truncate))
            {
                written.write(actual.toUtf8());
            }
            QFAIL(qPrintable(QStringLiteral("the Problems differ: diff %1 %2").arg(expectedPath(), got)));
        }
    }
};

QTEST_MAIN(AdjustmentEditorTests)
#include "AdjustmentEditorTests.moc"
