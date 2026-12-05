---
name: statfield
description: Add a new statblock field end to end
---
Add the field described in $ARGUMENTS to the monster statblock:
1. Model struct + defaults
2. Editor widget
3. Render (Paizo style, lowercase inline labels)
4. Save/load JSON + export
5. Build, run `ctest --test-dir build` and `tools/harness/statblockdump/run.sh` (before/after diff), report what needs manual testing in the app.
