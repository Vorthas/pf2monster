// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Model/Catalogue.h"

#include "Model/ChangeLines.h"
#include "Model/Homebrew.h"
#include "Model/Monster.h"
#include "Model/TraitNotes.h"

#include <QDir>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>

namespace monster
{
    namespace
    {
        // The built-in domains and, `withHomebrew`, the homebrew ones (see
        // Catalogue::domains()).
        std::vector<Domain> loadDomains(bool withHomebrew)
        {
            std::vector<Domain> made;
            QFile file(QStringLiteral(":/data/domains.json"));
            if (file.open(QIODevice::ReadOnly))
            {
                const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
                for (const QJsonValue &v : root.value(QStringLiteral("domains")).toArray())
                {
                    const QJsonObject o = v.toObject();
                    const QString name = o.value(QStringLiteral("name")).toString();
                    made.push_back({name, o.value(QStringLiteral("spell")).toString(),
                                    o.value(QStringLiteral("advanced")).toString(), name.toLower(), QString()});
                }
            }
            else
            {
                qWarning("domains.json is missing from the resources");
            }
            static const QSet<QString> topKeys{"format", "domains", "source", "license", "note"};
            static const QSet<QString> domainKeys{"name", "spell", "advanced", "source"};
            QHash<QString, QString> taken; // homebrew key -> its file
            for (const QString &path : withHomebrew ? homebrewFiles(QStringLiteral("domains")) : QStringList())
            {
                QString text;
                const std::optional<QJsonObject> root = readHomebrewJson(path, &text);
                if (!root)
                {
                    continue;
                }
                if (root->value(QStringLiteral("format")).toInt() != 1)
                {
                    const auto [line, column] = keyPosition(text, QStringLiteral("format"));
                    addHomebrewProblem({path, line, column, QStringLiteral("\"format\": 1 is missing (add it as the first key)")});
                }
                checkKeys(path, text, *root, topKeys);
                qsizetype from = 0;
                for (const QJsonValue &v : root->value(QStringLiteral("domains")).toArray())
                {
                    const QJsonObject o = v.toObject();
                    const QString name = o.value(QStringLiteral("name")).toString().trimmed();
                    // Where this domain is in the file, for its problems.
                    const auto [line, column] = keyPosition(text, QStringLiteral("name"), from);
                    if (const qsizetype at = text.indexOf(QStringLiteral("\"name\""), from); at >= 0)
                    {
                        from = at + 1;
                    }
                    checkKeys(path, text, o, domainKeys, QStringLiteral("in a domain"));
                    QStringList missing;
                    for (const char *key : {"name", "spell", "advanced"})
                    {
                        if (o.value(QLatin1String(key)).toString().trimmed().isEmpty())
                        {
                            missing << QStringLiteral("\"%1\"").arg(QLatin1String(key));
                        }
                    }
                    if (!missing.isEmpty())
                    {
                        addHomebrewProblem({path, line, column,
                                            QStringLiteral("a domain is missing %1, so it wasn't loaded")
                                                .arg(missing.join(QStringLiteral(" and ")))});
                        continue;
                    }
                    const QString key = kHomebrewPrefix + name.toLower();
                    if (const auto it = taken.constFind(key); it != taken.constEnd())
                    {
                        addHomebrewProblem({path, line, column,
                                            QStringLiteral("the domain \"%1\" is already in %2, which was loaded "
                                                           "instead; give this one another name")
                                                .arg(name, *it)});
                        continue;
                    }
                    taken.insert(key, path);
                    // As typed: a proper name keeps its capitals ("Eye of the Storm").
                    made.push_back({name, o.value(QStringLiteral("spell")).toString().trimmed(),
                                    o.value(QStringLiteral("advanced")).toString().trimmed(), key, path});
                }
            }
            // Homebrew ones among the built-in ones, alphabetically (one
            // named like a built-in one right after it).
            std::stable_sort(made.begin(), made.end(), [](const Domain &a, const Domain &b) {
                return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
            });
            return made;
        }

        // The keys an adjustment or template file can have, for telling the
        // user about typos in homebrew (see checkKeys()).
        const QSet<QString> kTopKeys{"format", "kind", "id", "name", "prefix", "prefixInText", "rules",
                                     "dialog", "appliesTo", "group", "optional", "order", "source",
                                     "license", "changes", "abilities", "strikes", "choices", "note"};
        const QSet<QString> kChangeKeys{
            "abilityDcs", "attributeMin", "attributeSet", "attributes", "bonus", "bonusSkip", "convertStrike", "derivedSpeeds",
            "domainSpells", "editAbilities", "splitAreaDamage", "grow", "hp", "hpAbilities", "immunities", "innateSpells",
            "items", "landSpeed", "landToFly", "languageExtras", "languages", "languagesAlways", "level", "livingType",
            "lores", "newSkills", "rarity", "reach", "recallKnowledge", "removeImmunities", "removeLanguages", "removeLiving",
            "removeTraits", "renameStrikes", "replaceOrAdd", "replaceTraits", "resistances", "saveNote", "senses",
            "senseUpgrades", "size", "skillBenchmarks", "skillsToHighest", "speeds", "spellBonus",
            "statChanges", "strikeDamage", "strikeDamageAdd", "strikeDie", "strikeTraits", "traits",
            "weaknesses"};
        const QSet<QString> kAbilityKeys{"key", "name", "type", "actions", "traits", "description", "when"};
        const QSet<QString> kStrikeKeys{"key",   "name",       "type",  "traits",   "damageType",
                                        "attack", "damage",    "when",  "from",     "damageText",
                                        "extra", "fallback",   "reachPlus", "replace",
                                        "die",   "mergeExtra", "fromType"};
        const QSet<QString> kChoiceKeys{"key",  "type",    "label",    "note",      "placeholder",
                                        "default", "when", "minLevel", "itemsFrom", "items"};
        const QSet<QString> kItemKeys{"key", "label", "tip", "on", "minLevel", "changes"};
        const QSet<QString> kAbilityDcsKeys{"change", "match", "when"};
        const QSet<QString> kRemoveImmunityKeys{"type", "when"};
        const QSet<QString> kAppliesToKeys{"min", "max", "traits"};
        const QSet<QString> kAttributeKeys{"attribute", "set", "change", "min", "max"};

        // The keys inside a "changes" object's lists that can be checked
        // too: "abilityDcs" entries.
        void checkChangeLists(const QString &path, const QString &text, const QJsonObject &changes)
        {
            for (const QJsonValue &v : changes.value(QStringLiteral("abilityDcs")).toArray())
            {
                checkKeys(path, text, v.toObject(), kAbilityDcsKeys, QStringLiteral("in an \"abilityDcs\" entry"));
            }
            for (const QJsonValue &v : changes.value(QStringLiteral("removeImmunities")).toArray())
            {
                if (v.isObject())
                {
                    checkKeys(path, text, v.toObject(), kRemoveImmunityKeys,
                              QStringLiteral("in a \"removeImmunities\" entry"));
                }
            }
        }

        // A homebrew adjustment or template file checked for what the user
        // might have got wrong; nullopt (with problems recorded) if it can't
        // be used at all.
        std::optional<Modifier> readHomebrewModifier(const QString &path, const std::vector<Domain> &domains)
        {
            QString text;
            const std::optional<QJsonObject> read = readHomebrewJson(path, &text);
            if (!read)
            {
                return std::nullopt;
            }
            const QJsonObject &root = *read;
            auto problem = [&](const QString &key, const QString &message) {
                const auto [line, column] = keyPosition(text, key);
                addHomebrewProblem({path, line, column, message});
            };
            bool usable = true;
            if (root.value(QStringLiteral("format")).toInt() != 1)
            {
                problem(QStringLiteral("format"), root.contains(QStringLiteral("format"))
                                                      ? QStringLiteral("\"format\" should be 1")
                                                      : QStringLiteral("\"format\": 1 is missing (add it as the first key)"));
            }
            const QString kind = root.value(QStringLiteral("kind")).toString();
            if (kind != QLatin1String("adjustment") && kind != QLatin1String("template"))
            {
                problem(QStringLiteral("kind"),
                        QStringLiteral("\"kind\" should be \"adjustment\" or \"template\", so this file wasn't loaded"));
                usable = false;
            }
            const QString id = root.value(QStringLiteral("id")).toString().trimmed();
            if (id.isEmpty())
            {
                problem(QStringLiteral("id"), QStringLiteral("it needs an \"id\" (a short name without spaces, "
                                                            "like \"custom-stonekin\"), so this file wasn't loaded"));
                usable = false;
            }
            else if (id.contains(QLatin1Char(':')))
            {
                problem(QStringLiteral("id"), QStringLiteral("its \"id\" can't contain a colon, so this file wasn't loaded"));
                usable = false;
            }
            if (root.value(QStringLiteral("name")).toString().trimmed().isEmpty())
            {
                problem(QStringLiteral("name"), QStringLiteral("it needs a \"name\" (what the menu shows), so this "
                                                              "file wasn't loaded"));
                usable = false;
            }
            checkKeys(path, text, root, kTopKeys);
            checkKeys(path, text, root.value(QStringLiteral("appliesTo")).toObject(), kAppliesToKeys,
                      QStringLiteral("in \"appliesTo\""));
            checkKeys(path, text, root.value(QStringLiteral("changes")).toObject(), kChangeKeys,
                      QStringLiteral("in \"changes\""));
            checkChangeLists(path, text, root.value(QStringLiteral("changes")).toObject());
            for (const QJsonValue &v : root.value(QStringLiteral("changes")).toObject().value(QStringLiteral("attributes")).toArray())
            {
                const QJsonObject o = v.toObject();
                checkKeys(path, text, o, kAttributeKeys, QStringLiteral("in an attribute change"));
                const QString attribute = o.value(QStringLiteral("attribute")).toString().trimmed().toLower();
                if (std::find(kAbilities.begin(), kAbilities.end(), attribute) == kAbilities.end())
                {
                    problem(QStringLiteral("attributes"),
                            QStringLiteral("\"%1\" in \"attributes\" isn't an attribute (strength, dexterity, "
                                           "constitution, intelligence, wisdom or charisma), so it changes nothing")
                                .arg(o.value(QStringLiteral("attribute")).toString()));
                }
            }
            for (const QJsonValue &v : root.value(QStringLiteral("abilities")).toArray())
            {
                checkKeys(path, text, v.toObject(), kAbilityKeys, QStringLiteral("in an ability"));
            }
            for (const QJsonValue &v : root.value(QStringLiteral("strikes")).toArray())
            {
                checkKeys(path, text, v.toObject(), kStrikeKeys, QStringLiteral("in a Strike"));
            }
            for (const QJsonValue &v : root.value(QStringLiteral("choices")).toArray())
            {
                const QJsonObject choice = v.toObject();
                checkKeys(path, text, choice, kChoiceKeys, QStringLiteral("in a choice"));
                for (const QJsonValue &item : choice.value(QStringLiteral("items")).toArray())
                {
                    checkKeys(path, text, item.toObject(), kItemKeys, QStringLiteral("in a choice's item"));
                    checkKeys(path, text, item.toObject().value(QStringLiteral("changes")).toObject(), kChangeKeys,
                              QStringLiteral("in a choice item's \"changes\""));
                    checkChangeLists(path, text, item.toObject().value(QStringLiteral("changes")).toObject());
                }
            }
            // What it means, checked as the editor checks it (the place is
            // the key, which the line and column point at).
            auto keyOf = [](const QString &key) {
                return key.startsWith(QLatin1Char('/')) ? key.mid(1) : key;
            };
            const QList<ChangeProblem> meaning = changeProblems(
                root, [&](const QString &key, int) { return QStringLiteral("\"%1\"").arg(keyOf(key)); });
            for (const ChangeProblem &p : meaning)
            {
                problem(keyOf(p.key), p.message);
            }
            // Only the built-in Mythic has a dialog of its own; a homebrew
            // one opens the options dialog or none (the user, 2026-12-06).
            const QString dialog = root.value(QStringLiteral("dialog")).toString();
            const bool dialogKnown = dialog.isEmpty() || dialog == QLatin1String("options");
            if (!dialogKnown)
            {
                problem(QStringLiteral("dialog"),
                        QStringLiteral("\"dialog\" can only be \"options\" (an options dialog for its "
                                       "choices) or left out; \"%1\" is ignored, so it's added as it is")
                            .arg(dialog));
            }
            if (!usable)
            {
                return std::nullopt;
            }
            Modifier m = modifierFromJson(root, domains);
            m.id = kHomebrewPrefix + id;
            m.file = path;
            if (!dialogKnown)
            {
                m.dialog.clear();
            }
            return m;
        }

        // The built-in adjustments and templates and, `withHomebrew`, the
        // homebrew ones, in menu order.
        std::vector<Modifier> loadModifiers(const std::vector<Domain> &domains, bool withHomebrew)
        {
            std::vector<std::pair<int, Modifier>> loaded;
            const QDir dir(QStringLiteral(":/data/adjustments"));
            for (const QString &name : dir.entryList({QStringLiteral("*.json")}, QDir::Files))
            {
                QFile file(dir.filePath(name));
                if (!file.open(QIODevice::ReadOnly))
                {
                    continue;
                }
                const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
                const QString kind = root.value(QStringLiteral("kind")).toString();
                if (kind != QLatin1String("adjustment") && kind != QLatin1String("template"))
                {
                    qWarning("%s is not an adjustment or template", qPrintable(name));
                    continue;
                }
                loaded.emplace_back(root.value(QStringLiteral("order")).toInt(1000), modifierFromJson(root, domains));
            }
            // Homebrew after the built-in ones, in folder order; an id
            // already taken by an earlier homebrew file is reported.
            QHash<QString, QString> taken;
            for (const QString &path : withHomebrew ? homebrewFiles(QStringLiteral("adjustments")) : QStringList())
            {
                std::optional<Modifier> m = readHomebrewModifier(path, domains);
                if (!m)
                {
                    continue;
                }
                if (const auto it = taken.constFind(m->id); it != taken.constEnd())
                {
                    QFile file(path);
                    QString text;
                    if (file.open(QIODevice::ReadOnly))
                    {
                        text = QString::fromUtf8(file.readAll());
                    }
                    const auto [line, column] = keyPosition(text, QStringLiteral("id"));
                    addHomebrewProblem({path, line, column,
                                        QStringLiteral("its id \"%1\" is already used by %2, which was loaded "
                                                       "instead; give this one another id")
                                            .arg(m->id.mid(kHomebrewPrefix.size()), *it)});
                    continue;
                }
                taken.insert(m->id, path);
                // After the built-in ones of the same order.
                loaded.emplace_back(m->order, std::move(*m));
            }
            std::stable_sort(loaded.begin(), loaded.end(),
                             [](const auto &a, const auto &b) { return a.first < b.first; });
            std::vector<Modifier> list;
            for (auto &entry : loaded)
            {
                list.push_back(std::move(entry.second));
            }
            return list;
        }

        // The traits an "any ancestry" replacement gives.
        void addGivenAncestries(const Modifier &m, QSet<QString> &set)
        {
            for (const auto &[from, to, when] : m.traits.replaceOrAdd)
            {
                if (from.compare(kAnyAncestry, Qt::CaseInsensitive) == 0 && !to.trimmed().isEmpty())
                {
                    set.insert(to.trimmed().toLower());
                }
            }
        }
    } // namespace

    struct Catalogue::Data
    {
        std::vector<Modifier> modifiers;
        std::vector<Domain> domains;
        QSet<QString> ancestryTraits; // the draft's aren't in it
    };

    Catalogue::Catalogue() : data_(std::make_shared<const Data>())
    {
    }

    Catalogue::Catalogue(std::shared_ptr<const Data> data) : data_(std::move(data))
    {
    }

    const std::vector<Modifier> &Catalogue::modifiers() const
    {
        return data_->modifiers;
    }

    const Modifier *Catalogue::find(const QString &id) const
    {
        if (draft_ && draft_->id == id)
        {
            return draft_.get();
        }
        for (const Modifier &m : data_->modifiers)
        {
            if (m.id == id)
            {
                return &m;
            }
        }
        return nullptr;
    }

    const std::vector<Domain> &Catalogue::domains() const
    {
        return data_->domains;
    }

    QSet<QString> Catalogue::ancestryTraits() const
    {
        QSet<QString> set = data_->ancestryTraits;
        if (draft_)
        {
            addGivenAncestries(*draft_, set);
        }
        return set;
    }

    Catalogue Catalogue::withDraft(Modifier draft) const
    {
        Catalogue copy = *this;
        copy.draft_ = std::make_shared<const Modifier>(std::move(draft));
        return copy;
    }

    Catalogue Catalogue::loaded(bool withHomebrew)
    {
        auto data = std::make_shared<Data>();
        // Domains first: the adjustments' domain choices list them. The
        // homebrew traits (from the trait notes, read on first use) before
        // the adjustments, so the problems come in the order they always
        // have: domains, traits, adjustments.
        data->domains = loadDomains(withHomebrew);
        const std::vector<HomebrewTrait> noTraits;
        const std::vector<HomebrewTrait> &traits = withHomebrew ? homebrewTraits() : noTraits;
        data->modifiers = loadModifiers(data->domains, withHomebrew);
        QFile file(QStringLiteral(":/data/ancestry-traits.json"));
        if (file.open(QIODevice::ReadOnly))
        {
            for (const QJsonValue &v :
                 QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("traits")).toArray())
            {
                data->ancestryTraits.insert(v.toString().toLower());
            }
        }
        for (const HomebrewTrait &trait : traits)
        {
            if (trait.ancestry)
            {
                data->ancestryTraits.insert(trait.key);
            }
        }
        for (const Modifier &m : data->modifiers)
        {
            addGivenAncestries(m, data->ancestryTraits);
        }
        return Catalogue(std::move(data));
    }

    Catalogue builtInCatalogue()
    {
        return Catalogue::loaded(false);
    }

    Catalogue loadCatalogue()
    {
        return Catalogue::loaded(true);
    }

    const QSet<QString> &modifierTopKeys()
    {
        return kTopKeys;
    }

    const QSet<QString> &modifierChangeKeys()
    {
        return kChangeKeys;
    }
} // namespace monster
