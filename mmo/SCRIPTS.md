# Script coverage

<!-- origin: engine | SCRIPTS.md — the 800 field and 204 frontier names
     are ScriptCommand rows in include/data/scripts/scrcmd.h and
     frscrcmd.h; the 78/800 baseline is pc/tests/script-coverage.txt -->

A dialog system that has only ever run one of its primitives is a system
nobody has tested. This page is that number, read out of the trees it
describes. It was re-derived by `tests/script_cov_test.sh` until 2026-08-20,
when the doc-consistency suite was removed; the numbers below are dated rather
than gated.

**The engine's own VM runs the cutscenes.** From 2026-08-20 a session runs
the game's own field scripts — `platrevamp_local_field_scripts_enabled()`
answers yes with or without a server — because a cutscene is **1124**
files of bytecode this binary already carries and a dispatch table that
already runs them. The argument, and the three opcodes it cost, are the
"who runs a cutscene" row in [DIVERGENCE.md](DIVERGENCE.md);
`mods/platrevamp/src/platrevamp_script.c` is the seat-and-report that makes the
progression persist.

**What used to be on this page.** Sixty-three `ScriptContext` primitives
and a **1262**-file Kotlin corpus that called them — the server running a
cutscene for a client with no game code in it. That corpus was deleted on
2026-08-20, and with it the register of which primitives a seated Sinnoh
script had reached. It is in this repository's history if the numbers are
ever wanted; nothing in the build looks for it.

So the page is now the two halves that survive: what the region's own
bytecode **asks for**, and how much of the table that **answers it** has
been exercised.

## What the Sinnoh corpus asks for

Counted over the pokeplatinum tree's `res/field/scripts`: **868** distinct
mnemonics over **58126** lines in **1124** files.

The distribution is why a port was ever finite, and it is worth keeping
now for the opposite reason — it says how much of this the engine has to
get right for a scene to play at all. The top **30** mnemonics are
**76.2%** of every line, the top 60 **86.5%**, the top 100 **91.8%** and
the top 200 **96.5%**, while **307** mnemonics are used exactly once.

Each row below is a command that mattered to the port, with the number of
lines that use it and what runs it now. Read the third column as the
change: the rows that once said "refused, and why" are the ones the engine
simply does.

| command | uses | what runs it |
|---|---|---|
| `End` | **5716** | ends a script; the VM's own terminator |
| `Message` | **3964** | a box, printed by `FieldMessage` out of the map's own bank |
| `NPCMessage` | **656** | the one-line form: locks, faces, shows and waits |
| `GoTo` | **2687** | a jump inside the bytecode |
| `GoToIfEq` | **2965** | the conditional jump every branch is built from |
| `CallIfEq` | **1418** | a conditional subroutine call |
| `Call` | **718** | a subroutine call |
| `Return` | **2058** | its return |
| `ScriptEntry` | **2866** | not a command — the archive's own index rows |
| `SetVar` | **2558** | writes `VarsFlags`; the write is reported to the server (c2s 0xCB) |
| `SetFlag` | **836** | the same, one bit |
| `ClearFlag` | **382** | the same, cleared |
| `ApplyMovement` | **2215** | the engine's own movement queue, with its own `END_MOVEMENT` |
| `ShowYesNoMenu` | **351** | the engine's `Menu_MakeYesNoChoice` |
| `AddObject` | **121** | spawns a map object |
| `RemoveObject` | **309** | deletes one |
| `SetObjectEventPos` | **177** | repositions one |
| `BufferPlayerName` | **431** | fills a `{STRVAR_1}` slot off the save |
| `BufferRivalName` | **190** | the same slot with the rival's name |
| `PlaySE` | **840** | **plays**. It is the engine's mixer and the ROM's own sequence data |
| `FadeScreenIn` | **216** | **fades**. It is the engine's own screen |
| `FadeScreenOut` | **219** | the pair of it |
| `WaitTime` | **253** | **waits**. A frame counter is what the VM has |
| `AddFreeCamera` | **10** | **pans**. The camera object and `Camera_TrackTarget` are both here |
| `ApplyFreeCameraMovement` | **24** | the walk that pans it |
| `RestoreCamera` | **10** | puts the camera back on the player |
| `AddCameraOverrideObject` | **1** | Route 202's Poke Radar, spawned hidden |
| `RemoveCameraOverrideObject` | **1** | and deleted again |
| `StartTrainerBattle` | **97** | **still the server's** — the party is, so the fight is |
| `GetPlayerMapPos` | **144** | reads the avatar |
| `GetPlayerGender` | **88** | reads `TrainerInfo` |
| `GivePokemon` | **4** | **still the server's** — it mints the monster |
| `StartChooseStarterScene` | **1** | the starter picker, bank 360's own text |
| `SetHasPartner` | **9** | the follower the engine already walks |
| `GiveBadge` | **9** | **still the server's** — badges live in `TrainerInfo` |
| `GoToIfBadgeAcquired` | **35** | reads them back |
| `SetTrainerFlag` | **101** | a gym leader retiring his gym's trainers is most of these |
| `CheckWonBattle` | **100** | branches on the result |
| `FindPartySlotWithMove` | **13** | reads the party |
| `InitGlobalTextListMenu` | **13** | a list menu |
| `InitGlobalTextMenu` | **64** | the same, from the global bank |
| `InitLocalTextMenu` | **40** | the same, from the map's own bank |
| `ShowListMenu` | **16** | shows one |
| `ShowMenu` | **99** | shows one |
| `GetLocalDexSeenCount` | **4** | reads the dex |
| `CheckLocalDexCompleted` | **4** | the completion test |
| `SetNationalDexEnabled` | **1** | Rowan's upgrade |
| `GetNationalDexEnabled` | **33** | branches on it |
| `SetSpeciesSeen` | **2** | Dialga and Palkia at Spear Pillar |
| `GetTimeOfDay` | **12** | asks the console clock |
| `GetDayOfWeek` | **9** | Friday's Drifloon is the case |
| `CheckDistributionEvent` | **13** | Mystery Gift; no distributor, so the empty-save arm |
| `CountBadgesAcquired` | **6** | counts them |
| `GetLeagueVictories` | **4** | the Hall of Fame count |
| `CheckGameCompleted` | **8** | the completed flag |
| `CheckHasTwoAliveMons` | **4** | the double-battle door |
| `ClearGame` | **1** | the credits-less clear |
| `RegisterPoketchApp` | **5** | a Poketch gift |
| `CheckPoketchAppRegistered` | **43** | branches on one |
| `PlayHallOfFameHealingAnimation` | **1** | the pokeball heal flash |
| `CreateJournalEvent` | **49** | the journal page |

**Sound, screen fades, waits and the free camera are the point of the
switch.** Every one of those was refused on the old wire, with a reason:
a server that sent `PlaySE` would be describing a speaker it cannot hear,
`WaitTime` is a frame counter a server does not have, and a camera that
leaves the player is not something a movement packet can say. They are not
refused now, because nothing is being sent — the VM that runs them is in
the same process as the screen.

**Three rows still say "the server's", and they are the honest remainder.**
`StartTrainerBattle`, `GivePokemon` and `GiveBadge` mint or spend state the
server owns: the party, a monster's identity, the badge bits in
`TrainerInfo`. The VM calls them directly, so a predicate cannot stand in
front of them the way `platrevamp_local_trainer_battles_enabled` stands in
front of the sight check. Routing them is the next piece of the switch.

## How much of the table answering it has run

The engine reports this half itself. `pc/tests/pc_scrcov.py --short` reads
the committed suite baseline and the same two dispatch headers the game
builds `ScrCmdFunc[]` from, and prints **78** of **800** field commands and
**0** of **204** frontier commands. Those 800 sit in an **840**-slot table
(40 handlers are the placeholder `ScrCmd_Unused_NNN`); the frontier table
is **204** slots and none of them match that placeholder.

**78 of 800 is now a number that can move.** It was zero-by-design while
the VM was cut, and it is the measurement to grow: the suite baseline is
what a port run executed, and a played session now executes the same
commands. The gap between 78 and the top-200 rows above is the honest
statement of how much of Sinnoh has actually been driven.

## A scene is one write

A cartridge has no save button inside a cutscene, and the cost of that is
exactly one scene: turn the machine off halfway through and the last save is
from before it, so the scene plays again. A session has no save button either,
but for the opposite reason, and until 2026-09-15 that opposite was a trap. The
server is told what the VM writes every half second, so a session that ended
inside a scene left half of it as the record: the flag saying the scene had
played was already stored while the scene that sets it had not yet moved the
npc, opened the path or handed over the monster. A character that came back to
that could not make the scene happen again. It was over as far as the story was
concerned, and it had not happened. Force-closing the game and leaving by the
menu both did it.

The four record ops a scene writes are now held instead. From the frame a local
script starts (`platrevamp_allow_local_script`, `platrevamp_allow_on_frame_script`)
until the first frame the field is at rest again, `ScriptState` (0xCB),
`ScriptGrantPokemon` (0xCE), `BagDelta` (0xDD) and `MoneyDelta` (0xDE) go onto a
ledger in the client rather than onto the wire, and the whole of it leaves in
one burst at the end. A session that ends in between sends none of them, so the
cartridge's bargain is back: either the whole scene is the record, or none of it
is and the scene plays again.

**Where the player stands needed nothing, and that is why this works.** A scene
walks the avatar with `ApplyMovement`, which the step hook deliberately does not
report, and both position reports (`ScriptWarpArrived`, 0xCC) are gated on the
field being settled, which it never is inside a scene. Position already
committed at the end of a scene and nowhere else. The ledger only makes
everything else agree with it.

**What is deliberately not held.** A battle's outcome and the party sweep behind
it are already sent from a settled field alone
(`mods/platrevamp/src/platrevamp_encounter.c`), so a scene that fights carries its
fight the way it carries its tile. Chat, steps and keepalives are not records of
this character at all.

**An unintended disconnect is the case this is really for**, and it needs one
thing more, because the client does not stop playing the scene when the link
dies. The rejoin campaign comes back two seconds later with a seat from before
the scene, and applying that seat empties `VarsFlags`, including the map-local
flags and vars a running script keeps its own progress in. Emptying those under
a scene that is branching on them is its own way of wedging one.

So a scene that outlives its session is marked
(`scene_hold_orphan` in `mods/platrevamp/src/platrevamp_boot.c`) and three things
follow from the mark. The ledger stays open across the break, so the rest of the
scene is dropped too rather than reported against a record that never heard of
its first half. Both seats, the script one in
`mods/platrevamp/src/platrevamp_script.c` and the position one in `try_apply_seat`,
wait for the field to settle instead of landing mid-script. And when the scene
finally ends, its position and party errands are dropped with its writes, so
nothing left over speaks for a scene that did not happen. The player is then
re-seated where the server still has them, standing where the scene began.

**A rolled-back scene puts the player one step BEFORE its trigger**, not on it.
A step is reported the moment it begins, from the tile it is leaving, so by the
time the tile it lands on fires a coord event the server already holds that
tile. Roll back to there and the player comes round standing on the trigger,
and a coord event fires on the step onto a tile rather than on being there:
they walk off and the event never happens at all, which is skipping the story
instead of repeating it (owner, 2026-09-15). So the tile the last step left is
kept, and a scene the GROUND started puts the server back on it for as long as
it is held. A scene an npc or a sign started does not: pressing A again needs no
step back, and doing it anyway would shuffle the player a tile in front of
everyone else on the map every time they read a sign. The map is checked too,
because the last step may have been through a door, and a scene that starts on
arrival needs no step back since the arrival script runs again on load.

**The menu says so too.** The window greys Continue Offline and Exit while a
scene is on screen, off a `scene` bit on the hud page
(`include/hud_channel.h`), because leaving now is safe but silently costs the
player the scene they are watching. The window's own close, and Escape, are
untouched and always work, which is the escape hatch that keeps the greying from
ever being a trap.

Code: the ledger is `platrevamp_client_hold_records` in `src/client.c`; the scene
that opens and closes it is `scene_hold_arm` / `scene_hold_tick` in
`mods/platrevamp/src/platrevamp_boot.c`.

## The anchors

Every bolded number above came out of the two trees this page names — the
decomp for the first half, the engine checkout for the second — and each is a
`grep` and a `wc` away from being re-derived. `tools/script_cov.py` used to do
it on every `make test` and was removed with the rest of the doc-consistency
suite on 2026-08-20. Date any number you re-derive.
