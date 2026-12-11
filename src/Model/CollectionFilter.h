// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include <QCoreApplication>
#include <QSet>
#include <QString>
#include <QStringList>

#include <vector>

namespace monster
{
    // A creature or hazard file of the Collection, as the list, Find and
    // the Collection menu show it.
    struct CollectionEntry
    {
        QString path;
        QString name;
        QString level;
        QStringList tags; // the file's, then builtInTag if any
        QString traits;
        // A hazard's "hazard:simple" or "hazard:complex" (plan 13): for
        // finding, not in the file.
        QString builtInTag;
    };

    // What narrows the Collection down: the Tags clicked to checked or
    // excluded (namespaced tags: Model/Tags.h) and the filter box's words.
    // The list panel shows the tags as chips, Find as a tree of boxes; each
    // has its own click cycle (the user, 2026-12-10: both kept), and they
    // match alike.
    class CollectionFilter
    {
        Q_DECLARE_TR_FUNCTIONS(CollectionFilter)

    public:
        // Which click cycle click() follows.
        enum class Clicks
        {
            // Chips: off -> checked -> excluded -> off. Excluding clears
            // what was checked or excluded inside; a chip inside a checked
            // namespace is checked by a click.
            Chips,
            // Boxes, as in a file tree: a checked namespace checks
            // everything inside it, and one no file has as a tag itself is
            // checked once everything inside it is. Inside a checked
            // namespace a click excludes a tag (the rest stays checked),
            // the next checks it again.
            Tree,
        };
        enum class TagState
        {
            Off,
            Checked,
            PartlyChecked, // a namespace with something checked inside
            Excluded,
        };

        explicit CollectionFilter(Clicks clicks = Clicks::Chips) : clicks_(clicks) {}
        void setClicks(Clicks clicks);

        // The Collection's tags, as its files write them: checks and
        // exclusions on tags no file has any more go.
        void setTags(const QStringList &all);
        // Every tag and namespace in the Collection (keys, see tagKey()).
        const QSet<QString> &tagKeys() const { return tagKeys_; }

        // The filter box's text: words to find in the name, traits, tags
        // and file name; "environment:" for a namespace or tag; "!ghost"
        // (or ~ -) to leave out tags with that part anywhere in them.
        void setText(const QString &text);

        // The user clicked tag (or namespace) `key`; nothing if it's locked.
        void click(const QString &key);
        // No tag checked or excluded.
        void clear();
        bool hasTagSelection() const { return !checked_.isEmpty() || !excluded_.isEmpty(); }

        TagState state(const QString &key) const;
        // Why a tag is excluded without being clickable ("Excluded by
        // filter", "Excluded with environment"); empty if it isn't.
        QString lockReason(const QString &key) const;

        // Whether the filter lets `entry` through.
        bool matches(const CollectionEntry &entry) const;

    private:
        bool isExcluded(const QString &key) const;
        void clickChip(const QString &key);
        void clickBox(const QString &key);
        // Tree clicks: checks go down into checked namespaces and up to
        // namespaces with everything inside checked.
        void spreadChecks();

        Clicks clicks_;
        QStringList checked_;  // keys
        QStringList excluded_; // keys clicked to excluded
        QSet<QString> tagKeys_;      // every tag and namespace
        QSet<QString> plainTagKeys_; // those some file has as a tag itself
        QStringList words_;          // the filter text's words but exclusions
        QStringList typedExclusions_; // "!ghost" -> "ghost"
    };

    // A Collection folder's group: its subfolders' groups (by name, ignoring
    // case) and its own entries (by name).
    struct CollectionGroup
    {
        QString name;
        std::vector<CollectionGroup> folders;
        std::vector<const CollectionEntry *> entries;

        bool isEmpty() const { return folders.empty() && entries.empty(); }
    };

    // `entries` grouped by the folders under `root` they're in, `maxDepth`
    // levels deep; a deeper folder is a group at the last level named by
    // the rest of its path ("Mercenary/Elite" beside "Mercenary"). Only
    // folders with entries get a group.
    CollectionGroup groupByFolder(const QString &root, const std::vector<const CollectionEntry *> &entries,
                                  int maxDepth = 3);
} // namespace monster
