# Monster Builder for Pathfinder 2e (pf2monster)

A native Qt6 / C++20 desktop version of https://monster.pf2.tools/, a
Pathfinder 2e creature builder. **Read `PF2eMonsterBuilderPlan.txt`
first**: its STATUS board says what's done and open, then the rules by
topic; the dated history is in `tools/PlanHistory.txt`.
`PF2MonsterBuilderWebsite.png` is a screenshot of the website being copied.
Reference files for Claude live in `.claude/references/` (e.g. `GLOSSARY.md`, the project's domain terms; it stands in for a root `GLOSSARY.md`): read what's relevant there.

Names: application "Monster Builder for Pathfinder 2e", binary/CMake target
`pf2monster`, repository `PF2MonsterBuilder`, this folder
`PF2eMonsterBuilderNative`. Nothing may imply it's official or from Paizo or
pf2.tools. English only. GPL-3.0-or-later, author handle "Vorthas"; every
source file starts with:

    // SPDX-License-Identifier: GPL-3.0-or-later
    // Copyright (C) 2026 Vorthas

## PF2e apps (pf2monster, pf2scribe)
- C++/Qt. A new statblock field must be wired through model, editor, render, save/load and export. After changes, run the checks under "Testing approach".
- Statblock text follows Paizo style: inline ability labels after HP are lowercase (e.g., 'hardness 10', 'regeneration 15').
- When a user preference conflicts with AoN wording (e.g., Recall Knowledge, flat-check phrasing), ask rather than defaulting to AoN.
- For larger features, write a phased plan first. After implementing, update the plan and history docs.
- Test theming and appearance changes in the real environment (with QT_STYLE_OVERRIDE set), not only offscreen.
- Help > Ability Text Placeholders / Ability Text Formulas (HelpDialog) show the placeholder table under "### Text placeholders" and the list under "#### Common Formulas" in docs/CustomData.md, built in at compile time. Any new text placeholder or formula option goes into that table or list (same format), so the dialogs show it; if one changes what the dialogs' lead-in sentences say (in HelpDialog::markdownFor), update those too.

## The sister project: pf2scribe

`../PF2eScribeNative/` (added to sessions with `--add-dir`) is pf2scribe,
"Scribe for Pathfinder 2e": a native Qt6/C++20 version of scribe.pf2.tools by
the same user. Its `src/Rendering/` renders Paizo-style pages from Scribe
markdown. The core idea here: turn a monster into a pf2scribe `item( ... )`
block and render it with that code, which gives the preview, PNG/PDF export
and the Scribe markdown export from one path. Plan section 4 lists what to
copy. Code is COPIED into this project (decided); the two projects stay
separate, each easy to build and use on its own (no shared library; the
user, 2026-10-26). Read pf2scribe's code for reference freely; change
pf2scribe only if the user asks.

## How the user works

- One feature at a time, each tested before the next. When given a task,
  they often want it planned first and clarifying questions asked before any
  code ("read through and ask me for clarification").
- They keep a Todo list in `tools/Todo.txt`; they rewrite it between
  rounds, so re-read it each session. Notes for Claude go in
  `tools/` (e.g. a measurement log), not in temporary folders.
- The user writes README.md themselves: suggest lines, don't edit it.
- Keep the app lightweight: a little extra memory for responsiveness is
  fine, gigabytes (Electron-style) are not. Quote measured numbers when
  proposing trade-offs.
- Match the website closely ("very similar, not 100%"), but the user wants
  some deliberate improvements over it, e.g. statblocks on a white
  background, creatures up to level 25, adjustments that stack.
- Never push to GitHub (or anywhere) without the user saying so.
- No surprise deletions: avoid `rm` on anything of theirs; write test output
  to fresh folders instead.
- Tests must never touch the user's real settings: run test harnesses with
  `XDG_CONFIG_HOME` pointing at a scratch folder and an organization name
  like "PF2eMonsterBuilderTest".
- Don't add, remove or rearrange menus or options beyond what was asked.
- Rules content:
  - Adjustments and templates: read each one's rules on Archives of Nethys,
    ORC-licensed content only. Check the entry's source book; leave out OGL
    entries (Book of the Dead, pre-remaster Bestiary templates; "negative" /
    "positive" damage gives them away) until Paizo remasters them. Add each
    new book's ORC attribution to resources/credits.html.
  - Class road maps: the user's `Class Roadmaps.txt` is the source; when
    they edit it, sync the matching resources/roadmaps JSON.

## Rules data and licensing

- Benchmark tables come from GM Core "Building Creatures" on Archives of
  Nethys (Paizo's official rules site, ORC license):
  https://2e.aonprd.com/Rules.aspx?ID=2874 . The tables stop at level 24;
  level 25 is extrapolated (plan section 2 has calibration data from four
  level-25 creatures). Re-read numbers from the page itself when typing
  tables in.
- Nothing from pf2.tools' own files (data.js, CSS, ...): it has no published
  license, so it is all rights reserved. Reading it to understand features
  or the website's JSON format (for import/export compatibility) is fine;
  copying it is not.
- Fonts: the same as pf2scribe (see its `fonts/README.txt`). Commercial
  fonts (Sabon, FF Good Pro, Gin, Taroca, Sofachrome, Pathfinder-Icons) never
  go in the repository; free fonts go in `fonts/free/` with one OFL license
  file per family. pf2scribe's CMake option `SCRIBE_EMBED_ALL_FONTS` (off by
  default: only fonts/free embedded) is the pattern to copy.
- Credit Paizo's ORC notice for GM Core content in the app/README.

## Technical lessons from pf2scribe (they apply to the copied code)

- Qt font engines and FreeType are per thread. Layouts built on a worker
  thread keep that thread's font engines when painted on the GUI thread. So:
  one long-lived build thread (QThreadPool max 1, expiry -1), never let it
  exit while layouts exist, and take `textEngineMutex()` (a fair lock in
  PageLayout) around anything that reads or paints a background-built
  layout. PDF export builds on the GUI thread. Breaking this caused
  segfaults in FreeType.
- Qt lays out a QTextDocument lazily (about the first 1000 characters, the
  rest on a timer that never runs here). Any edit after setTextWidth, or any
  geometry read, needs `doc.documentLayout()->frameBoundingRect(rootFrame)`
  first, or the end of long text silently disappears. Moving pf2scribe's
  tab-stop edit before that call was tried and changed the output (213
  pages became 209): leave Theme::finishLayout's order alone.
- Font files with bad metadata: FF Good Pro's files all claim regular weight
  and its italics lack the italic flag, so Qt slants them twice.
  `hideBrokenInstalledFonts()` (before QApplication) and `fixStyleMetadata()`
  in Fonts.cpp repair this; keep them.
- Images: pf2scribe's ImageCache decodes and tints each file once, shared by
  every layout, decodes in parallel and trims idle images to 128 MB.
- ThreadSanitizer reports hand-offs through Qt's own thread pool and mutexes
  as races (Qt isn't built with TSan); judge reports in our code only, and
  prefer std::mutex in new code so TSan can see it.

## Testing approach (worked well in pf2scribe)

- Checks: `ctest --test-dir build` (Qt Test, `tests/ModelTests`; build/ has
  `-DPF2MONSTER_BUILD_TESTS=ON`, and `tools/buildHook.sh` runs ctest after
  each C++ edit, `tools/preCommit.sh` before each commit). Before/after
  output: `tools/harness/statblockdump/run.sh <scratch> <label>` before and
  after a change, then `diff -r`; templates:
  `tools/harness/rimebound/run.sh <scratch>`, diffed against
  `tools/baselines/`. New one-off harnesses: offscreen
  (`QT_QPA_PLATFORM=offscreen`), in the scratch folder.
- Before/after render checks: hash every page image and compare; for text
  changes also check all the text is present (pdftotext), since a pixel
  baseline can share a bug.
- Run renders from the project root so `./fonts` loads.
- Measure performance with real data (build time, time until shown, VmRSS /
  VmHWM from /proc/self/status) and log results with dates.
