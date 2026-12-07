// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Model/StatblockContent.h"
#include "Model/Adjustments.h"
#include "Model/Catalogue.h"
#include "Model/StatblockText.h"

#include <QRegularExpression>

#include <algorithm>

namespace monster
{
    namespace
    {
        // The other values of a statistic its note gives, as Paizo prints
        // them: a number starting the note or a part in parentheses ("27
        // with Reactive Barrier active", "(+17 to Grapple)", "+14 in
        // forests"), less `level` (the user, 2026-12-06). Not a bonus or
        // penalty ("+2 status", "-2 item penalty"), a distance or duration
        // ("60 feet", "1 round"), nor a DC, which starts with "DC" and is
        // lowered with the others typed in the text. A 0 stays: no check
        // (the user, 2026-12-06).
        void lowerAlternates(QString &note, int level)
        {
            static const QRegularExpression alternate(QStringLiteral(
                R"((?:^|\()\s*([+-]?)(\d+)\b(?!\s*(?:status|circumstance|item|bonus|penalty|feet|foot|ft\b|)"
                R"(rounds?|minutes?|hours?|days?|turns?|actions?)\b))"),
                QRegularExpression::CaseInsensitiveOption);
            QString out;
            qsizetype at = 0;
            for (auto it = alternate.globalMatch(note); it.hasNext();)
            {
                const QRegularExpressionMatch match = it.next();
                int value = match.captured(2).toInt();
                if (value == 0)
                {
                    continue; // "0 to notice the mirror": no check, nothing to take off
                }
                if (match.captured(1) == QLatin1String("-"))
                {
                    value = -value;
                }
                value -= level;
                const bool signedValue = !match.captured(1).isEmpty();
                out += QStringView(note).mid(at, match.capturedStart(1) - at);
                out += signedValue && value >= 0 ? QStringLiteral("+%1").arg(value) : QString::number(value);
                at = match.capturedEnd(2);
            }
            if (at > 0)
            {
                note = out + QStringView(note).mid(at);
            }
        }

        // GM Core's Proficiency without Level: the level the statblock shows
        // taken off each statistic that includes a proficiency bonus, and
        // off the DCs typed in its text. Returns the level taken off, which
        // the hints and Recall Knowledge take off too (StatblockContent). Values
        // that aren't a number stay as typed; so does an empty Strike
        // attack. Level 0 and below change nothing (Archives of Nethys'
        // level -1 creatures are the same with it on).
        int takeOffLevel(Monster &m)
        {
            const int level = m.showlevel.number().value_or(m.level.number().value_or(0));
            if (level <= 0)
            {
                return 0;
            }
            auto lower = [level](Value &value) {
                if (const std::optional<int> number = value.number())
                {
                    value = Value(*number - level);
                }
            };
            QStringList keys{QStringLiteral("perception"), QStringLiteral("ac"),
                             QStringLiteral("fortitude"),  QStringLiteral("reflex"),
                             QStringLiteral("will"),       QStringLiteral("spellattack"),
                             QStringLiteral("spelldc")};
            for (const char *key : kSkills)
            {
                keys << QString::fromLatin1(key);
            }
            keys << m.loreKeys();
            for (auto &[key, stat] : m.stats)
            {
                if (keys.contains(key))
                {
                    if (!stat.value.isEmpty())
                    {
                        lower(stat.value);
                    }
                    lowerAlternates(stat.note, level);
                }
            }
            for (Strike &strike : m.strikes)
            {
                if (!strike.attack.isEmpty())
                {
                    lower(strike.attack);
                }
            }
            for (SpellList &list : m.morespells)
            {
                for (Stat *stat : {&list.spellattack, &list.spelldc})
                {
                    if (!stat->value.isEmpty())
                    {
                        lower(stat->value);
                    }
                }
            }

            // The DCs typed in the text ("DC 34 Fortitude", "DC 18
            // Thievery"), but not flat checks, which have no proficiency
            // (a d20 against the DC, nothing added): "DC 5 flat check",
            // "a DC 11 flat check", "flat check DC 15", "flat check (DC
            // 11)". Before the references are worked out, so "[dc]" isn't
            // lowered twice.
            static const QRegularExpression typedDc(QStringLiteral(R"(\bDC (\d+)\b)"));
            static const QRegularExpression flatAfter(QStringLiteral(R"(^\s*\)?\s*flat\b)"),
                                                      QRegularExpression::CaseInsensitiveOption);
            static const QRegularExpression flatBefore(
                QStringLiteral(R"(\bflat(?:\s+checks?)?\s*(?:\(|against|of|with\s+an?|at)?\s*$)"),
                QRegularExpression::CaseInsensitiveOption);
            auto lowerDcs = [level](QString &text) {
                QString out;
                qsizetype at = 0;
                for (auto it = typedDc.globalMatch(text); it.hasNext();)
                {
                    const QRegularExpressionMatch match = it.next();
                    const qsizetype start = match.capturedStart();
                    const qsizetype from = std::max<qsizetype>(0, start - 40);
                    // "DC 0": no check, nothing to take off.
                    if (match.captured(1).toInt() == 0 ||
                        flatAfter.matchView(QStringView(text).mid(match.capturedEnd())).hasMatch() ||
                        flatBefore.matchView(QStringView(text).mid(from, start - from)).hasMatch())
                    {
                        continue;
                    }
                    out += QStringView(text).mid(at, match.capturedStart(1) - at);
                    out += QString::number(match.captured(1).toInt() - level);
                    at = match.capturedEnd(1);
                }
                if (at > 0)
                {
                    text = out + QStringView(text).mid(at);
                }
            };
            // In every text field the statblock has (the one list
            // placeholders and references use): a "DC 20" in a hazard's
            // description, an HP part's note or regeneration is lowered too
            // (the user, 2026-12-06).
            forEachTextField(m, lowerDcs);
            return level;
        }
    } // namespace

    StatblockContent statblockContent(const Monster &input, const Catalogue &catalogue, bool withoutLevel)
    {
        // The applied adjustments first, then the adjustments' brace
        // placeholders ({level}, {=level / 2}, {dc:hard}: the user,
        // 2026-11-15) at the adjusted level, then Proficiency without Level
        // (which lowers the DCs they made, as it does the ones typed), then
        // the references and % (in the fields the website works them out
        // in) from those numbers; % is the name with the adjustments'
        // prefixes in lower case ("experimental flame drake"), as their
        // abilities say it. The braces go in the same fields.
        StatblockContent content{adjusted(input, catalogue), 0};
        Monster &m = content.monster;
        const QString spoken = spokenName(m.name, input.name, catalogue);
        // In this order: the placeholders see the numbers with the level
        // in them, the references the ones the statblock shows.
        expandPlaceholdersInFields(m, spoken);
        if (withoutLevel)
        {
            content.withoutLevel = takeOffLevel(m);
        }
        expandReferencesInFields(m, spoken, content.withoutLevel);
        return content;
    }
} // namespace monster
