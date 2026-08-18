# Script coverage

<!-- origin: engine | SCRIPTS.md — the 800 field and 204 frontier names
     are ScriptCommand rows in include/data/scripts/scrcmd.h and
     frscrcmd.h; the 78/800 baseline is pc/tests/script-coverage.txt -->

A dialog system that has only ever run one of its primitives is a system
nobody has tested. This page is that number, re-derived by
`tests/script_cov_test.sh` from the trees it describes.

The engine already reports the other half. `pc/tests/pc_scrcov.py --short`
reads the committed suite baseline and the same two dispatch headers the
game builds `ScrCmdFunc[]` from, and prints **78** of **800** field
commands and **0** of **204** frontier commands. Those 800 sit in an
**840**-slot table (40 handlers are the placeholder `ScrCmd_Unused_NNN`);
the frontier table is 204 slots and none of them match that placeholder.
The bytecode they would run is **1124** `res/field/scripts/*.s` files.

That VM is cut on a session. The server runs the cutscene. A fused boot's
engine coverage is therefore zero by design, and the number that can
still move is the server half: the public methods on `ScriptContext`,
which of those the generated corpus calls, and which a seated Sinnoh
script calls.

## How this was measured

* **The 30 primitives** are `ScriptContext`'s public `fun` rows, in
  source order. `internal` / `private` methods and the `val` accessors
  (`facingDirection`, `isFemale`) are not a command a script dispatches.
* **generated** is a `ctx.NAME(` call anywhere under
  `server.game/.../script/generated/`, except `GeneratedScripts.kt`
  (the registry). **668** files, **3714** `object … : Script` rows.
* **seated** is the same call in `generated/sinnoh/`. That directory
  holds the Twinleaf bedroom Wii and TV: **2** scripts, both `sign`.
* **The 78 / 0** are the engine suite's own baseline, names not opcode
  numbers, so an upstream insertion is not a hundred regressions. The
  survey reads those files the same way `pc_scrcov.py` does.

Hoenn's generated corpus calls **26** of the 30, Kanto **24**, Sinnoh
**1**. Two primitives have no caller anywhere: `trainerBattle` and
`setDynamicWarp`.

## The number

**1** of **30** primitives is seated on Sinnoh (`sign`). **28** of **30**
have a caller in the generated corpus.

| primitive | generated | seated |
|---|---|---|
| sign | yes | yes |
| say | yes | — |
| sayNpc | yes | — |
| sayNpcWithSpeciesName | yes | — |
| chooseHoennStarter | yes | — |
| askYesNo | yes | — |
| askYesNoNpc | yes | — |
| isFlagSet | yes | — |
| setFlag | yes | — |
| clearFlag | yes | — |
| getVar | yes | — |
| setVar | yes | — |
| givePokemon | yes | — |
| healParty | yes | — |
| giveItem | yes | — |
| takeItem | yes | — |
| pokemart | yes | — |
| battle | yes | — |
| trainerBattle | — | — |
| moveNpc | yes | — |
| moveNpcs | yes | — |
| moveSelfAndNpcs | yes | — |
| moveSelf | yes | — |
| showNpc | yes | — |
| showNpcAt | yes | — |
| repositionNpc | yes | — |
| repositionSelf | yes | — |
| removeNpc | yes | — |
| setDynamicWarp | — | — |
| warp | yes | — |

A later Sinnoh script that calls `say` or `giveItem` fails the check
until the seated count and this table move. A new public method on
`ScriptContext` does the same until it has a row. The engine 78/800
moves when that checkout's baseline or dispatch table does.
