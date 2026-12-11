// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

// The four file dialogs for creature and hazard files, seen from outside
// (written before favorite folders were added to them, and passing on
// both): Open, Open Folder, Save As, and Import from Website. For each:
// its title, where it starts, its filters and mode, and what choosing in it
// (or cancelling) does. The dialogs are Qt's own here (offscreen): the test
// fills them in. everyDialogShowsTheFavorites was added with the
// favorites.

#include "MainWindow.h"

#include "Model/Homebrew.h"
#include "Model/Monster.h"
#include "Widgets/MonsterList.h"

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QFileDialog>
#include <QLineEdit>
#include <QRegularExpression>
#include <QSettings>
#include <QTimer>
#include <QtTest>

#include <memory>

namespace
{
    QAction *action(QWidget *window, const QString &text)
    {
        for (QAction *a : window->findChildren<QAction *>())
        {
            if (a->text().remove(QLatin1Char('&')) == text)
            {
                return a;
            }
        }
        return nullptr;
    }

    // What the dialog was like when it showed.
    struct Seen
    {
        bool shown = false;
        QString title;
        QString folder;
        QStringList selected; // files suggested
        QStringList filters;
        QFileDialog::FileMode fileMode = QFileDialog::AnyFile;
        QFileDialog::AcceptMode acceptMode = QFileDialog::AcceptOpen;
        bool dirsOnly = false;
        QWidget *parent = nullptr;
        QList<QUrl> sidebar;
        bool qtsOwn = false;
    };

    // Answers the next file dialog: notes it in `seen`, then sets its
    // folder to `folder` and types `name` in its name box, as a user would,
    // and accepts; an empty folder cancels.
    void answer(std::shared_ptr<Seen> seen, const QString &folder, const QString &name = QString())
    {
        auto *timer = new QTimer;
        timer->setInterval(20);
        QObject::connect(timer, &QTimer::timeout, timer, [timer, seen, folder, name] {
            auto *dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
            if (!dialog)
            {
                return;
            }
            timer->deleteLater();
            seen->shown = true;
            seen->title = dialog->windowTitle();
            seen->folder = dialog->directory().absolutePath();
            seen->selected = dialog->selectedFiles();
            seen->filters = dialog->nameFilters();
            seen->fileMode = dialog->fileMode();
            seen->acceptMode = dialog->acceptMode();
            seen->dirsOnly = dialog->testOption(QFileDialog::ShowDirsOnly);
            seen->parent = dialog->parentWidget();
            seen->sidebar = dialog->sidebarUrls();
            seen->qtsOwn = dialog->testOption(QFileDialog::DontUseNativeDialog);
            if (folder.isEmpty())
            {
                dialog->reject();
                return;
            }
            dialog->setDirectory(folder);
            if (auto *edit = dialog->findChild<QLineEdit *>(QStringLiteral("fileNameEdit")))
            {
                edit->setText(name);
            }
            QMetaObject::invokeMethod(dialog, "accept");
        });
        timer->start();
    }

    const QStringList kJsonFilters{QStringLiteral("Creatures and Hazards (*.json)"), QStringLiteral("All files (*)")};
} // namespace

class FileDialogFlowTests : public QObject
{
    Q_OBJECT

    QString home;
    QString collection; // fresh per test
    QString elsewhere;  // fresh per test: another folder of files
    QString lastFolder; // fresh per test: where dialogs start
    std::unique_ptr<MainWindow> window;

    static QString write(const QString &folder, const QString &name)
    {
        monster::Monster m;
        m.name = name;
        m.level = 2;
        const QString path = QDir(folder).filePath(name + QStringLiteral(".json"));
        [[maybe_unused]] const bool saved = m.save(path);
        return path;
    }

    void start()
    {
        window = std::make_unique<MainWindow>();
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    }

    // Runs File > `menu`, its dialog answered with `folder` and `name`
    // (see answer()).
    std::shared_ptr<Seen> run(const QString &menu, const QString &folder, const QString &name = QString())
    {
        auto seen = std::make_shared<Seen>();
        answer(seen, folder, name);
        QAction *a = action(window.get(), menu);
        if (a)
        {
            a->trigger();
        }
        return seen;
    }

    static QString setting(const char *key) { return QSettings().value(QLatin1String(key)).toString(); }

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("PF2eMonsterBuilderTest"));
        QCoreApplication::setApplicationName(QStringLiteral("FileDialogFlowTests"));
        home = QDir::homePath();
        QVERIFY2(home.contains(QStringLiteral("AppTests")), qPrintable(home));
    }
    void init()
    {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("^QBasicTimer::start")));
        const QString name = QString::fromLatin1(QTest::currentTestFunction());
        collection = QDir(home).filePath(QStringLiteral("collection-%1").arg(name));
        elsewhere = QDir(home).filePath(QStringLiteral("elsewhere-%1").arg(name));
        lastFolder = QDir(home).filePath(QStringLiteral("last-%1").arg(name));
        for (const QString &folder : {collection, elsewhere, lastFolder})
        {
            QDir(folder).removeRecursively(); // only ever the test's own scratch folders
            QVERIFY(QDir().mkpath(folder));
        }
        QSettings().clear();
        // Qt's own file dialog settings (QtProject.conf, in the scratch
        // XDG_CONFIG_HOME) last from run to run: start each case without a
        // sidebar left there.
        QSettings(QSettings::UserScope, QStringLiteral("QtProject")).remove(QStringLiteral("FileDialog/shortcuts"));
        QSettings().setValue(QStringLiteral("collection/folder"), collection);
        QSettings().setValue(QStringLiteral("files/lastFolder"), lastFolder);
        monster::setHomebrewLogFolder(collection);
    }
    void cleanup() { window.reset(); }
    void cleanupTestCase() { QSettings().clear(); }

    void openStartsInTheLastFolder();
    void openCancelled();
    void openFolderStartsInTheCollection();
    void saveAsStartsAtTheFile();
    void saveAsNewStartsInTheLastFolder();
    void importCopiesIntoTheCollection();
    void everyDialogShowsTheFavorites();
};

void FileDialogFlowTests::openStartsInTheLastFolder()
{
    const QString imp = write(elsewhere, QStringLiteral("Imp"));
    start();
    const auto seen = run(QStringLiteral("Open..."), elsewhere, QStringLiteral("Imp.json"));
    QVERIFY(seen->shown);
    QCOMPARE(seen->title, QStringLiteral("Open Creature or Hazard"));
    QCOMPARE(seen->folder, lastFolder);
    QCOMPARE(seen->filters, kJsonFilters);
    QCOMPARE(seen->fileMode, QFileDialog::ExistingFile);
    QCOMPARE(seen->acceptMode, QFileDialog::AcceptOpen);
    QCOMPARE(seen->parent, window.get());
    QCOMPARE(setting("collection/lastMonster"), imp);
    QCOMPARE(setting("files/lastFolder"), elsewhere);
    QCOMPARE(setting("collection/folder"), collection); // the list stays
}

void FileDialogFlowTests::openCancelled()
{
    write(elsewhere, QStringLiteral("Imp"));
    start();
    const QString before = setting("collection/lastMonster");
    const auto seen = run(QStringLiteral("Open..."), QString());
    QVERIFY(seen->shown);
    QCOMPARE(setting("collection/lastMonster"), before);
    QCOMPARE(setting("files/lastFolder"), lastFolder);
}

void FileDialogFlowTests::openFolderStartsInTheCollection()
{
    write(elsewhere, QStringLiteral("Imp"));
    write(elsewhere, QStringLiteral("Kobold"));
    start();
    const auto seen = run(QStringLiteral("Open Folder..."), elsewhere);
    QVERIFY(seen->shown);
    QCOMPARE(seen->title, QStringLiteral("Open Folder"));
    QCOMPARE(seen->folder, collection);
    QCOMPARE(seen->fileMode, QFileDialog::Directory);
    QVERIFY(seen->dirsOnly);
    QCOMPARE(seen->parent, window.get());
    QCOMPARE(setting("collection/folder"), elsewhere);
    auto *list = window->findChild<MonsterList *>();
    QVERIFY(list);
    QCOMPARE(list->folder(), elsewhere);
    QCOMPARE(int(list->entries().size()), 2);
    QCOMPARE(setting("files/lastFolder"), lastFolder); // Open Folder doesn't move it

    // Cancelled: the list stays.
    const auto again = run(QStringLiteral("Open Folder..."), QString());
    QVERIFY(again->shown);
    QCOMPARE(again->folder, elsewhere);
    QCOMPARE(list->folder(), elsewhere);
}

void FileDialogFlowTests::saveAsStartsAtTheFile()
{
    const QString imp = write(collection, QStringLiteral("Imp"));
    start();
    QVERIFY(window->openFile(imp));
    const auto seen = run(QStringLiteral("Save As..."), elsewhere, QStringLiteral("Copy of Imp"));
    QVERIFY(seen->shown);
    QCOMPARE(seen->title, QStringLiteral("Save Creature or Hazard"));
    QCOMPARE(seen->folder, collection);
    QCOMPARE(seen->selected, QStringList{imp});
    QCOMPARE(seen->filters, QStringList{QStringLiteral("Creatures and Hazards (*.json)")});
    QCOMPARE(seen->acceptMode, QFileDialog::AcceptSave);
    QCOMPARE(seen->parent, window.get());
    const QString copy = QDir(elsewhere).filePath(QStringLiteral("Copy of Imp.json")); // .json added
    QVERIFY(QFileInfo::exists(copy));
    QCOMPARE(setting("collection/lastMonster"), copy);
    QCOMPARE(setting("files/lastFolder"), elsewhere);
}

void FileDialogFlowTests::saveAsNewStartsInTheLastFolder()
{
    start();
    QAction *newCreature = action(window.get(), QStringLiteral("New Creature"));
    QVERIFY(newCreature);
    newCreature->trigger();
    const auto seen = run(QStringLiteral("Save As..."), QString());
    QVERIFY(seen->shown);
    QCOMPARE(seen->folder, lastFolder);
    QCOMPARE(seen->selected.size(), 1);
    QCOMPARE(QFileInfo(seen->selected.first()).absolutePath(), lastFolder);
    QVERIFY2(seen->selected.first().endsWith(QStringLiteral(".json")), qPrintable(seen->selected.first()));
    QCOMPARE(QDir(lastFolder).entryList(QDir::Files), QStringList()); // cancelled: nothing written
}

void FileDialogFlowTests::importCopiesIntoTheCollection()
{
    const QString imp = write(elsewhere, QStringLiteral("Imp"));
    write(elsewhere, QStringLiteral("Kobold"));
    start();
    const auto seen = run(QStringLiteral("Import from Website..."), elsewhere, QStringLiteral("\"Imp.json\" \"Kobold.json\""));
    QVERIFY(seen->shown);
    QCOMPARE(seen->title, QStringLiteral("Import from Website"));
    QCOMPARE(seen->folder, lastFolder);
    QCOMPARE(seen->filters, kJsonFilters);
    QCOMPARE(seen->fileMode, QFileDialog::ExistingFiles);
    QCOMPARE(seen->parent, window.get());
    QCOMPARE(QDir(collection).entryList(QDir::Files, QDir::Name),
             (QStringList{QStringLiteral("Imp.json"), QStringLiteral("Kobold.json")}));
    QVERIFY(QFileInfo::exists(imp)); // the downloads stay
    QCOMPARE(QFileInfo(setting("collection/lastMonster")).absolutePath(), collection);
    QCOMPARE(setting("files/lastFolder"), elsewhere);
}

// Since favorite folders (Todo item 14): Open, Open Folder, Save As, and
// Import from Website are Qt's own dialog with Computer, Home, and the
// favorites in the sidebar; the exports aren't.
void FileDialogFlowTests::everyDialogShowsTheFavorites()
{
    QSettings().setValue(QStringLiteral("dialogs/favoriteFolders"), QStringList{elsewhere, lastFolder});
    const QList<QUrl> sidebar{QUrl(QStringLiteral("file:")), QUrl::fromLocalFile(QDir::homePath()),
                              QUrl::fromLocalFile(elsewhere), QUrl::fromLocalFile(lastFolder)};
    start();
    for (const QString &menu : {QStringLiteral("Open..."), QStringLiteral("Open Folder..."),
                                QStringLiteral("Save As..."), QStringLiteral("Import from Website...")})
    {
        const auto seen = run(menu, QString());
        QVERIFY2(seen->shown, qPrintable(menu));
        QCOMPARE(seen->sidebar, sidebar);
        QVERIFY2(seen->qtsOwn, qPrintable(menu));
    }
    const auto exported = run(QStringLiteral("Export Scribe Markdown..."), QString());
    QVERIFY(exported->shown);
    QVERIFY(!exported->sidebar.contains(QUrl::fromLocalFile(elsewhere)));
}

QTEST_MAIN(FileDialogFlowTests)
#include "FileDialogFlowTests.moc"
