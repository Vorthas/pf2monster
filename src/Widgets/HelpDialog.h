// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include <QDialog>

class QTextBrowser;

// A reference window from the Help menu: a short lead-in and a part of
// docs/CustomData.md (built in as :/docs/CustomData.md), so what it shows is
// whatever the docs list. Not modal, and owned by no window: it stays
// usable beside the main window and the (window-modal) homebrew editor.
// One window per topic: showTopic() opens it or brings it forward.
//   Placeholders: the first table under "### Text placeholders".
//   Formulas: the first list under "#### Common Formulas".
class HelpDialog : public QDialog
{
    Q_OBJECT

public:
    enum class Topic
    {
        Placeholders,
        Formulas
    };

    explicit HelpDialog(Topic topic, QWidget *parent = nullptr);

    // Opens the topic's window, or shows it again if it's open.
    static void showTopic(Topic topic);
    // Closes the open ones (the main window is closing: a window without a
    // parent would keep the app running).
    static void closeAll();

    // The Markdown it shows (lead-in and the docs' part), from the given
    // CustomData.md text; empty if the part can't be found there.
    static QString markdownFor(Topic topic, const QString &customData);
    // The built-in CustomData.md.
    static QString builtInDocs();
    static QString titleFor(Topic topic);

    QTextBrowser *browser() const { return browser_; }

signals:
    // A link to another topic ("see Formulas") was clicked.
    void topicRequested(HelpDialog::Topic topic);

private:
    QTextBrowser *browser_ = nullptr;
};
