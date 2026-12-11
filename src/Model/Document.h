// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include "Model/Monster.h"

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QTimer>

#include <functional>
#include <map>
#include <vector>

namespace monster
{
    // `name` as a file name's base: the characters file systems refuse
    // replaced ("A/B" to "A_B"), spaces simplified, leading dots dropped;
    // `fallback` if nothing is left.
    QString safeFileName(const QString &name, const QString &fallback);
    // A file name for a creature or hazard called `name`: "Temple
    // Guard.json", with the characters file systems refuse replaced. In
    // `dir`, and not taken by another file than `except` ("Temple Guard
    // 2.json" if it is).
    QString fileFor(const QString &dir, const QString &name, const QString &except = QString());

    // The open document: the creature or hazard being edited, its file, the
    // file as last saved (to tell whether it changed) and an undo history
    // per file, kept while the app runs. It asks nothing and shows nothing:
    // the window brings the dialogs and shows what it signals.
    class Document : public QObject
    {
        Q_OBJECT

    public:
        // Edits closer together than this undo as one step (a word typed, a
        // number changed), in milliseconds.
        static constexpr int kEditBurst = 700;
        // Undo steps kept per file.
        static constexpr size_t kMaxUndo = 200;

        explicit Document(QObject *parent = nullptr);

        const Monster &monster() const { return monster_; }
        // For the forms, which edit it in place and then call edited(). The
        // address stays the same for the Document's life.
        Monster *editable() { return &monster_; }

        const QString &path() const { return path_; } // empty until saved or opened
        bool modified() const { return modified_; }   // differs from the file
        bool canUndo() const;
        bool canRedo() const;
        // Its name, or "this creature" / "this hazard" ("This ..." with
        // `capital`) when it has none.
        QString displayName(bool capital = false) const;

        // A new document with no file: `monster`, nothing to save, and no
        // history.
        void startNew(Monster monster);
        // Opens the file at `path`; false, with `error`, if it can't be read
        // (the document stays as it was). `prepare` adjusts what was read
        // without it counting as a change (places for generated abilities).
        bool load(const QString &path, QString *error = nullptr,
                  const std::function<void(Monster &)> &prepare = {});
        // Saves to its file, renamed first when the name changed since the
        // last save ("Old.json" to "New.json", the history moving with it);
        // one never saved goes in `newFolder`, named after it. False, with a
        // message for the user in `error`, if it can't.
        bool save(const QString &newFolder, QString *error = nullptr);
        // Saves to `path`, which becomes its file, the history moving with
        // it.
        bool saveTo(const QString &path, QString *error = nullptr);
        // Drops the changes since the last save and their undo history.
        void discard();
        // Its file is gone (moved to the trash): drops that file's history
        // and starts `next` as a new document.
        void forgetFile(Monster next);

        // The form changed the creature or hazard in place: the first edit
        // of a burst records the state before it as an undo step.
        void edited();
        // Ends the current burst: the next edit is a new undo step.
        void finishEdit();
        // A change from a menu, made by `change`: one undo step, and shown.
        // False (no step) if it changed nothing.
        bool change(const std::function<void(Monster &)> &change);
        void undo();
        void redo();

        void setEditBurst(int milliseconds) { burst_.setInterval(milliseconds); }

    signals:
        // The creature or hazard was replaced (opened, new, undo, redo, a
        // menu change, discard): the form shows it again and the statblock
        // is built at once.
        void replaced();
        // Its file, modified state or undo / redo availability may have
        // changed.
        void stateChanged();

    private:
        struct History
        {
            std::vector<Monster> undo;
            std::vector<Monster> redo;
        };
        History &history() { return histories_[path_]; }
        const History *findHistory() const;
        void pushUndo(Monster before);
        // The history of file `from` belongs to file `to` now.
        void moveHistory(const QString &from, const QString &to);
        void updateModified();
        // Shows the creature or hazard as it is now: a new burst starts from
        // it.
        void show();

        Monster monster_;
        QString path_;
        QJsonObject saved_; // as on disk
        QString savedName_; // its name then: renaming it renames the file
        bool modified_ = false;
        std::map<QString, History> histories_; // by file ("" for a new one)
        Monster beforeEdit_;                   // where the current burst started
        QTimer burst_;
    };
} // namespace monster
