// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Model/Changes/Traits.h"

#include "Model/Adjustments.h"
#include "Model/Benchmarks.h"
#include "Model/Catalogue.h"

#include <QJsonArray>

namespace monster::changes
{
    namespace
    {
        // Animal -> beast: the creature type, or a trait.
        void replaceTrait(Monster &m, const QString &from, const QString &to)
        {
            if (m.type.trimmed().compare(from, Qt::CaseInsensitive) == 0)
            {
                m.type = to;
                return;
            }
            auto [items, rest] = splitList(m.traits);
            if (const qsizetype at = findItem(items, from); at >= 0 && items[at].compare(from, Qt::CaseInsensitive) == 0)
            {
                items.removeAt(at);
                m.traits = joinList(items, rest);
                if (findItem(items, to) < 0)
                {
                    addMissing(m.traits, to);
                    m.addedTraits << to;
                }
            }
        }

        // A trait swapped for another, or the other added (see
        // Modifier::replaceOrAdd).
        void replaceOrAddTrait(Monster &m, const QString &from, const QString &to)
        {
            if (m.type.trimmed().compare(from, Qt::CaseInsensitive) == 0)
            {
                m.type = to;
                return;
            }
            auto [items, rest] = splitList(m.traits);
            for (qsizetype i = 0; i < items.size(); ++i)
            {
                if (items[i].compare(from, Qt::CaseInsensitive) == 0)
                {
                    items.removeAt(i);
                    break;
                }
            }
            m.traits = joinList(items, rest);
            if (findItem(items, to) < 0 && m.type.trimmed().compare(to, Qt::CaseInsensitive) != 0)
            {
                addMissing(m.traits, to);
                m.addedTraits << to;
            }
        }

        // Every ancestry trait it has (its creature type too) becomes `to`,
        // or `to` is added if it has none (Modifier::replaceOrAdd's "any
        // ancestry").
        void replaceAncestry(Monster &m, const QString &to, const Catalogue &catalogue)
        {
            const QSet<QString> ancestries = catalogue.ancestryTraits();
            const QString key = to.trimmed().toLower();
            bool has = m.type.trimmed().compare(to, Qt::CaseInsensitive) == 0;
            if (!has && ancestries.contains(m.type.trimmed().toLower()))
            {
                m.type = to;
                has = true;
            }
            auto [items, rest] = splitList(m.traits);
            items.removeIf([&](const QString &t) {
                const QString trait = t.trimmed().toLower();
                return trait != key && ancestries.contains(trait);
            });
            m.traits = joinList(items, rest);
            if (!has && findItem(items, to) < 0)
            {
                addMissing(m.traits, to);
                m.addedTraits << to;
            }
        }

        // The traits of a life as a living creature (Monster Core's "such as
        // human and humanoid"): those and the ancestries, but not skeleton
        // (an ancestry, and the trait of undead skeletons).
        QSet<QString> livingTraits(const Catalogue &catalogue)
        {
            QSet<QString> set = catalogue.ancestryTraits();
            set.remove(QStringLiteral("skeleton"));
            set.insert(QStringLiteral("humanoid"));
            return set;
        }
    } // namespace

    void read(Traits &part, const QJsonObject &changes)
    {
        part.traits = readStrings(changes.value(QStringLiteral("traits")));
        part.removeTraits = readStrings(changes.value(QStringLiteral("removeTraits")));
        const QJsonObject replace = changes.value(QStringLiteral("replaceTraits")).toObject();
        for (auto it = replace.begin(); it != replace.end(); ++it)
        {
            part.replaceTraits.emplace_back(it.key(), it.value().toString());
        }
        const QJsonObject swaps = changes.value(QStringLiteral("replaceOrAdd")).toObject();
        for (auto it = swaps.begin(); it != swaps.end(); ++it)
        {
            // "dwarf", or {"to": "mutant", "when": "mutant"}.
            const QJsonObject o = it.value().toObject();
            part.replaceOrAdd.push_back({it.key(),
                                      it.value().isObject() ? o.value(QStringLiteral("to")).toString()
                                                            : it.value().toString(),
                                      o.value(QStringLiteral("when")).toString()});
        }
        part.removeLiving = changes.value(QStringLiteral("removeLiving")).toBool();
        part.livingType = changes.value(QStringLiteral("livingType")).toString();
    }

    void applyTraits(const Traits &part, Context &c)
    {
        Monster &m = c.m;
        for (const QString &trait : part.traits)
        {
            if (findItem(splitList(m.traits).first, trait) < 0 &&
                m.type.trimmed().compare(trait, Qt::CaseInsensitive) != 0)
            {
                addMissing(m.traits, trait);
                m.addedTraits << trait;
            }
        }
    }

    void applyRemoveTraits(const Traits &part, Context &c)
    {
        Monster &m = c.m;
        for (const QString &trait : part.removeTraits)
        {
            auto [items, rest] = splitList(m.traits);
            items.removeIf([&](const QString &t) { return t.compare(trait, Qt::CaseInsensitive) == 0; });
            m.traits = joinList(items, rest);
        }
    }

    void applyReplaceTraits(const Traits &part, Context &c)
    {
        Monster &m = c.m;
        const QJsonObject &options = c.options;
        const Catalogue &catalogue = c.catalogue;
        for (const auto &[from, to] : part.replaceTraits)
        {
            replaceTrait(m, from, to);
        }
        for (const auto &[from, to, when] : part.replaceOrAdd)
        {
            if (!chosen(options, when))
            {
                continue;
            }
            if (from.compare(kAnyAncestry, Qt::CaseInsensitive) == 0)
            {
                replaceAncestry(m, to, catalogue);
            }
            else
            {
                replaceOrAddTrait(m, from, to);
            }
        }
        if (part.removeLiving)
        {
            const QSet<QString> living = livingTraits(catalogue);
            auto [items, rest] = splitList(m.traits);
            items.removeIf([&](const QString &t) { return living.contains(t.trimmed().toLower()); });
            m.traits = joinList(items, rest);
            if (living.contains(m.type.trimmed().toLower()))
            {
                m.type = part.livingType.isEmpty() ? QStringLiteral("-") : part.livingType;
                m.addedTraits.removeAll(part.livingType);
                // Not also among the traits.
                auto [left, tail] = splitList(m.traits);
                left.removeIf([&](const QString &t) { return t.compare(part.livingType, Qt::CaseInsensitive) == 0; });
                m.traits = joinList(left, tail);
            }
        }
    }
} // namespace monster::changes
