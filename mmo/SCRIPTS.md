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

* **The 60 primitives** are `ScriptContext`'s public `fun` rows, in
  source order. `internal` / `private` methods and the `val` accessors
  (`facingDirection`, `isFemale`, `playerX`, `playerY`, `isSurfing`,
  `strengthActive`) are not a command a script dispatches — `playerX`
  and `playerY` are the decomp's `GetPlayerMapPos`, which a scene reads
  rather than dispatches.
* **generated** is a `ctx.NAME(` call anywhere under
  `server.game/.../script/generated/`, except `GeneratedScripts.kt`
  (the registry). **1262** files, **6075** `object … : Script` rows.
* **seated** is the same call in `generated/sinnoh/`. That directory now
  holds the bootstrapped Sinnoh corpus: **2369** keyed scripts — the six
  over 2,363 are the field moves, three obstacle objects and three tiles,
  which are keyed by the shared id the DS offset table gives them rather
  than by a map.
* **The 78 / 0** are the engine suite's own baseline, names not opcode
  numbers, so an upstream insertion is not a hundred regressions. The
  survey reads those files the same way `pc_scrcov.py` does.

Hoenn's generated corpus calls **26** of the 60, Kanto **24**, Sinnoh
**55**. Two primitives have no caller anywhere: `hasTwoAliveMons` and
`setDynamicWarp`.

## The number

**55** of **60** primitives are seated on Sinnoh — `sign`, `say`,
`sayNpc`, `chooseSinnohStarter`, `askYesNo`, `askYesNoNpc`, `askList`,
`partyKnowsMove`, `hasBadge`, `giveBadge`, `countBadgesAcquired`,
`isGameCompleted`, `leagueVictories`, `clearGame`, `localDexSeenCount`,
`isLocalDexCompleted`, `isNationalDexEnabled`, `setNationalDexEnabled`,
`setSpeciesSeen`, `timeOfDay`, `dayOfWeek`, `isPoketchAppRegistered`,
`registerPoketchApp`, `isFlagSet`, `setFlag`,
`clearFlag`, `getVar`, `setVar`, `givePokemon`, `giveEgg`, `healParty`,
`giveItem`, `takeItem`, `hasItem`, `partyCount`, `pokemart`, `battle`,
`trainerBattle`, `moveNpc`, `moveNpcs`, `moveSelfAndNpcs`, `moveSelf`,
`showNpc`, `showNpcAt`, `repositionNpc`, `setHasPartner`,
`clearHasPartner`, `removeNpc`,
`removeNpcTalkedTo`, `useSurf`, `useWaterfall`, `useRockClimb`,
`useStrength`, `setPartyGiratinaForm` and
`warp` — by the ported mainline, which now runs from the rival in the
bedroom through the Distortion World to the Hall of Fame, by the eight gyms,
by the three field moves that clear an obstacle and by the three that are
a tile rather than an object, by the five scenes that pick from a
list, by the counters a story branches on (Rowan's national dex,
Solaceon's seen-count, Friday's Drifloon, the Hall of Fame's visit
count), by `clearGame` itself, and by the Poketch gifts a new device,
the company president and Route 207 make. **58** of **60** have a caller in the generated corpus.

`hasItem`, `partyCount` and `giveEgg` are new here: they are the decomp's
`CheckItem`, `GetPartyCount` and `GiveEgg`, which the Looker's Pal Pad
question, the counterpart's first line in Jubilife and Cynthia's Togepi
respectively ask for, and none of them had a primitive before.

| primitive | generated | seated |
|---|---|---|
| sign | yes | yes |
| say | yes | yes |
| sayNpc | yes | yes |
| sayNpcWithSpeciesName | yes | — |
| chooseHoennStarter | yes | — |
| chooseSinnohStarter | yes | yes |
| askYesNo | yes | yes |
| askYesNoNpc | yes | yes |
| askList | yes | yes |
| partyKnowsMove | yes | yes |
| hasBadge | yes | yes |
| giveBadge | yes | yes |
| countBadgesAcquired | yes | yes |
| isGameCompleted | yes | yes |
| leagueVictories | yes | yes |
| clearGame | yes | yes |
| localDexSeenCount | yes | yes |
| isLocalDexCompleted | yes | yes |
| isNationalDexEnabled | yes | yes |
| setNationalDexEnabled | yes | yes |
| setSpeciesSeen | yes | yes |
| timeOfDay | yes | yes |
| dayOfWeek | yes | yes |
| isPoketchAppRegistered | yes | yes |
| registerPoketchApp | yes | yes |
| isFlagSet | yes | yes |
| setFlag | yes | yes |
| clearFlag | yes | yes |
| getVar | yes | yes |
| setVar | yes | yes |
| givePokemon | yes | yes |
| giveEgg | yes | yes |
| healParty | yes | yes |
| giveItem | yes | yes |
| takeItem | yes | yes |
| hasItem | yes | yes |
| partyCount | yes | yes |
| hasTwoAliveMons | — | — |
| pokemart | yes | yes |
| battle | yes | yes |
| trainerBattle | yes | yes |
| moveNpc | yes | yes |
| moveNpcs | yes | yes |
| moveSelfAndNpcs | yes | yes |
| moveSelf | yes | yes |
| showNpc | yes | yes |
| showNpcAt | yes | yes |
| repositionNpc | yes | yes |
| repositionSelf | yes | — |
| setHasPartner | yes | yes |
| clearHasPartner | yes | yes |
| removeNpc | yes | yes |
| removeNpcTalkedTo | yes | yes |
| useSurf | yes | yes |
| useWaterfall | yes | yes |
| useRockClimb | yes | yes |
| useStrength | yes | yes |
| setPartyGiratinaForm | yes | yes |
| setDynamicWarp | — | — |
| warp | yes | yes |

A later Sinnoh script that calls `say` or `giveItem` fails the check
until the seated count and this table move. A new public method on
`ScriptContext` does the same until it has a row. The engine 78/800
moves when that checkout's baseline or dispatch table does.

## The command set the Sinnoh corpus asks for

The table above is what this server can do. This one is what the region's own
bytecode asks it to do, counted over `decomp/pokeplatinum/res/field/scripts`:
**868** distinct mnemonics over **58126** lines in **1124** files. The
distribution is the reason a port is finite — the top **30** mnemonics are
**76.2%** of every line, the top 60 **86.5%**, the top 100 **91.8%** and the
top 200 **96.5%**, while **307** mnemonics are used exactly once and can be
read as they are met.

`ScriptContext` has **58** primitives. Each row below is one of the commands
that matter, with the number of lines that use it and what it becomes here.

### Already a primitive

| command | uses | becomes |
|---|---|---|
| `Message` | **3964** | `say` / `sign`, with `CloseMessage` and `WaitButton` folded into the wait |
| `NPCMessage` | **656** | `sayNpc` — the one-line form: it locks, faces, shows and waits where `Message` spells those out |
| `SetVar` | **2558** | `setVar` |
| `SetFlag` | **836** | `setFlag` |
| `ClearFlag` | **382** | `clearFlag` |
| `ApplyMovement` | **2215** | `moveNpc` / `moveSelf` / `moveNpcs`; the `Walk*` words are that command's data, not commands of their own |
| `ShowYesNoMenu` | **351** | `askYesNo` / `askYesNoNpc` |
| `InitGlobalTextListMenu` | **13** | `askList`. The reply is c2s 0x21, 0-based, on dialog action 0x31 |
| `InitGlobalTextMenu` | **64** | `askList` |
| `InitLocalTextMenu` | **40** | `askList`. The rows come from the map's own bank rather than `menu_entries` |
| `ShowListMenu` | **16** | folded into `askList`; the wait is the reply |
| `ShowMenu` | **99** | folded into `askList` |
| `RemoveObject` | **309** | `removeNpc` |
| `SetObjectEventPos` | **177** | `repositionNpc` / `repositionSelf` |
| `AddObject` | **121** | `showNpc` / `showNpcAt` |
| `StartTrainerBattle` | **97** | `trainerBattle`. Its first caller is the rival on Route 201, whose `StartFirstBattle` differs only in the scene the client opens with; the Platinum table behind it is **927** trainers, one JSON file each |
| `GetPlayerMapPos` | **144** | `playerX` / `playerY`. A scene that spans a wide coordinate trigger branches on the column the player walked in on; the decomp writes the scene out once per column and a port reads the column instead |
| `GetPlayerGender` | **88** | `isFemale` |
| `CheckWonBattle` | **100** | the `BattleResult` a battle primitive already returns, so it is a branch rather than a command |
| `SetTrainerFlag` | **101** | `setFlag` on that trainer's own `FLAG_DEFEATED_TRAINER_*`, which the trainer table carries — a gym leader retiring his gym's trainers is what most of these are |
| `GoToIfBadgeAcquired` | **35** | `hasBadge` |
| `FindPartySlotWithMove` | **13** | `partyKnowsMove`, which answers a boolean rather than the slot: the only other use of that slot is buffering the monster's nickname into the line, and a buffered name has nowhere to go on this wire |
| `GiveBadge` | **9** | `giveBadge`. A badge is one story flag, `region/BADGE_ID_NAME`, because the store that already persists is the one a script can already read; `LocalPlayerStatePacket` has always had the wire list and it is filled from that store |
| `CountBadgesAcquired` | **6** | `countBadgesAcquired`. The count over those same eight flags, not a second store |
| `CheckGameCompleted` | **8** | `isGameCompleted`. `region/FLAG_GAME_COMPLETED`, the decomp's `FLAG_GAME_COMPLETED` |
| `GetLeagueVictories` | **4** | `leagueVictories`. A story var, `region/LEAGUE_VICTORIES`; the cartridge keeps them on the Hall of Fame save |
| `ClearGame` | **1** | `clearGame`. Sets the completed flag, increments the victory count, opens the communication club, heals. No cutscene, no credits, no reboot |
| `RegisterPoketchApp` | **5** | `registerPoketchApp`. A roster id (0–5) is already on the device; any other id is one story flag, `region/POKETCH_APP_NAME` |
| `CheckPoketchAppRegistered` | **43** | `isPoketchAppRegistered`. The six roster ids are true with no flag; a stock extra is the flag `RegisterPoketchApp` wrote |
| `CheckHasTwoAliveMons` | **4** | `hasTwoAliveMons`. Two non-egg party members with HP > 0. The double-battle door (`scripts_battles.s`, Spear Pillar, daily doubles), not the League's five rooms |
| `GetLocalDexSeenCount` | **4** | `localDexSeenCount`. Seen species whose Sinnoh dex number is not 0; the listing is `sinnoh_pokedex.json` minus Arceus at index 0, **210** species |
| `CheckLocalDexCompleted` | **4** | `isLocalDexCompleted`. A seen count at 210, not a caught count |
| `GetNationalDexEnabled` | **33** | `isNationalDexEnabled` |
| `SetNationalDexEnabled` | **1** | `setNationalDexEnabled`. One story flag, `region/NATIONAL_DEX_OBTAINED` |
| `SetSpeciesSeen` | **2** | `setSpeciesSeen`. A wild encounter and a gift mark seen too; this is the cutscene form (Dialga and Palkia at Spear Pillar) |
| `GetTimeOfDay` | **12** | `timeOfDay`. The server's clock, `TimeOfDay.forHour`; a cartridge asks the console |
| `GetDayOfWeek` | **9** | `dayOfWeek`. Sunday is 0, matching `RTCDate.week`. Friday's Drifloon is the seated case |
| `SetHasPartner` | **9** | `setHasPartner` / `clearHasPartner`. The engine walks them once the 0x12 names FOLLOW_PLAYER and 0x2A sets FLAG_HAS_PARTNER (2408) |
| `GivePokemon` | **4** | `givePokemon` |
| `StartChooseStarterScene` | **1** | `chooseSinnohStarter`. The starter picker is a client scene the server drives over the same 0x23 dialog action the Emerald one uses — a count and that many species ids — so the Sinnoh picker is the three DS species and bank 360's own text, not a second wire |
| `SetPartyGiratinaForm` | **5** | `setPartyGiratinaForm`. 1 is Origin, 0 is Altered. The decomp's 0 is "by held item"; this store has no forme-from-item, so 0 is Altered |

`LockAll` and `ReleaseAll` need no primitive either: `ScriptRunner` claims the
player for a script's whole lifetime, which is what they do.

### Needs a new primitive

| command | uses | what is missing |
|---|---|---|
| `BufferPlayerName` | **431** | text substitution. A line is sent as a text id and the client owns the string, so a buffered name has nowhere to go. The nearest thing that exists is `DialogPresentation.messageArgs`, whose four wire tags fill a species or a creature slot and none of them a name; `TextArgumentPacket` is defined and registered nowhere. |
| `BufferRivalName` | **190** | the same slot, filled with the counterpart's name rather than the player's. |

### Refused, and why

| command | uses | reason |
|---|---|---|
| `PlaySE` | **840** | sound is the client's, and a server that sent it would be describing a speaker it cannot hear |
| `FadeScreenIn` / `FadeScreenOut` | **216** / **219** | screen presentation; the client fades its own screen or nobody does |
| `WaitTime` | **253** | a wait on a frame counter, which the server does not have and should not pretend to |
| `AddFreeCamera` / `RestoreCamera` | **10** / **10** | a camera that leaves the player. `AddFreeCamera` spawns an invisible map object and points `Camera_TrackTarget` plus `LandDataManager_TrackTarget` at it; `RestoreCamera` deletes it and re-tracks the player. It changes what is on screen, not what a player can do. Retail's follow is s2c 0xBB (`f/MC`, one S64LE entity id; id < 1 restores to the player). This server never sends 0xBB and the fused client never retargets. A box shown while that camera would have been elsewhere has no speaker, so it is a `sign` rather than a `say` |
| `ApplyFreeCameraMovement` | **24** | `ApplyMovement LOCALID_CAMERA` (`0xF1`). The walk is how the cartridge pans, and the pan is not sent |
| `AddCameraOverrideObject` / `RemoveCameraOverrideObject` | **1** / **1** | Route 202's Poke Radar only. The object is spawned hidden and is not tracked; one `WalkNormalEast` then delete. Still a camera object, still refused |
| `CheckDistributionEvent` | **13** | a distribution event has no distributor. Mystery Gift is not a service this server runs, so Rotom's wall, Shaymin, Darkrai and Arceus stay on the empty-save arm (false) until one exists |
| `PlayHallOfFameHealingAnimation` | **1** | the pokeball heal flash in the Hall of Fame. Presentation. The heal itself is inside `clearGame` |
| `CreateJournalEvent` | **49** | the journal is a single-player save page this server does not keep. Gyms already drop it; the Elite Four and Cynthia do too |

A refused row that says why is worth more than a primitive that silently does
nothing — a port that reaches one of these leaves it out and says so, rather
than growing a no-op.

### Control flow is Kotlin, not a primitive

`GoTo` (**2687**), `GoToIfEq` (**2965**), `CallIfEq` (**1418**), `Call`
(**718**), `Return` (**2058**) and `End` (**5716**) are `if`, function calls
and returns in the ported object. No port grows a jump table, and no primitive
is added for a branch.

`ScriptEntry` (**2866**) is not a command at all: those rows are the archive's
own index, read when a stub is generated and never dispatched. The
`InitScriptEntry_*` rows are the same for a map's arrival scripts.
