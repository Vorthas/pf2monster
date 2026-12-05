// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Widgets/HelpDialog.h"

#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QFile>
#include <QPalette>
#include <QPointer>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextCursor>
#include <QTextDocument>
#include <QUrl>
#include <QVBoxLayout>

#include <array>

namespace
{
    // The heading's level ("### Text" is 3), 0 if the line isn't one.
    int headingLevel(const QString &line)
    {
        int level = 0;
        while (level < line.size() && line.at(level) == QLatin1Char('#'))
        {
            ++level;
        }
        return level > 0 && level < line.size() && line.at(level) == QLatin1Char(' ') ? level : 0;
    }

    // The lines under a heading, up to the next heading of its level or
    // higher; empty if it isn't there.
    QStringList section(const QString &docs, const QString &heading)
    {
        const QStringList lines = docs.split(QLatin1Char('\n'));
        const int level = headingLevel(heading);
        QStringList out;
        bool inside = false;
        for (const QString &line : lines)
        {
            if (inside)
            {
                const int l = headingLevel(line);
                if (l > 0 && l <= level)
                {
                    break;
                }
                out << line;
            }
            else if (line.trimmed() == heading)
            {
                inside = true;
            }
        }
        return out;
    }

    // The first block of lines that pass `starts` (a table's "|" lines),
    // with the lines after each that continue it (`continues`), up to a
    // blank line or a line that does neither.
    QString firstBlock(const QStringList &lines, bool (*starts)(const QString &),
                       bool (*continues)(const QString &))
    {
        QStringList block;
        for (const QString &line : lines)
        {
            if (starts(line) || (!block.isEmpty() && continues(line)))
            {
                block << line;
            }
            else if (!block.isEmpty())
            {
                break;
            }
        }
        return block.join(QLatin1Char('\n'));
    }

    bool isTableLine(const QString &line)
    {
        return line.trimmed().startsWith(QLatin1Char('|'));
    }

    bool isListItem(const QString &line)
    {
        return line.startsWith(QLatin1String("* ")) || line.startsWith(QLatin1String("- "));
    }

    // A list item wrapped onto the next line (indented, not blank).
    bool isContinuation(const QString &line)
    {
        return !line.trimmed().isEmpty() && line.at(0).isSpace();
    }

    bool never(const QString &)
    {
        return false;
    }

    // `a` with `amount` (0 to 1) of `b` mixed in.
    QColor mix(const QColor &a, const QColor &b, double amount)
    {
        return QColor::fromRgbF(static_cast<float>(a.redF() + (b.redF() - a.redF()) * amount),
                                static_cast<float>(a.greenF() + (b.greenF() - a.greenF()) * amount),
                                static_cast<float>(a.blueF() + (b.blueF() - a.blueF()) * amount));
    }

    // Code spans (the placeholders and formulas) stand out from the text
    // they're in: a tint of the style's highlight colour behind them, and
    // their text towards it. From the palette, so any theme works.
    void highlightCode(QTextDocument *doc, const QPalette &palette)
    {
        const QColor base = palette.color(QPalette::Base);
        const QColor text = palette.color(QPalette::Text);
        const QColor highlight = palette.color(QPalette::Highlight);
        QTextCharFormat code;
        code.setBackground(mix(base, highlight, 0.22));
        code.setForeground(mix(text, highlight, base.lightnessF() < 0.5 ? 0.25 : 0.45));
        for (QTextBlock block = doc->begin(); block.isValid(); block = block.next())
        {
            for (auto it = block.begin(); !it.atEnd(); ++it)
            {
                const QTextFragment fragment = it.fragment();
                if (fragment.charFormat().fontFixedPitch())
                {
                    QTextCursor cursor(doc);
                    cursor.setPosition(fragment.position());
                    cursor.setPosition(fragment.position() + fragment.length(), QTextCursor::KeepAnchor);
                    cursor.mergeCharFormat(code);
                }
            }
        }
    }

    // The open windows, by topic.
    std::array<QPointer<HelpDialog>, 2> &openDialogs()
    {
        static std::array<QPointer<HelpDialog>, 2> dialogs;
        return dialogs;
    }
}

void HelpDialog::showTopic(Topic topic)
{
    QPointer<HelpDialog> &dialog = openDialogs().at(static_cast<std::size_t>(topic));
    if (!dialog)
    {
        dialog = new HelpDialog(topic);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        connect(dialog, &HelpDialog::topicRequested, dialog, &HelpDialog::showTopic);
    }
    dialog->show();
    dialog->raise();
    dialog->activateWindow();
}

void HelpDialog::closeAll()
{
    for (QPointer<HelpDialog> &dialog : openDialogs())
    {
        if (dialog)
        {
            dialog->close();
        }
    }
}

QString HelpDialog::titleFor(Topic topic)
{
    return topic == Topic::Placeholders ? tr("Ability Text Placeholders") : tr("Ability Text Formulas");
}

QString HelpDialog::builtInDocs()
{
    QFile file(QStringLiteral(":/docs/CustomData.md")); // built in: always there
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

QString HelpDialog::markdownFor(Topic topic, const QString &customData)
{
    QString lead;
    QString part;
    if (topic == Topic::Placeholders)
    {
        lead = tr("Type these in a monster's text (its abilities, description, notes, Speeds, HP line, Strikes, "
                  "spells, items and languages) or in a homebrew adjustment or template. The statblock shows what they "
                  "work out to for the monster; the form and the saved file keep what you typed. `{opt:...}` "
                  "only works in an adjustment or template.");
        part = firstBlock(section(customData, QStringLiteral("### Text placeholders")), isTableLine, never);
    }
    else
    {
        lead = tr("A formula goes in `{=...}` in a text, or in a homebrew `\"expr\"`. It is whole-number "
                  "arithmetic, rounded down: `+ - * /`, parentheses, `min(a, b)` and `max(a, b)`, using "
                  "`level` and the monster's statistics (`hp`, `will`, `spelldc`, ...). Some that come up "
                  "often:");
        part = firstBlock(section(customData, QStringLiteral("#### Common Formulas")), isListItem, isContinuation);
    }
    if (part.isEmpty())
    {
        return QString();
    }
    return lead + QStringLiteral("\n\n") + part + QLatin1Char('\n');
}

HelpDialog::HelpDialog(Topic topic, QWidget *parent) : QDialog(parent)
{
    setWindowTitle(titleFor(topic));
    auto *layout = new QVBoxLayout(this);
    browser_ = new QTextBrowser;
    browser_->setOpenLinks(false);
    const QString markdown = markdownFor(topic, builtInDocs());
    if (markdown.isEmpty())
    {
        browser_->setPlainText(tr("This part of the built-in docs/CustomData.md couldn't be found."));
    }
    else
    {
        browser_->setMarkdown(markdown);
        // "\|" (a "|" inside a table cell) is shown as typed: make it "|".
        QTextDocument *doc = browser_->document();
        QTextCursor cursor(doc);
        while (!(cursor = doc->find(QStringLiteral("\\|"), cursor)).isNull())
        {
            cursor.insertText(QStringLiteral("|"), cursor.charFormat());
        }
        highlightCode(doc, browser_->palette());
    }
    connect(browser_, &QTextBrowser::anchorClicked, this, [this](const QUrl &url) {
        if (url.scheme() == QLatin1String("http") || url.scheme() == QLatin1String("https"))
        {
            QDesktopServices::openUrl(url);
        }
        else if (url.fragment() == QLatin1String("formulas"))
        {
            emit topicRequested(Topic::Formulas);
        }
        else if (url.fragment() == QLatin1String("text-placeholders"))
        {
            emit topicRequested(Topic::Placeholders);
        }
    });
    layout->addWidget(browser_);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
    // Sized for the style it's shown in: the table is wide, the list short.
    const QFontMetrics metrics = fontMetrics();
    if (topic == Topic::Placeholders)
    {
        resize(metrics.averageCharWidth() * 120, metrics.height() * 35);
    }
    else
    {
        resize(metrics.averageCharWidth() * 100, metrics.height() * 26);
    }
}
