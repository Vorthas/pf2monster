// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Model/Changes/Languages.h"

#include "Model/Adjustments.h"

namespace monster::changes
{
    namespace
    {
        // "telepathy 100 feet" after the languages' semicolon ("Aklo,
        // Common; telepathy 100 feet"): added, or its amount raised if it
        // has a smaller one. A line of only such things ("telepathy 30
        // feet") counts them as after the semicolon.
        void addLanguageExtra(QString &languages, const QString &extra)
        {
            const QString wanted = extra.trimmed();
            if (wanted.isEmpty())
            {
                return;
            }
            const QString word = wanted.section(QLatin1Char(' '), 0, 0);
            const qsizetype semi = languages.indexOf(QLatin1Char(';'));
            QStringList head, extras;
            for (const QString &item : (semi < 0 ? languages : languages.left(semi)).split(QLatin1Char(',')))
            {
                if (!item.trimmed().isEmpty())
                {
                    head << item.trimmed();
                }
            }
            if (semi >= 0)
            {
                for (const QString &item : languages.mid(semi + 1).split(QLatin1Char(',')))
                {
                    if (!item.trimmed().isEmpty())
                    {
                        extras << item.trimmed();
                    }
                }
            }
            if (const qsizetype at = findItem(head, word); at >= 0)
            {
                extras << head.takeAt(at);
            }
            if (const qsizetype at = findItem(extras, word); at >= 0)
            {
                static const QRegularExpression number(QStringLiteral(R"(\d+)"));
                const QRegularExpressionMatch has = number.match(extras[at]);
                const std::optional<int> amount = firstNumber(wanted);
                if (has.hasMatch() && amount && has.captured().toInt() < *amount)
                {
                    extras[at].replace(has.capturedStart(), has.capturedLength(), QString::number(*amount));
                }
            }
            else
            {
                extras << wanted;
            }
            const QString list = head.join(QStringLiteral(", "));
            languages = extras.isEmpty() ? list
                        : list.isEmpty() ? extras.join(QStringLiteral(", "))
                                         : list + QStringLiteral("; ") + extras.join(QStringLiteral(", "));
        }

        // Takes languages out of its Languages line: "all" empties it;
        // a name takes the item that is it or starts with it and a space
        // ("telepathy" takes "telepathy 100 feet"), before or after the
        // semicolon.
        void removeLanguagesFrom(QString &languages, const QStringList &names)
        {
            for (const QString &name : names)
            {
                if (name.trimmed().compare(QLatin1String("all"), Qt::CaseInsensitive) == 0)
                {
                    languages.clear();
                    return;
                }
            }
            auto takes = [&](const QString &item) {
                for (const QString &name : names)
                {
                    const QString wanted = name.trimmed();
                    if (!wanted.isEmpty() && (item.compare(wanted, Qt::CaseInsensitive) == 0 ||
                                              item.startsWith(wanted + QLatin1Char(' '), Qt::CaseInsensitive)))
                    {
                        return true;
                    }
                }
                return false;
            };
            const qsizetype semi = languages.indexOf(QLatin1Char(';'));
            QStringList head, extras;
            for (const QString &item : (semi < 0 ? languages : languages.left(semi)).split(QLatin1Char(',')))
            {
                if (!item.trimmed().isEmpty() && !takes(item.trimmed()))
                {
                    head << item.trimmed();
                }
            }
            if (semi >= 0)
            {
                for (const QString &item : languages.mid(semi + 1).split(QLatin1Char(',')))
                {
                    if (!item.trimmed().isEmpty() && !takes(item.trimmed()))
                    {
                        extras << item.trimmed();
                    }
                }
            }
            const QString list = head.join(QStringLiteral(", "));
            languages = extras.isEmpty() ? list
                        : list.isEmpty() ? extras.join(QStringLiteral(", "))
                                         : list + QStringLiteral("; ") + extras.join(QStringLiteral(", "));
        }
    } // namespace

    void read(Languages &part, const QJsonObject &changes)
    {
        part.languages = readStrings(changes.value(QStringLiteral("languages")));
        part.languagesAlways = changes.value(QStringLiteral("languagesAlways")).toBool();
        part.removeLanguages = readStrings(changes.value(QStringLiteral("removeLanguages")));
        part.languageExtras = readStrings(changes.value(QStringLiteral("languageExtras")));
    }

    void applyLanguages(const Languages &part, Context &c)
    {
        Monster &m = c.m;
        const ChoiceText &choice = c.choice;
        if (!part.removeLanguages.isEmpty())
        {
            removeLanguagesFrom(m.languages, part.removeLanguages);
        }
        if (part.languagesAlways)
        {
            for (const QString &language : part.languages)
            {
                addMissing(m.languages, language);
            }
        }
        else if (!m.languages.trimmed().isEmpty())
        {
            for (const QString &language : part.languages)
            {
                // "Common; telepathy 100 feet" has languages; "telepathy
                // 100 feet" alone has none.
                if (!splitList(m.languages).first.isEmpty())
                {
                    addMissing(m.languages, language);
                }
            }
        }
        for (const QString &extra : part.languageExtras)
        {
            addLanguageExtra(m.languages, expandChoices(extra, choice));
        }
    }
} // namespace monster::changes
