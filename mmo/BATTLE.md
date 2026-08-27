# The 67-opcode presentation stream

<!-- origin: engine | BATTLE.md — the 67 names and numbers are enum
     BattleCommand in include/constants/battle/battle_controller.h -->

The engine already has a presentation vocabulary. `enum BattleCommand` is
67 opcodes (0..66). Every message the battle scene executes starts with
one of them. This page is that list as a contract: which server events
map onto which commands, which of the 67 have no server event, and which
server events have no command.

A 0x33 becomes PRINT_ATTACK then the animation commands a local fight
emits for that outcome. The rest of the mapping is in `src/battle_anim.c`.
A move the engine cannot draw plays as Pound; the price of authoring one
is [ANIM.md](ANIM.md). This page is what stops either half drifting — a
new `Battle*` binding or a renamed command fails `tests/battle_cmd_test.sh`
until the row moves.

## How this was measured

* **The 67 names** are the engine enum, in order, prefix stripped.
* **The sizes in the `lab` column** are a wild lab fight (Garchomp 100 /
  Earthquake vs Pikachu 5): 34 presents, **24** distinct opcodes. A
  `yes` is one of those 24. The six menu commands a halted recording
  skips are four of those 24 plus two that this fight did not send
  (target / bag / yes-no). A later fight is started the same way:
  `make -C mmo portbattle` or `tools/battle_lab.sh`. The six kinds
  and `--use-item` are that harness. Fighting one to the end and
  recording the seam is still `tests/battle_seam_test.sh`.
* **The other sizes** are the same engine on the same `-m32` ABI, from
  the mapper that already writes them (SHOW 116, RETURN 44, CATCH 4,
  PARTY 40, EXP 16, LEVEL 4). A dash is unmeasured.
* **The server column** is the s2c opcode this tree already maps or
  consumes. The three lists under the table are the partition of every
  `Battle*` binding in `GameProtocol.kt`.

The script VM steps one command at a time when `BATTLE_TYPE_LINK` is
set (`BattleScript_Exec`). That is the ack the enter/leave FSM can
use once the engine scene opens; it is not wired.

## The 67 commands

| # | name | bytes | lab | class | server |
|---|---|---|---|---|---|
| 0 | NONE | — | — | none | — |
| 1 | SETUP_UI | 8 | yes | enter | — |
| 2 | SET_ENCOUNTER | 60 | yes | enter | — |
| 3 | SHOW_ENCOUNTER | 116 | yes | enter | — |
| 4 | SHOW_POKEMON | 116 | — | mapped | 0x35 |
| 5 | RETURN_POKEMON | 44 | — | mapped | 0x35 |
| 6 | OPEN_CAPTURE_BALL | 4 | — | mapped | 0x37 |
| 7 | DELETE_POKEMON | — | — | open | — |
| 8 | SET_TRAINER_ENCOUNTER | 4 | yes | enter | — |
| 9 | THROW_TRAINER_BALL | 4 | yes | enter | — |
| 10 | SLIDE_TRAINER_OUT | — | — | enter | — |
| 11 | SLIDE_TRAINER_IN | — | — | enter | — |
| 12 | SLIDE_HEALTHBOX_IN | 24 | yes | enter | — |
| 13 | SLIDE_HEALTHBOX_OUT | 4 | yes | leave | — |
| 14 | SET_COMMAND_SELECTION | 44 | yes | menu | — |
| 15 | SHOW_MOVE_SELECT_MENU | 20 | yes | menu | — |
| 16 | SHOW_TARGET_SELECT_MENU | — | — | menu | — |
| 17 | SHOW_BAG_MENU | — | — | menu | — |
| 18 | SHOW_PARTY_MENU | 40 | — | mapped | 0x36 |
| 19 | SHOW_YES_NO_MENU | — | — | menu | — |
| 20 | PRINT_ATTACK_MESSAGE | 4 | yes | mapped | 0x33 |
| 21 | PRINT_MESSAGE | 36 | yes | scene | — |
| 22 | SET_MOVE_ANIMATION | 88 | yes | mapped | 0x33 |
| 23 | FLICKER_BATTLER | 4 | yes | mapped | 0x33 |
| 24 | UPDATE_HP_GAUGE | 20 | yes | mapped | 0x33 |
| 25 | UPDATE_EXP_GAUGE | 16 | — | mapped | 0x79 |
| 26 | PLAY_FAINTING_SEQUENCE | 48 | yes | mapped | 0x33 |
| 27 | PLAY_SOUND | — | — | scene | — |
| 28 | FADE_OUT | 4 | yes | leave | — |
| 29 | TOGGLE_VANISH | — | — | scene | — |
| 30 | SET_STATUS_ICON | — | — | open | — |
| 31 | PRINT_TRAINER_MESSAGE | — | — | open | — |
| 32 | PRINT_RECALL_MESSAGE | — | — | open | — |
| 33 | PRINT_SEND_OUT_MESSAGE | — | — | open | — |
| 34 | PRINT_BATTLE_START_MESSAGE | — | — | enter | — |
| 35 | PRINT_LEAD_MON_MESSAGE | — | — | enter | — |
| 36 | PLAY_LEVEL_UP_ANIMATION | 4 | — | mapped | 0x16 |
| 37 | SET_ALERT_MESSAGE | — | — | menu | — |
| 38 | REFRESH_HP_GAUGE | — | — | scene | — |
| 39 | UPDATE_PARTY_MON | 44 | yes | scene | — |
| 40 | SLIDE_IN_PANEL | — | — | scene | — |
| 41 | STOP_GAUGE_ANIMATION | 4 | yes | menu | — |
| 42 | REFRESH_PARTY_STATUS | — | — | scene | — |
| 43 | FORGET_MOVE | — | — | open | — |
| 44 | SET_MOSAIC | — | — | scene | — |
| 45 | CHANGE_WEATHER_FORM | — | — | open | — |
| 46 | UPDATE_BG | 4 | yes | scene | — |
| 47 | CLEAR_TOUCH_SCREEN | — | — | scene | — |
| 48 | SHOW_BATTLE_START_PARTY_GAUGE | — | — | enter | — |
| 49 | HIDE_BATTLE_START_PARTY_GAUGE | — | — | enter | — |
| 50 | SHOW_PARTY_GAUGE | — | — | scene | — |
| 51 | HIDE_PARTY_GAUGE | — | — | scene | — |
| 52 | LOAD_PARTY_GAUGE_GRAPHICS | — | — | scene | — |
| 53 | FREE_PARTY_GAUGE_GRAPHICS | — | — | scene | — |
| 54 | INCREMENT_RECORD | 4 | yes | scene | — |
| 55 | PRINT_LINK_WAIT_MESSAGE | — | — | menu | — |
| 56 | RESTORE_SPRITE | — | — | scene | — |
| 57 | SPRITE_TO_OAM | 4 | yes | scene | — |
| 58 | OAM_TO_SPRITE | 4 | yes | scene | — |
| 59 | PRINT_RESULT_MESSAGE | — | — | leave | — |
| 60 | PRINT_ESCAPE_MESSAGE | — | — | leave | — |
| 61 | PRINT_FORFEIT_MESSAGE | — | — | leave | — |
| 62 | REFRESH_SPRITE | — | — | scene | — |
| 63 | FLY_MOVE_HIT_SOUND_EFFECT | 4 | yes | scene | — |
| 64 | PLAY_MUSIC | — | — | leave | — |
| 65 | SUBMIT_RESULT | — | — | leave | — |
| 66 | CLEAR_MESSAGE_BOX | 4 | yes | scene | — |

`class` is why the command is or is not a server event:

* **mapped** — a mapper in `src/battle_anim.c` produces it
* **menu** — input chrome. A halted recording skips these; a host that
  wants one offers it
* **enter** — how the engine scene starts. 0x30 is the door, not these
  commands one-for-one. SET_TRAINER_ENCOUNTER and THROW_TRAINER_BALL
  fire on a *wild* fight: they are the player's own send-out
* **leave** — how the engine scene ends. Presence is the door out
* **scene** — draw-prep the engine emits; no server event names it
* **open** — exists, not seen on the lab fight, no mapping
* **none** — opcode 0, never sent

PRINT_MESSAGE has no message-id oracle. The four ids this fight sent
(`0x03c5`, `0x03d3`, `0x030c`, `0x001e`) are engine text-bank ids, not
a server field. They stay unmapped.

## Server events

Every `Battle*` s2c binding in `GameProtocol.kt` sits in exactly one
list. A mapping that starts handling one moves it; a new binding that
nobody classified fails the check.

mapped-s2c: 16 33 35 36 37 79
consumed-s2c: 30 31 32 34 C6 C7
unmapped-s2c: 38 39 3A 3B 3E 3F 40 41 42 43 44 46 4A 4B 4D 53 54 6B 93 9A 9C 9D C4 C5 CA

* **mapped** — 0x33 is the move (PRINT_ATTACK + animation), 0x35 the
  switch (RETURN then SHOW), 0x36 the forced-switch prompt
  (SHOW_PARTY_MENU), 0x37 sub-kind 4 the ball (OPEN_CAPTURE_BALL),
  0x79 the XP gauge, 0x16 a level-up when it carries stats without
  an experience group
* **consumed** — read and applied as state, no command. 0x30 is the
  door in. 0x31 is the end burst (prize, phase). 0x32 is the action
  prompt (`field.prompt`). 0x34 is the slot event (fled, in the only
  body we have). 0xC6 and 0xC7 are the duel's link battle, which is
  the engine's own and not this contract's: 0xC6 seats it
  (`PLATREVAMP_EV_LINK_BATTLE`) and 0xC7 carries the frames the two
  clients exchange. Neither becomes a BattleCommand, because the
  engine is running the fight rather than being told about one
* **unmapped** — bound, not read onto a command. Several are
  retail-scene packets (0xC4 tile-map, 0xCA start-scene, 0x41 sprite)
  that have no Gen-4 opcode. Do not invent one

**Five opcodes left this page rather than moving between its lists.** 0x47,
0x48, 0x49, 0x4C and 0x4E were bound under battle names and are the
matchmaking window's: it opens on 0x47, its signup is answered on 0x48, a
cleared signup on 0x49, a ladder page on 0x4C and the live-battle list on 0x4E.
They were never battle events and nothing here ever mapped one.
[PVP.md](PVP.md) has them. 0x4A and 0x4B stay, because a rating is still bound
under a `Battle*` name even though the matchmaking window is what reads it.
