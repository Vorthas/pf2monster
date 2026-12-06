// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Model/Changes/Common.h"

#include "Model/Adjustments.h"
#include "Model/Benchmarks.h"

#include <QJsonArray>

#include <algorithm>

namespace monster::changes
{
    std::vector<Step> readSteps(const QJsonValue &json)
    {
        std::vector<Step> steps;
        for (const QJsonValue &v : json.toArray())
        {
            const QJsonObject o = v.toObject();
            Step step;
            if (o.contains(QStringLiteral("min")))
            {
                step.min = o.value(QStringLiteral("min")).toInt();
            }
            if (o.contains(QStringLiteral("max")))
            {
                step.max = o.value(QStringLiteral("max")).toInt();
            }
            step.change = o.value(QStringLiteral("change")).toInt();
            steps.push_back(step);
        }
        return steps;
    }

    QStringList readStrings(const QJsonValue &json)
    {
        QStringList list;
        for (const QJsonValue &v : json.toArray())
        {
            list << v.toString();
        }
        return list;
    }

    // [{"type": "fly", "steps": [...]}, ...]
    std::vector<Typed> readTyped(const QJsonValue &json)
    {
        std::vector<Typed> list;
        for (const QJsonValue &v : json.toArray())
        {
            const QJsonObject o = v.toObject();
            list.push_back({o.value(QStringLiteral("type")).toString(),
                            readSteps(o.value(QStringLiteral("steps"))),
                            o.value(QStringLiteral("expr")).toString(),
                            o.value(QStringLiteral("suffix")).toString(),
                            o.value(QStringLiteral("when")).toString()});
        }
        return list;
    }

    int stepFor(const std::vector<Step> &steps, int level)
    {
        for (const Step &step : steps)
        {
            if ((!step.min || level >= *step.min) && (!step.max || level <= *step.max))
            {
                return step.change;
            }
        }
        return 0;
    }

    // `value` with `delta` added to its number: a number stays a
    // number; in text ("+12 (+14 with ...)", "250 (regeneration)") the
    // leading number changes and the rest stays. Text without one is
    // kept.
    Value add(const Value &value, int delta)
    {
        if (const QJsonValue json = value.toJson(); json.isDouble())
        {
            return Value(json.toInt() + delta);
        }
        static const QRegularExpression leading(QStringLiteral(R"(^(\s*)([+-]?)(\d+))"));
        const QString text = value.text();
        const QRegularExpressionMatch match = leading.match(text);
        if (!match.hasMatch())
        {
            return value;
        }
        const int number =
            (match.captured(2) == QLatin1String("-") ? -1 : 1) * match.captured(3).toInt() + delta;
        QString shown = QString::number(number);
        if (match.captured(2) == QLatin1String("+") && number >= 0)
        {
            shown.prepend(QLatin1Char('+'));
        }
        return Value(match.captured(1) + shown + text.mid(match.capturedEnd()));
    }

    // "DC 34" in text, flat checks ("DC 5 flat check") excepted.
    QString addTextDcs(const QString &text, int delta)
    {
        static const QRegularExpression dc(
            QStringLiteral(R"(\bDC (\d+)\b(?!\s+flat))"));
        QString out;
        qsizetype at = 0;
        for (auto it = dc.globalMatch(text); it.hasNext();)
        {
            const QRegularExpressionMatch match = it.next();
            out += QStringView(text).mid(at, match.capturedStart(1) - at);
            out += QString::number(match.captured(1).toInt() + delta);
            at = match.capturedEnd(1);
        }
        out += QStringView(text).mid(at);
        return out;
    }

    // A comma-separated list split at its first ';' ("Aklo, Common;
    // telepathy 100 feet"): the items before it, and the rest.
    std::pair<QStringList, QString> splitList(const QString &text)
    {
        const qsizetype semi = text.indexOf(QLatin1Char(';'));
        const QString head = semi < 0 ? text : text.left(semi);
        QStringList items;
        for (const QString &item : head.split(QLatin1Char(','), Qt::SkipEmptyParts))
        {
            if (!item.trimmed().isEmpty())
            {
                items << item.trimmed();
            }
        }
        return {items, semi < 0 ? QString() : text.mid(semi)};
    }

    QString joinList(const QStringList &items, const QString &rest)
    {
        return items.join(QStringLiteral(", ")) + rest;
    }

    // The index of the item that starts with the word `word` ("fire" in
    // "fire 10", "fly" in "fly 30 feet"), or -1.
    qsizetype findItem(const QStringList &items, const QString &word)
    {
        const QRegularExpression re(QStringLiteral(R"(^%1\b)").arg(QRegularExpression::escape(word)),
                                    QRegularExpression::CaseInsensitiveOption);
        for (qsizetype i = 0; i < items.size(); ++i)
        {
            if (re.match(items[i]).hasMatch())
            {
                return i;
            }
        }
        return -1;
    }

    // Adds `item` to the list unless an item starting with its first
    // word is there.
    void addMissing(QString &list, const QString &item)
    {
        auto [items, rest] = splitList(list);
        if (findItem(items, item.section(QLatin1Char(' '), 0, 0)) < 0)
        {
            items << item;
            list = joinList(items, rest);
        }
    }

    // The first number in `text` ("fly 30 feet" -> 30), if any.
    std::optional<int> firstNumber(const QString &text)
    {
        static const QRegularExpression number(QStringLiteral(R"(\d+)"));
        const QRegularExpressionMatch match = number.match(text);
        return match.hasMatch() ? std::optional<int>(match.captured().toInt()) : std::nullopt;
    }

    // Adds "`type` `amount``unit`" to the list, or raises the amount of
    // the `type` item there if it is smaller ("fire 5" -> "fire 10",
    // "fly 20 feet" -> "fly 25 feet"); the rest of that item stays.
    void raiseItem(QString &list, const QString &type, int amount, const QString &unit)
    {
        auto [items, rest] = splitList(list);
        const qsizetype at = findItem(items, type);
        if (at < 0)
        {
            items << QStringLiteral("%1 %2%3").arg(type).arg(amount).arg(unit);
        }
        else
        {
            static const QRegularExpression number(QStringLiteral(R"(\d+)"));
            const QRegularExpressionMatch match = number.match(items[at]);
            if (!match.hasMatch())
            {
                return; // "fire (see below)": left as written
            }
            if (match.captured().toInt() < amount)
            {
                items[at].replace(match.capturedStart(), match.capturedLength(), QString::number(amount));
            }
        }
        list = joinList(items, rest);
    }

    // Miniature: the lowest-reach melee Strikes get `lowest` reach, the
    // others `others`, as "reach N feet" traits. A Strike without one
    // has its size's reach.
    // "reach 10 feet" among a Strike's traits.
    const QRegularExpression &reachTrait()
    {
        static const QRegularExpression re(QStringLiteral(R"(\breach\s+(\d+)\s*(?:feet|foot|ft\.?))"),
                                           QRegularExpression::CaseInsensitiveOption);
        return re;
    }

    bool isMelee(const Strike &s)
    {
        return s.type.compare(QLatin1String("Ranged"), Qt::CaseInsensitive) != 0;
    }

    // A Strike's reach: its "reach N feet" trait, else its size's (tall
    // creatures').
    int reachOf(const Strike &s, const QString &size)
    {
        static const QHash<QString, int> bySize{{"tiny", 0},  {"small", 5},  {"medium", 5},
                                                {"large", 10}, {"huge", 15}, {"gargantuan", 20}};
        const QRegularExpressionMatch match = reachTrait().match(s.traits);
        return match.hasMatch() ? match.captured(1).toInt() : bySize.value(size.trimmed().toLower(), 5);
    }

    // Gives the Strike a "reach N feet" trait, in place of the one it has.
    void setStrikeReach(Strike &s, int feet)
    {
        const QString trait = QStringLiteral("reach %1 feet").arg(feet);
        if (const QRegularExpressionMatch match = reachTrait().match(s.traits); match.hasMatch())
        {
            s.traits.replace(match.capturedStart(), match.capturedLength(), trait);
        }
        else
        {
            s.traits = s.traits.trimmed().isEmpty() ? trait : s.traits.trimmed() + QStringLiteral(", ") + trait;
        }
    }

    // Whether an ability, Strike or change that is only made "when" a
    // choice is made has it ("abilities:stench", "primaryExtreme").
    bool chosen(const QJsonObject &options, const QString &when)
    {
        if (when.isEmpty())
        {
            return true;
        }
        // "abilities:ruinous-weapons&energy:fire": both.
        if (when.contains(QLatin1Char('&')))
        {
            const QStringList parts = when.split(QLatin1Char('&'));
            return std::all_of(parts.begin(), parts.end(),
                               [&](const QString &part) { return chosen(options, part.trimmed()); });
        }
        // "!fullText": not made.
        if (when.startsWith(QLatin1Char('!')))
        {
            return !chosen(options, when.mid(1));
        }
        const qsizetype colon = when.indexOf(QLatin1Char(':'));
        const QJsonValue value = options.value(colon < 0 ? when : when.left(colon));
        if (colon < 0)
        {
            return value.toBool();
        }
        const QString item = when.mid(colon + 1);
        if (value.isArray())
        {
            return value.toArray().contains(item);
        }
        return value.toString() == item;
    }

    // A choice's text for {opt:key}: the picked items' labels ("A and
    // B", "A, B and C"), the chosen one's, or the typed text (else the
    // choice's default).
    QString choiceText(const Modifier &mod, const QJsonObject &options, const QString &key, int level)
    {
        for (const Modifier::Choice &c : mod.choices)
        {
            if (c.key != key)
            {
                continue;
            }
            const QJsonValue value = options.value(key);
            if (c.type == QLatin1String("text"))
            {
                const QString text = value.toString().trimmed();
                return text.isEmpty() ? c.defaultValue.toString() : text;
            }
            QStringList labels;
            for (const Modifier::Choice::Item &item : c.items)
            {
                const bool on = value.isArray() ? value.toArray().contains(item.key) : value.toString() == item.key;
                if (on && (!item.minLevel || level >= *item.minLevel))
                {
                    labels << item.label;
                }
            }
            if (labels.size() < 2)
            {
                return labels.join(QString());
            }
            const QString last = labels.takeLast();
            return labels.join(QStringLiteral(", ")) + QStringLiteral(" and ") + last;
        }
        return QString();
    }

    // A typed statistic's amount: its formula at the new level, else its
    // step for the level before.
    int typedAmount(const Typed &t, int before, int level)
    {
        if (!t.expr.isEmpty())
        {
            return evaluateFormula(t.expr, level).value_or(0);
        }
        return stepFor(t.steps, before);
    }

    // Adds an innate spell to the spell list of its name (the main one
    // if that's what it's called), made with the DC from the spell DC
    // table if it has none (see Modifier::InnateSpell).
    // A made spell list's DC: "high" (the spell DC table at its level)
    // or "own:moderate" (the highest DC it lists, else the table's).
    int listDc(const Monster &m, const QString &dc, int level)
    {
        if (dc.startsWith(QLatin1String("own:")))
        {
            return ownDc(m, level, dc.mid(4));
        }
        return hint(Table::SpellDc, level, dc).value.value_or(0);
    }
} // namespace monster::changes
