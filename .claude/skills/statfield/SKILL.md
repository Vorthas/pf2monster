---
name: statfield
description: Add a new statblock field end to end
---
Add the field described in $ARGUMENTS to the monster statblock:
1. Model struct + defaults
2. Editor widget
3. Render (Paizo style, lowercase inline labels)
4. Save/load JSON + export
5. A text field the statblock shows goes in `eachTextField` (src/Model/StatblockText.cpp): that one list gives it text placeholders, references and Proficiency without Level's lowered DCs, and tests/ModelTests/StatblockContentTests reports it in expected/typed-dcs.txt (rewrite with PF2MONSTER_WRITE_EXPECTED=1, check the diff).
6. Build with `tools/check.sh`, run `tools/harness/statblockdump/run.sh` (before/after diff), report what needs manual testing in the app.
