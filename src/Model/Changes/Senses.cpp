// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Model/Changes/Senses.h"

#include "Model/Adjustments.h"

namespace monster::changes
{
    namespace
    {
        // Whether a sense is in the Perception note as a word ("darkvision"
        // in "greater darkvision"): "scent (imprecise) 30 feet" -> "scent".
        bool hasSense(const QString &note, const QString &sense)
        {
            static const QRegularExpression cut(QStringLiteral(R"(\s*[\(\d].*$)"));
            const QString base = QString(sense).remove(cut).trimmed();
            if (base.isEmpty())
            {
                return false;
            }
            const QRegularExpression word(QStringLiteral(R"(\b%1\b)").arg(QRegularExpression::escape(base)),
                                          QRegularExpression::CaseInsensitiveOption);
            return word.match(note).hasMatch();
        }

        // A sense it has that becomes another, in place: "darkvision" ->
        // "greater darkvision" (not when it has that already).
        void upgradeSense(Monster &m, const QString &from, const QString &to)
        {
            QString &note = m.stat(QStringLiteral("perception")).note;
            if (hasSense(note, to))
            {
                return;
            }
            const QRegularExpression word(QStringLiteral(R"(\b%1\b)").arg(QRegularExpression::escape(from)),
                                          QRegularExpression::CaseInsensitiveOption);
            note.replace(word, to);
        }
    } // namespace

    void read(Senses &part, const QJsonObject &changes)
    {
        part.senses = readStrings(changes.value(QStringLiteral("senses")));
        const QJsonObject upgrades = changes.value(QStringLiteral("senseUpgrades")).toObject();
        for (auto it = upgrades.begin(); it != upgrades.end(); ++it)
        {
            part.senseUpgrades.emplace_back(it.key(), it.value().toString());
        }
    }

    void applySenses(const Senses &part, Context &c)
    {
        Monster &m = c.m;
        const ChoiceText &choice = c.choice;
        // Before the senses it adds: Rumored gives darkvision, or greater
        // darkvision to one that has it.
        for (const auto &[from, to] : part.senseUpgrades)
        {
            upgradeSense(m, from, to);
        }
        QStringList senses;
        for (const QString &listed : part.senses)
        {
            // A typed list ("low-light vision, scent (imprecise) 30
            // feet"): each one.
            senses << splitList(expandChoices(listed, choice)).first;
        }
        for (const QString &sense : senses)
        {
            if (sense.trimmed().isEmpty())
            {
                continue;
            }
            QString &note = m.stat(QStringLiteral("perception")).note;
            // Darkvision covers low-light vision; greater darkvision,
            // darkvision.
            if (hasSense(note, sense) ||
                (sense.startsWith(QLatin1String("low-light vision")) &&
                 note.contains(QLatin1String("darkvision"), Qt::CaseInsensitive)))
            {
                continue;
            }
            addMissing(note, sense);
        }
    }
} // namespace monster::changes
