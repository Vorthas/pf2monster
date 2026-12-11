// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

// Namespaced tags (Model/Tags) and the Collection's filter and folder groups
// (Model/CollectionFilter) without a widget: both click cycles, the states
// and lock reasons, matching, and grouping.

#include "Model/CollectionFilter.h"
#include "Model/Tags.h"

#include <QDir>
#include <QtTest>

using monster::CollectionEntry;
using monster::CollectionFilter;
using State = monster::CollectionFilter::TagState;

namespace
{
    CollectionEntry entry(const QString &name, const QStringList &tags, const QString &path = QString(),
                          const QString &traits = QString())
    {
        CollectionEntry e;
        e.name = name;
        e.tags = tags;
        e.traits = traits;
        e.path = path.isEmpty() ? QStringLiteral("/c/%1.json").arg(name) : path;
        return e;
    }

    const QStringList kTags{QStringLiteral("environment"), QStringLiteral("environment:sewer"),
                            QStringLiteral("environment:forest"), QStringLiteral("Environment : Forest : Cold"),
                            QStringLiteral("environment:ocean:cold"), QStringLiteral("pack"),
                            QStringLiteral("creaturetype:undead:ghost"), QStringLiteral("ghost:poltergeist")};

    CollectionFilter filter(CollectionFilter::Clicks clicks)
    {
        CollectionFilter f(clicks);
        f.setTags(kTags);
        return f;
    }

    // The names of `group`, one per line, folders with "/", indented.
    void describe(const monster::CollectionGroup &group, int depth, QStringList &lines)
    {
        for (const monster::CollectionGroup &folder : group.folders)
        {
            lines << QString(depth * 2, QLatin1Char(' ')) + folder.name + QLatin1Char('/');
            describe(folder, depth + 1, lines);
        }
        for (const CollectionEntry *e : group.entries)
        {
            lines << QString(depth * 2, QLatin1Char(' ')) + e->name;
        }
    }
} // namespace

class CollectionFilterTests : public QObject
{
    Q_OBJECT

private slots:
    // Tags.
    void tagPathsAndKeys();
    void tagWithinWholeParts();
    void exclusionMarks();
    void runsOfParts();
    void groupsMatch();
    void tagTreeSortedAsWritten();

    // The filter.
    void chipCycle();
    void chipExcludeClearsInside();
    void chipInsideCheckedNamespace();
    void treeSpreadsDown();
    void treeSpreadsUpToPlainNamespacesOnly();
    void treeExcludeInsideAndBack();
    void lockedClickDoesNothing();
    void typedExclusionLocks();
    void lockedTagNotSpreadInto();
    void setTagsDropsGoneChecks();
    void setTagsSpreadsNewTagsInTree();
    void switchingToTreeSpreads();
    void clearAndSelection();
    void matchesWords();
    void matchesTags();

    // Groups.
    void groupsByFolder();
    void groupsDeepFoldersByPath();
    void groupsEmpty();
};

void CollectionFilterTests::tagPathsAndKeys()
{
    QCOMPARE(monster::tagPath(QStringLiteral(" environment : ocean::cold ")),
             (QStringList{QStringLiteral("environment"), QStringLiteral("ocean"), QStringLiteral("cold")}));
    QCOMPARE(monster::tagKey(QStringLiteral("Environment : Ocean")), QStringLiteral("environment:ocean"));
    QCOMPARE(monster::tagKey(QStringLiteral(":")), QString());
}

void CollectionFilterTests::tagWithinWholeParts()
{
    QVERIFY(monster::tagWithin(QStringLiteral("environment:ocean:cold"), QStringLiteral("environment:ocean")));
    QVERIFY(monster::tagWithin(QStringLiteral("Environment:Ocean"), QStringLiteral("environment:ocean")));
    QVERIFY(!monster::tagWithin(QStringLiteral("environment:oceanic"), QStringLiteral("environment:ocean")));
    QVERIFY(!monster::tagWithin(QStringLiteral("environment"), QStringLiteral("environment:ocean")));
    QVERIFY(!monster::tagWithin(QStringLiteral("environment"), QString()));
}

void CollectionFilterTests::exclusionMarks()
{
    for (const QChar c : QStringLiteral("!~-"))
    {
        QVERIFY(monster::isExclusionMark(c));
    }
    QVERIFY(!monster::isExclusionMark(QLatin1Char('+')));
    QVERIFY(!monster::isExclusionMark(QLatin1Char('g')));
}

void CollectionFilterTests::runsOfParts()
{
    const QStringList tags{QStringLiteral("creaturetype:undead:ghost")};
    QVERIFY(monster::tagsContainRun(tags, QStringLiteral("ghost")));
    QVERIFY(monster::tagsContainRun(tags, QStringLiteral("undead:ghost")));
    QVERIFY(monster::tagsContainRun(tags, QStringLiteral("creaturetype")));
    QVERIFY(!monster::tagsContainRun(tags, QStringLiteral("gho")));
    QVERIFY(!monster::tagsContainRun(tags, QStringLiteral("creaturetype:ghost")));
    QVERIFY(!monster::tagsContainRun(tags, QString()));
    QVERIFY(monster::tagsContainRun({QStringLiteral("ghost:poltergeist")}, QStringLiteral("ghost")));
}

void CollectionFilterTests::groupsMatch()
{
    const QStringList wolf{QStringLiteral("environment:forest"), QStringLiteral("pack")};
    QVERIFY(monster::tagsMatch(wolf, {}));
    QVERIFY(monster::tagsMatch(wolf, {QStringLiteral("environment:sewer"), QStringLiteral("environment:forest")}));
    QVERIFY(monster::tagsMatch(wolf, {QStringLiteral("environment"), QStringLiteral("pack")}));
    QVERIFY(!monster::tagsMatch(wolf, {QStringLiteral("environment:forest"), QStringLiteral("lone")}));
    QVERIFY(!monster::tagsMatch(wolf, {QStringLiteral("environment:forest:cold")}));
}

void CollectionFilterTests::tagTreeSortedAsWritten()
{
    const std::vector<monster::TagNode> tree =
        monster::tagTree({QStringLiteral("b:Zed"), QStringLiteral("B:apple"), QStringLiteral("a")});
    QCOMPARE(tree.size(), size_t(2));
    QCOMPARE(tree[0].name, QStringLiteral("a"));
    QCOMPARE(tree[1].name, QStringLiteral("b")); // as first written
    QCOMPARE(tree[1].key, QStringLiteral("b"));
    QCOMPARE(tree[1].children.size(), size_t(2));
    QCOMPARE(tree[1].children[0].name, QStringLiteral("apple"));
    QCOMPARE(tree[1].children[1].key, QStringLiteral("b:zed"));
    QCOMPARE(monster::tagTreeKeys({QStringLiteral("x:Y:z")}),
             (QSet<QString>{QStringLiteral("x"), QStringLiteral("x:y"), QStringLiteral("x:y:z")}));
}

void CollectionFilterTests::chipCycle()
{
    CollectionFilter f = filter(CollectionFilter::Clicks::Chips);
    const QString pack = QStringLiteral("pack");
    QCOMPARE(f.state(pack), State::Off);
    f.click(pack);
    QCOMPARE(f.state(pack), State::Checked);
    f.click(pack);
    QCOMPARE(f.state(pack), State::Excluded);
    QCOMPARE(f.lockReason(pack), QString()); // excluded by a click: clickable
    f.click(pack);
    QCOMPARE(f.state(pack), State::Off);
}

void CollectionFilterTests::chipExcludeClearsInside()
{
    CollectionFilter f = filter(CollectionFilter::Clicks::Chips);
    f.click(QStringLiteral("environment:forest:cold"));
    f.click(QStringLiteral("environment:forest"));
    f.click(QStringLiteral("environment:forest")); // excluded
    QCOMPARE(f.state(QStringLiteral("environment:forest:cold")), State::Excluded);
    QCOMPARE(f.lockReason(QStringLiteral("environment:forest:cold")),
             QStringLiteral("Excluded with environment:forest"));
    f.click(QStringLiteral("environment:forest")); // off: the check inside went
    QCOMPARE(f.state(QStringLiteral("environment:forest:cold")), State::Off);
    QCOMPARE(f.state(QStringLiteral("environment")), State::Off);
}

void CollectionFilterTests::chipInsideCheckedNamespace()
{
    CollectionFilter f = filter(CollectionFilter::Clicks::Chips);
    f.click(QStringLiteral("environment"));
    QCOMPARE(f.state(QStringLiteral("environment:sewer")), State::Off); // no spreading
    f.click(QStringLiteral("environment:sewer"));
    QCOMPARE(f.state(QStringLiteral("environment:sewer")), State::Checked);
    QCOMPARE(f.state(QStringLiteral("environment")), State::Checked);
}

void CollectionFilterTests::treeSpreadsDown()
{
    CollectionFilter f = filter(CollectionFilter::Clicks::Tree);
    f.click(QStringLiteral("environment"));
    for (const QString &key : {QStringLiteral("environment:sewer"), QStringLiteral("environment:forest:cold"),
                               QStringLiteral("environment:ocean")})
    {
        QCOMPARE(f.state(key), State::Checked);
    }
    QCOMPARE(f.state(QStringLiteral("pack")), State::Off);
}

void CollectionFilterTests::treeSpreadsUpToPlainNamespacesOnly()
{
    CollectionFilter f = filter(CollectionFilter::Clicks::Tree);
    f.click(QStringLiteral("creaturetype:undead:ghost"));
    QCOMPARE(f.state(QStringLiteral("creaturetype:undead")), State::Checked);
    QCOMPARE(f.state(QStringLiteral("creaturetype")), State::Checked);
    // environment:forest is a tag itself: partly checked, not checked.
    f.click(QStringLiteral("environment:forest:cold"));
    QCOMPARE(f.state(QStringLiteral("environment:forest")), State::PartlyChecked);
    QCOMPARE(f.state(QStringLiteral("environment")), State::PartlyChecked);
    // A partly checked box checks.
    f.click(QStringLiteral("environment:forest"));
    QCOMPARE(f.state(QStringLiteral("environment:forest")), State::Checked);
}

void CollectionFilterTests::treeExcludeInsideAndBack()
{
    CollectionFilter f = filter(CollectionFilter::Clicks::Tree);
    f.click(QStringLiteral("environment"));
    f.click(QStringLiteral("environment:ocean"));
    QCOMPARE(f.state(QStringLiteral("environment:ocean")), State::Excluded);
    QCOMPARE(f.state(QStringLiteral("environment:ocean:cold")), State::Excluded);
    QCOMPARE(f.lockReason(QStringLiteral("environment:ocean:cold")),
             QStringLiteral("Excluded with environment:ocean"));
    QCOMPARE(f.state(QStringLiteral("environment")), State::Checked);
    QVERIFY(!f.matches(entry(QStringLiteral("Deep"), {QStringLiteral("environment:ocean:cold")})));
    QVERIFY(f.matches(entry(QStringLiteral("Rat"), {QStringLiteral("environment:sewer")})));
    f.click(QStringLiteral("environment:ocean"));
    QCOMPARE(f.state(QStringLiteral("environment:ocean")), State::Checked);
    QCOMPARE(f.state(QStringLiteral("environment:ocean:cold")), State::Checked);
    // The namespace: excluded, then off with everything inside.
    f.click(QStringLiteral("environment"));
    QCOMPARE(f.state(QStringLiteral("environment")), State::Excluded);
    f.click(QStringLiteral("environment"));
    QCOMPARE(f.state(QStringLiteral("environment")), State::Off);
    QCOMPARE(f.state(QStringLiteral("environment:ocean")), State::Off);
}

void CollectionFilterTests::lockedClickDoesNothing()
{
    for (const auto clicks : {CollectionFilter::Clicks::Chips, CollectionFilter::Clicks::Tree})
    {
        CollectionFilter f = filter(clicks);
        f.click(QStringLiteral("environment:forest"));
        f.click(QStringLiteral("environment:forest")); // excluded
        f.click(QStringLiteral("environment:forest:cold")); // locked
        QCOMPARE(f.state(QStringLiteral("environment:forest:cold")), State::Excluded);
        f.click(QStringLiteral("environment:forest")); // off
        QCOMPARE(f.state(QStringLiteral("environment:forest:cold")), State::Off);
    }
}

void CollectionFilterTests::typedExclusionLocks()
{
    CollectionFilter f = filter(CollectionFilter::Clicks::Chips);
    f.setText(QStringLiteral("!ghost"));
    QCOMPARE(f.lockReason(QStringLiteral("creaturetype:undead:ghost")), QStringLiteral("Excluded by filter"));
    QCOMPARE(f.lockReason(QStringLiteral("ghost:poltergeist")), QStringLiteral("Excluded by filter"));
    QCOMPARE(f.lockReason(QStringLiteral("ghost")), QStringLiteral("Excluded by filter"));
    QCOMPARE(f.lockReason(QStringLiteral("creaturetype:undead")), QString()); // no ghost part
    f.click(QStringLiteral("ghost:poltergeist"));
    QCOMPARE(f.state(QStringLiteral("ghost:poltergeist")), State::Excluded);
    QVERIFY(!f.hasTagSelection());
    QVERIFY(!f.matches(entry(QStringLiteral("Polt"), {QStringLiteral("creaturetype:undead:ghost")})));
    QVERIFY(f.matches(entry(QStringLiteral("Rat"), {QStringLiteral("environment:sewer")})));
    // A lone mark, or half a part, excludes nothing.
    f.setText(QStringLiteral("! gho"));
    QCOMPARE(f.lockReason(QStringLiteral("ghost:poltergeist")), QString());
}

// A tag locked while its namespace is checked isn't checked with it, and
// stays unchecked once the lock goes (the widget's behaviour before the move).
void CollectionFilterTests::lockedTagNotSpreadInto()
{
    CollectionFilter f = filter(CollectionFilter::Clicks::Tree);
    f.setText(QStringLiteral("!ghost"));
    f.click(QStringLiteral("creaturetype"));
    QCOMPARE(f.state(QStringLiteral("creaturetype:undead")), State::Checked);
    QCOMPARE(f.state(QStringLiteral("creaturetype:undead:ghost")), State::Excluded);
    f.setText(QString());
    QCOMPARE(f.state(QStringLiteral("creaturetype:undead:ghost")), State::Off);
}

void CollectionFilterTests::setTagsDropsGoneChecks()
{
    CollectionFilter f = filter(CollectionFilter::Clicks::Chips);
    f.click(QStringLiteral("pack"));
    f.click(QStringLiteral("environment:sewer"));
    f.click(QStringLiteral("environment:sewer")); // excluded
    f.setTags({QStringLiteral("environment:forest")});
    QVERIFY(!f.hasTagSelection());
    QVERIFY(f.tagKeys().contains(QStringLiteral("environment")));
    QVERIFY(!f.tagKeys().contains(QStringLiteral("pack")));
}

void CollectionFilterTests::setTagsSpreadsNewTagsInTree()
{
    CollectionFilter f = filter(CollectionFilter::Clicks::Tree);
    f.click(QStringLiteral("environment"));
    f.setTags(kTags + QStringList{QStringLiteral("environment:desert")});
    QCOMPARE(f.state(QStringLiteral("environment:desert")), State::Checked);
    // Chips don't spread.
    CollectionFilter chips = filter(CollectionFilter::Clicks::Chips);
    chips.click(QStringLiteral("environment"));
    chips.setTags(kTags + QStringList{QStringLiteral("environment:desert")});
    QCOMPARE(chips.state(QStringLiteral("environment:desert")), State::Off);
}

void CollectionFilterTests::switchingToTreeSpreads()
{
    CollectionFilter f = filter(CollectionFilter::Clicks::Chips);
    f.click(QStringLiteral("environment"));
    f.setClicks(CollectionFilter::Clicks::Tree);
    QCOMPARE(f.state(QStringLiteral("environment:sewer")), State::Checked);
    f.click(QStringLiteral("environment:sewer")); // tree rules now
    QCOMPARE(f.state(QStringLiteral("environment:sewer")), State::Excluded);
}

void CollectionFilterTests::clearAndSelection()
{
    CollectionFilter f = filter(CollectionFilter::Clicks::Tree);
    QVERIFY(!f.hasTagSelection());
    f.click(QStringLiteral("pack"));
    QVERIFY(f.hasTagSelection());
    f.clear();
    QVERIFY(!f.hasTagSelection());
    QCOMPARE(f.state(QStringLiteral("pack")), State::Off);
    f.click(QStringLiteral("pack"));
    f.click(QStringLiteral("pack")); // excluded only
    QVERIFY(f.hasTagSelection());
}

void CollectionFilterTests::matchesWords()
{
    CollectionFilter f = filter(CollectionFilter::Clicks::Chips);
    const CollectionEntry wolf = entry(QStringLiteral("Grey Wolf"), {QStringLiteral("environment:forest"),
                                                                     QStringLiteral("pack")},
                                       QStringLiteral("/c/beasts/lupus.json"), QStringLiteral("animal, canine"));
    QVERIFY(f.matches(wolf));
    for (const QString &text : {QStringLiteral("wolf"), QStringLiteral("GREY wo"), QStringLiteral("canine"),
                                QStringLiteral("pack"), QStringLiteral("lupus.json"), QStringLiteral("environment:"),
                                QStringLiteral("Environment:Forest"), QStringLiteral("!sewer"),
                                QStringLiteral("  wolf   animal ")})
    {
        f.setText(text);
        QVERIFY2(f.matches(wolf), qPrintable(text));
    }
    for (const QString &text : {QStringLiteral("bear"), QStringLiteral("wolf bear"), QStringLiteral("environment:sewer"),
                                QStringLiteral("~forest"), QStringLiteral("-pack"), QStringLiteral("forest:")})
    {
        f.setText(text);
        QVERIFY2(!f.matches(wolf), qPrintable(text));
    }
}

void CollectionFilterTests::matchesTags()
{
    CollectionFilter f = filter(CollectionFilter::Clicks::Chips);
    const CollectionEntry wolf = entry(QStringLiteral("Wolf"), {QStringLiteral("environment:forest"),
                                                                QStringLiteral("pack")});
    const CollectionEntry rat = entry(QStringLiteral("Rat"), {QStringLiteral("environment:sewer")});
    f.click(QStringLiteral("environment:sewer"));
    f.click(QStringLiteral("environment:forest"));
    QVERIFY(f.matches(wolf));
    QVERIFY(f.matches(rat));
    f.click(QStringLiteral("pack"));
    QVERIFY(f.matches(wolf));
    QVERIFY(!f.matches(rat));
    f.click(QStringLiteral("pack")); // excluded
    QVERIFY(!f.matches(wolf));
    QVERIFY(f.matches(rat));
}

void CollectionFilterTests::groupsByFolder()
{
    const QString root = QDir::cleanPath(QStringLiteral("/c"));
    const CollectionEntry rat = entry(QStringLiteral("rat"), {}, QStringLiteral("/c/rat.json"));
    const CollectionEntry bear = entry(QStringLiteral("bear"), {}, QStringLiteral("/c/beasts/bear.json"));
    const CollectionEntry wolf = entry(QStringLiteral("Wolf"), {}, QStringLiteral("/c/beasts/wolf.json"));
    const CollectionEntry shark = entry(QStringLiteral("Shark"), {}, QStringLiteral("/c/Aquatic/shark.json"));
    const CollectionEntry cat = entry(QStringLiteral("Cat"), {}, QStringLiteral("/c/cat.json"));
    const monster::CollectionGroup top = monster::groupByFolder(root, {&wolf, &rat, &shark, &bear, &cat});
    QStringList lines;
    describe(top, 0, lines);
    QCOMPARE(lines.join(QLatin1Char('\n')), QStringLiteral("Aquatic/\n  Shark\nbeasts/\n  bear\n  Wolf\nCat\nrat"));
    QVERIFY(!top.isEmpty());
    QCOMPARE(top.name, QString());
}

void CollectionFilterTests::groupsDeepFoldersByPath()
{
    const CollectionEntry deep = entry(QStringLiteral("Deep"), {}, QStringLiteral("/c/a/b/c/d/e/deep.json"));
    const CollectionEntry three = entry(QStringLiteral("Three"), {}, QStringLiteral("/c/a/b/c/three.json"));
    QStringList lines;
    describe(monster::groupByFolder(QStringLiteral("/c"), {&deep, &three}), 0, lines);
    QCOMPARE(lines.join(QLatin1Char('\n')), QStringLiteral("a/\n  b/\n    c/\n      Three\n    c/d/e/\n      Deep"));
    lines.clear();
    describe(monster::groupByFolder(QStringLiteral("/c"), {&deep}, 1), 0, lines);
    QCOMPARE(lines.join(QLatin1Char('\n')), QStringLiteral("a/b/c/d/e/\n  Deep"));
}

void CollectionFilterTests::groupsEmpty()
{
    QVERIFY(monster::groupByFolder(QStringLiteral("/c"), {}).isEmpty());
}

QTEST_MAIN(CollectionFilterTests)
#include "CollectionFilterTests.moc"
