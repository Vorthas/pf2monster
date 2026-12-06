// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Model/Changes/Speeds.h"

#include "Model/Adjustments.h"
#include "Model/Benchmarks.h"

#include <QJsonArray>

namespace monster::changes
{
    namespace
    {
        // The index of the land Speed in a Speed list (the item that
        // starts with a number: "25 feet"), or -1.
        qsizetype landItem(const QStringList &items)
        {
            static const QRegularExpression leading(QStringLiteral(R"(^\d)"));
            for (qsizetype i = 0; i < items.size(); ++i)
            {
                if (leading.match(items[i]).hasMatch())
                {
                    return i;
                }
            }
            return -1;
        }

        // Lowers a Speed by `by` feet, to no less than 5 feet (the rounding
        // rule's minimum; one already slower stays): "fly" (the item that
        // starts with it), "land" (the one that starts with a number) or
        // "all" (every one). A Speed it doesn't have stays missing.
        void lowerSpeed(QString &speed, const QString &type, int by)
        {
            auto [items, rest] = splitList(speed);
            const bool all = type.compare(QLatin1String("all"), Qt::CaseInsensitive) == 0;
            const qsizetype only = type.compare(QLatin1String("land"), Qt::CaseInsensitive) == 0 ? landItem(items)
                                                                                                 : findItem(items, type);
            static const QRegularExpression number(QStringLiteral(R"(\d+)"));
            for (qsizetype i = 0; i < items.size(); ++i)
            {
                if (!all && i != only)
                {
                    continue;
                }
                const QRegularExpressionMatch match = number.match(items[i]);
                if (!match.hasMatch())
                {
                    continue; // "climb (see below)": left as written
                }
                const int feet = match.captured().toInt();
                const int lowered = std::max(std::min(feet, 5), feet - by);
                items[i].replace(match.capturedStart(), match.capturedLength(), QString::number(lowered));
            }
            speed = joinList(items, rest);
        }

        void deriveSpeed(Monster &m, const Speeds::DerivedSpeed &d)
        {
            auto [items, rest] = splitList(m.speed);
            auto feetOf = [&](const QString &type) -> std::optional<int> {
                const qsizetype at = type == QLatin1String("land") ? landItem(items) : findItem(items, type);
                return at < 0 ? std::nullopt : firstNumber(items[at]);
            };
            std::optional<int> source;
            if (d.from == QLatin1String("fastest"))
            {
                for (const QString &item : items)
                {
                    if (const std::optional<int> feet = firstNumber(item); feet && (!source || *feet > *source))
                    {
                        source = feet;
                    }
                }
            }
            else
            {
                source = feetOf(d.from);
            }
            if (!source)
            {
                return;
            }
            // Rounded down to a multiple of 5, never below the minimum.
            int feet = d.half ? *source / 2 / 5 * 5 : *source;
            feet = std::max(feet, d.min);
            if (d.type == QLatin1String("land"))
            {
                if (landItem(items) < 0)
                {
                    items.prepend(QStringLiteral("%1 feet").arg(feet));
                    m.speed = joinList(items, rest);
                }
                return;
            }
            if (d.onlyIfMissing && findItem(items, d.type) >= 0)
            {
                return;
            }
            raiseItem(m.speed, d.type, feet, QStringLiteral(" feet"));
        }

        // Sets, lowers or raises its land Speed (the Speed item that starts
        // with a number); added if it has none and one is set or raised.
        void changeLandSpeed(Monster &m, const Modifier &mod)
        {
            if (!mod.speeds.landSet && !mod.speeds.landAdd && !mod.speeds.landMax && !mod.speeds.landMin)
            {
                return;
            }
            auto [items, rest] = splitList(m.speed);
            const qsizetype at = landItem(items);
            std::optional<int> feet = at < 0 ? std::nullopt : firstNumber(items[at]);
            std::optional<int> wanted = feet;
            if (mod.speeds.landSet)
            {
                wanted = mod.speeds.landSet;
            }
            if (mod.speeds.landAdd && wanted)
            {
                // Lowered: never below 5 feet (one already slower stays).
                *wanted = std::max(std::min(*wanted, 5), *wanted + *mod.speeds.landAdd);
            }
            if (mod.speeds.landMax && wanted && *wanted > *mod.speeds.landMax)
            {
                wanted = mod.speeds.landMax;
            }
            if (mod.speeds.landMin && (!wanted || *wanted < *mod.speeds.landMin))
            {
                wanted = mod.speeds.landMin;
            }
            if (!wanted || wanted == feet)
            {
                return;
            }
            if (at < 0)
            {
                items.prepend(QStringLiteral("%1 feet").arg(*wanted));
            }
            else
            {
                static const QRegularExpression number(QStringLiteral(R"(\d+)"));
                const QRegularExpressionMatch match = number.match(items[at]);
                items[at].replace(match.capturedStart(), match.capturedLength(), QString::number(*wanted));
            }
            m.speed = joinList(items, rest);
        }

        // Its land Speed becomes a fly Speed of that amount (or raises the
        // one it has): "25 feet, climb 10 feet" -> "fly 25 feet, climb 10
        // feet".
        void landToFly(Monster &m)
        {
            auto [items, rest] = splitList(m.speed);
            const qsizetype at = landItem(items);
            if (at < 0)
            {
                return;
            }
            const std::optional<int> feet = firstNumber(items[at]);
            items.removeAt(at);
            m.speed = joinList(items, rest);
            if (feet)
            {
                raiseItem(m.speed, QStringLiteral("fly"), *feet, QStringLiteral(" feet"));
                // First, where the land Speed was.
                auto [now, tail] = splitList(m.speed);
                const qsizetype fly = findItem(now, QStringLiteral("fly"));
                if (fly > 0)
                {
                    now.move(fly, 0);
                }
                m.speed = joinList(now, tail);
            }
        }
    } // namespace

    void read(Speeds &part, const QJsonObject &changes)
    {
        part.speeds = readTyped(changes.value(QStringLiteral("speeds")));
        for (const QJsonValue &v : changes.value(QStringLiteral("derivedSpeeds")).toArray())
        {
            const QJsonObject o = v.toObject();
            Speeds::DerivedSpeed d;
            d.type = o.value(QStringLiteral("type")).toString();
            d.from = o.value(QStringLiteral("from")).toString();
            d.half = o.value(QStringLiteral("half")).toBool();
            d.min = o.value(QStringLiteral("min")).toInt(5);
            d.onlyIfMissing = o.value(QStringLiteral("onlyIfMissing")).toBool(true);
            d.when = o.value(QStringLiteral("when")).toString();
            part.derivedSpeeds.push_back(d);
        }
        if (const QJsonObject land = changes.value(QStringLiteral("landSpeed")).toObject(); !land.isEmpty())
        {
            for (const auto &[key, target] : {std::pair{"set", &part.landSet}, std::pair{"add", &part.landAdd},
                                              std::pair{"max", &part.landMax}, std::pair{"min", &part.landMin}})
            {
                if (land.contains(QLatin1String(key)))
                {
                    *target = land.value(QLatin1String(key)).toInt();
                }
            }
        }
        part.landToFly = changes.value(QStringLiteral("landToFly")).toBool();
    }

    void applyDerivedSpeeds(const Speeds &part, Context &c)
    {
        Monster &m = c.m;
        const QJsonObject &options = c.options;
        for (const Speeds::DerivedSpeed &d : part.derivedSpeeds)
        {
            if (chosen(options, d.when))
            {
                deriveSpeed(m, d);
            }
        }
    }

    void applyLandSpeed(const Speeds &part, Context &c)
    {
        Monster &m = c.m;
        const Modifier &mod = c.mod;
        changeLandSpeed(m, mod);
        if (part.landToFly)
        {
            landToFly(m);
        }
    }

    void applySpeeds(const Speeds &part, Context &c)
    {
        Monster &m = c.m;
        const QJsonObject &options = c.options;
        int &level = c.level;
        const int before = c.before;
        for (const Modifier::Typed &t : part.speeds)
        {
            if (!chosen(options, t.when))
            {
                continue;
            }
            // "fly -10" lowers its fly Speed, "all -10" every one; "all"
            // with a positive amount does nothing.
            const int feet = typedAmount(t, before, level);
            if (feet < 0)
            {
                lowerSpeed(m.speed, t.type, -feet);
            }
            else if (feet > 0 && t.type.compare(QLatin1String("all"), Qt::CaseInsensitive) != 0)
            {
                raiseItem(m.speed, t.type, feet, QStringLiteral(" feet"));
            }
        }
    }
} // namespace monster::changes
