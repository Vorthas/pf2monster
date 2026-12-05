// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Model/ChangeLines.h"

#include <QCoreApplication>
#include <QJsonObject>
#include <QRegularExpression>

#include <vector>

namespace monster
{
    // "a, b, c" <-> ["a", "b", "c"].
    QJsonArray commaList(const QString &text)
    {
        QJsonArray list;
        for (const QString &item : text.split(QLatin1Char(','), Qt::SkipEmptyParts))
        {
            if (const QString t = item.trimmed(); !t.isEmpty())
            {
                list.append(t);
            }
        }
        return list;
    }

    QString joinList(const QJsonValue &value)
    {
        QStringList items;
        for (const QJsonValue &v : value.toArray())
        {
            items << v.toString();
        }
        return items.join(QStringLiteral(", "));
    }

    QStringList nonEmptyLines(const QString &text)
    {
        QStringList out;
        for (const QString &line : text.split(QLatin1Char('\n')))
        {
            if (!line.trimmed().isEmpty())
            {
                out << line.trimmed();
            }
        }
        return out;
    }

    // A list of steps that is a single change for every level
    // ([{"change": 2}]), as a number; nullopt otherwise.
    std::optional<int> singleChange(const QJsonValue &steps)
    {
        const QJsonArray list = steps.toArray();
        if (list.size() != 1)
        {
            return std::nullopt;
        }
        const QJsonObject step = list.first().toObject();
        if (step.size() != 1 || !step.contains(QStringLiteral("change")))
        {
            return std::nullopt;
        }
        return step.value(QStringLiteral("change")).toInt();
    }

    QJsonArray stepsOf(int change)
    {
        return QJsonArray{QJsonObject{{QStringLiteral("change"), change}}};
    }

    // HP steps as the form writes them: "15", or "5 | 6=10 | 12=15" (5 at
    // first, 10 from level 6, 15 from level 12; levels before the change,
    // like Paizo's tables by starting level). Only steps with a "max" in
    // rising order and a last one without it can be shown; nullopt
    // otherwise. No steps: empty text.
    std::optional<QString> stepsText(const QJsonValue &steps)
    {
        const QJsonArray list = steps.toArray();
        QStringList parts;
        std::optional<int> previousMax;
        for (qsizetype i = 0; i < list.size(); ++i)
        {
            const QJsonObject step = list.at(i).toObject();
            const bool last = i == list.size() - 1;
            if (!step.value(QStringLiteral("change")).isDouble() || step.contains(QStringLiteral("min")) ||
                step.size() != (last ? 1 : 2) || (!last && !step.value(QStringLiteral("max")).isDouble()))
            {
                return std::nullopt;
            }
            const int change = step.value(QStringLiteral("change")).toInt();
            if (previousMax)
            {
                parts << QStringLiteral("%1=%2").arg(*previousMax + 1).arg(change);
            }
            else
            {
                parts << QString::number(change);
            }
            if (!last)
            {
                const int max = step.value(QStringLiteral("max")).toInt();
                if (previousMax && max <= *previousMax)
                {
                    return std::nullopt;
                }
                previousMax = max;
            }
        }
        return parts.join(QStringLiteral(" | "));
    }

    // The steps typed as stepsText writes them; nullopt if they can't be
    // read. Empty text or "0": no steps.
    std::optional<QJsonArray> stepsFromText(const QString &text)
    {
        static const QRegularExpression number(QStringLiteral(R"(^[+-]?\d+$)"));
        static const QRegularExpression fromLevel(QStringLiteral(R"(^(-?\d+)\s*=\s*([+-]?\d+)$)"));
        const QStringList parts = text.split(QLatin1Char('|'));
        if (text.trimmed().isEmpty())
        {
            return QJsonArray();
        }
        const QString first = parts.first().trimmed();
        if (!number.match(first).hasMatch())
        {
            return std::nullopt;
        }
        std::vector<int> changes{first.toInt()};
        std::vector<int> froms;
        for (qsizetype i = 1; i < parts.size(); ++i)
        {
            const QRegularExpressionMatch m = fromLevel.match(parts.at(i).trimmed());
            if (!m.hasMatch())
            {
                return std::nullopt;
            }
            const int from = m.captured(1).toInt();
            if (!froms.empty() && from <= froms.back())
            {
                return std::nullopt;
            }
            froms.push_back(from);
            changes.push_back(m.captured(2).toInt());
        }
        if (changes.size() == 1 && changes.front() == 0)
        {
            return QJsonArray();
        }
        QJsonArray steps;
        for (std::size_t i = 0; i < changes.size(); ++i)
        {
            QJsonObject step;
            if (i < froms.size())
            {
                step.insert(QStringLiteral("max"), froms.at(i) - 1);
            }
            step.insert(QStringLiteral("change"), changes.at(i));
            steps.append(step);
        }
        return steps;
    }

    // A condition as typed at the end of a line ("fly 25 when
    // heritage:skywatcher"): choice keys and items, "!" and "&".
    const QString kWhenPattern = QStringLiteral(R"(!?[\w-]+(?::[\w-]+)?(?:\s*&\s*!?[\w-]+(?::[\w-]+)?)*)");

    // The sizes a choice item can give ("| size large").
    const QStringList kItemSizes{"tiny", "small", "medium", "large", "huge", "gargantuan"};

    // An item line split at its "|"s (trimmed): the item, then what it
    // changes. A "|" inside braces ("{steps|1d6|10=2d6}") isn't a split.
    QStringList splitItemLine(const QString &line)
    {
        QStringList parts;
        QString current;
        int depth = 0;
        for (const QChar c : line)
        {
            if (c == QLatin1Char('{'))
            {
                ++depth;
            }
            else if (c == QLatin1Char('}') && depth > 0)
            {
                --depth;
            }
            if (c == QLatin1Char('|') && depth == 0)
            {
                parts << current.trimmed();
                current.clear();
                continue;
            }
            current += c;
        }
        parts << current.trimmed();
        return parts;
    }

    // An item line's changes, from its parts after the first: "size large"
    // (the size it becomes), "grow 1" or "grow 1 reach 5" (sizes larger,
    // and reach at Huge or bigger), "traits holy, fire" (traits it gains),
    // "melee plus brood fever" and "all plus 1d6 fire" (Strike damage, as
    // strikeDamageAdd), any case. nullopt without any, or if one can't be
    // read (it then stays in the label, for checkForm() to point out).
    std::optional<QJsonObject> itemChanges(const QStringList &parts)
    {
        if (parts.size() < 2)
        {
            return std::nullopt;
        }
        static const QRegularExpression sizePart(QStringLiteral(R"(^size\s+(\w+)$)"),
                                                 QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression damagePart(QStringLiteral(R"(^(melee|all)\s+(\S.*)$)"),
                                                   QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression growPart(QStringLiteral(R"(^grow\s+(\d+)(?:\s+reach\s+(\d+))?$)"),
                                                 QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression traitsPart(QStringLiteral(R"(^traits?\s+(\S.*)$)"),
                                                   QRegularExpression::CaseInsensitiveOption);
        QJsonObject changes;
        QJsonObject damage;
        for (qsizetype i = 1; i < parts.size(); ++i)
        {
            const QRegularExpressionMatch size = sizePart.match(parts.at(i));
            const QRegularExpressionMatch extra = damagePart.match(parts.at(i));
            const QRegularExpressionMatch grow = growPart.match(parts.at(i));
            const QRegularExpressionMatch traits = traitsPart.match(parts.at(i));
            if (size.hasMatch() && kItemSizes.contains(size.captured(1).toLower()) &&
                !changes.contains(QStringLiteral("size")))
            {
                changes.insert(QStringLiteral("size"), size.captured(1).toLower());
            }
            else if (grow.hasMatch() && grow.captured(1).toInt() > 0 && !changes.contains(QStringLiteral("grow")))
            {
                QJsonObject g{{QStringLiteral("sizes"), grow.captured(1).toInt()}};
                if (!grow.captured(2).isEmpty())
                {
                    g.insert(QStringLiteral("reach"), grow.captured(2).toInt());
                }
                changes.insert(QStringLiteral("grow"), g);
            }
            else if (traits.hasMatch() && !changes.contains(QStringLiteral("traits")))
            {
                const QJsonArray list = commaList(traits.captured(1));
                if (list.isEmpty())
                {
                    return std::nullopt;
                }
                changes.insert(QStringLiteral("traits"), list);
            }
            else if (extra.hasMatch() && !damage.contains(extra.captured(1).toLower()))
            {
                damage.insert(extra.captured(1).toLower(), extra.captured(2).trimmed());
            }
            else
            {
                return std::nullopt;
            }
        }
        if (!damage.isEmpty())
        {
            changes.insert(QStringLiteral("strikeDamageAdd"), damage);
        }
        return changes;
    }

    // An item's changes as the Items box shows them after its label ("|
    // size large | melee plus brood fever"); nullopt if it can't show them
    // (they're then in the Advanced box).
    std::optional<QString> itemChangesText(const QJsonObject &changes)
    {
        QString text;
        for (auto it = changes.begin(); it != changes.end(); ++it)
        {
            if (it.key() == QLatin1String("size") && kItemSizes.contains(it.value().toString()))
            {
                continue;
            }
            if (it.key() == QLatin1String("grow"))
            {
                // {"sizes": 1} or {"sizes": 1, "reach": 5}.
                const QJsonObject g = it.value().toObject();
                for (auto k = g.begin(); k != g.end(); ++k)
                {
                    if ((k.key() != QLatin1String("sizes") && k.key() != QLatin1String("reach")) ||
                        !k.value().isDouble() || k.value().toInt() < 0 || k.value().toDouble() != k.value().toInt())
                    {
                        return std::nullopt;
                    }
                }
                if (g.value(QStringLiteral("sizes")).toInt() < 1)
                {
                    return std::nullopt;
                }
                continue;
            }
            if (it.key() == QLatin1String("traits"))
            {
                // Plain trait names, as "traits holy, fire" writes them.
                const QJsonArray list = it.value().toArray();
                if (!it.value().isArray() || list.isEmpty())
                {
                    return std::nullopt;
                }
                for (const QJsonValue &t : list)
                {
                    const QString trait = t.toString();
                    if (!t.isString() || trait.isEmpty() || trait != trait.trimmed() ||
                        trait.contains(QLatin1Char(',')) || trait.contains(QLatin1Char('|')))
                    {
                        return std::nullopt;
                    }
                }
                continue;
            }
            if (it.key() != QLatin1String("strikeDamageAdd") || !it.value().isObject())
            {
                return std::nullopt;
            }
            const QJsonObject damage = it.value().toObject();
            for (auto d = damage.begin(); d != damage.end(); ++d)
            {
                const QString plus = d.value().toString().trimmed();
                if ((d.key() != QLatin1String("all") && d.key() != QLatin1String("melee")) || !d.value().isString() ||
                    plus.isEmpty() || splitItemLine(plus).size() != 1)
                {
                    return std::nullopt;
                }
            }
        }
        if (changes.isEmpty())
        {
            return std::nullopt;
        }
        if (changes.contains(QStringLiteral("size")))
        {
            text += QStringLiteral(" | size ") + changes.value(QStringLiteral("size")).toString();
        }
        if (changes.contains(QStringLiteral("grow")))
        {
            const QJsonObject g = changes.value(QStringLiteral("grow")).toObject();
            text += QStringLiteral(" | grow ") + QString::number(g.value(QStringLiteral("sizes")).toInt());
            if (g.contains(QStringLiteral("reach")))
            {
                text += QStringLiteral(" reach ") + QString::number(g.value(QStringLiteral("reach")).toInt());
            }
        }
        if (changes.contains(QStringLiteral("traits")))
        {
            QStringList traits;
            for (const QJsonValue &t : changes.value(QStringLiteral("traits")).toArray())
            {
                traits << t.toString();
            }
            text += QStringLiteral(" | traits ") + traits.join(QStringLiteral(", "));
        }
        const QJsonObject damage = changes.value(QStringLiteral("strikeDamageAdd")).toObject();
        for (const QString &key : {QStringLiteral("all"), QStringLiteral("melee")})
        {
            if (damage.contains(key))
            {
                text += QStringLiteral(" | ") + key + QLatin1Char(' ') + damage.value(key).toString().trimmed();
            }
        }
        return text;
    }

    // A typed entry ("fire" resistance, "fly" Speed) as one line: "fire 5",
    // "fire {=max(1, level / 2)}", "physical 5 (except silver)", or "strigoi
    // weaknesses" without an amount, each with " when ..." at the end if
    // it depends on a choice; nullopt if it can't be one line.
    std::optional<QString> typedLine(const QJsonValue &value)
    {
        if (value.isString())
        {
            return value.toString(); // an HP ability without an amount
        }
        const QJsonObject o = value.toObject();
        for (auto it = o.begin(); it != o.end(); ++it)
        {
            if (!QStringList{"type", "steps", "expr", "suffix", "when"}.contains(it.key()))
            {
                return std::nullopt;
            }
        }
        QString line = o.value(QStringLiteral("type")).toString();
        if (o.contains(QStringLiteral("expr")))
        {
            line += QStringLiteral(" {=%1}").arg(o.value(QStringLiteral("expr")).toString());
        }
        else if (o.contains(QStringLiteral("steps")))
        {
            const std::optional<int> change = singleChange(o.value(QStringLiteral("steps")));
            if (!change)
            {
                return std::nullopt;
            }
            line += QLatin1Char(' ') + QString::number(*change);
        }
        if (const QString suffix = o.value(QStringLiteral("suffix")).toString(); !suffix.isEmpty())
        {
            line += QLatin1Char(' ') + suffix;
        }
        if (const QString when = o.value(QStringLiteral("when")).toString(); !when.isEmpty())
        {
            static const QRegularExpression whole(QStringLiteral("^(?:%1)$").arg(kWhenPattern));
            if (!whole.match(when).hasMatch())
            {
                return std::nullopt; // not one the line could read back
            }
            line += QStringLiteral(" when ") + when;
        }
        return line;
    }

    // The other way: a line to a typed entry; `amountNeeded` (Speeds):
    // nullopt without one.
    std::optional<QJsonObject> typedFromLine(const QString &typed, bool amountNeeded)
    {
        // " when heritage:skywatcher" at the end: kept apart.
        static const QRegularExpression whenPart(QStringLiteral(R"(\s+when\s+(%1)\s*$)").arg(kWhenPattern),
                                                 QRegularExpression::CaseInsensitiveOption);
        QString line = typed.trimmed();
        QString when;
        if (const QRegularExpressionMatch w = whenPart.match(line); w.hasMatch())
        {
            when = w.captured(1);
            when.remove(QRegularExpression(QStringLiteral(R"(\s+)")));
            line = line.left(w.capturedStart()).trimmed();
        }
        // Speeds can be lowered: "fly -10".
        static const QRegularExpression parts(QStringLiteral(R"(^(.+?)\s+(\d+|\{=[^{}]*\})(?:\s+(.*))?$)"));
        static const QRegularExpression speedParts(
            QStringLiteral(R"(^(.+?)\s+(-?\d+|\{=[^{}]*\})(?:\s+(.*))?$)"));
        const QRegularExpressionMatch match = (amountNeeded ? speedParts : parts).match(line);
        if (!match.hasMatch())
        {
            if (amountNeeded || line.isEmpty())
            {
                return std::nullopt;
            }
            QJsonObject plain{{QStringLiteral("type"), line}};
            if (!when.isEmpty())
            {
                plain.insert(QStringLiteral("when"), when);
            }
            return plain;
        }
        QJsonObject o{{QStringLiteral("type"), match.captured(1).trimmed()}};
        if (!when.isEmpty())
        {
            o.insert(QStringLiteral("when"), when);
        }
        const QString amount = match.captured(2);
        if (amount.startsWith(QLatin1Char('{')))
        {
            o.insert(QStringLiteral("expr"), amount.mid(2, amount.size() - 3).trimmed());
        }
        else
        {
            o.insert(QStringLiteral("steps"), stepsOf(amount.toInt()));
        }
        if (!match.captured(3).trimmed().isEmpty())
        {
            o.insert(QStringLiteral("suffix"), match.captured(3).trimmed());
        }
        return o;
    }

    // An "abilityDcs" entry as a line of the form ("-2", "+2 poison, spore
    // when abilities:potent-poison"); nullopt if the line can't say it.
    std::optional<QString> abilityDcLine(const QJsonValue &value)
    {
        const QJsonObject o = value.toObject();
        for (auto it = o.begin(); it != o.end(); ++it)
        {
            if (!QStringList{"change", "match", "when"}.contains(it.key()))
            {
                return std::nullopt;
            }
        }
        const int change = o.value(QStringLiteral("change")).toInt();
        if (change == 0)
        {
            return std::nullopt;
        }
        QString line = change > 0 ? QStringLiteral("+%1").arg(change) : QString::number(change);
        const QJsonValue match = o.value(QStringLiteral("match"));
        QStringList words;
        if (match.isArray())
        {
            for (const QJsonValue &w : match.toArray())
            {
                words << w.toString().trimmed();
            }
        }
        else if (!match.toString().trimmed().isEmpty())
        {
            for (const QString &w : match.toString().split(QLatin1Char(',')))
            {
                words << w.trimmed();
            }
        }
        if (!words.isEmpty())
        {
            line += QLatin1Char(' ') + words.join(QStringLiteral(", "));
        }
        if (const QString when = o.value(QStringLiteral("when")).toString(); !when.isEmpty())
        {
            static const QRegularExpression whole(QStringLiteral("^(?:%1)$").arg(kWhenPattern));
            if (!whole.match(when).hasMatch())
            {
                return std::nullopt;
            }
            line += QStringLiteral(" when ") + when;
        }
        return line;
    }

    // The other way: nullopt for a line without a change ("+2", "-2").
    std::optional<QJsonObject> abilityDcFromLine(const QString &text)
    {
        static const QRegularExpression whenPart(QStringLiteral(R"(\s+when\s+(%1)\s*$)").arg(kWhenPattern),
                                                 QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression parts(QStringLiteral(R"(^([+-]?\d+)(?:\s+(.+))?$)"));
        QString line = text.trimmed();
        QString when;
        if (const QRegularExpressionMatch w = whenPart.match(line); w.hasMatch())
        {
            when = w.captured(1);
            when.remove(QRegularExpression(QStringLiteral(R"(\s+)")));
            line = line.left(w.capturedStart()).trimmed();
        }
        const QRegularExpressionMatch match = parts.match(line);
        if (!match.hasMatch() || match.captured(1).toInt() == 0)
        {
            return std::nullopt;
        }
        QJsonObject o{{QStringLiteral("change"), match.captured(1).toInt()}};
        QStringList words;
        for (const QString &w : match.captured(2).split(QLatin1Char(',')))
        {
            if (!w.trimmed().isEmpty())
            {
                words << w.trimmed();
            }
        }
        if (!words.isEmpty())
        {
            o.insert(QStringLiteral("match"), words.join(QStringLiteral(", ")));
        }
        if (!when.isEmpty())
        {
            o.insert(QStringLiteral("when"), when);
        }
        return o;
    }

    namespace
    {
        // An attribute's full name from what the user typed ("int",
        // "Intelligence"), or empty if it isn't one.
        QString attributeName(const QString &typed)
        {
            static const QList<std::pair<QString, QString>> names{
                {"str", "strength"},     {"dex", "dexterity"}, {"con", "constitution"},
                {"int", "intelligence"}, {"wis", "wisdom"},    {"cha", "charisma"}};
            const QString word = typed.trimmed().toLower();
            for (const auto &[shortName, full] : names)
            {
                if (word == shortName || word == full)
                {
                    return full;
                }
            }
            return QString();
        }
    } // namespace

    // An "attributes" entry as the form's line: "intelligence = -4",
    // "constitution +1", "intelligence -2 (min -4)". nullopt if it can't
    // be written so.
    std::optional<QString> attributeLine(const QJsonValue &value)
    {
        const QJsonObject o = value.toObject();
        for (auto it = o.begin(); it != o.end(); ++it)
        {
            if (it.key() != QLatin1String("attribute") && it.key() != QLatin1String("set") &&
                it.key() != QLatin1String("change") && it.key() != QLatin1String("min") &&
                it.key() != QLatin1String("max"))
            {
                return std::nullopt;
            }
        }
        const QString attribute = attributeName(o.value(QStringLiteral("attribute")).toString());
        if (attribute.isEmpty())
        {
            return std::nullopt;
        }
        if (o.contains(QStringLiteral("set")))
        {
            if (o.contains(QStringLiteral("change")) || o.contains(QStringLiteral("min")) ||
                o.contains(QStringLiteral("max")))
            {
                return std::nullopt;
            }
            return attribute + QStringLiteral(" = ") + QString::number(o.value(QStringLiteral("set")).toInt());
        }
        const int change = o.value(QStringLiteral("change")).toInt();
        if (change == 0)
        {
            return std::nullopt;
        }
        QString line = attribute + QLatin1Char(' ') + (change > 0 ? QStringLiteral("+") : QString()) +
                       QString::number(change);
        for (const char *limit : {"min", "max"})
        {
            if (o.contains(QLatin1String(limit)))
            {
                line += QStringLiteral(" (%1 %2)").arg(QLatin1String(limit)).arg(o.value(QLatin1String(limit)).toInt());
            }
        }
        return line;
    }

    // The other way: nullopt if the line isn't an attribute and a change.
    std::optional<QJsonObject> attributeFromLine(const QString &text)
    {
        static const QRegularExpression parts(
            QStringLiteral(R"(^([a-z]+)\s*(?:=\s*([+-]?\d+)|([+-]\d+)((?:\s*\(\s*(?:min|max)\s*[+-]?\d+\s*\))*))$)"),
            QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression limit(QStringLiteral(R"(\(\s*(min|max)\s*([+-]?\d+)\s*\))"),
                                              QRegularExpression::CaseInsensitiveOption);
        const QRegularExpressionMatch match = parts.match(text.trimmed());
        if (!match.hasMatch())
        {
            return std::nullopt;
        }
        const QString attribute = attributeName(match.captured(1));
        if (attribute.isEmpty())
        {
            return std::nullopt;
        }
        QJsonObject o{{QStringLiteral("attribute"), attribute}};
        if (!match.captured(2).isEmpty())
        {
            o.insert(QStringLiteral("set"), match.captured(2).toInt());
            return o;
        }
        const int change = match.captured(3).toInt();
        if (change == 0)
        {
            return std::nullopt;
        }
        o.insert(QStringLiteral("change"), change);
        for (auto it = limit.globalMatch(match.captured(4)); it.hasNext();)
        {
            const QRegularExpressionMatch l = it.next();
            o.insert(l.captured(1).toLower(), l.captured(2).toInt());
        }
        return o;
    }

    // "removeImmunities" as the form's line: "fire, cold when burnable".
    // nullopt if an entry can't be written so.
    std::optional<QString> removeImmunitiesLine(const QJsonValue &value)
    {
        static const QRegularExpression whole(QStringLiteral("^(?:%1)$").arg(kWhenPattern));
        QStringList parts;
        for (const QJsonValue &v : value.toArray())
        {
            if (v.isString())
            {
                if (v.toString().contains(QLatin1Char(',')))
                {
                    return std::nullopt;
                }
                parts << v.toString().trimmed();
                continue;
            }
            const QJsonObject o = v.toObject();
            for (auto it = o.begin(); it != o.end(); ++it)
            {
                if (it.key() != QLatin1String("type") && it.key() != QLatin1String("when"))
                {
                    return std::nullopt;
                }
            }
            const QString type = o.value(QStringLiteral("type")).toString().trimmed();
            const QString when = o.value(QStringLiteral("when")).toString();
            if (type.isEmpty() || type.contains(QLatin1Char(',')) || (!when.isEmpty() && !whole.match(when).hasMatch()))
            {
                return std::nullopt;
            }
            parts << (when.isEmpty() ? type : type + QStringLiteral(" when ") + when);
        }
        return parts.join(QStringLiteral(", "));
    }

    // The other way: each comma-separated item, with "when ..." at its end
    // made its condition.
    QJsonArray removeImmunitiesFromLine(const QString &line)
    {
        static const QRegularExpression whenPart(QStringLiteral(R"(\s+when\s+(%1)\s*$)").arg(kWhenPattern),
                                                 QRegularExpression::CaseInsensitiveOption);
        QJsonArray out;
        for (const QString &part : line.split(QLatin1Char(',')))
        {
            QString type = part.trimmed();
            if (type.isEmpty())
            {
                continue;
            }
            if (const QRegularExpressionMatch w = whenPart.match(type); w.hasMatch())
            {
                QString when = w.captured(1);
                when.remove(QRegularExpression(QStringLiteral(R"(\s+)")));
                type = type.left(w.capturedStart()).trimmed();
                if (!type.isEmpty())
                {
                    out.append(QJsonObject{{QStringLiteral("type"), type}, {QStringLiteral("when"), when}});
                }
                continue;
            }
            out.append(type);
        }
        return out;
    }

    bool linesShow(const QJsonValue &value)
    {
        for (const QJsonValue &v : value.toArray())
        {
            if (!typedLine(v))
            {
                return false;
            }
        }
        return true;
    }

    QString linesOf(const QJsonValue &value)
    {
        QStringList out;
        for (const QJsonValue &v : value.toArray())
        {
            out << typedLine(v).value_or(QString());
        }
        return out.join(QLatin1Char('\n'));
    }

    bool isSkillBenchmark(const QString &benchmark)
    {
        static const QStringList benchmarks{"extreme", "high", "moderate", "low", "terrible", "primary", "secondary"};
        return benchmarks.contains(benchmark.trimmed().toLower());
    }

    bool isLoreBenchmark(const QString &benchmark)
    {
        return isSkillBenchmark(benchmark) || benchmark.trimmed().toLower() == QLatin1String("highest");
    }

    namespace
    {
        QString tr(const char *text)
        {
            return QCoreApplication::translate("monster", text);
        }

        // The choice keys an "Only when" names that `choiceKeys` hasn't
        // ("heritage:skywatcher & !wings": "heritage", "wings"), in order.
        QStringList missingChoices(const QString &when, const QStringList &choiceKeys)
        {
            QStringList missing;
            for (QString part : when.split(QLatin1Char('&'), Qt::SkipEmptyParts))
            {
                part = part.trimmed();
                if (part.startsWith(QLatin1Char('!')))
                {
                    part = part.mid(1);
                }
                const QString key = part.section(QLatin1Char(':'), 0, 0);
                if (!key.isEmpty() && !choiceKeys.contains(key))
                {
                    missing << key;
                }
            }
            return missing;
        }
    } // namespace

    QList<ChangeProblem> changeProblems(const QJsonObject &entry, const ChangePlace &placeOf)
    {
        QList<ChangeProblem> problems;
        const QJsonObject changes = entry.value(QStringLiteral("changes")).toObject();

        // "all" only lowers Speeds.
        const QJsonArray speeds = changes.value(QStringLiteral("speeds")).toArray();
        for (qsizetype i = 0; i < speeds.size(); ++i)
        {
            const QJsonObject o = speeds.at(i).toObject();
            if (o.value(QStringLiteral("type")).toString().compare(QLatin1String("all"), Qt::CaseInsensitive) == 0 &&
                singleChange(o.value(QStringLiteral("steps"))).value_or(-1) > 0)
            {
                problems.push_back({QStringLiteral("speeds"), int(i),
                                    tr("%1: \"all\" can only lower its Speeds (\"all -10\"); it can't raise them.")
                                        .arg(placeOf(QStringLiteral("speeds"), int(i))),
                                    false});
            }
        }

        // Choices: each has a key, which "Only when" names.
        QStringList choiceKeys;
        const QJsonArray choices = entry.value(QStringLiteral("choices")).toArray();
        for (const QJsonValue &v : choices)
        {
            choiceKeys << v.toObject().value(QStringLiteral("key")).toString();
        }
        for (qsizetype i = 0; i < choices.size(); ++i)
        {
            if (choices.at(i).toObject().value(QStringLiteral("key")).toString().isEmpty())
            {
                problems.push_back({QStringLiteral("/choices"), int(i), tr("A choice needs a key (what \"Only when\" names)."),
                                    true});
            }
        }
        for (qsizetype i = 0; i < choices.size(); ++i)
        {
            const QJsonObject o = choices.at(i).toObject();
            const QString when = o.value(QStringLiteral("when")).toString();
            for (qsizetype n = missingChoices(when, choiceKeys).size(); n > 0; --n)
            {
                problems.push_back({QStringLiteral("/choices"), int(i),
                                    tr("\"%1\" (%2's Only when) names no choice of this one; it would never be shown.")
                                        .arg(when, o.value(QStringLiteral("label")).toString()),
                                    false});
            }
        }

        // Abilities and Strikes: a name, and an "Only when" naming a choice.
        auto namedList = [&](const QString &key, const QString &what) {
            const QJsonArray list = entry.value(key).toArray();
            for (qsizetype i = 0; i < list.size(); ++i)
            {
                const QJsonObject o = list.at(i).toObject();
                if (o.value(QStringLiteral("name")).toString().trimmed().isEmpty())
                {
                    problems.push_back({QLatin1Char('/') + key, int(i), tr("Each %1 needs a name.").arg(what), true});
                }
                const QString when = o.value(QStringLiteral("when")).toString();
                for (qsizetype n = missingChoices(when, choiceKeys).size(); n > 0; --n)
                {
                    problems.push_back({QLatin1Char('/') + key, int(i),
                                        tr("\"%1\" (%2's Only when) names no choice of this one; it would never be made.")
                                            .arg(when, o.value(QStringLiteral("name")).toString()),
                                        false});
                }
            }
        };
        namedList(QStringLiteral("abilities"), tr("ability"));
        namedList(QStringLiteral("strikes"), tr("Strike"));

        // The changes' "when"s ("fly 25 when heritage:skywatcher").
        auto whenProblem = [&](const QString &key, int index, const QString &when) {
            for (qsizetype n = missingChoices(when, choiceKeys).size(); n > 0; --n)
            {
                problems.push_back({key, index,
                                    tr("\"%1\" (in %2) names no choice of this one; it would never be made.")
                                        .arg(when, placeOf(key, index)),
                                    false});
            }
        };
        for (const char *name : {"speeds", "resistances", "weaknesses", "hpAbilities", "abilityDcs"})
        {
            const QString key = QLatin1String(name);
            const QJsonArray list = changes.value(key).toArray();
            for (qsizetype i = 0; i < list.size(); ++i)
            {
                whenProblem(key, int(i), list.at(i).toObject().value(QStringLiteral("when")).toString());
            }
        }
        const QJsonObject replace = changes.value(QStringLiteral("replaceOrAdd")).toObject();
        for (auto it = replace.begin(); it != replace.end(); ++it)
        {
            whenProblem(QStringLiteral("replaceOrAdd"), -1, it.value().toObject().value(QStringLiteral("when")).toString());
        }
        const QJsonArray removed = changes.value(QStringLiteral("removeImmunities")).toArray();
        for (qsizetype i = 0; i < removed.size(); ++i)
        {
            whenProblem(QStringLiteral("removeImmunities"), int(i),
                        removed.at(i).toObject().value(QStringLiteral("when")).toString());
        }

        // Benchmarks.
        const QJsonObject skills = changes.value(QStringLiteral("skillBenchmarks")).toObject();
        for (auto it = skills.begin(); it != skills.end(); ++it)
        {
            if (!isSkillBenchmark(it.value().toString()))
            {
                problems.push_back({QStringLiteral("skillBenchmarks"), -1,
                                    tr("\"%1\" for %2 (in %3) isn't a benchmark; use extreme, high, moderate, low, "
                                       "terrible, primary or secondary.")
                                        .arg(it.value().toString(), it.key(),
                                             placeOf(QStringLiteral("skillBenchmarks"), -1)),
                                    true});
            }
        }
        const QJsonArray lores = changes.value(QStringLiteral("lores")).toArray();
        for (qsizetype i = 0; i < lores.size(); ++i)
        {
            const QJsonObject o = lores.at(i).toObject();
            const QString benchmark = o.value(QStringLiteral("benchmark")).toString();
            if (!isLoreBenchmark(benchmark))
            {
                problems.push_back({QStringLiteral("lores"), int(i),
                                    tr("\"%1\" for %2 (in %3) isn't a benchmark; use extreme, high, moderate, low, "
                                       "terrible, primary, secondary or highest.")
                                        .arg(benchmark, o.value(QStringLiteral("name")).toString(),
                                             placeOf(QStringLiteral("lores"), int(i))),
                                    true});
            }
        }

        // HP steps: the first that fits the level is used, so each "max"
        // has to be higher than the one before, and only the last can leave
        // it out.
        const QJsonArray hp = changes.value(QStringLiteral("hp")).toArray();
        std::optional<int> previousMax;
        for (qsizetype i = 0; i < hp.size(); ++i)
        {
            const QJsonObject step = hp.at(i).toObject();
            if (!step.contains(QStringLiteral("max")))
            {
                if (i < hp.size() - 1)
                {
                    problems.push_back({QStringLiteral("hp"), int(i),
                                        tr("%1: a step without \"max\" fits every level, so the steps after it are "
                                           "never used.")
                                            .arg(placeOf(QStringLiteral("hp"), int(i))),
                                        true});
                }
                break;
            }
            const int max = step.value(QStringLiteral("max")).toInt();
            if (previousMax && max <= *previousMax)
            {
                problems.push_back({QStringLiteral("hp"), int(i),
                                    tr("%1: the step for levels up to %2 comes after the one for levels up to %3, so "
                                       "it's never used.")
                                        .arg(placeOf(QStringLiteral("hp"), int(i)))
                                        .arg(max)
                                        .arg(*previousMax),
                                    true});
                continue;
            }
            previousMax = max;
        }
        return problems;
    }
} // namespace monster
