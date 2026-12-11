// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Model/Document.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

#include <utility>

namespace monster
{
    QString safeFileName(const QString &name, const QString &fallback)
    {
        static const QRegularExpression unsafe(QStringLiteral(R"([\\/:*?"<>|\x00-\x1f])"));
        QString base = QString(name).replace(unsafe, QStringLiteral("_")).simplified();
        while (base.startsWith(QLatin1Char('.')))
        {
            base.remove(0, 1);
        }
        return base.isEmpty() ? fallback : base;
    }

    QString fileFor(const QString &dir, const QString &name, const QString &except)
    {
        const QString base = safeFileName(name, QObject::tr("Unnamed"));
        const QDir folder(dir);
        const QString exceptPath = except.isEmpty() ? QString() : QFileInfo(except).absoluteFilePath();
        for (int n = 1;; ++n)
        {
            const QString candidate = folder.absoluteFilePath(
                (n == 1 ? base : QStringLiteral("%1 %2").arg(base).arg(n)) + QStringLiteral(".json"));
            if (!QFileInfo::exists(candidate) || candidate == exceptPath)
            {
                return candidate;
            }
        }
    }

    Document::Document(QObject *parent)
        : QObject(parent)
    {
        saved_ = monster_.toJson(); // a new, empty creature: nothing to save
        beforeEdit_ = monster_;
        burst_.setSingleShot(true);
        burst_.setInterval(kEditBurst);
        connect(&burst_, &QTimer::timeout, this, &Document::finishEdit);
    }

    bool Document::canUndo() const
    {
        const History *h = findHistory();
        return h && !h->undo.empty();
    }

    bool Document::canRedo() const
    {
        const History *h = findHistory();
        return h && !h->redo.empty();
    }

    QString Document::displayName(bool capital) const
    {
        const QString name = monster_.name.trimmed();
        if (!name.isEmpty())
        {
            return name;
        }
        if (monster_.isHazard())
        {
            return capital ? tr("This hazard") : tr("this hazard");
        }
        return capital ? tr("This creature") : tr("this creature");
    }

    void Document::startNew(Monster monster)
    {
        monster_ = std::move(monster);
        path_.clear();
        saved_ = monster_.toJson();
        savedName_.clear();
        histories_.erase(QString());
        show();
    }

    bool Document::load(const QString &path, QString *error, const std::function<void(Monster &)> &prepare)
    {
        std::optional<Monster> loaded = Monster::load(path, error);
        if (!loaded)
        {
            return false;
        }
        monster_ = std::move(*loaded);
        if (prepare)
        {
            prepare(monster_);
        }
        path_ = QFileInfo(path).absoluteFilePath();
        saved_ = monster_.toJson();
        savedName_ = monster_.name;
        show();
        return true;
    }

    bool Document::save(const QString &newFolder, QString *error)
    {
        finishEdit();
        QString target = path_;
        if (path_.isEmpty())
        {
            if (!QDir().mkpath(newFolder))
            {
                if (error)
                {
                    *error = tr("Couldn't create the folder %1.").arg(QDir::toNativeSeparators(newFolder));
                }
                return false;
            }
            target = fileFor(newFolder, monster_.name);
        }
        else if (monster_.name.trimmed() != savedName_.trimmed())
        {
            const QString renamed = fileFor(QFileInfo(path_).absolutePath(), monster_.name, path_);
            if (renamed != path_ && QFile::rename(path_, renamed))
            {
                moveHistory(path_, renamed);
                target = renamed;
                path_ = renamed;
            }
        }
        return saveTo(target, error);
    }

    bool Document::saveTo(const QString &path, QString *error)
    {
        finishEdit();
        QString reason;
        if (!monster_.save(path, &reason))
        {
            if (error)
            {
                *error = tr("Couldn't save %1:\n%2").arg(QDir::toNativeSeparators(path), reason);
            }
            return false;
        }
        const QString absolute = QFileInfo(path).absoluteFilePath();
        if (absolute != path_)
        {
            moveHistory(path_, absolute);
            path_ = absolute;
        }
        saved_ = monster_.toJson();
        savedName_ = monster_.name;
        updateModified();
        emit stateChanged();
        return true;
    }

    void Document::discard()
    {
        burst_.stop();
        histories_.erase(path_);
        if (modified_)
        {
            std::optional<Monster> saved = Monster::fromJson(saved_);
            monster_ = saved ? std::move(*saved) : Monster();
            show();
        }
        else
        {
            emit stateChanged();
        }
    }

    void Document::forgetFile(Monster next)
    {
        histories_.erase(path_);
        startNew(std::move(next));
    }

    void Document::edited()
    {
        if (!burst_.isActive())
        {
            pushUndo(beforeEdit_);
        }
        burst_.start();
        updateModified();
        emit stateChanged();
    }

    void Document::finishEdit()
    {
        burst_.stop();
        beforeEdit_ = monster_;
    }

    bool Document::change(const std::function<void(Monster &)> &change)
    {
        finishEdit();
        Monster before = monster_;
        change(monster_);
        if (monster_.toJson() == before.toJson())
        {
            return false; // nothing changed: no undo step
        }
        pushUndo(std::move(before));
        show();
        return true;
    }

    void Document::undo()
    {
        finishEdit();
        History &h = history();
        if (h.undo.empty())
        {
            return;
        }
        h.redo.push_back(std::move(monster_));
        monster_ = std::move(h.undo.back());
        h.undo.pop_back();
        show();
    }

    void Document::redo()
    {
        finishEdit();
        History &h = history();
        if (h.redo.empty())
        {
            return;
        }
        h.undo.push_back(std::move(monster_));
        monster_ = std::move(h.redo.back());
        h.redo.pop_back();
        show();
    }

    const Document::History *Document::findHistory() const
    {
        const auto it = histories_.find(path_);
        return it == histories_.end() ? nullptr : &it->second;
    }

    void Document::pushUndo(Monster before)
    {
        History &h = history();
        h.undo.push_back(std::move(before));
        if (h.undo.size() > kMaxUndo)
        {
            h.undo.erase(h.undo.begin());
        }
        h.redo.clear();
    }

    void Document::moveHistory(const QString &from, const QString &to)
    {
        histories_[to] = std::move(histories_[from]);
        histories_.erase(from);
    }

    void Document::updateModified()
    {
        // Compared with the file, so undoing back to it counts as unchanged.
        modified_ = monster_.toJson() != saved_;
    }

    void Document::show()
    {
        burst_.stop();
        beforeEdit_ = monster_;
        updateModified();
        emit replaced();
        emit stateChanged();
    }
} // namespace monster
