# Homebrew

Monster Builder for Pathfinder 2e can load your own adjustments, templates,
road maps, domains and traits beside the ones it comes with. This page
explains where homebrew lives, how to make it with the editors, and, for
anyone who prefers to write files by hand, every key the files can hold.

You don't need to read past the first part to use homebrew: the editors in
the **Homebrew** menu make the files for you.

- [Making homebrew with the editors](#making-homebrew-with-the-editors)
- [Where homebrew lives](#where-homebrew-lives)
- [When something is wrong](#when-something-is-wrong)
- [Writing files by hand](#writing-files-by-hand)
- [Adjustments and templates](#adjustments-and-templates)
- [Road maps](#road-maps)
- [Domains](#domains)
- [Traits](#traits)


## Making homebrew with the editors

The **Homebrew** menu has an editor for each kind of homebrew:

| Menu item | Makes |
|---|---|
| Adjustments and Templates... | Things you apply to a monster: an ancestry, a "Stonekin" or "Elite"-style change (Creature or Hazard > Adjustments), or a template that remakes it, like a vampire (Creature or Hazard > Templates). |
| Domains... | Domains a Divine Warden can pick, with their domain spells. |
| Road Maps... | Starting benchmarks for a kind of creature (Creature or Hazard > Roadmap). |
| Traits... | Your own traits: a note shown in the form for monsters with the trait, and the skills that identify them for Recall Knowledge. |

Every editor works the same way:

- The list on the left shows your homebrew of that kind, and which folder
  each one is in.
- **New** starts an empty form. **Copy from Built-in...** starts from one of
  the app's own (the built-in one never changes), so you can make a house
  rule version of it.
- **Save** writes the file. A new entry goes in the folder chosen at the
  bottom (the homebrew data folder unless you pick another one); an entry
  you opened is saved back to its own file. The app reloads its homebrew
  each time you save, so menus and the statblock catch up at once.
- **Delete...** asks first, then moves the file to your system's trash (or,
  for a file that holds several domains or traits, takes just that one out).
- Leaving an entry with unsaved changes asks whether to save them.

Problems are listed at the top of the form: **To fix before saving** (it
can't be saved like that) and **Worth checking** (it can be saved, but may
not do what you expect). The fields concerned are outlined in red; point at
one to see its problem.

The **Advanced** box under each form holds anything in the file that the
form doesn't show, exactly as written, so editing a file in the form never
loses part of it. It's usually empty. If a field is greyed out, the file sets
that part in a way the form can't show (for example HP that changes in tiers
by level); it's in the Advanced box instead.

While the **Adjustments and Templates** editor is open, the statblock shows
the open monster with the entry you're editing applied, updated as you type.
Move the editor aside to see it. Your monster isn't changed by this; close
the editor and the statblock is back to normal. If the monster already uses
the entry you're editing, the preview shows your edited version in its
place.

A file that isn't valid JSON (see [Writing files by hand](#writing-files-by-hand))
can't be shown as a form. It opens as text, with the cursor on the line the
problem is on. Fix it there and save, and it opens as a form again.


## Where homebrew lives

Homebrew is read from **homebrew folders**. The first is the homebrew data
folder, which **Homebrew > Open Homebrew Folder** opens (it's made if it
doesn't exist yet). On Linux it is `~/.local/share/pf2monster/homebrew`.

You can add more folders in **Homebrew > Homebrew Folders...**, for example
one per campaign or setting, or a folder a friend shares with you. Each has a
checkbox: untick it to leave that folder's homebrew out for now without
removing it from the list. Folders are read top to bottom, after the
built-in data. The data folder always comes first.

Every homebrew folder has the same layout:

```
homebrew/
  adjustments/   adjustments and templates, one per file
  roadmaps/      road maps, one per file
  domains/       domains, one or more per file
  traits/        traits, one or more per file
```

Inside each of those you can make subfolders to keep things sorted
(`adjustments/my-campaign/stonekin.json`). Only files ending in `.json` are read.

After changing files by hand, use **Homebrew > Reload Homebrew**.

### How monsters remember homebrew

A monster saves the adjustments applied to it by their id. Homebrew ids are
saved with `homebrew:` in front (`homebrew:stonekin`), so a homebrew
entry never mixes with a built-in one of the same id: your own "Elite" and
the built-in Elite can both exist.

If you open a monster where its homebrew isn't loaded (the folder is
switched off, or you gave the monster to a friend without the file), the
monster keeps the entry and the form marks it as not in effect. Nothing is
lost; it works again once the homebrew is back.

To share homebrew, share the files (or the whole folder) along with the
monsters.

### Same names and ids

- A homebrew entry with the same name as a built-in one shows up beside it,
  not in its place.
- Two homebrew files with the same id (or two domains or traits with the
  same name): the first one read wins, and the other is reported as a
  problem.


## When something is wrong

When the app loads homebrew (at start, on Reload Homebrew, or after an
editor saves) and a file has a problem, it says which file, and where in it
when it can:

```
custom-ancestry.json, line 12, column 5: "langauges" in "changes" isn't a key the app
knows, so it's ignored (did you mean "languages"?)
    in /home/you/.local/share/pf2monster/homebrew/adjustments
```

The parts of your homebrew without problems still load. A message after
starting or reloading lists the first problems; every problem also goes to
the problem log, `pf2monster-homebrew.log`, which **Open Log** opens. It's
written to your monster collection folder unless you choose another folder
in Homebrew Folders..., and replaced each time homebrew loads with problems.

An adjustment or template written by hand gets the same checks as one made in
the editor: an "Only when" naming no choice, `"all"` raising Speeds, a choice
without a key, an ability or Strike without a name, an unknown benchmark, HP
steps that are never reached.

Common problems:

| Message | What to do |
|---|---|
| isn't valid JSON ... probably a comma is missing at the end of line N | Add the comma at the end of that line (see below). |
| "x" isn't a key the app knows, so it's ignored (did you mean "y"?) | A typo: rename the key. |
| it needs an "id" / a "name" ... so this file wasn't loaded | Add the missing key. |
| "format": 1 is missing | Add `"format": 1,` as the first line inside the `{`. |
| its id "x" is already used by ... | Give one of the two files another id. |
| "hihg" isn't a benchmark for will | Use one of the benchmarks listed in the message. |
| "heritage:x" (in "speeds") names no choice of this one; it would never be made | Its `"when"` names a choice key the file doesn't have: fix the spelling, or add the choice. |


## Writing files by hand

Homebrew files are JSON, a plain-text format. Any text editor can edit them;
save them as UTF-8. If you've never written JSON, the editors are the easier
way; these are the rules if you do:

- A file is one `{ ... }`. Inside, each entry is `"key": value`, with a comma
  between entries but **not after the last one**.
- Text goes in double quotes: `"Stonekin"`. A `"` inside text is written `\"`,
  a backslash `\\`.
- Numbers, `true`, `false` and `null` go without quotes: `5`, `-2`, `true`.
- A list is `[ ... ]` with commas between items: `["primal", "earth"]`.
- An object is `{ ... }` with `"key": value` entries.
- Every file starts with `"format": 1`.

The app's own files (in the source code, under `resources/`) use exactly the
same format, so they make good examples. So does `docs/examples/homebrew/`,
a homebrew folder you can add as it is in **Homebrew > Homebrew Folders...**:
it holds two serpentfolk ancestries (Zyss and Aapoph, in Creature or
Hazard > Adjustments > Ancestry > Serpentfolk), worked out from Monster Core's
serpentfolk, with choices, Strikes and abilities, and an advanced template,
Rimebound (see [A third example](#a-third-example-an-advanced-template)).


## Adjustments and templates

One file each, in `adjustments/`. An adjustment changes a creature (Elite,
an ancestry); a template remakes it (a vampire). Both work the same way;
`"kind"` decides which menu they go in.

### A first example

A Stonekin ancestry for an NPC: it replaces its ancestry trait, adds a language,
darkvision, fire resistance growing with its level, and an ability.

```json
{
 "format": 1,
 "kind": "adjustment",
 "id": "stonekin",
 "name": "Stonekin",
 "group": "Ancestry",
 "rules": "Replaces its ancestry trait with stonekin; adds Petran, darkvision, fire resistance and Rock Hide.",
 "changes": {
  "replaceOrAdd": {"any ancestry": "stonekin"},
  "languagesAlways": true,
  "languages": ["Petran"],
  "senses": ["darkvision"],
  "resistances": [{"type": "fire", "expr": "max(1, level / 2)"}]
 },
 "abilities": [
  {"key": "rock-hide", "name": "Rock Hide", "type": "defense", "actions": "none",
   "description": "{Name}'s rocky skin shrugs off small blows."}
 ]
}
```

### A second example: choices

A Robot ancestry: it replaces its ancestry traits with robot and humanoid
with construct, and adds darkvision. When it's applied, a dialog asks for
its frame (Small, standard or Large) and whether it has flight thrusters
(a fly Speed of 25 feet).

In the editor's form:

| Field | What to type |
|---|---|
| Other Speeds | `fly 25 when thrusters` |
| Choices: a choice with key `frame`, kind "one of (a list)", default `standard` | Items:<br>`small: Small frame \| size small`<br>`standard: Standard frame`<br>`large: Large frame \| size large` |
| Choices: a choice with key `thrusters`, kind "a checkbox" | (no items) |

`when thrusters` at the end of the Speed line makes that Speed only when
the thrusters checkbox is ticked. `| size large` after an item makes the
creature Large when that item is picked. Everything before the `|` is what
the dialog shows. Choose the standard frame and its size doesn't change.

An item can also add to its Strikes' damage when it's picked: `| melee plus
brood fever` for its melee Strikes, `| all plus 1d6 fire` for all of them.
It can make the creature larger instead of a set size: `| grow 1` is one
size larger, `| grow 1 reach 5` also adds 5 feet of melee reach at Huge or
bigger. And it can add traits: `| traits holy` (commas between several).
Several can follow one item, each once: `big: Big frame | size large |
melee plus 1d6 bludgeoning`.

The same file, as written:

```json
{
 "format": 1,
 "kind": "adjustment",
 "id": "robot",
 "name": "Robot",
 "group": "Ancestry",
 "rules": "Replaces its ancestry traits with robot and humanoid with construct; adds darkvision, a frame size and optional flight.",
 "dialog": "options",
 "changes": {
  "replaceOrAdd": {"any ancestry": "robot", "humanoid": "construct"},
  "senses": ["darkvision"],
  "speeds": [{"type": "fly", "steps": [{"change": 25}], "when": "thrusters"}]
 },
 "choices": [
  {"key": "frame", "type": "choice", "label": "Frame", "default": "standard",
   "items": [
    {"key": "small", "label": "Small frame", "changes": {"size": "small"}},
    {"key": "standard", "label": "Standard frame"},
    {"key": "large", "label": "Large frame", "changes": {"size": "large"}}
   ]},
  {"key": "thrusters", "type": "check", "label": "Flight thrusters", "note": "A fly Speed of 25 feet."}
 ]
}
```

An ancestry with several heritages works the same way: make the heritages
one choice (`heritage`), give each item its size, and end the lines that
belong to one heritage with `when heritage:skywatcher`. Abilities and Strikes
use their **Only when** field for the same thing.

### A third example: an advanced template

`docs/examples/homebrew/adjustments/rimebound.json` is a Rimebound template
(in Creature or Hazard > Templates > Examples once you add the folder): a
living creature hollowed out by an alien cold. It touches most of what a
template can change, and all of it can be edited in the form:

| Part | What it shows |
|---|---|
| Applies to | Levels 1 to 24, and no constructs, elementals, undead or incorporeal creatures (`!construct`, ...). |
| Level, bonus, HP | One level higher, +1 to its numbers, 15 more HP. |
| Attributes | `intelligence = -4`, `constitution +1`, `dexterity -1 (min 0)`. |
| Traits | Adds cold and makes it uncommon; its ancestry becomes mutant only when the "Nothing left of who it was" box is ticked (Replace traits, **only when** `hollowed`). |
| Senses, languages, Speed | Darkvision and heatsight; loses all its languages; 5 feet slower, with a burrow Speed only with the Ice Stride gift (`burrow 15 when gifts:ice-stride`). |
| Defenses | Immune to cold and paralyzed, loses a fire immunity, resistances and a fire weakness that grow with its level (`{=max(5, resmin)}`), fast healing only with the Deep frost gift. |
| Ability DCs | Its own cold abilities' DCs +1 (`+1 cold`). |
| Strikes | `plus {steps\|1d6\|10=2d6\|16=3d6} cold` on its melee Strikes; a rime claw only when the "No natural attacks" box is ticked. |
| Area damage | Its own aura and area abilities deal half cold damage. |
| Abilities | An aura and a breath using `{dc:standard}` and `{area:limited}`, a cone of 15 or 30 feet (`{opt:breath}`), a line naming what hollowed it (a typed text choice, `{opt:source}`), and two abilities that come with gifts. |
| Choices | All four kinds. The gifts show what an item can change: Rime Fever adds `\| melee plus rime fever`, Frostbite `\| all plus {steps\|1\|8=2\|15=3} persistent cold`, Glacial bulk `\| size large`. |

Open it in **Homebrew > Adjustments and Templates...** after adding the
folder to see how each part is typed in the form.

### Main keys

| Key | What it is |
|---|---|
| `format` | Always `1`. |
| `kind` | `"adjustment"` (Creature or Hazard > Adjustments) or `"template"` (Creature or Hazard > Templates). Required. |
| `id` | A short name without spaces or colons, unique among your homebrew (`"custom-stonekin"`). Monsters remember it, so don't change it once monsters use it. Required. |
| `name` | What the menu shows. Homebrew is marked "(homebrew)" once: on a submenu that holds only homebrew ("Legend of Zelda (homebrew)"), or on an entry among built-in ones whose name a built-in one also has ("Shadowbound (homebrew)"). Required. |
| `group` | The submenu it's in (`"Ancestry"`, `"Undead"`); `"Undead/Vampire"` for a submenu inside another. A submenu that doesn't exist yet is made, at any depth (`"Ancestry/My Campaign"` adds My Campaign inside Ancestry). Empty or left out: the menu itself. |
| `prefix` | Put before the monster's name (`"Stonekin"` makes "Stonekin guard"). |
| `prefixInText` | `false`: the prefix shows in the title but not where abilities name the creature (as Elite and Weak do). Default `true`. |
| `rules` | What it does, in a line or two; shown in the status bar. |
| `optional` | What the GM does by hand; a grey note under it in the form. |
| `appliesTo` | `{"min": 3, "max": 20}`: the creature levels it works at (the level so far, before this one's change). `"traits": ["elemental", "dragon"]`: only creatures with one of these traits (the creature type counts, and so do traits given by adjustments applied before it). A trait starting with `!` leaves those creatures out: `["!elemental", "!construct"]` is any creature but elementals and constructs. Outside them it changes nothing and the form says so. |
| `order` | Its place in the menu among the others (built-in ones use numbers up to about 150; homebrew without it goes after them). |
| `dialog` | `"options"` when it has `choices` (the options dialog opens when it's applied), else left out. The editor sets it for you. Any other value is ignored, with a Problem (only the built-in Mythic has a dialog of its own). |
| `changes` | What it changes; see [Changes](#changes). |
| `abilities` | Abilities it gives; see [Abilities](#abilities). |
| `strikes` | Strikes it gives; see [Strikes](#strikes). |
| `choices` | Choices in its options dialog; see [Choices](#choices). |
| `source`, `license`, `note` | For you; the app ignores them. |

### Changes

Everything inside `"changes": { ... }`. Leave out what doesn't change.

**Numbers by level ("steps").** Some changes depend on the creature's level
*before* the change. They are a list of steps; the first one whose `min` and
`max` include the level wins. A step without `min` or `max` covers every
level:

```json
"level": [{"change": 1}]
"hp": [{"max": 4, "change": 10}, {"max": 19, "change": 20}, {"change": 30}]
```

In the editor's form, HP change takes a number (`15`, or `-20` to lower
it) or steps: the first change, then `level=change` from each level on, by
the creature's level before the change (as Paizo's tables go by starting
level). `10 | 5=20 | 20=30` is the `hp` above; a vampire's
`-20 | 5=-30 | 8=-40 | 15=-60` lowers it. Steps written another way (with
`min`, say) stay in the Advanced box. Level change is one number.

**Typed entries.** Speeds, resistances, weaknesses and HP abilities are
written as a type and an amount. The amount is either steps (as above) or a
formula (`"expr"`, see [Formulas](#formulas)) worked out at the creature's
new level. A `"suffix"` goes after the amount, and `"when"` makes it depend
on a choice:

```json
"resistances": [
 {"type": "fire", "steps": [{"change": 5}]},
 {"type": "physical", "steps": [{"max": 7, "change": 5}, {"change": 10}], "suffix": "(except silver)"},
 {"type": "fire", "expr": "max(1, level / 2)"}
]
```

An entry with only a `"type"` is added as written, without an amount
(`{"type": "strigoi weaknesses"}`).

In the editor's form, each of these is one line: `fire 5`,
`physical 5 (except silver)`, `fire {=max(1, level / 2)}`. Add `when` and a
condition at the end to make it depend on a choice: `fly 25 when thrusters`,
`fire 5 when frame:large` (see [Conditions](#conditions)). This works for
Other Speeds, Resistances, Weaknesses and HP abilities. In Other Speeds, a
negative amount lowers a Speed it has: `fly -10`, or `all -10` for every
Speed (land too).

| Key | What it does |
|---|---|
| `level` | Steps: the level change (`[{"change": 1}]`). |
| `bonus` | Added to AC, attacks, DCs, saves, Perception and skills (`1`, `-2`). |
| `bonusSkip` | Left out of the bonus: `["perception"]`, `["dcs"]`, or both. |
| `strikeDamage` | Added to its Strikes' damage. |
| `spellBonus` | Added to its spell DCs and spell attacks. |
| `abilityDcs` | The DCs written in the abilities it already has, raised or lowered; see [Ability DCs](#ability-dcs). |
| `hp` | Steps: the HP change. HP never goes below 1. |
| `traits` | Traits added if missing: `["stonekin"]`. |
| `removeTraits` | Traits taken away. |
| `replaceOrAdd` | `{"human": "stonekin"}`: a trait (or the creature type) that becomes another; if the creature doesn't have it, the other is added. `{"any ancestry": "stonekin"}` replaces every ancestry trait it has (see below). Only when a choice is made: `{"any ancestry": {"to": "mutant", "when": "mutant"}}` (in the form: the row's "only when" box). |
| `replaceTraits` | `{"animal": "beast"}`: like `replaceOrAdd`, but only replaces. |
| `removeLiving` | `true`: it loses the traits of a living creature (humanoid and the ancestry traits, but not skeleton). |
| `livingType` | With `removeLiving`, the creature type it becomes when its type was one of those (`"undead"`). |
| `rarity` | `"uncommon"`, `"rare"`, `"unique"` (at least that rare), or `"raise"` (one step rarer). |
| `senses` | Senses added after Perception: `["darkvision", "tremorsense (imprecise) 30 feet"]`. |
| `senseUpgrades` | `{"darkvision": "greater darkvision"}`: a sense it has becomes another. |
| `languages` | Languages added, only to a creature that has languages. |
| `languagesAlways` | `true`: add `languages` even to a creature with none. |
| `languageExtras` | `["telepathy 100 feet"]`: added after the semicolon in its Languages line ("Aklo, Common; telepathy 100 feet"), even to a creature with no languages. One it has with a smaller amount is raised. |
| `removeLanguages` | Languages it loses, before `languages` are added: `["all"]` removes every one, and everything after the semicolon (telepathy too); names remove just those (`["Common", "telepathy"]`; "telepathy" removes "telepathy 100 feet"). |
| `landSpeed` | `{"set": 25}`, `{"add": 5}`, `{"add": -10}` (lowered by; never below 5 feet), `{"max": 20}` (lowered to at most) or `{"min": 30}` (raised to at least). |
| `speeds` | Typed: Speeds added, or raised to this (`{"type": "fly", "steps": [{"change": 30}]}`). A negative amount lowers a Speed it has, never below 5 feet (`{"type": "fly", "steps": [{"change": -10}]}`); type `"all"` lowers every Speed, land too. A Speed it doesn't have isn't added. |
| `derivedSpeeds` | Speeds worked out from others: `{"type": "swim", "from": "land", "half": true, "min": 5, "onlyIfMissing": true}`. `"from"` can be `"fastest"`. |
| `landToFly` | `true`: its land Speed becomes a fly Speed. |
| `size` | The size it becomes: `"tiny"` to `"gargantuan"`. |
| `grow` | `{"sizes": 1, "reach": 5}`: it grows by that many sizes; at Huge or bigger, its melee reach grows by `reach` feet. |
| `reach` | `{"lowest": 0, "others": 5}`: its shortest-reach melee Strikes get the first reach, the others the second (Miniature). |
| `immunities` | Immunities added; a resistance or weakness to the same thing is removed. |
| `removeImmunities` | Immunities it loses, before its immunities, resistances and weaknesses are added (so a weakness to fire can replace an immunity to fire): `["fire"]` (also removes "fire (except magical)"), or `[{"type": "fire", "when": "burnable"}]` for only when a choice is made. In the form: `fire, cold when burnable`. |
| `resistances`, `weaknesses` | Typed: added, or raised to this amount. A resistance and weakness to the same type cancel out. |
| `hpAbilities` | After its HP: `["void healing"]`, or typed for an amount (`{"type": "fast healing", "steps": [{"change": 5}]}`). |
| `saveNote` | Added to the saves' note: `"+1 status to all saves vs. magic"`. |
| `attributes` | The form's Attributes lines: `[{"attribute": "constitution", "change": 1}, {"attribute": "intelligence", "set": -4}, {"attribute": "intelligence", "change": -2, "min": -4}]`. `set` sets it; `change` changes it, and `min` / `max` stop the change there (an attribute already past them stays as it is: Intelligence -5 with "-2 (min -4)" stays -5). In the form: `constitution +1`, `intelligence = -4`, `intelligence -2 (min -4)`, one per line (str, dex, con, int, wis, cha work too). |
| `attributeMin` | `{"intelligence": -3}`: attributes raised to at least this. |
| `attributeSet` | `{"strength": -5}`: attributes set to this. |
| `items` | Items added if missing: `["clan dagger"]`. |
| `skillBenchmarks` | `{"stealth": "high"}`: skills raised to that benchmark for the new level. Also `"primary"` (high, extreme from 11th level with the `primaryExtreme` choice) and `"secondary"` (moderate). |
| `skillsToHighest` | `["stealth"]`: skills set to its highest skill modifier. |
| `statChanges` | `{"will": -1, "athletics": -2}`: statistics changed by an amount when it has them. |
| `lores` | `[{"name": "Stonekin Lore", "benchmark": "high"}]`: a Lore raised to a benchmark, or `"highest"` (its highest skill). |
| `newSkills` | `[{"skill": "deception", "benchmark": "moderate", "ifHigh": "charisma", "better": "high", "note": "{+4} to lie"}]`: a skill it gains if it has none; `better` when the attribute `ifHigh` is high or extreme; `{+N}` in the note is its modifier plus N. |
| `strikeTraits` | `{"all": ["magical"], "melee": ["unarmed"]}`: traits its Strikes gain, its own new Strikes (`strikes`) included. |
| `strikeDamageAdd` | `{"all": "plus 1d6 fire", "melee": "plus 2d6 void"}`: added to its Strikes' damage, its own new Strikes (`strikes`) included. The text can use [placeholders](#text-placeholders), worked out at its new level: `"plus {steps\|1d6\|10=2d6\|16=3d6} void"` is 1d6 void, 2d6 from level 10 and 3d6 from level 16. Dice of the same size and type it already has are added to instead ("plus 1d6 fire and 1d6 void" with "plus 1d6 void" becomes "plus 1d6 fire and 2d6 void"). Riders are joined as Paizo writes them, extra damage before the rest: "1d8 piercing plus Grab" with "plus 1d6 void" becomes "1d8 piercing plus 1d6 void and Grab". A damage type as the key adds it only to Strikes of that type, joined to any rider they have: `{"piercing": "plus serpentfolk venom"}` makes "1d6 piercing plus Grab" into "1d6 piercing plus Grab and serpentfolk venom". |
| `strikeDie` | `"fire"`: one die of each Strike becomes this damage type (as the elemental adjustments). |
| `renameStrikes` | `[{"from": "fist", "name": "claw", "damageFrom": "bludgeoning", "damageTo": "slashing"}]`. |
| `convertStrike` | `{"name": "ghostly hand", "attack": 2, "traits": "agile, finesse, magical", "damageType": "void"}`: its best melee Strike becomes this. |
| `editAbilities` | `[{"match": "breath", "rename": "Void Breath", "addDamage": "4d6 void damage", "append": "text", "traits": "void"}]`: its abilities whose name contains `match` are changed. |
| `splitAreaDamage` | `"void"`: the damage in its aura and area abilities (the `aura` trait, or "10-foot emanation", cone, line, burst, cylinder or wall in the text) becomes half this type. The greater half keeps its own type: "9d6 electricity damage" becomes "5d6 electricity and 4d6 void damage", "7 fire damage" becomes "4 fire and 3 void damage", and persistent damage stays persistent. Every damage type is split except void and vitality; a single die ("1d6 fire") or a flat 1 stays as it is. In the form: Abilities, "Half area damage". |
| `innateSpells` | `[{"list": "Divine Innate", "spell": "levitate (at will)", "rank": "(level + 1) / 2", "dc": "high"}]`: spells added to a list of that name (made if missing). `"rank": "cantrip"` for a cantrip; `"dc": "own:moderate"` uses its own highest DC; `"attack": true` gives the list a spell attack. |
| `domainSpells` | `{"choices": ["domain1", "domain2"], "list": "Divine Domain", "advancedLevel": 10, "points": [{"max": 9, "change": 1}, {"change": 2}], "dc": "own:moderate"}`: the domain spells of the domains picked in those choices. |
| `recallKnowledge` | `{"difficulty": "incredibly hard", "skills": ["Society"], "when": "abilities:obscura"}`: its Recall Knowledge DC uses this difficulty instead of its rarity's, and these skills are added. |

**Ancestry traits.** "any ancestry" knows the ancestries on Archives of
Nethys (human, elf, dwarf, ..., and grippli for older creatures). Versatile
heritages (changeling, nephilim, ...) aren't ancestries, so they stay. Your
own ancestries count too: every trait an "any ancestry" replacement gives,
so a Stonekin replaces an Elf and the other way round, and every homebrew
trait with `"ancestry": true` (see [Traits](#traits)).

### Ability DCs

`"abilityDcs"` raises or lowers the DCs written in the creature's abilities
("DC 24 Fortitude"; "DC 5 flat check" is left alone). Only the abilities it
already has change, not the ones this adjustment adds, and not its spells
(those are `spellBonus`). Each entry has a `change` and, if wanted:

- `match`: only abilities with one of these words among their traits, or
  starting a word of their name (`"poison, spore"` fits a (poison) ability
  and Emit Spores).
- `when`: only when a choice is made (see [Conditions](#conditions)).

For each ability the first entry that fits is used, so put the entries with
`match` or `when` before one without. A sporeborn lowers its old abilities'
DCs by 2, but raises its poison and spore ones by 2 with Potent Poison:

```json
"abilityDcs": [
 {"change": 2, "match": "poison, spore", "when": "abilities:potent-poison"},
 {"change": -2}
]
```

In the editor's form (Ability DCs), each entry is one line: `-2`,
`+2 poison, spore when abilities:potent-poison`. Put `abilityDcs` in the
main `changes` with a `when`, not in a choice item's changes (those come
after the adjustment's own abilities, so they would change those too).

### Abilities

Each ability in `"abilities"`:

| Key | What it is |
|---|---|
| `key` | A short name, unique in this file (`"rock-hide"`). The editor makes one from the name. |
| `name` | The ability's name. |
| `type` | Where it goes: `"general"` (top of the statblock), `"defense"`, or `"offense"`. |
| `actions` | `"none"`, `"one"`, `"two"`, `"three"`, `"one to two"`, `"one to three"`, `"two to three"`, `"free"` or `"reaction"`. |
| `traits` | `"aura, fire"`. |
| `description` | Its text; see [Text placeholders](#text-placeholders). Bold labels like **Trigger**, **Effect**, **Frequency**, **Saving Throw** and **Critical Success** are made bold for you. A new line starts a new paragraph. |
| `when` | Only made when a choice is made; see [Conditions](#conditions). |

An ability the monster already has (same name) isn't added again.

### Strikes

Each Strike in `"strikes"`:

| Key | What it is |
|---|---|
| `key`, `name` | As for abilities. |
| `type` | `"Melee"` or `"Ranged"` (if left out: Ranged). |
| `from` | Where its numbers come from: `"best"` (copies its best Strike of that type), `"lowest"` (its weakest), `"agile"` (its agile Strike's damage, else three-quarters of its best), `"nonagile"` (its best non-agile Strike's), or `"none"` (the benchmarks below). |
| `fromType` | `"Melee"` or `"Ranged"`: the Strikes `from` copies, when not those of its own `type`. A ranged laser that "deals damage equal to the creature's lowest melee Strike" is `"type": "Ranged", "from": "lowest", "fromType": "Melee"`; it gets that Strike's attack and damage dice. |
| `attack` | Attack benchmark when it isn't copied: `"extreme"`, `"high"`, `"moderate"` (default), `"low"`, or `"best"` (its best melee attack). |
| `damage` | Damage benchmark when it isn't copied: `"extreme"`, `"high"`, `"moderate"` or `"low"` (default). |
| `traits` | `"agile, finesse"`. |
| `die` | The damage die it uses instead (`"d8"`): copied "2d4+9" becomes "2d8+9". |
| `damageType` | `"slashing"`. |
| `extra` | After the damage: `"plus Grab"`. |
| `damageText` | Damage written out instead, with [text placeholders](#text-placeholders): `"{=max(1, level / 3)}d8 void"`, `"{=strength + 2}d6 {opt:energy}"`. |
| `fallback` | With `"nonagile"`: when it has no non-agile Strike, its best Strike's damage times this (`1.3333`). |
| `reachPlus` | A reach this many feet longer than its size's. |
| `replace` | `true`: takes the place of a Strike of that name it already has. |
| `mergeExtra` | `true`: if it has a Strike of that name already, that one gets the `traits` and `extra` (a serpentfolk's own fangs get the venom). |
| `when` | See [Conditions](#conditions). |

A Strike the monster already has (same name) isn't added again, unless
`replace` or `mergeExtra` is set. A new melee Strike goes before its ranged
ones, as Paizo prints them.

### Choices

With `"choices"`, applying it opens an options dialog (set `"dialog":
"options"`). Each choice:

| Key | What it is |
|---|---|
| `key` | What conditions name (`"abilities"`). |
| `type` | `"pick"` (several of, as checkboxes), `"choice"` (one of, as a list), `"check"` (one checkbox) or `"text"` (typed text). |
| `label` | Its title in the dialog. |
| `note` | A grey line under it. |
| `items` | For pick and choice: `[{"key": "rock-hide", "label": "Rock Hide", "on": true}]`. `"on"`: ticked at first. An item can have `"tip"` (a tooltip), `"minLevel"` (offered only from that level, after the change) and `"changes"` (changes made only when it's picked, in the same format as the main `changes`). In the form's Items box, an item's size, growing, traits and melee or all Strike damage are written after a `\|` each: `large: Large frame \| size large \| melee plus 1d6 bludgeoning`, `larger: One size larger \| grow 1 reach 5`, `holy: Holy \| traits holy` (`size`, `grow`, `traits` and `strikeDamageAdd`); other changes go in the Advanced box. |
| `default` | For check (`true`/`false`), text or choice (an item's key). |
| `placeholder` | For text: grey example text in the box (the editor's Placeholder field; not the same as the [text placeholders](#text-placeholders) like `{level}`). |
| `minLevel` | For check: offered only from that level. |
| `when` | Offered only when another choice is made (the form's **Only when** field). |
| `itemsFrom` | `"domains"`: the items are every domain (built-in and homebrew), with "(none)" first and any `items` after them (the form's **Items from** list). |

A typed text choice can be used in texts as `{opt:key}`, and a prefix like
`"Were{opt:animal|lower}"` makes "Werewolf".

### Conditions

`"when"` on an ability, Strike, choice, typed entry or derived Speed makes it
depend on the options dialog (in the form: the **Only when** field, or
`when ...` at the end of a Speed, resistance, weakness or HP ability line):

| Condition | True when |
|---|---|
| `"abilities:rock-hide"` | The item `rock-hide` of the choice `abilities` is picked (or chosen). |
| `"armored"` | The checkbox choice `armored` is ticked. |
| `"!armored"` | It isn't. |
| `"armored&abilities:roll"` | Both. |

### Text placeholders

Ability texts (and traits, names and Strike damage) can hold these; they are
worked out for each monster:

<!-- The app's Help > Ability Text Placeholders window shows this table (the
first table under "### Text placeholders"; src/Widgets/HelpDialog.cpp). Add new
placeholders as rows here and keep it the first table in this section. -->

| Placeholder                                  | Becomes                                                                                                         |
| -------------------------------------------- | --------------------------------------------------------------------------------------------------------------- |
| `{Name}`, `{name}`                           | What the monster is called, with or without a capital ("The stonekin guard", or "Sziskazha" for a proper name). |
| `{level}`                                    | Its level after the change.                                                                                     |
| `{halfHp}`                                   | Half its Hit Points.                                                                                            |
| `{=level / 2}`                               | A number; see [Formulas](#formulas).                                                                            |
| `{steps\|1d6\|5=2d6\|15=3d6}`                | The text of the last step its level reaches.                                                                    |
| `{dc:standard}`                              | GM Core's DC for its level (`easy`, `hard`, `very hard`, ... also work).                                        |
| `{spelldc:high}`                             | The spell DC table at its level (`extreme`, `high`, `moderate`).                                                |
| `{spellattack:high}`, `{skill:high}`         | Those tables at its level ("+17").                                                                              |
| `{area:unlimited}`, `{area:limited}`         | The area damage table's dice at its level.                                                                      |
| `{statdc:will}`                              | 10 + its Will (any statistic).                                                                                  |
| `{abilitydc}`                                | The highest DC in its other abilities, else the high spell DC.                                                  |
| `{owndc:moderate}`                           | The highest DC it lists anywhere, else the spell DC table's.                                                    |
| `{strikeattack:best}`, `{strikeattack:claw}` | Its best melee Strike's attack, or its claw's.                                                                  |
| `{strikedice:claw}`                          | Its claw's damage dice ("1d8+9").                                                                               |
| `{opt:key}`                                  | A choice's text; `{opt:key\|lower}` in lower case, `{opt:key\|cap}` with a capital.                             |
| `{tradition}`                                | Its magic tradition (arcane, divine, occult or primal), from a `"tradition"` choice or its traits.              |

These also work in a monster's own text, typed in the form: its abilities
(name, traits and text), description, information, items, languages,
Speeds, the notes after its statistics and saves, its immunities,
resistances and weaknesses, its HP line (regeneration, Hardness, troop
thresholds and HP parts), its Strikes' names, damage and traits, and its
spells and rituals (and a hazard's Disable, Routine, Reset, routine traits
and Broken Threshold). Its name, traits, numbers and Recall Knowledge keep
what you typed. There they use the monster's level as the
statblock shows it, so `{level}` goes up with Elite. `{opt:...}` only works
in an adjustment. The form keeps what you typed, and so does the saved file;
the statblock and its exports show the numbers. A placeholder that can't be
worked out (a typo, parentheses that don't match, a statistic the monster
doesn't have) shows as typed, and a **Worth checking** line under the
ability's text says why.

The DC placeholders (`{dc:...}`, `{spelldc:...}`, `{statdc:...}`,
`{abilitydc}`, `{owndc:...}`) give a number only: write `DC {dc:standard}`,
as Paizo prints a DC. With Proficiency without Level on, every "DC 25" in the
statblock's text is lowered by its level once the placeholders are worked
out, but a number on its own isn't a DC and stays as it is; so does a flat
check's DC ("DC 5 flat check").

A lone `%` in a text is the monster's name, as on the website. For a percent
sign, type `\%` in the editor (in a JSON file that's written `"\\%"`, since
a backslash is doubled there).

### Formulas

Formulas (in `{=...}`, `"expr"` and `"rank"`) are whole-number arithmetic,
rounded down: `+ - * /`, parentheses, `min(a, b)` and `max(a, b)`. They can
use `level`, the monster's statistics by key (`hp`, `spelldc`, `will`, ...),
and `resmin` / `resmax` (the resistance table's ends for its level). A
statistic left empty uses its benchmark value, as `[hp]` does, even one the
statblock leaves out (an empty skill, the spell DC of a creature without
spells), so `athletics - 2` works on any creature. A value typed with words
after it uses its first number (`50 (head)` is 50).

#### Common Formulas

<!-- The app's Help > Ability Text Formulas window shows this list (the first
list under "#### Common Formulas"; src/Widgets/HelpDialog.cpp). Add new
formulas as "* " items here; a wrapped item continues on indented lines. -->

* `max(1, level / 2)` is half the level, rounded down, and at least 1.
* `max(1, (level + 1) / 2)` is half the level, rounded up, and at least 1.  Useful for scaling cantrip-like abilities and what cantrips and Focus Spells scale to.
* `spelldc - 2` is 2 below its spell DC; any statistic works the same way (`ac - 4`, `athletics - 2`), for anything "lower than its own".
* `hp / 10` is a tenth of its Hit Points (10%), rounded down, for abilities like Drink Blood; `hp / 3` is a third, and so on.
* `max(5, resmin)` is the resistance table's low end for its level, and at least 5; `resmax` is the high end.  Useful for resistances and weaknesses a template gives.
* `min(10, max(4, level / 2 + 1))` keeps a number between 4 and 10 (here a spell rank); `min(HIGH, max(LOW, ...))` around any formula does the same.
* `1 + max(0, level) / 8` counts starting at 1 and goes up every 8 levels (2 from 8th, 3 from 16th, 4 from 24th); change the 8 for another step.
* `max(1, (2 * level + 4) / 7)` counts starting at 1 and goes up at 5th, 9th, 12th, 16th, and 19th (and 23rd for monsters at that level).
* `1 + min(1, max(0, level - 3)) + min(1, max(0, level - 11)) + min(1, max(0, level - 18))` counts starting at 1 and goes up at 4th, 12th and 19th, the levels of striking, greater striking and major striking runes. Useful for weapon-like damage dice on PC-style creatures, and for abilities that scale "as a weapon would".
* `min(1, max(0, level - N + 1))` is 0 below level N and 1 from level N on. Add one for each level on a list to count any schedule, e.g. `1 +` steps at 4, 12 and 19 for the line above, as a general formula.

## Road maps

One file each, in `roadmaps/`. A road map sets the benchmarks a creature of
a role starts from (Creature or Hazard > Roadmap) and shows notes in the form while
it's applied.

```json
{
 "format": 1,
 "kind": "roadmap",
 "id": "custom-sage",
 "name": "Sage",
 "variant": "Wisdom",
 "list": "class",
 "rules": "High Wisdom; high Will; light spells.",
 "benchmarks": {
  "wisdom": ["high", "extreme"],
  "will": ["high"],
  "religion": ["high"]
 },
 "notes": {
  "spells": "Light spells up to {maxrank}."
 }
}
```

| Key | What it is |
|---|---|
| `format` | `1`. |
| `kind` | `"roadmap"`. Required. |
| `id` | As for adjustments. Required. |
| `name` | What the menu shows. Homebrew is marked "(homebrew)" once: on a submenu that holds only homebrew ("Legend of Zelda (homebrew)"), or on an entry among built-in ones whose name a built-in one also has ("Shadowbound (homebrew)"). Required. |
| `variant` | Optional: road maps with the same name and different variants share a submenu ("Fighter > Strength, Dexterity"). |
| `list` | `"base"` (Roadmap > Base) or `"class"` (Roadmap > Class). |
| `rules` | Shown in the status bar. |
| `order` | Its place in the menu. |
| `benchmarks` | For each statistic, the benchmark it sets, then any alternatives the rules allow (offered in the form's hint). |
| `notes` | Notes shown at the top of the form's sections while the road map is applied. `{maxrank}` becomes the highest spell rank for the monster's level, `{maxrank-1}` the one below. |

Statistics and their benchmarks:

| Statistic keys | Benchmarks |
|---|---|
| `perception`, `fortitude`, `reflex`, `will` | extreme, high, moderate, low, terrible |
| `strength`, `dexterity`, `constitution`, `intelligence`, `wisdom`, `charisma` | extreme, high, moderate, low, terrible, abysmal |
| `ac` | extreme, high, moderate, low |
| `hp` | high, moderate, low |
| `spelldc`, `spellattack` | extreme, high, moderate |
| skills (`acrobatics`, `arcana`, ... `thievery`) | extreme, high, moderate, low |

Perception, attributes, AC, saves and HP that a road map doesn't name go to
moderate; skills it doesn't name stay as they are.

Note sections: `perception`, `attributes`, `skills`, `defense`, `offense`,
`spells`, `specials`.


## Domains

Any number per file, in `domains/`. Homebrew domains are listed with the
built-in ones (alphabetically) wherever a domain is picked, as for the
Divine Warden template.

```json
{
 "format": 1,
 "domains": [
  {"name": "Storm", "spell": "thunderclap", "advanced": "eye of the storm"}
 ]
}
```

| Key | What it is |
|---|---|
| `name` | The domain's name. Required, unique among your homebrew domains. |
| `spell` | Its domain spell. Required. |
| `advanced` | Its advanced domain spell. Required. |
| `source` | For you. |

A monster remembers a homebrew domain as `homebrew:` and its name in lower
case (`homebrew:storm`), so renaming a domain a monster uses breaks the link.


## Traits

Any number per file, in `traits/`. A homebrew trait gives monsters with
that trait (in their Type or Traits) a note in the form, and adds skills to
identify them in their Recall Knowledge line. It can also add to a trait the
app already knows: your note shows beside the built-in one, and your skills
are added to the built-in ones.

```json
{
 "format": 1,
 "traits": {
  "stonekin": {
   "name": "Stonekin",
   "lines": ["**Senses** darkvision", "**Resistances** fire"],
   "recall": ["Society", "Stonekin Lore"],
   "ancestry": true
  }
 }
}
```

| Key | What it is |
|---|---|
| (the key) | The trait as typed in a monster's Traits, in lower case (`"stonekin"`). |
| `name` | How the note and the Recall Knowledge line write it; default: the trait with a capital letter. |
| `lines` | The note, one line each; `**bold**` for labels, as the built-in notes do. |
| `recall` | Skills that identify a creature with this trait. A trait with skills counts as a creature type, so a monster with it gets no "no creature type trait" warning. |
| `ancestry` | `true`: an ancestry, which an adjustment's "any ancestry" replaces. Not needed when an "any ancestry" adjustment gives the trait: that counts already. |
| `source` | For you. |
