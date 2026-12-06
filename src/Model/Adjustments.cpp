// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Model/Adjustments.h"

#include "Model/Benchmarks.h"
#include "Model/Catalogue.h"
#include "Model/Changes/Common.h"
#include "Model/Homebrew.h"
#include "Model/Mythic.h"
#include "Model/Roadmaps.h"
#include "Model/TraitNotes.h"
#include "Model/Monster.h"
#include "Model/StatblockText.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <tuple>

namespace monster
{
    // The helpers the change parts share (Model/Changes/Common.h).
    using namespace changes;

    namespace
    {
        const QString kModifiersKey = QStringLiteral("modifiers");

        // Where the abilities adjustments make name the creature, until
        // nameAbilities() writes the name in.
        const QString kCallIt = QStringLiteral("\u0001callit\u0001");
        const QString kCallItCapital = QStringLiteral("\u0001CallIt\u0001");

        void nameAbilities(Monster &m, const QString &baseName, const Catalogue &catalogue)
        {
            const QString callIt = callItFor(spokenName(m.name, baseName, catalogue));
            const QString capital = callIt.left(1).toUpper() + callIt.mid(1);
            for (Special &s : m.specials)
            {
                s.description.replace(kCallIt, callIt).replace(kCallItCapital, capital);
            }
        }

        // The "changes" of an adjustment file, or of one of its choices.
        void readChanges(Modifier &m, const QJsonObject &changes)
        {
            read(m.identity, changes);
            read(m.statistics, changes);
            read(m.strikes, changes);
            read(m.defenses, changes);
            read(m.traits, changes);
            read(m.languages, changes);
            read(m.senses, changes);
            read(m.speeds, changes);
            read(m.skills, changes);
            read(m.attributes, changes);
            read(m.abilities, changes);
            read(m.spells, changes);
            read(m.recall, changes);
        }

        // An adjustment or template from its file's object (its kind already
        // checked).
        Modifier readModifier(const QJsonObject &root, const std::vector<Domain> &domains)
        {
            Modifier m;
            m.kind = root.value(QStringLiteral("kind")).toString();
            m.id = root.value(QStringLiteral("id")).toString();
            m.order = root.value(QStringLiteral("order")).toInt(1000);
            m.name = root.value(QStringLiteral("name")).toString();
            m.identity.prefix = root.value(QStringLiteral("prefix")).toString();
            m.identity.prefixInText = root.value(QStringLiteral("prefixInText")).toBool(true);
            m.rules = root.value(QStringLiteral("rules")).toString();
            m.dialog = root.value(QStringLiteral("dialog")).toString();
            const QJsonObject applies = root.value(QStringLiteral("appliesTo")).toObject();
            if (applies.contains(QStringLiteral("min")))
            {
                m.minLevel = applies.value(QStringLiteral("min")).toInt();
            }
            if (applies.contains(QStringLiteral("max")))
            {
                m.maxLevel = applies.value(QStringLiteral("max")).toInt();
            }
            const QJsonValue only = applies.value(QStringLiteral("traits"));
            for (const QString &trait : only.isString() ? QStringList{only.toString()} : readStrings(only))
            {
                if (!trait.trimmed().isEmpty())
                {
                    m.onlyTraits << trait.trimmed();
                }
            }
            m.group = groupPath(root.value(QStringLiteral("group")).toString());
            m.optional = root.value(QStringLiteral("optional")).toString();
            readChanges(m, root.value(QStringLiteral("changes")).toObject());
            for (const QJsonValue &v : root.value(QStringLiteral("abilities")).toArray())
            {
                const QJsonObject o = v.toObject();
                m.abilities.abilities.push_back({o.value(QStringLiteral("key")).toString(),
                                       o.value(QStringLiteral("name")).toString(),
                                       o.value(QStringLiteral("type")).toString(),
                                       o.value(QStringLiteral("actions")).toString(QStringLiteral("none")),
                                       o.value(QStringLiteral("traits")).toString(),
                                       o.value(QStringLiteral("description")).toString(),
                                       o.value(QStringLiteral("when")).toString()});
            }
            for (const QJsonValue &v : root.value(QStringLiteral("strikes")).toArray())
            {
                const QJsonObject o = v.toObject();
                Strikes::MadeStrike strike;
                strike.key = o.value(QStringLiteral("key")).toString();
                strike.name = o.value(QStringLiteral("name")).toString();
                strike.type = o.value(QStringLiteral("type")).toString(strike.type);
                strike.traits = o.value(QStringLiteral("traits")).toString();
                strike.damageType = o.value(QStringLiteral("damageType")).toString();
                strike.attackBenchmark = o.value(QStringLiteral("attack")).toString(strike.attackBenchmark);
                strike.damageBenchmark = o.value(QStringLiteral("damage")).toString(strike.damageBenchmark);
                strike.when = o.value(QStringLiteral("when")).toString();
                strike.from = o.value(QStringLiteral("from")).toString(strike.from);
                strike.fromType = o.value(QStringLiteral("fromType")).toString().trimmed();
                strike.damageText = o.value(QStringLiteral("damageText")).toString();
                strike.extra = o.value(QStringLiteral("extra")).toString();
                strike.fallbackScale = o.value(QStringLiteral("fallback")).toDouble();
                strike.reachPlus = o.value(QStringLiteral("reachPlus")).toInt();
                strike.replace = o.value(QStringLiteral("replace")).toBool();
                strike.die = o.value(QStringLiteral("die")).toString().trimmed();
                strike.mergeExtra = o.value(QStringLiteral("mergeExtra")).toBool();
                m.strikes.strikes.push_back(strike);
            }
            for (const QJsonValue &v : root.value(QStringLiteral("choices")).toArray())
            {
                const QJsonObject o = v.toObject();
                Modifier::Choice choice;
                choice.key = o.value(QStringLiteral("key")).toString();
                choice.type = o.value(QStringLiteral("type")).toString();
                choice.label = o.value(QStringLiteral("label")).toString();
                choice.note = o.value(QStringLiteral("note")).toString();
                choice.placeholder = o.value(QStringLiteral("placeholder")).toString();
                choice.defaultValue = o.value(QStringLiteral("default"));
                choice.when = o.value(QStringLiteral("when")).toString();
                if (o.contains(QStringLiteral("minLevel")))
                {
                    choice.minLevel = o.value(QStringLiteral("minLevel")).toInt();
                }
                choice.itemsFrom = o.value(QStringLiteral("itemsFrom")).toString();
                if (choice.itemsFrom == QLatin1String("domains"))
                {
                    Modifier::Choice::Item none;
                    none.key = QString();
                    none.label = QStringLiteral("(none)");
                    choice.items.push_back(none);
                    for (const Domain &d : domains)
                    {
                        Modifier::Choice::Item item;
                        item.key = d.key;
                        item.label = d.name;
                        item.tip = QStringLiteral("%1; advanced: %2").arg(d.spell, d.advanced);
                        if (!d.file.isEmpty())
                        {
                            item.tip = QStringLiteral("Homebrew, from %1. ").arg(d.file) + item.tip;
                        }
                        choice.items.push_back(item);
                    }
                }
                for (const QJsonValue &iv : o.value(QStringLiteral("items")).toArray())
                {
                    const QJsonObject io = iv.toObject();
                    Modifier::Choice::Item item;
                    item.key = io.value(QStringLiteral("key")).toString();
                    item.label = io.value(QStringLiteral("label")).toString();
                    item.tip = io.value(QStringLiteral("tip")).toString();
                    item.on = io.value(QStringLiteral("on")).toBool();
                    if (io.contains(QStringLiteral("minLevel")))
                    {
                        item.minLevel = io.value(QStringLiteral("minLevel")).toInt();
                    }
                    if (const QJsonObject changes = io.value(QStringLiteral("changes")).toObject();
                        !changes.isEmpty())
                    {
                        auto made = std::make_shared<Modifier>();
                        made->id = m.id;
                        readChanges(*made, changes);
                        item.changes = made;
                    }
                    choice.items.push_back(item);
                }
                m.choices.push_back(choice);
            }
            return m;
        }

        // The level the rules look at: the one the statblock shows.
        int shownLevel(const Monster &m)
        {
            if (const std::optional<int> shown = m.showlevel.number())
            {
                return *shown;
            }
            return m.level.number().value_or(0);
        }

        bool hasSpells(const Monster &m)
        {
            return std::any_of(m.spells.begin(), m.spells.end(),
                               [](const QString &s) { return !s.trimmed().isEmpty(); }) ||
                   !m.constant.trimmed().isEmpty();
        }

        // Empty values the statblock fills from their hints get the hint's
        // number, so the changes have something to add to.
        void fillHints(Monster &m)
        {
            const bool spells = hasSpells(m);
            for (auto &[key, stat] : m.stats)
            {
                const bool hinted = usesHint(key) ||
                                    (spells && (key == QLatin1String("spelldc") ||
                                                key == QLatin1String("spellattack")));
                if (hinted && stat.value.isEmpty())
                {
                    if (const Hint h = statHint(m, key); h.valid && h.value)
                    {
                        stat.value = Value(*h.value);
                    }
                }
            }
            const int level = m.level.number().value_or(0);
            for (SpellList &list : m.morespells)
            {
                if (list.spelldc.value.isEmpty())
                {
                    if (const Hint h = hint(Table::SpellDc, level, list.spelldc.benchmark);
                        h.valid && h.value)
                    {
                        list.spelldc.value = Value(*h.value);
                    }
                }
            }
            for (Strike &strike : m.strikes)
            {
                if (strike.attack.isEmpty())
                {
                    strike.attack = Value(0);
                }
            }
        }

        // {+4} in a statistic's note: its modifier plus 4 ("+16 to hide
        // its identity"), once every adjustment is applied.
        void fillNoteBonuses(Monster &m)
        {
            static const QRegularExpression plus(QStringLiteral(R"(\{\+(\d+)\})"));
            for (auto &[key, stat] : m.stats)
            {
                if (!stat.note.contains(QLatin1String("{+")))
                {
                    continue;
                }
                const int base = stat.value.number().value_or(0);
                QString out;
                qsizetype at = 0;
                for (auto it = plus.globalMatch(stat.note); it.hasNext();)
                {
                    const QRegularExpressionMatch match = it.next();
                    out += QStringView(stat.note).mid(at, match.capturedStart() - at);
                    const int n = base + match.captured(1).toInt();
                    out += (n >= 0 ? QStringLiteral("+") : QString()) + QString::number(n);
                    at = match.capturedEnd();
                }
                out += QStringView(stat.note).mid(at);
                stat.note = out;
            }
        }

        // The choices made, less those offered only from a level it hasn't
        // reached (hidden in the dialog; kept there in case it does).
        QJsonObject reachableOptions(const Modifier &mod, QJsonObject options, int level)
        {
            for (const Modifier::Choice &c : mod.choices)
            {
                if (c.type == QLatin1String("check") && c.minLevel && level < *c.minLevel)
                {
                    options.insert(c.key, false);
                }
                else if (c.type == QLatin1String("pick"))
                {
                    QJsonArray picked;
                    for (const QJsonValue &v : options.value(c.key).toArray())
                    {
                        const auto item = std::find_if(c.items.begin(), c.items.end(), [&](const auto &i) {
                            return i.key == v.toString();
                        });
                        if (item == c.items.end() || !item->minLevel || level >= *item->minLevel)
                        {
                            picked.append(v);
                        }
                    }
                    options.insert(c.key, picked);
                }
            }
            return options;
        }

        // Whether it fits Modifier::onlyTraits: one of the traits (when any
        // are listed without "!") and none of those with "!", its creature
        // type included (whole names, any case).
        bool fitsTraits(const Monster &m, const QStringList &traits)
        {
            const QStringList own = splitList(m.traits).first;
            auto has = [&](const QString &trait) {
                return m.type.trimmed().compare(trait, Qt::CaseInsensitive) == 0 ||
                       std::any_of(own.begin(), own.end(), [&](const QString &o) {
                           return o.compare(trait, Qt::CaseInsensitive) == 0;
                       });
            };
            bool anyWanted = false;
            bool hasWanted = false;
            for (const QString &trait : traits)
            {
                if (trait.startsWith(QLatin1Char('!')))
                {
                    if (has(trait.mid(1).trimmed()))
                    {
                        return false;
                    }
                }
                else
                {
                    anyWanted = true;
                    hasWanted = hasWanted || has(trait);
                }
            }
            return !anyWanted || hasWanted;
        }

        // `m`: the creature as the ones before it left it.
        bool appliesAt(const Modifier &mod, int level, const Monster &m)
        {
            return (!mod.minLevel || level >= *mod.minLevel) &&
                   (!mod.maxLevel || level <= *mod.maxLevel) &&
                   (mod.onlyTraits.isEmpty() || fitsTraits(m, mod.onlyTraits));
        }

        // Whether any of the applied ones is only for some creatures (then
        // knowing which are in effect means applying them).
        bool anyTraitLimited(const Monster &monster, const Catalogue &catalogue)
        {
            const QStringList ids = appliedModifiers(monster);
            return std::any_of(ids.begin(), ids.end(), [&](const QString &id) {
                const Modifier *mod = catalogue.find(id);
                return mod && !mod->onlyTraits.isEmpty();
            });
        }

        // `name`: the base monster's, without the prefixes.
        // `owner`: for the changes of a choice, the adjustment whose choices
        // they are (for {opt:...}).
        void apply(Monster &m, const Modifier &mod, const QJsonObject &stored, int &level,
                   const QString &name, const Catalogue &catalogue, const Modifier *owner = nullptr)
        {
            const Modifier &choicesOf = owner ? *owner : mod;
            QJsonObject options =
                mod.dialog == QLatin1String("options") ? optionsWithDefaults(mod, stored) : stored;
            // {opt:key} in its short texts: the choice's text with the
            // options and level as they are then.
            const ChoiceText choice = [&choicesOf, &options, &level](const QString &key) {
                return choiceText(choicesOf, options, key, level);
            };
            if (mod.dialog == QLatin1String("mythic"))
            {
                applyMythic(m, options, level, name);
            }
            const int before = level;
            // What the parts' steps work on and with (Model/Changes/Common.h).
            // The steps run in this order, which the statblocks depend on;
            // each part's own reasons are in its steps.
            Context ctx{m, mod, options, level, before, name, catalogue, choice};
            // The level first: most steps work from the new level.
            applyLevel(mod.identity, ctx);
            // The choices offered at the new level.
            if (mod.dialog == QLatin1String("options"))
            {
                options = reachableOptions(mod, options, level);
            }
            applyBonus(mod.statistics, ctx);
            applyAbilityDcs(mod.abilities, ctx);
            applySpellBonus(mod.spells, ctx);
            applyStrikeDamage(mod.strikes, ctx);
            applyHp(mod.defenses, ctx);
            applyTraits(mod.traits, ctx);
            applyLanguages(mod.languages, ctx);
            applyRemoveTraits(mod.traits, ctx);
            applyRarity(mod.identity, ctx);
            applyReplaceTraits(mod.traits, ctx);
            applyHpAbilitiesAndSaveNote(mod.defenses, ctx);
            applyItems(mod.attributes, ctx);
            applySenses(mod.senses, ctx);
            applyAttributes(mod.attributes, ctx);
            applySkills(mod.skills, ctx);
            applyStatChanges(mod.statistics, ctx);
            applyNewSkillsAndLores(mod.skills, ctx);
            applyDerivedSpeeds(mod.speeds, ctx);
            applySizeAndReach(mod.identity, ctx);
            applyLandSpeed(mod.speeds, ctx);
            applyRecallKnowledge(mod.recall, ctx);
            applyRenameStrikes(mod.strikes, ctx);
            // Before its abilities, which name the creature with it.
            applyPrefix(mod.identity, ctx);
            applyImmunitiesResistancesWeaknesses(mod.defenses, ctx);
            applySpeeds(mod.speeds, ctx);
            applyStrikeDieAndMadeStrikes(mod.strikes, ctx);
            applyInnateAndDomainSpells(mod.spells, ctx);
            // After its Strikes, which their text can name ({strikedice:claw}).
            // Its name with every adjustment's prefix, filled in once they
            // are all applied (see nameAbilities()).
            // Its other abilities' DCs (already raised by this one).
            PlaceholderContext context = placeholderContext(m, level, kCallIt, kCallItCapital);
            // Its choices as they are now.
            context.choice = [&choicesOf, options, level](const QString &key) {
                return choiceText(choicesOf, options, key, level);
            };
            context.chosenTradition = options.value(QStringLiteral("tradition")).toString();
            ctx.text = &context;
            // Its Strikes, the ones it made included, then its abilities.
            applyStrikeTraitsAndDamage(mod.strikes, ctx);
            applyAbilities(mod.abilities, ctx);
            // The changes that come with a choice (Hybrid Form's Speed, the
            // skills Secret Society Member raises).
            for (const Modifier::Choice &choice : mod.choices)
            {
                if (!chosen(options, choice.when))
                {
                    continue;
                }
                for (const Modifier::Choice::Item &item : choice.items)
                {
                    if (item.changes && chosen(options, choice.key + QLatin1Char(':') + item.key))
                    {
                        int same = level;
                        apply(m, *item.changes, options, same, name, catalogue, &mod);
                    }
                }
            }
        }
    } // namespace

    QString spokenName(const QString &adjustedName, const QString &baseName, const Catalogue &catalogue)
    {
        const QString base = baseName.trimmed();
        if (base.isEmpty() || !base.at(0).isLower())
        {
            return base; // a proper name ("Sziskazha") stays as it is
        }
        const QString full = adjustedName.trimmed();
        if (!full.endsWith(base, Qt::CaseInsensitive))
        {
            return base;
        }
        // The prefixes, less those left out of the text.
        QStringList words = full.left(full.size() - base.size()).split(QLatin1Char(' '), Qt::SkipEmptyParts);
        words.removeIf([&](const QString &word) {
            const std::vector<Modifier> &all = catalogue.modifiers();
            return std::any_of(all.begin(), all.end(), [&](const Modifier &m) {
                return !m.identity.prefixInText && m.identity.prefix.compare(word, Qt::CaseInsensitive) == 0;
            });
        });
        for (QString &word : words)
        {
            word = word.toLower();
        }
        words << base;
        return words.join(QLatin1Char(' '));
    }

    QJsonObject optionsWithDefaults(const Modifier &modifier, const QJsonObject &options)
    {
        QJsonObject result = options;
        for (const Modifier::Choice &c : modifier.choices)
        {
            if (result.contains(c.key))
            {
                continue;
            }
            if (c.type == QLatin1String("pick"))
            {
                QJsonArray picked;
                for (const Modifier::Choice::Item &item : c.items)
                {
                    if (item.on)
                    {
                        picked.append(item.key);
                    }
                }
                result.insert(c.key, picked);
            }
            else if (c.type == QLatin1String("choice"))
            {
                result.insert(c.key, c.defaultValue.isString() || c.items.empty()
                                         ? c.defaultValue.toString()
                                         : c.items.front().key);
            }
            else if (c.type == QLatin1String("check"))
            {
                result.insert(c.key, c.defaultValue.toBool());
            }
            else
            {
                result.insert(c.key, QString());
            }
        }
        return result;
    }

    void reloadHomebrew()
    {
        clearHomebrewProblems();
        reloadTraitNotes();
        reloadRoadmaps();
    }

    QString shownName(const Modifier &modifier)
    {
        return modifier.file.isEmpty() ? modifier.name
                                       : QCoreApplication::translate("monster", "%1 (homebrew)").arg(modifier.name);
    }

    QString generatedSource(const QString &generatedKey, const Catalogue &catalogue)
    {
        // "amphibious:drag-along", "homebrew:custom-stonekin:drag-along"; Mythic's
        // keys have no prefix.
        const qsizetype colon = generatedKey.lastIndexOf(QLatin1Char(':'));
        const Modifier *m = catalogue.find(colon < 0 ? QStringLiteral("mythic") : generatedKey.left(colon));
        return m ? m->name : generatedKey.left(colon);
    }

    Modifier modifierFromJson(const QJsonObject &root, const std::vector<Domain> &domains)
    {
        return readModifier(root, domains);
    }

    QString groupPath(const QString &group)
    {
        QStringList parts;
        for (const QString &part : group.split(QLatin1Char('/')))
        {
            if (!part.trimmed().isEmpty())
            {
                parts << part.simplified();
            }
        }
        return parts.join(QLatin1Char('/'));
    }

    QStringList appliedModifiers(const Monster &monster)
    {
        QStringList ids;
        for (const QJsonValue &v : monster.own.value(kModifiersKey).toArray())
        {
            ids << v.toObject().value(QStringLiteral("id")).toString();
        }
        return ids;
    }

    void setAppliedModifiers(Monster &monster, const QStringList &ids, const Catalogue &catalogue)
    {
        monster.own.remove(kModifiersKey);
        for (const QString &id : ids)
        {
            addAppliedModifier(monster, id, catalogue);
        }
    }

    QJsonObject modifierOptions(const Monster &monster, int index)
    {
        return monster.own.value(kModifiersKey)
            .toArray()
            .at(index)
            .toObject()
            .value(QStringLiteral("options"))
            .toObject();
    }

    void addAppliedModifier(Monster &monster, const QString &id, const Catalogue &catalogue, const QJsonObject &options)
    {
        QJsonArray list = monster.own.value(kModifiersKey).toArray();
        const Modifier *m = catalogue.find(id);
        QJsonObject entry{{QStringLiteral("id"), id},
                          {QStringLiteral("kind"), m ? m->kind : QStringLiteral("adjustment")}};
        if (!options.isEmpty())
        {
            entry.insert(QStringLiteral("options"), options);
        }
        list.append(entry);
        monster.own.insert(kModifiersKey, list);
    }

    void setModifierOptions(Monster &monster, int index, const QJsonObject &options)
    {
        QJsonArray list = monster.own.value(kModifiersKey).toArray();
        if (index < 0 || index >= list.size())
        {
            return;
        }
        QJsonObject entry = list.at(index).toObject();
        entry.insert(QStringLiteral("options"), options);
        list.replace(index, entry);
        monster.own.insert(kModifiersKey, list);
    }

    bool replaceAppliedModifier(Monster &monster, const QString &from, const QString &to)
    {
        QJsonArray list = monster.own.value(kModifiersKey).toArray();
        for (qsizetype i = 0; i < list.size(); ++i)
        {
            QJsonObject entry = list[i].toObject();
            if (entry.value(QStringLiteral("id")).toString() == from)
            {
                entry.insert(QStringLiteral("id"), to);
                list[i] = entry;
                monster.own.insert(kModifiersKey, list);
                return true;
            }
        }
        return false;
    }

    void moveAppliedModifier(Monster &monster, int from, int to)
    {
        QJsonArray list = monster.own.value(kModifiersKey).toArray();
        if (from < 0 || to < 0 || from >= list.size() || to >= list.size())
        {
            return;
        }
        const QJsonValue entry = list.takeAt(from);
        list.insert(to, entry);
        monster.own.insert(kModifiersKey, list);
    }

    void removeAppliedModifier(Monster &monster, int index)
    {
        QJsonArray list = monster.own.value(kModifiersKey).toArray();
        if (index < 0 || index >= list.size())
        {
            return;
        }
        list.removeAt(index);
        if (list.isEmpty())
        {
            monster.own.remove(kModifiersKey);
        }
        else
        {
            monster.own.insert(kModifiersKey, list);
        }
    }

    namespace
    {
        // The first `count` applied ones worked in, as adjustedUpTo()
        // describes; `inEffect` (if given) gets whether each changed
        // anything.
        Monster applyModifiers(const Monster &monster, const Catalogue &catalogue, int count, int *levelOut,
                               QList<bool> *inEffect)
        {
            Monster m = monster;
            bool filled = false;
            int level = shownLevel(monster);
            const QStringList ids = appliedModifiers(monster);
            for (int i = 0; i < std::min<int>(count, ids.size()); ++i)
            {
                const Modifier *mod = catalogue.find(ids[i]);
                const bool applies = mod && appliesAt(*mod, level, m);
                if (inEffect)
                {
                    *inEffect << applies;
                }
                if (!applies)
                {
                    continue;
                }
                if (!filled)
                {
                    fillHints(m);
                    filled = true;
                }
                apply(m, *mod, modifierOptions(monster, i), level, monster.name, catalogue);
            }
            if (filled)
            {
                nameAbilities(m, monster.name, catalogue);
                fillNoteBonuses(m);
                // Shown as the display level; the level the benchmarks are
                // built for stays, so nothing else follows the new level's
                // tables.
                m.showlevel = Value(level);
            }
            if (levelOut)
            {
                *levelOut = level;
            }
            // Places no adjustment filled (no longer made) aren't abilities.
            std::erase_if(m.specials, [](const Special &s) { return s.placeholder; });
            return m;
        }
    } // namespace

    QList<bool> modifiersInEffect(const Monster &monster, const Catalogue &catalogue)
    {
        QList<bool> inEffect;
        const QStringList ids = appliedModifiers(monster);
        if (anyTraitLimited(monster, catalogue))
        {
            // Which traits it has depends on the ones before (Lich makes it
            // undead).
            applyModifiers(monster, catalogue, static_cast<int>(ids.size()), nullptr, &inEffect);
            return inEffect;
        }
        int level = shownLevel(monster);
        for (const QString &id : ids)
        {
            const Modifier *mod = catalogue.find(id);
            inEffect << (mod && appliesAt(*mod, level, monster));
            if (inEffect.back())
            {
                level += stepFor(mod->identity.level, level);
            }
        }
        return inEffect;
    }

    std::optional<int> adjustedLevel(const Monster &monster, const Catalogue &catalogue)
    {
        if (anyTraitLimited(monster, catalogue))
        {
            QList<bool> inEffect;
            int level = 0;
            applyModifiers(monster, catalogue, static_cast<int>(appliedModifiers(monster).size()), &level, &inEffect);
            return inEffect.contains(true) ? std::optional<int>(level) : std::nullopt;
        }
        int level = shownLevel(monster);
        bool changed = false;
        for (const QString &id : appliedModifiers(monster))
        {
            if (const Modifier *mod = catalogue.find(id); mod && appliesAt(*mod, level, monster))
            {
                level += stepFor(mod->identity.level, level);
                changed = true;
            }
        }
        return changed ? std::optional<int>(level) : std::nullopt;
    }

    Monster adjustedUpTo(const Monster &monster, const Catalogue &catalogue, int count, int *levelOut)
    {
        return applyModifiers(monster, catalogue, count, levelOut, nullptr);
    }

    bool syncGeneratedSpecials(Monster &monster, const Catalogue &catalogue)
    {
        Monster bare = monster;
        std::erase_if(bare.specials, [](const Special &s) { return !s.generated.isEmpty(); });
        std::vector<std::pair<QString, QString>> made; // key, name
        for (const Special &s : adjusted(bare, catalogue).specials)
        {
            if (!s.generated.isEmpty())
            {
                made.emplace_back(s.generated, s.name);
            }
        }
        auto isMade = [&](const QString &key) {
            return std::any_of(made.begin(), made.end(), [&](const auto &e) { return e.first == key; });
        };
        bool changed = false;
        changed |= std::erase_if(monster.specials, [&](const Special &s) {
                       return !s.generated.isEmpty() && !isMade(s.generated);
                   }) > 0;
        for (const auto &[key, name] : made)
        {
            const bool placed = std::any_of(monster.specials.begin(), monster.specials.end(),
                                            [&](const Special &s) { return s.generated == key; });
            if (!placed)
            {
                Special place;
                place.generated = key;
                place.name = name;
                place.placeholder = true;
                monster.specials.push_back(place);
                changed = true;
            }
        }
        return changed;
    }

    Monster adjusted(const Monster &monster, const Catalogue &catalogue)
    {
        return adjustedUpTo(monster, catalogue, static_cast<int>(appliedModifiers(monster).size()));
    }
} // namespace monster
