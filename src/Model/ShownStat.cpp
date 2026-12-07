// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Model/ShownStat.h"
#include "Model/Benchmarks.h"
#include "Model/Monster.h"

#include <QRegularExpression>

#include <algorithm>
#include <cmath>

namespace monster
{
    namespace
    {
        // The hint's number for the statistic, as text; empty without one.
        QString hintText(const Monster &monster, const QString &statKey, int withoutLevel)
        {
            if (const Hint h = statHint(monster, statKey, withoutLevel); h.valid && h.value)
            {
                return QString::number(*h.value);
            }
            return {};
        }

        // A typed value's number: the value's own, else the first in its text.
        std::optional<int> typedNumber(const Value &value)
        {
            if (const std::optional<int> n = value.number())
            {
                return n;
            }
            return firstNumber(value.text());
        }
    } // namespace

    std::optional<int> firstNumber(const QString &text)
    {
        static const QRegularExpression number(QStringLiteral(R"(\d+)"));
        const QRegularExpressionMatch match = number.match(text);
        return match.hasMatch() ? std::optional<int>(match.captured().toInt()) : std::nullopt;
    }

    std::optional<int> numberIn(const QString &text)
    {
        bool ok = false;
        const int number = text.trimmed().toInt(&ok);
        return ok ? std::optional<int>(number) : firstNumber(text);
    }

    int halfOf(int number)
    {
        return static_cast<int>(std::floor(number / 2.0));
    }

    bool hasSpells(const Monster &monster)
    {
        return std::any_of(monster.spells.begin(), monster.spells.end(),
                           [](const QString &s) { return !s.trimmed().isEmpty(); }) ||
               !monster.constant.trimmed().isEmpty();
    }

    bool showsHint(const Monster &monster, const QString &statKey)
    {
        if (usesHint(monster, statKey))
        {
            return true;
        }
        return (statKey == QLatin1String("spelldc") || statKey == QLatin1String("spellattack")) &&
               hasSpells(monster);
    }

    QString shownText(const Monster &monster, const QString &statKey, int withoutLevel)
    {
        const Stat *stat = monster.findStat(statKey);
        if (stat && !stat->value.isEmpty())
        {
            return stat->value.text().trimmed();
        }
        return showsHint(monster, statKey) ? hintText(monster, statKey, withoutLevel) : QString();
    }

    std::optional<int> shownNumber(const Monster &monster, const QString &statKey, int withoutLevel)
    {
        const Stat *stat = monster.findStat(statKey);
        if (stat && !stat->value.isEmpty())
        {
            return typedNumber(stat->value);
        }
        return showsHint(monster, statKey) ? numberIn(hintText(monster, statKey, withoutLevel)) : std::nullopt;
    }

    QString formulaText(const Monster &monster, const QString &statKey, int withoutLevel)
    {
        const Stat *stat = monster.findStat(statKey);
        if (!stat)
        {
            return {};
        }
        return stat->value.isEmpty() ? hintText(monster, statKey, withoutLevel) : stat->value.text().trimmed();
    }

    std::optional<int> formulaNumber(const Monster &monster, const QString &statKey, int withoutLevel)
    {
        const Stat *stat = monster.findStat(statKey);
        if (!stat)
        {
            return std::nullopt;
        }
        if (!stat->value.isEmpty())
        {
            return typedNumber(stat->value);
        }
        return numberIn(hintText(monster, statKey, withoutLevel));
    }

    int halfHp(const Monster &monster)
    {
        return halfOf(formulaNumber(monster, QStringLiteral("hp")).value_or(0));
    }
} // namespace monster
