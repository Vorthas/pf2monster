// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include "Export/StatblockExport.h"
#include "Model/Catalogue.h"
#include "Model/Document.h"
#include "Model/Monster.h"
#include "Rendering/Statblock.h"

#include <QJsonObject>
#include <QMainWindow>

#include <array>
#include <memory>
#include <optional>

class HazardEditor;
class MonsterEditor;
class MonsterList;
class PreviewWidget;
class QAction;
class QMenu;
class HomebrewEditor;
class QSplitter;
class QStackedWidget;
namespace scribe
{
    class RenderScheduler;
} // namespace scribe

// The main window: the editor (with the monster list in its lower-left
// corner) and the statblock preview, side by side.
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow();
    ~MainWindow() override;

    // Opens a monster file. False (after telling the user) if it can't.
    bool openFile(const QString &path);
    // Shows the monsters in `folder` in the list.
    void openFolder(const QString &folder);

protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void newMonster();
    void newHazard();
    // Starts `monster` as a new document, with the theme last picked.
    void startNew(monster::Monster monster);
    void open();
    void chooseFolder();
    bool save();
    bool saveAs();
    // Tells the user why a save failed (`error`); false.
    bool saveFailed(const QString &error);
    // After a save: remembered as the last one, shown in the list.
    void saved();
    void duplicateMonster();
    void deleteMonster();
    // Asks what to do with unsaved changes; false to stay.
    bool maybeSave();
    // Opens the monster picked in the list (after maybeSave()).
    void switchTo(const QString &path);
    // Shows the open document's creature or hazard as it is now (after
    // monster::Document::replaced): the form, the menus, the statblock.
    void showMonster();
    // Shows the monster in its form: the hazard form for a hazard, the
    // creature form otherwise, with the monster list under it.
    void loadEditor();
    // The title and the undo actions (after monster::Document::stateChanged).
    void updateTitle();
    // A form changed the creature or hazard.
    void edited();

    // Fills the Collection menu with the folder's monsters.
    void fillCollectionMenu();
    // Find Monster: a search over the collection; opens the one picked.
    void findMonster();
    // Help > About: the version, the licences and the ORC credits.
    void about();

    void applyHints();
    // Gives the open monster theme `key` (an undoable edit) and makes it
    // the one new monsters get.
    void setTheme(const QString &key);
    // `monster`'s Statblock as the preview and the exports make it: the
    // catalogue shown (with the homebrew draft while one is previewed) and
    // the View and Creature or Hazard options.
    monster::StatblockExport statblock(const monster::Monster &monster) const;
    void applyRoadmap(const QString &id);
    void clearRoadmap();
    void addModifier(const QString &id);
    // The Adjustments and Templates menus, from monster::modifiers().
    void fillModifierMenus();
    // The Roadmap menu, from monster::roadmaps().
    void fillRoadmapMenu();
    // Homebrew menu.
    void openHomebrewFolder();
    void editHomebrewFolders();
    // Reads all homebrew again; `showProblems`: the problems message too.
    void reloadHomebrew(bool showProblems = true);
    // Opens a homebrew editor (it deletes itself when closed).
    void editHomebrew(HomebrewEditor *editor);
    // While a homebrew adjustment/template is edited: the statblock shows
    // the open monster with `entry` applied (empty: back to the monster).
    void previewHomebrew(const QJsonObject &entry);
    // The problems the last homebrew load found, if any, in a dialog and
    // the log.
    void showHomebrewProblems();
    // Opens the Mythic dialog for the applied entry at `index`, or for the
    // monster's Mythic entry (a new one if it has none) when -1.
    void editMythic(int index = -1);
    // The options dialog of the applied adjustment at `index`, or of a new
    // one with this id (index -1); false if it was cancelled.
    bool editOptions(int index, const QString &id = QString());
    // Gives the applied adjustment at `index` these options, or adds `id`
    // with them (index -1): one undo step, if it changes anything.
    void setOptions(int index, const QString &id, const QJsonObject &options);
    // The applied adjustment's dialog, whichever it has.
    void editModifier(int index);
    void exportScribe();
    void copyScribe();
    // The PF2e Statblocks code block for Obsidian (plan section 14), with
    // the catalogue and Proficiency without Level the Statblock shows.
    // Creatures only so far: greyed for a hazard (loadEditor()).
    [[nodiscard]] QString obsidianMarkdown() const;
    void exportObsidian();
    void copyObsidian();
    void exportPdf(bool a4);
    void exportPng();
    // Asks where to export to, starting in the last export folder with the
    // creature or hazard's name; empty if cancelled. Remembers the folder.
    QString askExportPath(const QString &title, const QString &suffix, const QString &filter);
    void importFromWebsite();
    // Copies these website downloads into the collection; returns the new
    // files.
    QStringList importFiles(const QStringList &paths);

    void applyPanelShares();
    void storePanelShares();

    // The adjustments, templates and domains the app knows: read at start,
    // made again when homebrew is reloaded (the forms and editors keep a
    // reference to this member).
    monster::Catalogue catalogue_;
    // The homebrew entry being edited, while its editor shows a preview.
    std::optional<monster::Modifier> previewDraft_;
    // The open creature or hazard, its file and its undo history.
    monster::Document document_;
    const monster::Monster &monster() const { return document_.monster(); }
    // The open monster with the homebrew entry being edited applied, shown
    // instead of it while the editor is open.
    std::optional<monster::Monster> previewMonster_;
    QAction *undoAction_ = nullptr;
    QAction *redoAction_ = nullptr;

    QSplitter *splitter_ = nullptr;
    MonsterList *monsterList_ = nullptr;
    QMenu *collectionMenu_ = nullptr;
    QMenu *roadmapMenu_ = nullptr;
    QMenu *adjustmentMenu_ = nullptr;
    QMenu *templateMenu_ = nullptr;
    QAction *folderAction_ = nullptr;
    QAction *importAction_ = nullptr;
    QAction* m_exportObsidianAction = nullptr;
    QAction* m_copyObsidianAction = nullptr;
    MonsterEditor *editor_ = nullptr;
    HazardEditor *hazardEditor_ = nullptr; // for a hazard (plan 13)
    QStackedWidget *editors_ = nullptr;    // the two forms, one shown
    PreviewWidget *preview_ = nullptr;

    // Lays the statblock out in the background; the preview keeps showing
    // the last layout until the newest build is done.
    std::unique_ptr<scribe::RenderScheduler> renderer_;
    QString newTheme_; // the theme last picked: new and imported monsters get it
    QAction *compactAction_ = nullptr;
    QAction *withoutLevelAction_ = nullptr;

    // Each panel's share of the window's width (editor, preview).
    std::array<double, 2> panelShares_{0.73, 0.27};

    static constexpr const char *kPanelSharesKey = "window/panelShares";
    static constexpr const char *kGeometryKey = "window/geometry";
    static constexpr const char *kListSplitKey = "window/listSplit";
    static constexpr const char *kFindSplitKey = "window/findMonsterSplit";
    static constexpr const char *kShowListKey = "view/monsterList";
    static constexpr const char *kThemeKey = "view/lastTheme";
    static constexpr const char *kCompactKey = "view/compactSpacing";
    static constexpr const char *kWithoutLevelKey = "view/proficiencyWithoutLevel";
    static constexpr const char *kLastFolderKey = "files/lastFolder";
    static constexpr const char *kLastExportFolderKey = "files/lastExportFolder";
    static constexpr const char *kCollectionKey = "collection/folder";
    static constexpr const char *kLastMonsterKey = "collection/lastMonster";
};
