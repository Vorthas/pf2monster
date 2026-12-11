# Monster Builder for Pathfinder 2e

A desktop builder for Pathfinder 2e creatures and hazards: the user fills in a
form, and the app shows and exports the result as a Paizo-style statblock.
Named for its main use, **Monsters**; **NPCs** are built the same way and
**Hazards** in a very similar way.

## Language

### Creatures, hazards and statblocks

**Creature**:
Anything with a creature statblock, from level -1 to 25: every **Monster** and every **NPC**. With **Hazard**, one of the two things the app builds.
_Avoid_: monster (for creatures in general)

**Monster**:
A **Creature** that isn't an **NPC**: a beast, dragon, undead and so on. The app treats it like any other **Creature**.
_Avoid_: creature (when monsters specifically are meant)

**NPC**:
A **Creature** that is a person (a guard, a barrister), usually built from an ancestry and class rather than as a **Monster**. The app treats it like any other **Creature**.

**Hazard**:
A trap, haunt or environmental danger rather than a **Creature**, with its own Disable, Routine and Reset text.

**Creature or hazard**:
The phrase for "a **Creature** or a **Hazard**": one file in a **Collection**, and what the editor, list and Find work on. There is no single word for the two.
_Avoid_: monster, entry, statblock (for the thing being edited)

**Open document**:
The **Creature or hazard** being edited, with its file, the file as last saved (to tell whether it changed) and its undo history; each file keeps its own history while the app runs. In the code, monster::Document.
_Avoid_: monster (for the thing being edited)

**Statblock**:
The rendered, Paizo-style presentation of a **Creature or hazard** after its **Adjustments** and **Templates** apply. What the preview shows and what exports contain.
_Avoid_: preview (the pane that shows it)

**Base creature**:
A **Creature or hazard** as the user typed it, before any **Adjustment** or **Template** applies. The form always shows it; only the **Statblock** shows the changes.

**Level**:
A **Creature**'s or **Hazard**'s level, -1 to 25. Level 25 is not in GM Core; its numbers are extrapolated.

**Non-combat level**:
A second **Level** for an **NPC** whose listed statistics (usually skills) are built for that level instead of its own; not shown in the **Statblock**.

**HP part**:
A separately tracked pool of Hit Points with its own name, such as a hydra's heads beside its body.

**Troop**:
A **Creature** with the troop trait, whose Hit Points drop through **Thresholds**.

**Thresholds**:
A **Troop**'s HP values, each with the number of segments it has from there down ("66 (3 segments), 33 (2 segments)").

### Building blocks

**Benchmark**:
A named rung on GM Core's Building Creatures tables (extreme, high, moderate, low, terrible, abysmal) that gives a statistic its value for the **Level**.
_Avoid_: tier, rank

**Attribute modifier**:
Paizo's number for each of the six attributes (Strength, Dexterity, Constitution, Intelligence, Wisdom, Charisma).
_Avoid_: ability score, modifier (alone)

**Road map**:
A starting set of **Benchmarks** for a kind of **Creature** (brute, soldier, a class), with notes shown in the form while it's applied.
_Avoid_: roadmap (Paizo writes two words), template

**Domain**:
A deity's domain with a domain spell and an advanced domain spell, picked where a **Template** asks for one (such as Divine Warden).

**Trait note**:
A note shown in the form for **Creatures or hazards** with a given trait, plus the skills that identify them for **Recall Knowledge**.

**Recall Knowledge**:
The DCs and skills that identify a **Creature**, which the app can add to the **Statblock** in one of three places.

**Proficiency without Level**:
GM Core's variant rule that takes the **Level** out of the numbers; the app can render a **Statblock** that way.

**DC**:
A difficulty class, always written "DC 25" in a **Statblock**'s text. A number on its own is never counted as a DC, so write a DC **Text placeholder** as `DC {dc:standard}`. A flat check's DC ("DC 5 flat check") has no proficiency, so **Proficiency without Level** leaves it alone.
_Avoid_: difficulty (alone), a bare number for a DC

### Adjustments and templates

**Adjustment**:
A change applied to a **Creature or hazard** that leaves it the same thing: Elite, Weak, an ancestry.
_Avoid_: modifier (that's Paizo's word for an **Attribute modifier**)

**Template**:
A change applied to a **Creature or hazard** that remakes it as something else: a vampire, a ghost, a lich. Works exactly like an **Adjustment**; only its menu differs.
_Avoid_: modifier, road map

**Adjustment or template**:
The phrase for "an **Adjustment** or a **Template**" when it could be either; there is no single word for the two.
_Avoid_: modifier

**Mythic**:
The built-in **Adjustment** that makes a **Creature** mythic, with its own customization dialog.

**Change**:
One thing an **Adjustment or template** alters: HP, a resistance, a language, size, and so on.

**Change line**:
One line of text in the **Adjustment or template** editor that stands for a **Change**, such as `fire 10 when burnable`. It reads back to exactly the same **Change**.

**Steps**:
A value that depends on the **Level** before the **Change**: a list of level ranges, the first matching one wins.

**Choice**:
A question an **Adjustment or template** asks in its **Options dialog** when it is applied: pick several, choose one, a checkbox, or typed text.

**Options dialog**:
The dialog that opens when an **Adjustment or template** with **Choices** is applied.

**Condition**:
A rule that makes an ability, Strike, **Choice** or **Change** apply only when certain **Choices** are made ("Only when" in the form).

**Stacking**:
Applying more than one **Adjustment or template**, repeats included, in a user-chosen order.

### Text in abilities

**Text placeholder**:
A `{...}` marker in ability or other text that becomes a number or words worked out for each **Creature or hazard** (`{level}`, `{dc:standard}`, `{opt:animal}`).
_Avoid_: placeholder (alone; a **Choice**'s grey example text is also called that), variable, token

**Formula**:
Whole-number arithmetic, rounded down, inside `{=...}` and in numeric **Changes**, using the **Level** and statistics.
_Avoid_: expression

**Reference**:
A `[ac]`-style marker, or a lone `%` for the name, that the **Statblock** replaces with the **Creature or hazard**'s own value, as on the website.
_Avoid_: placeholder

**Spoken name**:
How ability text names the **Creature or hazard** (`{name}`, `{Name}`): its name with the prefixes of its **Adjustments and templates** (some leave theirs out), in lower case with "the" for a common name ("the elite ogre boss"), as is for a proper name ("Sziskazha"). **Mythic**'s "Called" replaces it in **Mythic**'s own abilities.
_Avoid_: call-it name, callIt

### Homebrew

**Homebrew**:
**Adjustments**, **Templates**, **Road maps**, **Domains** and **Trait notes** the user makes, loaded beside the **Built-in** ones.
_Avoid_: custom data, mod

**Built-in**:
**Adjustments**, **Templates**, **Road maps**, **Domains** and **Trait notes** that ship with the app and never change.

**Homebrew folder**:
A folder the app reads **Homebrew** from, which can be switched off without being removed. The **Homebrew data folder** is always first.

**Homebrew data folder**:
The user's default **Homebrew folder**, where new **Homebrew** is saved unless another folder is picked.

**Catalogue**:
Every **Adjustment or template** and **Domain** the app knows at the moment: the **Built-in** ones and the **Homebrew** ones loaded from the switched-on **Homebrew folders**. Reloading **Homebrew** makes a new one.

**Problem**:
Something wrong in **Homebrew** or in a **Creature or hazard**'s text, either **To fix before saving** (blocks saving) or **Worth checking** (saves, but may not do what was meant).

### Collections and tags

**Collection**:
The folder of **Creature or hazard** files the app has open, browsed through the Collection menu, Find, and the list panel.
_Avoid_: bestiary, library

**Collection folder**:
A subfolder in a **Collection** used to sort its files (Elemental > Fire); shown as a group in menus and trees.

**Favorite folder**:
A folder the user added to the sidebar of the app's Open, Open Folder, Save As, and Import dialogs, to get back to it quickly (often a **Collection**). Listed below Computer and Home, which are always there.
_Avoid_: bookmark, shortcut (Qt's word for any sidebar entry)

**Tag**:
A free-form label the user gives a **Creature or hazard** to find it later; not a Pathfinder trait.
_Avoid_: trait (a Pathfinder rules term), label

**Namespaced tag**:
A **Tag** written with colons ("environment:cave"), shown as a tree of namespaces.

**Excluded tag**:
A **Tag** the filter rules out: only files without it match. Typed with `!`, `~` or `-` in front.
_Avoid_: negated tag, NOT tag

### Export

**Scribe markdown**:
The text format of the sister app pf2scribe (and scribe.pf2.tools) that a **Statblock** exports to, and that the app renders from.
