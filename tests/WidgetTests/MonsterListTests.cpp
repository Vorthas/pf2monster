// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

// The Collection's list as the user sees it (written before the filter and
// the folder grouping moved into the Model, and passing on both):
//   - the chips' click cycle: off -> checked -> excluded -> off; excluding
//     a namespace clears what was checked or excluded inside it, and locks
//     the chips inside ("Excluded with ..."); a chip inside a checked
//     namespace is checked by a click, not excluded;
//   - the tag tree's click cycle (Find): a checked namespace checks
//     everything inside it, and a namespace no file has as a tag itself is
//     checked once everything inside it is; inside a checked namespace a
//     click excludes a tag, the next brings it back checked; partly checked
//     namespaces;
//   - matching: checked tags of one namespace, any one will do, and every
//     group must match; excluded tags hide; typed words ("!ghost" by tag
//     parts, "environment:" by namespace, others in the name, traits, tags
//     and file name), with the tags a typed exclusion covers locked
//     ("Excluded by filter");
//   - hazards' built-in tag; checks on tags gone after a rescan dropped;
//   - the folder groups, three levels deep, deeper folders named by their
//     path; the shown count in the header.

#include "Model/Monster.h"
#include "Widgets/MonsterList.h"

#include <QDir>
#include <QFile>
#include <QHeaderView>
#include <QLineEdit>
#include <QListWidget>
#include <QTemporaryDir>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QtTest>

#include <memory>

namespace
{
    // The fixture collection: name, folder, tags.
    struct File
    {
        QString folder;
        QString name;
        QStringList tags;
        QString traits;
    };
    const QList<File> kFiles{
        {QString(), QStringLiteral("Rat"), {QStringLiteral("environment:sewer")}, QStringLiteral("animal")},
        {QString(), QStringLiteral("Nomad"), {QStringLiteral("environment")}, QStringLiteral("human")},
        {QStringLiteral("Beasts"), QStringLiteral("Wolf"), {QStringLiteral("environment:forest"), QStringLiteral("pack")},
         QStringLiteral("animal")},
        {QStringLiteral("Beasts"), QStringLiteral("Bear"), {QStringLiteral("Environment : Forest : Cold")},
         QStringLiteral("animal")},
        {QStringLiteral("Undead/Ghost"), QStringLiteral("Poltergeist"), {QStringLiteral("creaturetype:undead:ghost")},
         QStringLiteral("undead")},
        {QStringLiteral("Undead"), QStringLiteral("Spirit Lantern"), {QStringLiteral("ghost:poltergeist")},
         QStringLiteral("construct")},
        {QStringLiteral("a/b/c/d"), QStringLiteral("Deep One"), {QStringLiteral("environment:ocean:cold")},
         QStringLiteral("aberration")},
        {QStringLiteral("a/b"), QStringLiteral("Middle One"), {}, QStringLiteral("aberration")},
    };
} // namespace

class MonsterListTests : public QObject
{
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> folder;
    std::unique_ptr<MonsterList> list;
    QTreeWidget *monsters = nullptr; // the creatures and hazards
    QListWidget *chips = nullptr;
    QTreeWidget *tagTree = nullptr; // after useTagTree()
    QLineEdit *filter = nullptr;

    void writeCollection()
    {
        for (const File &f : kFiles)
        {
            monster::Monster m;
            m.name = f.name;
            m.level = 2;
            m.tags = f.tags;
            m.traits = f.traits;
            const QDir dir(QDir(folder->path()).filePath(f.folder));
            QVERIFY(QDir().mkpath(dir.path()));
            QVERIFY(m.save(dir.filePath(f.name + QStringLiteral(".json"))));
        }
        monster::Monster pit = monster::Monster::newHazard();
        pit.name = QStringLiteral("Pit");
        QVERIFY(pit.save(QDir(folder->path()).filePath(QStringLiteral("Pit.json"))));
    }

    void open(bool tree)
    {
        folder = std::make_unique<QTemporaryDir>();
        QVERIFY(folder->isValid());
        writeCollection();
        list = std::make_unique<MonsterList>();
        if (tree)
        {
            list->useTagTree();
        }
        list->resize(900, 700);
        list->show();
        QVERIFY(QTest::qWaitForWindowExposed(list.get()));
        list->setFolder(folder->path());
        monsters = nullptr;
        tagTree = nullptr;
        for (QTreeWidget *view : list->findChildren<QTreeWidget *>())
        {
            (view->columnCount() == 2 ? monsters : tagTree) = view;
        }
        chips = list->findChild<QListWidget *>();
        filter = list->findChild<QLineEdit *>();
        QVERIFY(monsters && chips && filter);
        QVERIFY(tree == (tagTree != nullptr));
    }

    // The names shown, sorted.
    QStringList shown() const
    {
        QStringList names;
        for (QTreeWidgetItemIterator it(monsters); *it; ++it)
        {
            if (!(*it)->data(0, Qt::UserRole).toString().isEmpty())
            {
                names << (*it)->text(0);
            }
        }
        names.sort();
        return names;
    }

    QListWidgetItem *chip(const QString &text) const
    {
        for (int row = 0; row < chips->count(); ++row)
        {
            if (chips->item(row)->text() == text)
            {
                return chips->item(row);
            }
        }
        return nullptr;
    }
    void clickChip(const QString &text)
    {
        QListWidgetItem *item = chip(text);
        QVERIFY2(item, qPrintable(text));
        chips->scrollToItem(item);
        QTest::mouseClick(chips->viewport(), Qt::LeftButton, {}, chips->visualItemRect(item).center());
    }
    // "checked", "excluded", "off"; " locked: <tooltip>" when locked.
    QString chipState(const QString &text) const
    {
        const QListWidgetItem *item = chip(text);
        if (!item)
        {
            return QStringLiteral("missing");
        }
        const bool struck = item->font().strikeOut();
        QString state = struck ? QStringLiteral("excluded")
                               : (item->isSelected() ? QStringLiteral("checked") : QStringLiteral("off"));
        if (struck && !item->toolTip().isEmpty())
        {
            state += QStringLiteral(" locked: ") + item->toolTip();
        }
        return state;
    }

    QTreeWidgetItem *box(const QString &key) const
    {
        for (QTreeWidgetItemIterator it(tagTree); *it; ++it)
        {
            if ((*it)->data(0, Qt::UserRole + 1).toString() == key)
            {
                return *it;
            }
        }
        return nullptr;
    }
    // A click on the box: Qt changes its check state, the list decides.
    void clickBox(const QString &key)
    {
        QTreeWidgetItem *item = box(key);
        QVERIFY2(item, qPrintable(key));
        item->setCheckState(0, item->checkState(0) == Qt::Checked ? Qt::Unchecked : Qt::Checked);
    }
    QString boxState(const QString &key) const
    {
        const QTreeWidgetItem *item = box(key);
        if (!item)
        {
            return QStringLiteral("missing");
        }
        if (item->font(0).strikeOut())
        {
            const QString tip = item->toolTip(0);
            return tip.isEmpty() ? QStringLiteral("excluded") : QStringLiteral("excluded locked: ") + tip;
        }
        switch (item->checkState(0))
        {
        case Qt::Checked:
            return QStringLiteral("checked");
        case Qt::PartiallyChecked:
            return QStringLiteral("partly");
        default:
            return QStringLiteral("off");
        }
    }

    // The tree of groups and names, one line each, indented by level.
    QString groups() const
    {
        QStringList lines;
        for (QTreeWidgetItemIterator it(monsters); *it; ++it)
        {
            int depth = 0;
            for (QTreeWidgetItem *p = (*it)->parent(); p; p = p->parent())
            {
                ++depth;
            }
            const bool group = (*it)->data(0, Qt::UserRole).toString().isEmpty();
            lines << QString(depth * 2, QLatin1Char(' ')) + (*it)->text(0) + (group ? QStringLiteral("/") : QString());
        }
        return lines.join(QLatin1Char('\n'));
    }

private slots:
    void cleanup()
    {
        list.reset();
        folder.reset();
    }

    void chipsCycle();
    void chipsExcludingANamespaceLocksInside();
    void chipInsideACheckedNamespaceIsChecked();
    void anyOfAGroupEveryGroup();
    void typedExclusionLocksTags();
    void typedWords();
    void hazardsBuiltInTag();
    void rescanDropsGoneTags();
    void folderGroups();
    void treeCycleAndSpread();
    void treeSpreadsUp();
    void treePartlyChecked();
    void treeExcludedNamespaceLocksInside();
    void treeTypedExclusion();
};

void MonsterListTests::chipsCycle()
{
    open(false);
    const QStringList all = shown();
    QCOMPARE(all.size(), 9);
    QCOMPARE(monsters->headerItem()->text(0), QStringLiteral("Creature or Hazard (9)"));
    clickChip(QStringLiteral("pack"));
    QCOMPARE(chipState(QStringLiteral("pack")), QStringLiteral("checked"));
    QCOMPARE(shown(), QStringList{QStringLiteral("Wolf")});
    QCOMPARE(monsters->headerItem()->text(0), QStringLiteral("Creature or Hazard (1)"));
    clickChip(QStringLiteral("pack"));
    QCOMPARE(chipState(QStringLiteral("pack")), QStringLiteral("excluded"));
    QCOMPARE(shown().size(), 8);
    QVERIFY(!shown().contains(QStringLiteral("Wolf")));
    clickChip(QStringLiteral("pack"));
    QCOMPARE(chipState(QStringLiteral("pack")), QStringLiteral("off"));
    QCOMPARE(shown(), all);
}

void MonsterListTests::chipsExcludingANamespaceLocksInside()
{
    open(false);
    // The chips are written tidied, as first written: "Environment:Forest:Cold".
    QVERIFY(chip(QStringLiteral("Environment:Forest:Cold")));
    clickChip(QStringLiteral("Environment:Forest:Cold"));
    clickChip(QStringLiteral("environment:forest"));
    QCOMPARE(shown(), (QStringList{QStringLiteral("Bear"), QStringLiteral("Wolf")}));
    clickChip(QStringLiteral("environment:forest")); // excluded
    QCOMPARE(chipState(QStringLiteral("environment:forest")), QStringLiteral("excluded"));
    QCOMPARE(chipState(QStringLiteral("Environment:Forest:Cold")),
             QStringLiteral("excluded locked: Excluded with environment:forest"));
    QCOMPARE(shown().size(), 7);
    // A locked chip doesn't change.
    clickChip(QStringLiteral("Environment:Forest:Cold"));
    QCOMPARE(chipState(QStringLiteral("Environment:Forest:Cold")),
             QStringLiteral("excluded locked: Excluded with environment:forest"));
    // Back off: the chip inside is off too (its check went with the
    // exclusion).
    clickChip(QStringLiteral("environment:forest"));
    QCOMPARE(chipState(QStringLiteral("Environment:Forest:Cold")), QStringLiteral("off"));
    QCOMPARE(shown().size(), 9);
}

void MonsterListTests::chipInsideACheckedNamespaceIsChecked()
{
    open(false);
    clickChip(QStringLiteral("environment"));
    const QStringList environment = shown();
    QCOMPARE(environment, (QStringList{QStringLiteral("Bear"), QStringLiteral("Deep One"), QStringLiteral("Nomad"),
                                       QStringLiteral("Rat"), QStringLiteral("Wolf")}));
    QCOMPARE(chipState(QStringLiteral("environment:sewer")), QStringLiteral("off")); // chips don't spread
    clickChip(QStringLiteral("environment:sewer"));
    QCOMPARE(chipState(QStringLiteral("environment:sewer")), QStringLiteral("checked"));
    QCOMPARE(shown(), environment); // any one of the group will do
}

void MonsterListTests::anyOfAGroupEveryGroup()
{
    open(false);
    clickChip(QStringLiteral("environment:sewer"));
    clickChip(QStringLiteral("environment:forest"));
    QCOMPARE(shown(), (QStringList{QStringLiteral("Bear"), QStringLiteral("Rat"), QStringLiteral("Wolf")}));
    clickChip(QStringLiteral("pack"));
    QCOMPARE(shown(), QStringList{QStringLiteral("Wolf")});
}

void MonsterListTests::typedExclusionLocksTags()
{
    open(false);
    QTest::keyClicks(filter, QStringLiteral("!ghost"));
    QCOMPARE(shown().size(), 7);
    QVERIFY(!shown().contains(QStringLiteral("Poltergeist")));
    QVERIFY(!shown().contains(QStringLiteral("Spirit Lantern")));
    QCOMPARE(chipState(QStringLiteral("creaturetype:undead:ghost")),
             QStringLiteral("excluded locked: Excluded by filter"));
    QCOMPARE(chipState(QStringLiteral("ghost:poltergeist")), QStringLiteral("excluded locked: Excluded by filter"));
    QCOMPARE(chipState(QStringLiteral("pack")), QStringLiteral("off"));
    clickChip(QStringLiteral("ghost:poltergeist"));
    QCOMPARE(chipState(QStringLiteral("ghost:poltergeist")), QStringLiteral("excluded locked: Excluded by filter"));
    // The other marks do the same; a part in the middle counts, half a
    // part doesn't; a lone mark does nothing.
    for (const QString &text : {QStringLiteral("~undead"), QStringLiteral("-undead:ghost")})
    {
        filter->clear();
        QTest::keyClicks(filter, text);
        QVERIFY2(!shown().contains(QStringLiteral("Poltergeist")), qPrintable(text));
        QCOMPARE(shown().size(), 8);
    }
    filter->clear();
    QTest::keyClicks(filter, QStringLiteral("!gho !"));
    QCOMPARE(shown().size(), 9);
}

void MonsterListTests::typedWords()
{
    open(false);
    QTest::keyClicks(filter, QStringLiteral("environment:"));
    QCOMPARE(shown(), (QStringList{QStringLiteral("Bear"), QStringLiteral("Deep One"), QStringLiteral("Nomad"),
                                   QStringLiteral("Rat"), QStringLiteral("Wolf")}));
    filter->clear();
    QTest::keyClicks(filter, QStringLiteral("ENVIRONMENT:forest"));
    QCOMPARE(shown(), (QStringList{QStringLiteral("Bear"), QStringLiteral("Wolf")}));
    filter->clear();
    // Not a tag or namespace: plain text ("forest:" matches no tag key, but
    // its text isn't in any name either).
    QTest::keyClicks(filter, QStringLiteral("forest:"));
    QCOMPARE(shown(), QStringList());
    filter->clear();
    QTest::keyClicks(filter, QStringLiteral("animal wo"));
    QCOMPARE(shown(), QStringList{QStringLiteral("Wolf")});
    filter->clear();
    QTest::keyClicks(filter, QStringLiteral("Lantern.json"));
    QCOMPARE(shown(), QStringList{QStringLiteral("Spirit Lantern")});
    filter->clear();
    QTest::keyClicks(filter, QStringLiteral("poltergeist"));
    QCOMPARE(shown(), (QStringList{QStringLiteral("Poltergeist"), QStringLiteral("Spirit Lantern")}));
}

void MonsterListTests::hazardsBuiltInTag()
{
    open(false);
    QVERIFY(chip(QStringLiteral("hazard:simple")));
    QVERIFY(!list->allTags(false).contains(QStringLiteral("hazard:simple")));
    QVERIFY(list->allTags(true).contains(QStringLiteral("hazard:simple")));
    clickChip(QStringLiteral("hazard:simple"));
    QCOMPARE(shown(), QStringList{QStringLiteral("Pit")});
}

void MonsterListTests::rescanDropsGoneTags()
{
    open(false);
    clickChip(QStringLiteral("pack"));
    QCOMPARE(shown(), QStringList{QStringLiteral("Wolf")});
    QVERIFY(QFile::remove(QDir(folder->path()).filePath(QStringLiteral("Beasts/Wolf.json"))));
    list->rescan();
    QVERIFY(!chip(QStringLiteral("pack")));
    QCOMPARE(shown().size(), 8);
}

void MonsterListTests::folderGroups()
{
    open(false);
    QCOMPARE(groups(), QStringLiteral("a/\n"
                                      "  b/\n"
                                      "    c/d/\n"
                                      "      Deep One\n"
                                      "    Middle One\n"
                                      "Beasts/\n"
                                      "  Bear\n"
                                      "  Wolf\n"
                                      "Undead/\n"
                                      "  Ghost/\n"
                                      "    Poltergeist\n"
                                      "  Spirit Lantern\n"
                                      "Nomad\n"
                                      "Pit\n"
                                      "Rat"));
    // Only groups with something shown.
    QTest::keyClicks(filter, QStringLiteral("wolf"));
    QCOMPARE(groups(), QStringLiteral("Beasts/\n  Wolf"));
}

void MonsterListTests::treeCycleAndSpread()
{
    open(true);
    QVERIFY(!chips->isVisible());
    clickBox(QStringLiteral("environment"));
    QCOMPARE(boxState(QStringLiteral("environment")), QStringLiteral("checked"));
    QCOMPARE(boxState(QStringLiteral("environment:forest:cold")), QStringLiteral("checked")); // spread
    QCOMPARE(shown().size(), 5);
    // Inside a checked namespace: excluded, the namespace stays checked.
    clickBox(QStringLiteral("environment:ocean"));
    QCOMPARE(boxState(QStringLiteral("environment:ocean")), QStringLiteral("excluded"));
    QCOMPARE(boxState(QStringLiteral("environment:ocean:cold")),
             QStringLiteral("excluded locked: Excluded with environment:ocean"));
    QCOMPARE(boxState(QStringLiteral("environment")), QStringLiteral("checked"));
    QCOMPARE(shown(), (QStringList{QStringLiteral("Bear"), QStringLiteral("Nomad"), QStringLiteral("Rat"),
                                   QStringLiteral("Wolf")}));
    // Again: checked again with the namespace.
    clickBox(QStringLiteral("environment:ocean"));
    QCOMPARE(boxState(QStringLiteral("environment:ocean")), QStringLiteral("checked"));
    QCOMPARE(boxState(QStringLiteral("environment:ocean:cold")), QStringLiteral("checked"));
    QCOMPARE(shown().size(), 5);
    // The namespace itself: excluded, then off.
    clickBox(QStringLiteral("environment"));
    QCOMPARE(boxState(QStringLiteral("environment")), QStringLiteral("excluded"));
    QCOMPARE(shown().size(), 4);
    clickBox(QStringLiteral("environment"));
    QCOMPARE(boxState(QStringLiteral("environment")), QStringLiteral("off"));
    QCOMPARE(boxState(QStringLiteral("environment:forest")), QStringLiteral("off"));
    QCOMPARE(shown().size(), 9);
}

void MonsterListTests::treeSpreadsUp()
{
    open(true);
    // "creaturetype" and "creaturetype:undead" are namespaces no file has
    // as a tag: checking all inside checks them.
    clickBox(QStringLiteral("creaturetype:undead:ghost"));
    QCOMPARE(boxState(QStringLiteral("creaturetype:undead")), QStringLiteral("checked"));
    QCOMPARE(boxState(QStringLiteral("creaturetype")), QStringLiteral("checked"));
    QCOMPARE(shown(), QStringList{QStringLiteral("Poltergeist")});
}

void MonsterListTests::treePartlyChecked()
{
    open(true);
    // "environment:forest" is a tag too (Wolf): not checked by its only
    // tag inside, partly checked instead, as "environment" is.
    clickBox(QStringLiteral("environment:forest:cold"));
    QCOMPARE(boxState(QStringLiteral("environment:forest")), QStringLiteral("partly"));
    QCOMPARE(boxState(QStringLiteral("environment")), QStringLiteral("partly"));
    QCOMPARE(shown(), QStringList{QStringLiteral("Bear")});
    // A click on a partly checked box checks it, and all inside.
    clickBox(QStringLiteral("environment:forest"));
    QCOMPARE(boxState(QStringLiteral("environment:forest")), QStringLiteral("checked"));
    QCOMPARE(shown(), (QStringList{QStringLiteral("Bear"), QStringLiteral("Wolf")}));
}

void MonsterListTests::treeExcludedNamespaceLocksInside()
{
    open(true);
    clickBox(QStringLiteral("environment:forest:cold"));
    clickBox(QStringLiteral("environment:forest")); // checked (was partly)
    clickBox(QStringLiteral("environment:forest")); // excluded
    QCOMPARE(boxState(QStringLiteral("environment:forest")), QStringLiteral("excluded"));
    QCOMPARE(boxState(QStringLiteral("environment:forest:cold")),
             QStringLiteral("excluded locked: Excluded with environment:forest"));
    QCOMPARE(boxState(QStringLiteral("environment")), QStringLiteral("off"));
    clickBox(QStringLiteral("environment:forest:cold")); // locked
    QCOMPARE(boxState(QStringLiteral("environment:forest:cold")),
             QStringLiteral("excluded locked: Excluded with environment:forest"));
    QCOMPARE(shown().size(), 7);
}

void MonsterListTests::treeTypedExclusion()
{
    open(true);
    QTest::keyClicks(filter, QStringLiteral("!cold"));
    QCOMPARE(boxState(QStringLiteral("environment:forest:cold")), QStringLiteral("excluded locked: Excluded by filter"));
    QCOMPARE(boxState(QStringLiteral("environment:ocean:cold")), QStringLiteral("excluded locked: Excluded by filter"));
    QCOMPARE(boxState(QStringLiteral("environment:ocean")), QStringLiteral("off"));
    QCOMPARE(shown().size(), 7);
}

QTEST_MAIN(MonsterListTests)
#include "MonsterListTests.moc"
