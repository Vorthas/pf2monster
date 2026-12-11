// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

// The Collection menu's creatures and hazards (written before the folder
// grouping moved into the Model, and passing on both): a submenu per
// collection folder, folders first, each sorted by name ignoring case; three
// levels deep, deeper folders a submenu named by their path; "Name (level)",
// & shown as written; the open one checked; "(Nothing in this folder)" for
// an empty collection.

#include "MainWindow.h"

#include "Model/Homebrew.h"
#include "Model/Monster.h"

#include <QAction>
#include <QDir>
#include <QMenu>
#include <QMenuBar>
#include <QRegularExpression>
#include <QSettings>
#include <QtTest>

#include <memory>

class CollectionMenuTests : public QObject
{
    Q_OBJECT

    QString home;
    QString collection;
    std::unique_ptr<MainWindow> window;

    QString write(const QString &folder, const QString &name, int level)
    {
        monster::Monster m;
        m.name = name;
        m.level = level;
        const QDir dir(QDir(collection).filePath(folder));
        [[maybe_unused]] const bool made = QDir().mkpath(dir.path());
        const QString path = dir.filePath(QString(name).replace(QLatin1Char('&'), QLatin1Char('_')) +
                                          QStringLiteral(".json"));
        [[maybe_unused]] const bool saved = m.save(path);
        return path;
    }

    QMenu *collectionMenu()
    {
        for (QAction *a : window->menuBar()->actions())
        {
            if (a->text().remove(QLatin1Char('&')) == QStringLiteral("Collection"))
            {
                emit a->menu()->aboutToShow();
                return a->menu();
            }
        }
        return nullptr;
    }

    // The menu between its separators: submenus ("name/") and entries, one
    // per line, indented by level; "[x]" before the checked one.
    static void list(QMenu *menu, int depth, QStringList &lines)
    {
        for (QAction *a : menu->actions())
        {
            const QString indent(depth * 2, QLatin1Char(' '));
            if (a->menu())
            {
                lines << indent + a->text() + QLatin1Char('/');
                list(a->menu(), depth + 1, lines);
            }
            else if (!a->isSeparator())
            {
                lines << indent + (a->isChecked() ? QStringLiteral("[x] ") : QString()) + a->text();
            }
        }
    }
    QString entries()
    {
        QMenu *menu = collectionMenu();
        if (!menu)
        {
            return QStringLiteral("no Collection menu");
        }
        // Only the part between the first and last separators.
        const QList<QAction *> actions = menu->actions();
        int first = -1;
        int last = -1;
        for (int i = 0; i < actions.size(); ++i)
        {
            if (actions[i]->isSeparator())
            {
                if (first < 0)
                {
                    first = i;
                }
                last = i;
            }
        }
        QMenu part;
        for (int i = first + 1; i < last; ++i)
        {
            part.addAction(actions[i]);
        }
        QStringList lines;
        list(&part, 0, lines);
        return lines.join(QLatin1Char('\n'));
    }

    void start()
    {
        window = std::make_unique<MainWindow>();
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    }

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("PF2eMonsterBuilderTest"));
        QCoreApplication::setApplicationName(QStringLiteral("CollectionMenuTests"));
        home = QDir::homePath();
        QVERIFY2(home.contains(QStringLiteral("AppTests")), qPrintable(home));
    }
    void init()
    {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("^QBasicTimer::start")));
        collection = QDir(home).filePath(
            QStringLiteral("collection-%1").arg(QString::fromLatin1(QTest::currentTestFunction())));
        QDir(collection).removeRecursively(); // only ever the test's own scratch folder
        QVERIFY(QDir().mkpath(collection));
        QSettings().clear();
        QSettings().setValue(QStringLiteral("collection/folder"), collection);
        monster::setHomebrewLogFolder(collection);
    }
    void cleanup() { window.reset(); }
    void cleanupTestCase() { QSettings().clear(); }

    void foldersFirstThreeDeep();
    void emptyCollection();
};

void CollectionMenuTests::foldersFirstThreeDeep()
{
    write(QString(), QStringLiteral("rat"), 0);
    write(QString(), QStringLiteral("Cat & Mouse"), -1);
    const QString wolf = write(QStringLiteral("beasts"), QStringLiteral("Wolf"), 1);
    write(QStringLiteral("beasts"), QStringLiteral("bear"), 3);
    write(QStringLiteral("Aquatic"), QStringLiteral("Shark"), 4);
    write(QStringLiteral("a/b/c/d"), QStringLiteral("Deep One"), 9);
    write(QStringLiteral("a/b/c"), QStringLiteral("Three Down"), 5);
    write(QStringLiteral("a/b"), QStringLiteral("Middle One"), 2);
    start();
    QVERIFY(window->openFile(wolf));
    QCOMPARE(entries(), QStringLiteral("a/\n"
                                       "  b/\n"
                                       "    c/\n"
                                       "      Three Down (5)\n"
                                       "    c/d/\n"
                                       "      Deep One (9)\n"
                                       "    Middle One (2)\n"
                                       "Aquatic/\n"
                                       "  Shark (4)\n"
                                       "beasts/\n"
                                       "  bear (3)\n"
                                       "  [x] Wolf (1)\n"
                                       "Cat && Mouse (-1)\n"
                                       "rat (0)"));
}

void CollectionMenuTests::emptyCollection()
{
    start();
    QCOMPARE(entries(), QStringLiteral("(Nothing in this folder)"));
}

QTEST_MAIN(CollectionMenuTests)
#include "CollectionMenuTests.moc"
