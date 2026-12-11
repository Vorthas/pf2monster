// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Model/CollectionFilter.h"

#include "Model/Tags.h"

#include <QDir>
#include <QFileInfo>

#include <algorithm>
#include <functional>
#include <map>
#include <memory>

namespace monster
{
    void CollectionFilter::setClicks(Clicks clicks)
    {
        clicks_ = clicks;
        if (clicks_ == Clicks::Tree)
        {
            spreadChecks();
        }
    }

    void CollectionFilter::setTags(const QStringList &all)
    {
        tagKeys_ = tagTreeKeys(all);
        plainTagKeys_.clear();
        for (const QString &tag : all)
        {
            plainTagKeys_.insert(tagKey(tag));
        }
        checked_.removeIf([this](const QString &key) { return !tagKeys_.contains(key); });
        excluded_.removeIf([this](const QString &key) { return !tagKeys_.contains(key); });
        if (clicks_ == Clicks::Tree)
        {
            spreadChecks(); // tags new inside a checked namespace
        }
    }

    void CollectionFilter::setText(const QString &text)
    {
        words_.clear();
        typedExclusions_.clear();
        for (const QString &word : text.split(QLatin1Char(' '), Qt::SkipEmptyParts))
        {
            if (!isExclusionMark(word.front()))
            {
                words_ << word;
            }
            // A lone mark does nothing.
            else if (const QString key = tagKey(word.mid(1)); !key.isEmpty())
            {
                typedExclusions_ << key;
            }
        }
    }

    void CollectionFilter::click(const QString &key)
    {
        if (!lockReason(key).isEmpty())
        {
            return;
        }
        if (clicks_ == Clicks::Tree)
        {
            clickBox(key);
        }
        else
        {
            clickChip(key);
        }
    }

    void CollectionFilter::clickChip(const QString &key)
    {
        const QString inside = key + QLatin1Char(':');
        if (checked_.contains(key) && !isExcluded(key))
        {
            checked_.removeAll(key);
            checked_.removeIf([&](const QString &checked) { return checked.startsWith(inside); });
            excluded_.removeIf([&](const QString &excluded) { return excluded.startsWith(inside); });
            excluded_ << key;
        }
        else if (excluded_.contains(key))
        {
            excluded_.removeAll(key);
        }
        else
        {
            checked_ << key;
        }
    }

    void CollectionFilter::clickBox(const QString &key)
    {
        // From the state the box had, not what Qt just showed.
        const QString inside = key + QLatin1Char(':');
        const bool wasChecked = checked_.contains(key);
        checked_.removeIf([&](const QString &checked) { return checked == key || checked.startsWith(inside); });
        if (excluded_.contains(key))
        {
            excluded_.removeAll(key);
        }
        else if (wasChecked)
        {
            // The namespaces above stay checked: the exclusion is an
            // exception inside them, as typing it would be.
            excluded_.removeIf([&](const QString &excluded) { return excluded.startsWith(inside); });
            excluded_ << key;
        }
        else
        {
            checked_ << key;
        }
        spreadChecks();
    }

    void CollectionFilter::clear()
    {
        checked_.clear();
        excluded_.clear();
    }

    // A namespace that is a tag too isn't checked by what's inside, as that
    // would add the files tagged with it.
    void CollectionFilter::spreadChecks()
    {
        QSet<QString> checked(checked_.begin(), checked_.end());
        for (const QString &key : tagKeys_)
        {
            for (QString above = key; above.contains(QLatin1Char(':'));)
            {
                above = above.section(QLatin1Char(':'), 0, -2);
                if (checked.contains(above))
                {
                    if (!isExcluded(key)) // an exclusion inside stays one
                    {
                        checked.insert(key);
                    }
                    break;
                }
            }
        }
        // Deepest namespaces first, so a check can climb several levels.
        QStringList namespaces;
        for (const QString &key : tagKeys_)
        {
            if (!plainTagKeys_.contains(key))
            {
                namespaces << key;
            }
        }
        std::sort(namespaces.begin(), namespaces.end(), [](const QString &a, const QString &b) {
            return a.count(QLatin1Char(':')) > b.count(QLatin1Char(':'));
        });
        for (const QString &space : namespaces)
        {
            const QString inside = space + QLatin1Char(':');
            bool all = true;
            for (const QString &key : tagKeys_)
            {
                if (key.startsWith(inside) && !key.mid(inside.size()).contains(QLatin1Char(':')) &&
                    !checked.contains(key))
                {
                    all = false;
                    break;
                }
            }
            if (all)
            {
                checked.insert(space);
            }
        }
        for (const QString &key : checked)
        {
            if (!checked_.contains(key))
            {
                checked_ << key;
            }
        }
    }

    CollectionFilter::TagState CollectionFilter::state(const QString &key) const
    {
        if (isExcluded(key))
        {
            return TagState::Excluded;
        }
        if (checked_.contains(key))
        {
            return TagState::Checked;
        }
        const QString inside = key + QLatin1Char(':');
        if (std::any_of(checked_.begin(), checked_.end(),
                        [&](const QString &checked) { return checked.startsWith(inside); }))
        {
            return TagState::PartlyChecked;
        }
        return TagState::Off;
    }

    QString CollectionFilter::lockReason(const QString &key) const
    {
        for (const QString &typed : typedExclusions_)
        {
            if (tagsContainRun({key}, typed))
            {
                return tr("Excluded by filter");
            }
        }
        for (const QString &excluded : excluded_)
        {
            if (excluded != key && tagWithin(key, excluded))
            {
                return tr("Excluded with %1").arg(excluded);
            }
        }
        return QString();
    }

    bool CollectionFilter::isExcluded(const QString &key) const
    {
        return excluded_.contains(key) || !lockReason(key).isEmpty();
    }

    bool CollectionFilter::matches(const CollectionEntry &entry) const
    {
        // Tags clicked to excluded hide every file with them (or inside).
        for (const QString &tag : entry.tags)
        {
            if (std::any_of(excluded_.begin(), excluded_.end(),
                            [&](const QString &key) { return tagWithin(tag, key); }))
            {
                return false;
            }
        }
        if (!tagsMatch(entry.tags, checked_))
        {
            return false;
        }
        // "!ghost" hides any tag with a ghost part, at any depth.
        for (const QString &key : typedExclusions_)
        {
            if (tagsContainRun(entry.tags, key))
            {
                return false;
            }
        }
        const QString haystack = QStringList{entry.name, entry.traits, entry.tags.join(QLatin1Char(' ')),
                                             QFileInfo(entry.path).fileName()}
                                     .join(QLatin1Char(' '));
        for (const QString &word : words_)
        {
            // A word naming a tag or namespace ("environment:",
            // "environment:ocean") matches it and everything inside; other
            // words match any text.
            if (word.contains(QLatin1Char(':')))
            {
                if (const QString key = tagKey(word); tagKeys_.contains(key))
                {
                    if (std::none_of(entry.tags.begin(), entry.tags.end(),
                                     [&](const QString &tag) { return tagWithin(tag, key); }))
                    {
                        return false;
                    }
                    continue;
                }
            }
            if (!haystack.contains(word, Qt::CaseInsensitive))
            {
                return false;
            }
        }
        return true;
    }

    CollectionGroup groupByFolder(const QString &root, const std::vector<const CollectionEntry *> &entries,
                                  int maxDepth)
    {
        struct CaseInsensitiveLess
        {
            bool operator()(const QString &a, const QString &b) const
            {
                const int order = QString::compare(a, b, Qt::CaseInsensitive);
                return order != 0 ? order < 0 : a < b; // "a" and "A" stay apart
            }
        };
        struct Node
        {
            std::map<QString, std::unique_ptr<Node>, CaseInsensitiveLess> folders;
            std::vector<const CollectionEntry *> entries;
        };
        Node top;
        const QDir dir(root);
        for (const CollectionEntry *entry : entries)
        {
            const QString path = dir.relativeFilePath(QFileInfo(entry->path).absolutePath());
            QStringList parts = path == QLatin1String(".") ? QStringList() : path.split(QLatin1Char('/'));
            if (parts.size() > maxDepth)
            {
                // The deepest group gets the rest of the path as its name.
                const QString rest = parts.mid(maxDepth - 1).join(QLatin1Char('/'));
                parts = parts.mid(0, maxDepth - 1);
                parts.append(rest);
            }
            Node *node = &top;
            for (const QString &part : parts)
            {
                std::unique_ptr<Node> &child = node->folders[part];
                if (!child)
                {
                    child = std::make_unique<Node>();
                }
                node = child.get();
            }
            node->entries.push_back(entry);
        }
        const std::function<CollectionGroup(const QString &, Node &)> group = [&](const QString &name, Node &node) {
            CollectionGroup result;
            result.name = name;
            for (auto &[folder, child] : node.folders)
            {
                result.folders.push_back(group(folder, *child));
            }
            std::sort(node.entries.begin(), node.entries.end(), [](const CollectionEntry *a, const CollectionEntry *b) {
                return QString::compare(a->name, b->name, Qt::CaseInsensitive) < 0;
            });
            result.entries = std::move(node.entries);
            return result;
        };
        return group(QString(), top);
    }
} // namespace monster
