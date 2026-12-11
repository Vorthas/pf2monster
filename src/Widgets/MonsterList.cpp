// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Widgets/MonsterList.h"

#include "Model/Monster.h"
#include "Model/Tags.h"
#include "Widgets/TagCompleter.h"

#include <QContextMenuEvent>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QListWidget>
#include <QMap>
#include <QMenu>
#include <QSplitter>
#include <QTimer>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>

#include <functional>

namespace
{
    constexpr int kPathRole = Qt::UserRole;
    constexpr int kTagKeyRole = Qt::UserRole + 1; // chips and the tag tree
    // Monster files are a few kilobytes; anything far bigger isn't one.
    constexpr qint64 kMaxFileSize = 4 * 1024 * 1024;

    // Excluded tags' text: a red that reads on the view's background.
    QColor excludedColor(const QWidget *view)
    {
        return view->palette().color(QPalette::Base).lightness() < 128 ? QColor(255, 120, 120) : QColor(190, 0, 0);
    }

    QString levelText(const QJsonValue &level)
    {
        if (level.isDouble())
        {
            return QString::number(level.toInt());
        }
        return level.toString().trimmed();
    }
} // namespace

MonsterList::MonsterList(QWidget *parent) : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);

    filter_ = new QLineEdit;
    filter_->setPlaceholderText(tr("Filter: name, trait or tag"));
    filter_->setClearButtonEnabled(true);
    filterCompleter_ = new TagCompleter(filter_, TagCompleter::Mode::Filter);
    layout->addWidget(filter_);

    // Tags as chips that wrap: selecting some shows only monsters with
    // them (any one of a namespace's, Model/Tags.h).
    tags_ = new QListWidget;
    tags_->setFlow(QListView::LeftToRight);
    tags_->setWrapping(true);
    tags_->setResizeMode(QListView::Adjust);
    tags_->setSelectionMode(QAbstractItemView::MultiSelection);
    tags_->setSpacing(2);
    tags_->setMaximumHeight(fontMetrics().height() * 4);
    tags_->setToolTip(tr("Click a tag to show only creatures and hazards with it, again to hide\n"
                         "the ones with it (struck through), a third time to clear it\n"
                         "(of tags in one namespace, such as environment:..., any one will do)"));
    layout->addWidget(tags_);

    tree_ = new QTreeWidget;
    tree_->setColumnCount(2);
    tree_->setHeaderLabels({tr("Creature or Hazard"), tr("Level")});
    tree_->header()->setStretchLastSection(false);
    tree_->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    tree_->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    tree_->setRootIsDecorated(true);
    tree_->setUniformRowHeights(true);
    layout->addWidget(tree_, 1);

    // Typed exclusions ("!ghost") show on the tags too.
    connect(filter_, &QLineEdit::textChanged, this, [this](const QString &text) {
        collectionFilter_.setText(text);
        updateChips();
        updateTagChecks();
        rebuildTree();
    });
    // Enter in the filter opens the first monster it shows.
    connect(filter_, &QLineEdit::returnPressed, this, [this] {
        for (QTreeWidgetItemIterator it(tree_); *it; ++it)
        {
            const QString path = (*it)->data(0, kPathRole).toString();
            if (!path.isEmpty())
            {
                emit monsterActivated(path);
                return;
            }
        }
    });
    // A click cycles a chip: off -> selected (checked) -> excluded -> off.
    // Qt only toggles the selection, so the chip whose selection no longer
    // shows its state is the one clicked.
    connect(tags_, &QListWidget::itemSelectionChanged, this, [this] {
        for (int row = 0; row < tags_->count(); ++row)
        {
            const QListWidgetItem *item = tags_->item(row);
            const QString key = item->data(kTagKeyRole).toString();
            const bool shown = collectionFilter_.state(key) == monster::CollectionFilter::TagState::Checked;
            if (item->isSelected() != shown)
            {
                collectionFilter_.click(key); // a locked one stays as it is
            }
        }
        updateChips();
        rebuildTree();
    });
    // A click or the keyboard picks a monster.
    connect(tree_, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *item) {
        if (!tree_->signalsBlocked() && item)
        {
            const QString path = item->data(0, kPathRole).toString();
            if (!path.isEmpty() && path != current_)
            {
                emit monsterActivated(path);
            }
        }
    });

    watcher_ = new QFileSystemWatcher(this);
    rescanTimer_ = new QTimer(this);
    rescanTimer_->setSingleShot(true);
    rescanTimer_->setInterval(300);
    connect(rescanTimer_, &QTimer::timeout, this, &MonsterList::rescan);
    connect(watcher_, &QFileSystemWatcher::directoryChanged, rescanTimer_,
            qOverload<>(&QTimer::start));
}

void MonsterList::setFolder(const QString &folder)
{
    folder_ = QDir(folder).absolutePath();
    rescan();
}

bool MonsterList::readEntry(const QString &path, Entry *entry)
{
    QFile file(path);
    if (file.size() > kMaxFileSize || !file.open(QIODevice::ReadOnly))
    {
        return false;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    const QJsonObject json = doc.object();
    // The website's monsters always have these.
    if (!doc.isObject() || !json.contains(QLatin1String("name")) ||
        !json.contains(QLatin1String("level")))
    {
        return false;
    }
    if (entry)
    {
        entry->path = QFileInfo(path).absoluteFilePath();
        entry->name = json.value(QLatin1String("name")).toString().trimmed();
        if (entry->name.isEmpty())
        {
            entry->name = QFileInfo(path).completeBaseName();
        }
        entry->level = levelText(json.value(QLatin1String("level")));
        entry->tags.clear();
        for (const QJsonValue &tag : json.value(QLatin1String("tags")).toArray())
        {
            if (const QString t = tag.toString().trimmed(); !t.isEmpty())
            {
                entry->tags << t;
            }
        }
        entry->traits = json.value(QLatin1String("traits")).toString();
        // Hazards get a built-in tag for finding them ("hazard:simple",
        // "hazard:complex"; plan 13), kept here only, never in the file.
        if (json.value(QLatin1String("type")).toString().compare(monster::kHazardType, Qt::CaseInsensitive) == 0)
        {
            const QJsonObject own = json.value(QLatin1String("pf2monster")).toObject();
            const bool complex =
                monster::Hazard::fromJson(own.value(QLatin1String("hazard")).toObject(), entry->traits).complex;
            entry->builtInTag = complex ? QStringLiteral("hazard:complex") : QStringLiteral("hazard:simple");
            entry->tags << entry->builtInTag;
        }
    }
    return true;
}

void MonsterList::rescan()
{
    entries_.clear();
    if (!watcher_->directories().isEmpty())
    {
        watcher_->removePaths(watcher_->directories());
    }
    if (folder_.isEmpty() || !QDir(folder_).exists())
    {
        rebuildTags();
        rebuildTree();
        return;
    }
    QStringList folders{folder_};
    QDirIterator dirs(folder_, QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (dirs.hasNext())
    {
        folders << dirs.next();
    }
    watcher_->addPaths(folders);

    QDirIterator files(folder_, {QStringLiteral("*.json"), QStringLiteral("*.JSON")}, QDir::Files,
                       QDirIterator::Subdirectories);
    while (files.hasNext())
    {
        Entry entry;
        if (readEntry(files.next(), &entry))
        {
            entries_.push_back(entry);
        }
    }
    rebuildTags();
    rebuildTree();
}

void MonsterList::setCurrent(const QString &path)
{
    current_ = path.isEmpty() ? QString() : QFileInfo(path).absoluteFilePath();
    const QSignalBlocker block(tree_);
    tree_->setCurrentItem(nullptr);
    for (QTreeWidgetItemIterator it(tree_); *it; ++it)
    {
        if ((*it)->data(0, kPathRole).toString() == current_)
        {
            tree_->setCurrentItem(*it);
            tree_->scrollToItem(*it);
            break;
        }
    }
}

void MonsterList::useTagTree()
{
    if (tagTree_)
    {
        return;
    }
    tagTree_ = new QTreeWidget;
    tagTree_->setHeaderHidden(true);
    tagTree_->setUniformRowHeights(true);
    tagTree_->setToolTip(tr("Click a tag's box to show only creatures and hazards with it, again to hide\n"
                            "the ones with it (struck through), a third time to clear it\n"
                            "(of tags in one namespace, such as environment:..., any one will do;\n"
                            "a namespace means any tag in it)\n"
                            "Inside a checked namespace, a click hides a tag or brings it back,\n"
                            "and the rest of the namespace stays shown"));
    tagTree_->setContextMenuPolicy(Qt::CustomContextMenu);
    tagSplitter_ = new QSplitter(Qt::Horizontal);
    tagSplitter_->setChildrenCollapsible(false);
    auto *box = static_cast<QVBoxLayout *>(layout());
    box->removeWidget(tree_);
    tagSplitter_->addWidget(tagTree_);
    tagSplitter_->addWidget(tree_);
    tagSplitter_->setStretchFactor(0, 1);
    tagSplitter_->setStretchFactor(1, 2);
    box->addWidget(tagSplitter_, 1);

    connect(tagTree_, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem *item) {
        // A click cycles a box (CollectionFilter::Clicks::Tree), from the
        // state it had, not what Qt just set; a locked one is put back.
        collectionFilter_.click(item->data(0, kTagKeyRole).toString());
        updateTagChecks();
        rebuildTree();
    });
    connect(tagTree_, &QTreeWidget::itemExpanded, this, [this](QTreeWidgetItem *item) {
        expandedTags_.insert(item->data(0, kTagKeyRole).toString());
    });
    connect(tagTree_, &QTreeWidget::itemCollapsed, this, [this](QTreeWidgetItem *item) {
        expandedTags_.remove(item->data(0, kTagKeyRole).toString());
    });
    // Checks can hide in closed namespaces: one way to clear them all.
    connect(tagTree_, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        QMenu menu(tagTree_);
        QAction *clear = menu.addAction(tr("Clear Tag Selection"), this, [this] {
            collectionFilter_.clear();
            updateTagChecks();
            rebuildTree();
        });
        clear->setEnabled(collectionFilter_.hasTagSelection());
        menu.exec(tagTree_->viewport()->mapToGlobal(pos));
    });
    tags_->hide();
    collectionFilter_.setClicks(monster::CollectionFilter::Clicks::Tree);
    rebuildTags();
    rebuildTree();
}

QStringList MonsterList::allTags(bool builtIn) const
{
    QStringList all;
    for (const Entry &entry : entries_)
    {
        for (const QString &tag : entry.tags)
        {
            if (builtIn || tag != entry.builtInTag)
            {
                all << tag;
            }
        }
    }
    return all;
}

void MonsterList::rebuildTags()
{
    const QStringList all = allTags(true);
    filterCompleter_->setTags(all);
    emit tagsChanged();
    // Checks on tags no monster has any more go.
    collectionFilter_.setTags(all);

    if (tagTree_)
    {
        fillTagTree(all);
        tagTree_->setVisible(!collectionFilter_.tagKeys().isEmpty());
        return;
    }
    QMap<QString, QString> chips; // key -> as first written, tidied ("environment:cave")
    for (const QString &tag : all)
    {
        if (const QString key = monster::tagKey(tag); !key.isEmpty() && !chips.contains(key))
        {
            chips.insert(key, monster::tagPath(tag).join(QLatin1Char(':')));
        }
    }
    const QSignalBlocker block(tags_);
    tags_->clear();
    for (auto it = chips.begin(); it != chips.end(); ++it)
    {
        auto *item = new QListWidgetItem(it.value(), tags_);
        item->setData(kTagKeyRole, it.key());
    }
    updateChips();
    tags_->setVisible(!chips.isEmpty());
}

// Each level sorted by name; namespaces open as the user left them.
void MonsterList::fillTagTree(const QStringList &all)
{
    const QSignalBlocker block(tagTree_);
    tagTree_->clear();
    const auto add = [this](const auto &self, QTreeWidgetItem *parent,
                            const std::vector<monster::TagNode> &nodes) -> void {
        for (const monster::TagNode &node : nodes)
        {
            auto *item = parent ? new QTreeWidgetItem(parent, {node.name})
                                : new QTreeWidgetItem(tagTree_, {node.name});
            item->setData(0, kTagKeyRole, node.key);
            item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
            item->setCheckState(0, Qt::Unchecked);
            self(self, item, node.children);
            item->setExpanded(expandedTags_.contains(node.key));
        }
    };
    add(add, nullptr, monster::tagTree(all));
    updateTagChecks();
}

// Checked for a checked tag or namespace, partly checked for a namespace
// with something checked inside it.
void MonsterList::updateTagChecks()
{
    if (!tagTree_)
    {
        return;
    }
    const QSignalBlocker block(tagTree_);
    for (QTreeWidgetItemIterator it(tagTree_); *it; ++it)
    {
        const QString key = (*it)->data(0, kTagKeyRole).toString();
        using TagState = monster::CollectionFilter::TagState;
        const TagState state = collectionFilter_.state(key);
        if (state == TagState::Excluded)
        {
            (*it)->setCheckState(0, Qt::Unchecked);
            showExcluded(*it, collectionFilter_.lockReason(key));
            continue;
        }
        clearExcludedLook(*it);
        (*it)->setCheckState(0, state == TagState::Checked         ? Qt::Checked
                                : state == TagState::PartlyChecked ? Qt::PartiallyChecked
                                                                   : Qt::Unchecked);
    }
}

// Selected for a checked tag; excluded ones unselected and struck through.
void MonsterList::updateChips()
{
    if (tagTree_)
    {
        return;
    }
    const QSignalBlocker block(tags_);
    for (int row = 0; row < tags_->count(); ++row)
    {
        QListWidgetItem *item = tags_->item(row);
        const QString key = item->data(kTagKeyRole).toString();
        const monster::CollectionFilter::TagState state = collectionFilter_.state(key);
        if (state == monster::CollectionFilter::TagState::Excluded)
        {
            item->setSelected(false);
            showExcluded(item, collectionFilter_.lockReason(key));
        }
        else
        {
            item->setSelected(state == monster::CollectionFilter::TagState::Checked);
            clearExcludedLook(item);
        }
    }
}

void MonsterList::showExcluded(QTreeWidgetItem *item, const QString &reason)
{
    QFont font = tagTree_->font();
    font.setStrikeOut(true);
    item->setFont(0, font);
    item->setForeground(0, excludedColor(tagTree_));
    item->setToolTip(0, reason);
}

void MonsterList::showExcluded(QListWidgetItem *item, const QString &reason)
{
    QFont font = tags_->font();
    font.setStrikeOut(true);
    item->setFont(font);
    item->setForeground(excludedColor(tags_));
    item->setToolTip(reason);
}

// Back to the view's own look (and its tooltip).
void MonsterList::clearExcludedLook(QTreeWidgetItem *item)
{
    item->setData(0, Qt::FontRole, QVariant());
    item->setData(0, Qt::ForegroundRole, QVariant());
    item->setData(0, Qt::ToolTipRole, QVariant());
}

void MonsterList::clearExcludedLook(QListWidgetItem *item)
{
    item->setData(Qt::FontRole, QVariant());
    item->setData(Qt::ForegroundRole, QVariant());
    item->setData(Qt::ToolTipRole, QVariant());
}

// A group per subfolder, then the monsters in the folder itself (folders
// first, as in a file manager), each sorted by name. Three levels deep, as in
// the Collection menu ("Humanoid / Human / Mercenary"); deeper folders get a
// group at the third level named by their path ("Mercenary/Elite" beside
// "Mercenary"). Only those matching the filter and selected tags.
void MonsterList::rebuildTree()
{
    const QSignalBlocker block(tree_);
    tree_->clear();
    std::vector<const Entry *> shownEntries;
    for (const Entry &entry : entries_)
    {
        if (collectionFilter_.matches(entry))
        {
            shownEntries.push_back(&entry);
        }
    }
    const monster::CollectionGroup top = monster::groupByFolder(folder_, shownEntries);
    QTreeWidgetItem *currentItem = nullptr;
    // A folder's row: bold, not selectable, open.
    const auto addFolder = [](QTreeWidgetItem *item) {
        QFont bold = item->font(0);
        bold.setBold(true);
        item->setFont(0, bold);
        item->setFlags(Qt::ItemIsEnabled);
        item->setExpanded(true);
        return item;
    };
    const auto addEntries = [&](QTreeWidgetItem *parent, const std::vector<const Entry *> &group) {
        for (const Entry *entry : group)
        {
            auto *item = parent ? new QTreeWidgetItem(parent, {entry->name, entry->level})
                                : new QTreeWidgetItem(tree_, {entry->name, entry->level});
            item->setData(0, kPathRole, entry->path);
            item->setTextAlignment(1, Qt::AlignRight);
            QString tip = QDir::toNativeSeparators(entry->path);
            if (!entry->tags.isEmpty())
            {
                tip += QLatin1Char('\n') + tr("Tags: %1").arg(entry->tags.join(QStringLiteral(", ")));
            }
            item->setToolTip(0, tip);
            if (entry->path == current_)
            {
                currentItem = item;
            }
        }
    };
    const std::function<void(QTreeWidgetItem *, const monster::CollectionGroup &)> addGroup =
        [&](QTreeWidgetItem *parent, const monster::CollectionGroup &group) {
            for (const monster::CollectionGroup &folder : group.folders)
            {
                addGroup(addFolder(parent ? new QTreeWidgetItem(parent, {folder.name})
                                          : new QTreeWidgetItem(tree_, {folder.name})),
                         folder);
            }
            addEntries(parent, group.entries);
        };
    addGroup(nullptr, top);
    // How many the filter and tags let through (all of them without one).
    tree_->setHeaderLabels(
        {tr("Creature or Hazard (%1)").arg(static_cast<int>(shownEntries.size())), tr("Level")});
    if (currentItem)
    {
        tree_->setCurrentItem(currentItem);
    }
    // Lay out now. Left to Qt, the Level column (ResizeToContents) does it
    // from inside the header's paint, where the repaint of the list it asks
    // for gets lost: only rows already marked (the old current one) were
    // redrawn, and the rest kept the unfiltered list.
    tree_->doItemsLayout();
}

void MonsterList::contextMenuEvent(QContextMenuEvent *event)
{
    if (contextActions_.isEmpty())
    {
        return;
    }
    QMenu menu(this);
    menu.addActions(contextActions_);
    menu.exec(event->globalPos());
}
