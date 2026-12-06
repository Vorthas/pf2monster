// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Model/Changes/Attributes.h"

#include "Model/Adjustments.h"

#include <QJsonArray>

namespace monster::changes
{
    void read(Attributes &part, const QJsonObject &changes)
    {
        const QJsonObject mins = changes.value(QStringLiteral("attributeMin")).toObject();
        for (auto it = mins.begin(); it != mins.end(); ++it)
        {
            part.attributeMin.emplace_back(it.key(), it.value().toInt());
        }
        part.items = readStrings(changes.value(QStringLiteral("items")));
        for (const QJsonValue &v : changes.value(QStringLiteral("attributes")).toArray())
        {
            const QJsonObject o = v.toObject();
            Attributes::AttributeChange change;
            change.attribute = o.value(QStringLiteral("attribute")).toString().trimmed().toLower();
            if (o.contains(QStringLiteral("set")))
            {
                change.set = o.value(QStringLiteral("set")).toInt();
            }
            change.change = o.value(QStringLiteral("change")).toInt();
            if (o.contains(QStringLiteral("min")))
            {
                change.min = o.value(QStringLiteral("min")).toInt();
            }
            if (o.contains(QStringLiteral("max")))
            {
                change.max = o.value(QStringLiteral("max")).toInt();
            }
            if (!change.attribute.isEmpty())
            {
                part.attributeChanges.push_back(change);
            }
        }
        const QJsonObject set = changes.value(QStringLiteral("attributeSet")).toObject();
        for (auto it = set.begin(); it != set.end(); ++it)
        {
            part.attributeSet.emplace_back(it.key(), it.value().toInt());
        }
    }

    void applyItems(const Attributes &part, Context &c)
    {
        Monster &m = c.m;
        const ChoiceText &choice = c.choice;
        for (const QString &listed : part.items)
        {
            const QString item = expandChoices(listed, choice);
            if (!item.isEmpty() && !m.items.contains(item, Qt::CaseInsensitive))
            {
                m.items = m.items.trimmed().isEmpty() ? item : m.items.trimmed() + QStringLiteral(", ") + item;
            }
        }
    }

    void applyAttributes(const Attributes &part, Context &c)
    {
        Monster &m = c.m;
        for (const auto &[key, least] : part.attributeMin)
        {
            Stat &stat = m.stat(key);
            if (const std::optional<int> n = stat.value.number(); n && *n < least)
            {
                stat.value = Value(least);
            }
        }
        for (const auto &[key, value] : part.attributeSet)
        {
            m.stat(key).value = Value(value);
        }
        for (const Attributes::AttributeChange &c : part.attributeChanges)
        {
            if (std::find(kAbilities.begin(), kAbilities.end(), c.attribute) == kAbilities.end())
            {
                continue;
            }
            Stat &stat = m.stat(c.attribute);
            if (c.set)
            {
                stat.value = Value(*c.set);
                continue;
            }
            const std::optional<int> old = stat.value.number();
            if (!old)
            {
                continue;
            }
            int value = *old + c.change;
            // Stopped at the limit, unless it was past it already.
            if (c.min && value < *c.min)
            {
                value = std::min(*old, *c.min);
            }
            if (c.max && value > *c.max)
            {
                value = std::max(*old, *c.max);
            }
            // As written ("+3" -> "+4").
            stat.value = add(stat.value, value - *old);
        }
    }
} // namespace monster::changes
