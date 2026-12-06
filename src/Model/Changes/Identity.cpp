// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Model/Changes/Identity.h"

#include "Model/Adjustments.h"
#include "Model/Benchmarks.h"
#include "Model/Catalogue.h"
#include "Model/Mythic.h"

#include <QJsonArray>

namespace monster::changes
{
    namespace
    {
        void setReach(Monster &m, int lowest, int others)
        {
            auto reach = [&](const Strike &s) { return reachOf(s, m.size); };
            auto melee = isMelee;
            std::optional<int> least;
            for (const Strike &s : m.strikes)
            {
                if (melee(s) && (!least || reach(s) < *least))
                {
                    least = reach(s);
                }
            }
            for (Strike &s : m.strikes)
            {
                if (melee(s))
                {
                    setStrikeReach(s, reach(s) == *least ? lowest : others);
                }
            }
        }

        // Primeval: grows by `sizes` (Gargantuan at most); if that makes it
        // Huge or bigger, its melee Strikes' reach grows by `reach` feet.
        void grow(Monster &m, int sizes, int reach)
        {
            static const QStringList order{"tiny", "small", "medium", "large", "huge", "gargantuan"};
            const qsizetype at = order.indexOf(m.size.trimmed().toLower());
            if (at < 0 || sizes <= 0)
            {
                return;
            }
            const QString old = m.size;
            m.size = order.at(std::min<qsizetype>(at + sizes, order.size() - 1));
            // Only when growing makes it Huge or Gargantuan: one already
            // Gargantuan stays as it is.
            if (reach > 0 && m.size != old.trimmed().toLower() &&
                order.indexOf(m.size) >= order.indexOf(QStringLiteral("huge")))
            {
                for (Strike &s : m.strikes)
                {
                    if (isMelee(s))
                    {
                        setStrikeReach(s, reachOf(s, old) + reach);
                    }
                }
            }
        }

        // The rarity among the traits ("uncommon"), empty for common.
        void setRarity(Monster &m, const QString &how)
        {
            static const QStringList rarities{"uncommon", "rare", "unique"};
            auto [items, rest] = splitList(m.traits);
            qsizetype at = -1;
            QString current;
            for (qsizetype i = 0; i < items.size(); ++i)
            {
                if (rarities.contains(items[i].toLower()))
                {
                    at = i;
                    current = items[i].toLower();
                }
            }
            QString wanted = current;
            if (how == QLatin1String("raise"))
            {
                wanted = current.isEmpty() ? QStringLiteral("uncommon") : current == QLatin1String("uncommon") ? QStringLiteral("rare") : current;
            }
            else if (rarities.indexOf(how) > rarities.indexOf(current))
            {
                wanted = how;
            }
            if (wanted == current)
            {
                return;
            }
            wanted[0] = wanted[0].toUpper();
            if (at >= 0)
            {
                items[at] = wanted;
            }
            else
            {
                items.prepend(wanted); // first, as the website writes it
            }
            m.traits = joinList(items, rest);
        }
    } // namespace

    void read(Identity &part, const QJsonObject &changes)
    {
        part.level = readSteps(changes.value(QStringLiteral("level")));
        part.size = changes.value(QStringLiteral("size")).toString();
        if (const QJsonObject reach = changes.value(QStringLiteral("reach")).toObject(); !reach.isEmpty())
        {
            part.reachLowest = reach.value(QStringLiteral("lowest")).toInt();
            part.reachOthers = reach.value(QStringLiteral("others")).toInt();
        }
        part.rarity = changes.value(QStringLiteral("rarity")).toString();
        if (const QJsonObject grow = changes.value(QStringLiteral("grow")).toObject(); !grow.isEmpty())
        {
            part.grow = grow.value(QStringLiteral("sizes")).toInt();
            part.growReach = grow.value(QStringLiteral("reach")).toInt();
        }
    }

    void applyLevel(const Identity &part, Context &c)
    {
        int &level = c.level;
        const int before = c.before;
        level += stepFor(part.level, before);
    }

    void applyRarity(const Identity &part, Context &c)
    {
        Monster &m = c.m;
        if (!part.rarity.isEmpty())
        {
            setRarity(m, part.rarity);
        }
    }

    void applySizeAndReach(const Identity &part, Context &c)
    {
        Monster &m = c.m;
        if (part.reachLowest && part.reachOthers)
        {
            setReach(m, *part.reachLowest, *part.reachOthers); // at its size before the change
        }
        if (!part.size.isEmpty())
        {
            m.size = part.size;
        }
        grow(m, part.grow, part.growReach);
    }

    void applyPrefix(const Identity &part, Context &c)
    {
        Monster &m = c.m;
        const QJsonObject &options = c.options;
        const QString &name = c.name;
        const Modifier &mod = c.mod;
        const ChoiceText &choice = c.choice;
        // Before its abilities, which name the creature with it.
        const bool prefixed = mod.dialog != QLatin1String("mythic") || mythicPrefixName(name, options);
        // "Were{opt:animal|lower}" -> "Werewolf".
        QString prefix = part.prefix;
        if (prefix.contains(QLatin1String("{opt:")))
        {
            static const QRegularExpression opt(QStringLiteral(R"(\{opt:([^{}|]*)(?:\|[a-z]*)?\})"));
            for (auto it = opt.globalMatch(part.prefix); it.hasNext();)
            {
                const QRegularExpressionMatch match = it.next();
                prefix.replace(match.captured(0), choice(match.captured(1)).toLower());
            }
        }
        if (prefixed && !prefix.isEmpty() &&
            !m.name.startsWith(prefix + QLatin1Char(' '), Qt::CaseInsensitive))
        {
            m.name = prefix + QLatin1Char(' ') + m.name;
        }
    }
} // namespace monster::changes
