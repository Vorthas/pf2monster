// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

// harness <template.json> <creature folder> <output file>
//
// Applies the template to every creature file in the folder (not its
// subfolders) with each set of choices below, and writes each statblock as
// Scribe text, with the problems the homebrew check finds in the template.
// Diff the output against a baseline to see what a change did.

#include "Model/Adjustments.h"
#include "Model/Catalogue.h"
#include "Model/Homebrew.h"
#include "Model/Monster.h"
#include "Model/ScribeExport.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTextStream>

namespace
{
    // The sets of choices: none (its defaults), all on, all off, and
    // checkboxes off with everything else on (for "!check&pick:item"
    // conditions).
    std::vector<std::pair<QString, QJsonObject>> optionSets(const monster::Modifier &mod)
    {
        QJsonObject on;
        QJsonObject off;
        QJsonObject mixed;
        for (const monster::Modifier::Choice &choice : mod.choices)
        {
            if (choice.type == QLatin1String("check"))
            {
                on.insert(choice.key, true);
                off.insert(choice.key, false);
            }
            else if (choice.type == QLatin1String("pick"))
            {
                QJsonArray all;
                for (const monster::Modifier::Choice::Item &item : choice.items)
                {
                    all.append(item.key);
                }
                on.insert(choice.key, all);
                off.insert(choice.key, QJsonArray());
            }
            else if (choice.type == QLatin1String("choice") && !choice.items.empty())
            {
                on.insert(choice.key, choice.items.back().key);
                off.insert(choice.key, choice.items.front().key);
            }
            else if (choice.type == QLatin1String("text"))
            {
                on.insert(choice.key, QStringLiteral("the long night"));
                off.insert(choice.key, QString());
            }
        }
        mixed = on;
        for (auto it = off.begin(); it != off.end(); ++it)
        {
            if (it.value().isBool())
            {
                mixed.insert(it.key(), false);
            }
        }
        return {{QStringLiteral("defaults"), monster::optionsWithDefaults(mod, QJsonObject())},
                {QStringLiteral("all on"), on},
                {QStringLiteral("all off"), off},
                {QStringLiteral("checks off, rest on"), mixed}};
    }
} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("PF2eMonsterBuilderTest"));
    QCoreApplication::setApplicationName(QStringLiteral("pf2monster-test"));
    if (argc < 4)
    {
        QTextStream(stderr) << "usage: harness <template.json> <creature folder> <output file>\n";
        return 2;
    }
    QFile templateFile(QString::fromLocal8Bit(argv[1]));
    if (!templateFile.open(QIODevice::ReadOnly))
    {
        QTextStream(stderr) << "can't read " << templateFile.fileName() << "\n";
        return 1;
    }
    QFile out(QString::fromLocal8Bit(argv[3]));
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate))
    {
        QTextStream(stderr) << "can't write " << out.fileName() << "\n";
        return 1;
    }
    QTextStream s(&out);

    const QJsonObject root = QJsonDocument::fromJson(templateFile.readAll()).object();
    for (const QString &problem : monster::unknownKeyMessages(root, monster::modifierTopKeys()))
    {
        s << "PROBLEM (top): " << problem << "\n";
    }
    for (const QString &problem :
         monster::unknownKeyMessages(root.value(QStringLiteral("changes")).toObject(), monster::modifierChangeKeys()))
    {
        s << "PROBLEM (changes): " << problem << "\n";
    }
    // The template as the homebrew editor previews it: the app's catalogue
    // with it as the draft.
    const monster::Catalogue loaded = monster::loadCatalogue();
    monster::Modifier draft = monster::modifierFromJson(root, loaded.domains());
    draft.id = monster::kPreviewModifierId;
    const monster::Catalogue catalogue = loaded.withDraft(std::move(draft));
    const monster::Modifier *mod = catalogue.find(monster::kPreviewModifierId);
    if (!mod)
    {
        QTextStream(stderr) << "the template didn't load\n";
        return 1;
    }

    const QDir folder(QString::fromLocal8Bit(argv[2]));
    QStringList files = folder.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
    for (const QString &name : files)
    {
        QFile f(folder.filePath(name));
        if (!f.open(QIODevice::ReadOnly))
        {
            continue;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        if (!doc.isObject())
        {
            continue;
        }
        const monster::Monster base = monster::Monster::fromJson(doc.object());
        for (const auto &[label, options] : optionSets(*mod))
        {
            monster::Monster m = base;
            monster::setAppliedModifiers(m, {}, catalogue);
            monster::addAppliedModifier(m, monster::kPreviewModifierId, catalogue, options);
            monster::syncGeneratedSpecials(m, catalogue);
            s << "=== " << name << " | " << label << " | in effect: "
              << (monster::modifiersInEffect(m, catalogue).value(0) ? "yes" : "no") << "\n";
            // toScribe applies the adjustments itself.
            s << monster::toScribe(m, catalogue) << "\n";
        }
    }
    return 0;
}
