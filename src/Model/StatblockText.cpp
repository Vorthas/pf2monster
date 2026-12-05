// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Model/StatblockText.h"
#include "Model/Benchmarks.h"
#include "Model/Monster.h"

#include <QHash>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <limits>

namespace monster
{
    namespace
    {
        // The first number in `text` ("50 (head)" -> 50), if any.
        std::optional<int> firstNumber(const QString &text)
        {
            static const QRegularExpression number(QStringLiteral(R"(\d+)"));
            const QRegularExpressionMatch match = number.match(text);
            return match.hasMatch() ? std::optional<int>(match.captured().toInt()) : std::nullopt;
        }

        // A statistic's number: its value, else its benchmark's.
        std::optional<int> statNumber(const Monster &m, const QString &key)
        {
            const Stat *stat = m.findStat(key);
            if (!stat)
            {
                return std::nullopt;
            }
            if (!stat->value.text().trimmed().isEmpty())
            {
                // "-1" keeps its sign; text with a number in it ("50
                // (head)", as {halfHp} always read it) gives that number.
                if (const std::optional<int> n = stat->value.number())
                {
                    return n;
                }
                return firstNumber(stat->value.text());
            }
            if (const Hint h = statHint(m, key); h.valid && h.value)
            {
                return *h.value;
            }
            return std::nullopt;
        }

        // A number from the level: "max(2, level)", "(level + 1) / 2". Integer
        // arithmetic, rounded down; nullopt if it can't be read.
        class Expression
        {
        public:
            // `monster`: its statistics can be named ("hp / 3", "spelldc - 2",
            // "10 + will").
            Expression(const QString &text, int level, const Monster *monster = nullptr)
                : text_(text), level_(level), monster_(monster)
            {
            }

            std::optional<int> value()
            {
                const std::optional<int> v = sum();
                skip();
                return pos_ == text_.size() ? v : std::nullopt;
            }

        private:
            void skip()
            {
                while (pos_ < text_.size() && text_[pos_].isSpace())
                {
                    ++pos_;
                }
            }

            bool take(QChar c)
            {
                skip();
                if (pos_ < text_.size() && text_[pos_] == c)
                {
                    ++pos_;
                    return true;
                }
                return false;
            }

            // Deeper than any real formula; a file nesting brackets (or
            // minus signs) further would otherwise exhaust the stack.
            static constexpr int kMaxDepth = 32;

            // Worked in 64 bits, so an int result too large to fit (an
            // overflow, or INT_MIN / -1, which traps) reads as nullopt.
            static std::optional<int> fits(qint64 v)
            {
                return v >= std::numeric_limits<int>::min() && v <= std::numeric_limits<int>::max()
                           ? std::optional<int>(static_cast<int>(v))
                           : std::nullopt;
            }

            static qint64 floorDiv(qint64 a, qint64 b)
            {
                const qint64 q = a / b;
                return (a % b != 0 && ((a < 0) != (b < 0))) ? q - 1 : q;
            }

            std::optional<int> sum()
            {
                std::optional<int> v = product();
                while (v)
                {
                    if (take(QLatin1Char('+')))
                    {
                        const std::optional<int> r = product();
                        v = r ? fits(qint64(*v) + *r) : std::nullopt;
                    }
                    else if (take(QLatin1Char('-')))
                    {
                        const std::optional<int> r = product();
                        v = r ? fits(qint64(*v) - *r) : std::nullopt;
                    }
                    else
                    {
                        break;
                    }
                }
                return v;
            }

            std::optional<int> product()
            {
                std::optional<int> v = atom();
                while (v)
                {
                    if (take(QLatin1Char('*')))
                    {
                        const std::optional<int> r = atom();
                        v = r ? fits(qint64(*v) * *r) : std::nullopt;
                    }
                    else if (take(QLatin1Char('/')))
                    {
                        const std::optional<int> r = atom();
                        v = r && *r != 0 ? fits(floorDiv(*v, *r)) : std::nullopt;
                    }
                    else
                    {
                        break;
                    }
                }
                return v;
            }

            std::optional<int> atom()
            {
                if (depth_ >= kMaxDepth)
                {
                    return std::nullopt;
                }
                ++depth_;
                const std::optional<int> v = operand();
                --depth_;
                return v;
            }

            std::optional<int> operand()
            {
                skip();
                if (take(QLatin1Char('-')))
                {
                    const std::optional<int> v = atom();
                    return v ? fits(-qint64(*v)) : std::nullopt;
                }
                if (take(QLatin1Char('(')))
                {
                    const std::optional<int> v = sum();
                    return take(QLatin1Char(')')) ? v : std::nullopt;
                }
                const qsizetype start = pos_;
                while (pos_ < text_.size() && text_[pos_].isLetterOrNumber())
                {
                    ++pos_;
                }
                const QString word = text_.mid(start, pos_ - start);
                if (word.isEmpty())
                {
                    return std::nullopt;
                }
                if (word == QLatin1String("level"))
                {
                    return level_;
                }
                // The resistance table's ends for the level.
                if (word == QLatin1String("resmin") || word == QLatin1String("resmax"))
                {
                    const Hint h = hint(Table::Resistance, level_);
                    return word == QLatin1String("resmin") ? h.min : h.max;
                }
                if (word == QLatin1String("min") || word == QLatin1String("max"))
                {
                    if (!take(QLatin1Char('(')))
                    {
                        return std::nullopt;
                    }
                    const std::optional<int> a = sum();
                    if (!a || !take(QLatin1Char(',')))
                    {
                        return std::nullopt;
                    }
                    const std::optional<int> b = sum();
                    if (!b || !take(QLatin1Char(')')))
                    {
                        return std::nullopt;
                    }
                    return word == QLatin1String("min") ? std::min(*a, *b) : std::max(*a, *b);
                }
                bool ok = false;
                const int n = word.toInt(&ok);
                if (ok)
                {
                    return n;
                }
                if (monster_)
                {
                    if (monster_->findStat(word))
                    {
                        return statNumber(*monster_, word);
                    }
                }
                return std::nullopt;
            }

            QString text_;
            int level_;
            const Monster *monster_ = nullptr;
            qsizetype pos_ = 0;
            int depth_ = 0;
        };

        bool isMelee(const Strike &s)
        {
            return s.type.compare(QLatin1String("Ranged"), Qt::CaseInsensitive) != 0;
        }

        // Its melee Strike with the highest attack, if any.
        const Strike *bestMelee(const Monster &m)
        {
            const Strike *best = nullptr;
            for (const Strike &s : m.strikes)
            {
                if (isMelee(s) &&
                    (!best || s.attack.number().value_or(-99) > best->attack.number().value_or(-99)))
                {
                    best = &s;
                }
            }
            return best;
        }

        // Its Strike of that name, else its best melee Strike.
        const Strike *namedStrike(const Monster &m, const QString &name)
        {
            for (const Strike &s : m.strikes)
            {
                if (s.name.trimmed().compare(name, Qt::CaseInsensitive) == 0)
                {
                    return &s;
                }
            }
            return bestMelee(m);
        }

        // The highest DC its abilities name ("DC 27 basic Reflex", not "DC
        // 5 flat check").
        std::optional<int> highestAbilityDc(const Monster &m)
        {
            static const QRegularExpression dc(QStringLiteral(R"(\bDC (\d+)\b(?!\s+flat))"));
            std::optional<int> highest;
            for (const Special &s : m.specials)
            {
                if (s.placeholder)
                {
                    continue;
                }
                for (auto it = dc.globalMatch(s.description); it.hasNext();)
                {
                    const int n = it.next().captured(1).toInt();
                    if (!highest || n > *highest)
                    {
                        highest = n;
                    }
                }
            }
            return highest;
        }

        // The highest DC it lists anywhere (abilities, spell DCs), else the
        // spell DC table's at that benchmark.
        int highestListedDc(const Monster &m, int level, const QString &benchmark)
        {
            std::optional<int> best;
            auto consider = [&](std::optional<int> dc) {
                if (dc && (!best || *dc > *best))
                {
                    best = dc;
                }
            };
            for (const Special &s : m.specials)
            {
                if (s.placeholder)
                {
                    continue;
                }
                static const QRegularExpression dc(QStringLiteral(R"(\bDC (\d+)\b(?!\s+flat))"));
                for (auto it = dc.globalMatch(s.description); it.hasNext();)
                {
                    consider(it.next().captured(1).toInt());
                }
            }
            if (const Stat *spellDc = m.findStat(QStringLiteral("spelldc")))
            {
                consider(spellDc->value.number());
            }
            for (const SpellList &list : m.morespells)
            {
                consider(list.spelldc.value.number());
            }
            return best.value_or(hint(Table::SpellDc, level, benchmark).value.value_or(0));
        }

        // The "tradition" choice, else its tradition trait, else one its
        // abilities have (a dragon's Breath Weapon), else nothing.
        QString traditionOf(const Monster &m, const QString &chosen)
        {
            if (!chosen.isEmpty() && chosen != QLatin1String("auto"))
            {
                return chosen;
            }
            auto find = [](const QString &traits) {
                // The traits before any ";".
                const QString head = traits.section(QLatin1Char(';'), 0, 0);
                for (const QString &trait : head.split(QLatin1Char(','), Qt::SkipEmptyParts))
                {
                    const QString t = trait.trimmed().toLower();
                    if (t == QLatin1String("arcane") || t == QLatin1String("divine") ||
                        t == QLatin1String("occult") || t == QLatin1String("primal"))
                    {
                        return t;
                    }
                }
                return QString();
            };
            if (const QString own = find(m.traits); !own.isEmpty())
            {
                return own;
            }
            for (const Special &s : m.specials)
            {
                if (const QString t = find(s.traits); !s.placeholder && !t.isEmpty())
                {
                    return t;
                }
            }
            return QString();
        }

        int shownLevel(const Monster &m)
        {
            return m.showlevel.number().value_or(m.level.number().value_or(0));
        }

        // Every "{...}" in `text`, given to `fn` with what is inside.
        const QRegularExpression &placeholderPattern()
        {
            static const QRegularExpression brace(QStringLiteral(R"(\{([^{}]*)\})"));
            return brace;
        }

        // One placeholder worked out: what it becomes (as typed when it
        // can't be worked out) and, when it won't work as meant, why. A
        // placeholder can have both: {dc:wild} still gives a number.
        struct Worked
        {
            QString text;
            QString problem;
        };

        const QStringList &dcDifficulties()
        {
            static const QStringList kDifficulties{QStringLiteral("incredibly easy"), QStringLiteral("very easy"),
                                                   QStringLiteral("easy"),            QStringLiteral("standard"),
                                                   QStringLiteral("hard"),            QStringLiteral("very hard"),
                                                   QStringLiteral("incredibly hard")};
            return kDifficulties;
        }

        // {strikeattack:...} and {strikedice:...}: why the Strike named
        // isn't the one used.
        QString strikeProblem(const Monster &m, const QString &token, const QString &inner)
        {
            const QString strikeName = inner.section(QLatin1Char(':'), 1).trimmed();
            const bool named = std::any_of(m.strikes.begin(), m.strikes.end(), [&](const Strike &s) {
                return s.name.trimmed().compare(strikeName, Qt::CaseInsensitive) == 0;
            });
            if (!bestMelee(m))
            {
                return QStringLiteral("%1: it has no melee Strike to take it from.").arg(token);
            }
            if (!named && strikeName != QLatin1String("best"))
            {
                return QStringLiteral("%1: it has no Strike called \"%2\", so its best melee Strike's is used.")
                    .arg(token, strikeName);
            }
            return QString();
        }

        Worked work(const QString &token, const QString &inner, const PlaceholderContext &c)
        {
            Worked w{token, QString()};
            // A table's value at a benchmark ("+17" with `sign`).
            auto fromTable = [&](Table table, const QString &benchmark, bool sign) {
                const Hint h = hint(table, c.level, benchmark);
                if (h.valid && h.value)
                {
                    w.text = (sign ? QStringLiteral("+") : QString()) + QString::number(*h.value);
                }
                if (!h.valid)
                {
                    w.problem = QStringLiteral("%1: \"%2\" isn't a benchmark for that table (extreme, high, "
                                               "moderate, ...).")
                                    .arg(token, benchmark);
                }
            };

            if (inner == QLatin1String("name"))
            {
                w.text = c.callIt;
            }
            else if (inner == QLatin1String("Name"))
            {
                w.text = c.capital;
            }
            else if (inner == QLatin1String("halfHp"))
            {
                w.text = QString::number(c.halfHp);
            }
            else if (inner == QLatin1String("level"))
            {
                w.text = QString::number(c.level);
            }
            else if (inner == QLatin1String("abilitydc"))
            {
                w.text = QString::number(c.abilityDc);
            }
            else if (inner == QLatin1String("tradition"))
            {
                if (c.monster)
                {
                    w.text = traditionOf(*c.monster, c.chosenTradition);
                }
            }
            else if (inner.startsWith(QLatin1Char('=')))
            {
                const QString formula = inner.mid(1);
                const qsizetype open = formula.count(QLatin1Char('('));
                const qsizetype close = formula.count(QLatin1Char(')'));
                if (const std::optional<int> v = Expression(formula, c.level, c.monster).value())
                {
                    w.text = QString::number(*v);
                }
                else if (open != close)
                {
                    w.problem = QStringLiteral("%1: the parentheses don't match (%2 \"(\" and %3 \")\").")
                                    .arg(token)
                                    .arg(open)
                                    .arg(close);
                }
                else
                {
                    w.problem = QStringLiteral("%1: can't be worked out. A formula can use numbers, level, its "
                                               "statistics (hp, spelldc, will, ...), + - * /, parentheses, "
                                               "min(a, b) and max(a, b); check for a typo, a statistic it "
                                               "doesn't have, or a division by 0.")
                                    .arg(token);
                }
            }
            else if (inner.startsWith(QLatin1String("dc:")))
            {
                w.text = QString::number(levelDc(c.level, inner.mid(3)));
                if (!dcDifficulties().contains(inner.mid(3).trimmed().toLower()))
                {
                    w.problem = QStringLiteral("%1: \"%2\" isn't a DC difficulty (%3).")
                                    .arg(token, inner.mid(3), dcDifficulties().join(QStringLiteral(", ")));
                }
            }
            else if (inner.startsWith(QLatin1String("spelldc:")))
            {
                fromTable(Table::SpellDc, inner.mid(8), false);
            }
            else if (inner.startsWith(QLatin1String("skill:")))
            {
                fromTable(Table::Skill, inner.mid(6), true);
            }
            else if (inner.startsWith(QLatin1String("spellattack:")))
            {
                fromTable(Table::SpellAttack, inner.mid(12), true);
            }
            else if (inner.startsWith(QLatin1String("area:")))
            {
                // "11d6 (39)": the dice.
                const QString dice = hint(Table::AreaDamage, c.level, inner.mid(5)).text;
                w.text = dice.section(QLatin1Char(' '), 0, 0);
                if (dice.isEmpty())
                {
                    w.problem = QStringLiteral("%1: \"%2\" isn't an area damage column (limited, unlimited).")
                                    .arg(token, inner.mid(5));
                }
            }
            else if (inner.startsWith(QLatin1String("strikeattack:")) && c.monster)
            {
                // Its Strike of that name's attack, else its best melee
                // Strike's ("best").
                if (const Strike *strike = namedStrike(*c.monster, inner.mid(13)))
                {
                    w.text = withSign(strike->attack.text().trimmed());
                }
                w.problem = strikeProblem(*c.monster, token, inner);
            }
            else if (inner.startsWith(QLatin1String("strikedice:")) && c.monster)
            {
                // The dice of its Strike of that name, else of its best
                // melee Strike ("1d8+9").
                static const QRegularExpression roll(QStringLiteral(R"(\d+d\d+(?:\s*[+-]\s*\d+(?!\s*d\d))?)"));
                if (const Strike *source = namedStrike(*c.monster, inner.mid(11)))
                {
                    w.text = roll.match(source->damage).captured().remove(QLatin1Char(' '));
                }
                w.problem = strikeProblem(*c.monster, token, inner);
            }
            else if (inner.startsWith(QLatin1String("owndc:")) && c.monster)
            {
                w.text = QString::number(highestListedDc(*c.monster, c.level, inner.mid(6)));
                if (!hint(Table::SpellDc, c.level, inner.mid(6)).valid)
                {
                    w.problem = QStringLiteral("%1: \"%2\" isn't a benchmark for that table (extreme, high, "
                                               "moderate, ...).")
                                    .arg(token, inner.mid(6));
                }
            }
            else if (inner.startsWith(QLatin1String("statdc:")) && c.monster)
            {
                // A save's or skill's DC: 10 + its modifier.
                if (const std::optional<int> n = statNumber(*c.monster, inner.mid(7)))
                {
                    w.text = QString::number(10 + *n);
                }
                else
                {
                    w.problem = QStringLiteral("%1: it has no number for \"%2\" (fortitude, reflex, will, "
                                               "perception, a skill, ...).")
                                    .arg(token, inner.mid(7));
                }
            }
            else if (inner.startsWith(QLatin1String("opt:")))
            {
                if (c.choice)
                {
                    // "{opt:energy|lower}": in lower case.
                    w.text = c.choice(inner.mid(4).section(QLatin1Char('|'), 0, 0));
                    if (inner.endsWith(QLatin1String("|lower")))
                    {
                        w.text = w.text.toLower();
                    }
                    else if (inner.endsWith(QLatin1String("|cap")) && !w.text.isEmpty())
                    {
                        w.text[0] = w.text[0].toUpper();
                    }
                }
                else
                {
                    w.problem = QStringLiteral("%1: only works in an adjustment's text (it names one of its "
                                               "choices).")
                                    .arg(token);
                }
            }
            else if (inner.startsWith(QLatin1String("steps|")))
            {
                // "steps|first|5=at 5th|15=at 15th": the last one reached.
                static const QRegularExpression step(QStringLiteral(R"(^\d+=)"));
                const QStringList parts = inner.mid(6).split(QLatin1Char('|'));
                w.text = parts.value(0);
                for (qsizetype i = 1; i < parts.size(); ++i)
                {
                    const qsizetype eq = parts[i].indexOf(QLatin1Char('='));
                    bool ok = false;
                    const int from = parts[i].left(eq).toInt(&ok);
                    if (eq > 0 && ok && c.level >= from)
                    {
                        w.text = parts[i].mid(eq + 1);
                    }
                    if (w.problem.isEmpty() && !step.match(parts[i]).hasMatch())
                    {
                        w.problem = QStringLiteral("%1: \"%2\" should be a level, \"=\" and its text (\"5=2d6\").")
                                        .arg(token, parts[i]);
                    }
                }
            }
            else if (Expression(inner, c.level, c.monster).value())
            {
                // A formula without its "=" ("{level / 2}"; the user,
                // 2026-11-15).
                w.problem = QStringLiteral("%1 isn't a placeholder the app knows. If it's a formula, it may "
                                           "be missing an \"=\": {=%2}.")
                                .arg(token, inner);
            }
            else if (inner.contains(QRegularExpression(QStringLiteral(R"([-+*/()])"))))
            {
                w.problem = QStringLiteral("%1 isn't a placeholder the app knows. If it's a formula, it "
                                           "needs an \"=\" at the start ({=level / 2}).")
                                .arg(token);
            }
            else
            {
                w.problem = QStringLiteral("%1 isn't a placeholder the app knows, so it shows as typed.").arg(token);
            }
            return w;
        }

        // The statblock's text fields that take placeholders and references:
        // its prose and notes. Not its name (what {Name} and % give), its
        // traits, size, alignment, type or creature label (labels), its level
        // or the numbers Proficiency without Level changes (statistics,
        // Strike attacks), Lore names, nor Recall Knowledge (the app makes
        // it).
        template <typename MonsterT, typename Fn>
        void eachTextField(MonsterT &target, const Fn &fn)
        {
            fn(target.description);
            fn(target.info);
            fn(target.items);
            fn(target.languages);
            fn(target.speed);
            fn(target.savenote);
            for (auto &[key, stat] : target.stats)
            {
                fn(stat.note);
                // The lists among them: "fire 10, cold 5".
                if (key == QLatin1String("immunity") || key == QLatin1String("resistance") ||
                    key == QLatin1String("weakness"))
                {
                    QString text = stat.value.text();
                    const QString before = text;
                    fn(text);
                    if (text != before)
                    {
                        stat.value = Value(text);
                    }
                }
            }
            fn(target.regeneration);
            fn(target.hardness);
            fn(target.thresholds);
            for (auto &part : target.hpParts)
            {
                fn(part.name);
                fn(part.hp);
                fn(part.note);
                fn(part.hardness);
                fn(part.bt);
                fn(part.immunities);
                fn(part.resistances);
                fn(part.weaknesses);
            }
            for (auto &strike : target.strikes)
            {
                fn(strike.name);
                fn(strike.damage);
                fn(strike.traits);
            }
            for (auto &special : target.specials)
            {
                fn(special.name);
                fn(special.traits);
                fn(special.description);
            }
            fn(target.constant);
            for (auto &spells : target.spells)
            {
                fn(spells);
            }
            fn(target.rituals);
            for (auto &list : target.morespells)
            {
                fn(list.name);
                fn(list.note);
                fn(list.constant);
                for (auto &spells : list.spells)
                {
                    fn(spells);
                }
            }
            if (target.isHazard())
            {
                fn(target.hazard.bt);
                fn(target.hazard.routineTraits);
                fn(target.hazard.disable);
                fn(target.hazard.routine);
                fn(target.hazard.reset);
            }
        }
    } // namespace

    QString callItFor(const QString &spokenName)
    {
        if (spokenName.isEmpty())
        {
            return QStringLiteral("the creature");
        }
        return spokenName.at(0).isLower() ? QStringLiteral("the ") + spokenName : spokenName;
    }

    PlaceholderContext placeholderContext(const Monster &monster, int level, const QString &callIt,
                                          const QString &capital)
    {
        PlaceholderContext context;
        context.monster = &monster;
        context.level = level;
        context.callIt = callIt;
        context.capital = capital;
        context.halfHp = statNumber(monster, QStringLiteral("hp")).value_or(0) / 2;
        context.abilityDc = highestAbilityDc(monster).value_or(
            hint(Table::SpellDc, level, QStringLiteral("high")).value.value_or(0));
        return context;
    }

    QString expandPlaceholders(const QString &text, const PlaceholderContext &context)
    {
        QString out;
        qsizetype at = 0;
        for (auto it = placeholderPattern().globalMatch(text); it.hasNext();)
        {
            const QRegularExpressionMatch match = it.next();
            out += QStringView(text).mid(at, match.capturedStart() - at);
            at = match.capturedEnd();
            out += work(match.captured(0), match.captured(1), context).text;
        }
        out += QStringView(text).mid(at);
        // A step that gave nothing leaves no doubled spaces behind, and an
        // empty choice no "()".
        static const QRegularExpression spaces(QStringLiteral(R"(  +)"));
        static const QRegularExpression emptyParens(QStringLiteral(R"(\s*\(\s*\))"));
        out.remove(emptyParens);
        return out.replace(spaces, QStringLiteral(" ")).trimmed();
    }

    QString expandPlaceholders(const Monster &monster, const QString &text, const QString &spokenName)
    {
        if (!text.contains(QLatin1Char('{')))
        {
            return text;
        }
        const QString callIt = callItFor(spokenName);
        // The level shown (adjusted() puts the new level there).
        return expandPlaceholders(text, placeholderContext(monster, shownLevel(monster), callIt,
                                                           callIt.left(1).toUpper() + callIt.mid(1)));
    }

    QString expandChoices(const QString &text, const ChoiceText &choice)
    {
        static const QRegularExpression opt(QStringLiteral(R"(\{opt:([^{}]*)\})"));
        QString out = text;
        for (auto it = opt.globalMatch(text); it.hasNext();)
        {
            const QRegularExpressionMatch match = it.next();
            const QString key = match.captured(1).section(QLatin1Char('|'), 0, 0);
            out.replace(match.captured(0), choice ? choice(key).toLower() : QString());
        }
        return out.trimmed();
    }

    QStringList placeholderProblems(const Monster &monster, const QString &text)
    {
        QStringList problems;
        if (!text.contains(QLatin1Char('{')) && !text.contains(QLatin1Char('}')))
        {
            return problems;
        }
        const PlaceholderContext context = placeholderContext(monster, shownLevel(monster), QString(), QString());
        QString rest = text; // what's left once the placeholders are taken out
        for (auto it = placeholderPattern().globalMatch(text); it.hasNext();)
        {
            const QRegularExpressionMatch match = it.next();
            rest.replace(match.captured(0), QString());
            if (const Worked w = work(match.captured(0), match.captured(1), context); !w.problem.isEmpty())
            {
                problems << w.problem;
            }
        }
        if (rest.contains(QLatin1Char('{')) || rest.contains(QLatin1Char('}')))
        {
            problems << QStringLiteral("A \"{\" or \"}\" without its partner: placeholders are written "
                                       "{like this}.");
        }
        problems.removeDuplicates(); // the same formula used twice
        return problems;
    }

    int ownDc(const Monster &monster, int level, const QString &benchmark)
    {
        return highestListedDc(monster, level, benchmark);
    }

    std::optional<int> evaluateFormula(const QString &formula, int level, const Monster *monster)
    {
        return Expression(formula, level, monster).value();
    }

    QString expandReferences(const Monster &monster, const QString &text)
    {
        if (!text.contains(QLatin1Char('%')) && !text.contains(QLatin1Char('[')))
        {
            return text;
        }
        // The website's short names.
        static const QHash<QString, QString> aliases{
            {"dc", "spelldc"},     {"fort", "fortitude"},  {"ref", "reflex"},
            {"str", "strength"},   {"dex", "dexterity"},   {"con", "constitution"},
            {"int", "intelligence"}, {"wis", "wisdom"},    {"cha", "charisma"}};
        // "\%", an escaped bracket ("\[ac]" stays as it is: markdown shows
        // "[ac]"), "%", or a reference not followed by "(" (a markdown link).
        static const QRegularExpression token(
            QStringLiteral(R"(\\%|\\\[|%|\[([A-Za-z][A-Za-z ]*)\](?!\())"));

        QString out;
        qsizetype at = 0;
        for (auto it = token.globalMatch(text); it.hasNext();)
        {
            const QRegularExpressionMatch match = it.next();
            out += QStringView(text).mid(at, match.capturedStart() - at);
            at = match.capturedEnd();
            const QString found = match.captured();
            if (found == QLatin1String("\\%"))
            {
                out += QLatin1Char('%');
                continue;
            }
            if (found == QLatin1String("\\["))
            {
                out += found;
                continue;
            }
            if (found == QLatin1String("%"))
            {
                out += monster.name;
                continue;
            }
            QString key = match.captured(1).toLower().remove(QLatin1Char(' '));
            key = aliases.value(key, key);
            const Stat *stat = monster.findStat(key);
            if (!stat)
            {
                out += found; // unknown: kept as typed
                continue;
            }
            QString value = stat->value.text().trimmed();
            if (value.isEmpty())
            {
                if (const Hint h = statHint(monster, key); h.valid && h.value)
                {
                    value = QString::number(*h.value);
                }
            }
            // Bonuses with their sign, as the statblock shows them; AC, DCs
            // and HP without.
            const std::optional<Table> table = tableFor(key);
            const bool withPlus = table && (*table == Table::Attribute || *table == Table::Perception ||
                                            *table == Table::Skill || *table == Table::Save ||
                                            *table == Table::SpellAttack);
            const bool hazardDc = monster.isHazard() && key == QLatin1String("stealth") &&
                                  !monster.hazard.complex;
            out += withPlus && !hazardDc && !value.isEmpty() ? withSign(value) : value;
        }
        out += QStringView(text).mid(at);
        return out;
    }

    void forEachTextField(Monster &monster, const std::function<void(QString &)> &fn)
    {
        eachTextField(monster, fn);
    }

    void expandPlaceholdersInFields(Monster &monster, const QString &spokenName)
    {
        const Monster source = monster; // its numbers before any text changes
        eachTextField(monster, [&](QString &field) { field = expandPlaceholders(source, field, spokenName); });
    }

    void expandReferencesInFields(Monster &monster, const QString &spokenName)
    {
        Monster source = monster;
        source.name = spokenName;
        eachTextField(monster, [&source](QString &field) { field = expandReferences(source, field); });
    }

    QString withSign(const QString &value)
    {
        const QString trimmed = value.trimmed();
        bool ok = false;
        const int number = trimmed.toInt(&ok);
        if (!ok || trimmed.startsWith(QLatin1Char('+')) || trimmed.startsWith(QLatin1Char('-')))
        {
            return trimmed;
        }
        return number >= 0 ? QStringLiteral("+%1").arg(number) : QString::number(number);
    }
} // namespace monster
