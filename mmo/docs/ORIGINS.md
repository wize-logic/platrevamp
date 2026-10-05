# Where the code came from

This client is a hybrid of two programs that are not ours. The pokeplatinum PC
port supplies the implementation and the decompiled PokeMMO 31914 client
supplies what an MMO client is, and code has been carried across from both. That
is deliberate and it is allowed — but only for as long as anyone can still point
at the regions and say which is which. Once a carried region is indistinguishable
from a written one, the licence position stops being recoverable and a
clean-room rewrite stops being scopeable, because nobody can say what would have
to be rewritten.

So each carried region declares itself, in place, next to itself:

    origin: <class> | <anchor> — <what was taken, and from where>

inside whatever comment the file's language uses, and every declaration has a
row in the table below.

**This page is not machine-checked any more.** `tests/origin_test.sh` used to
compare the markers against the table and sweep the tree for undeclared mentions
of the retail client; it was removed on 2026-08-20 along with the rest of the
doc-consistency suite, which cost more in bookkeeping than it caught. The
licence obligation it enforced has not changed — a carried-in region still has
to be identifiable, and the marker is still how — but keeping the ledger true is
a person's job now.

## The classes

| class | means | what it costs |
|---|---|---|
| `retail` | the content is the decompiled PokeMMO 31914 client's — its logic transcribed, its layouts read out of its own readers, its constants lifted, or its bytes | not ours to relicense. Every row here is a line item in a clean-room rewrite, and the reason this file exists |
| `engine` | the content is derived from the pokeplatinum PC port in `engine/` (GPLv3) | compatible with our AGPLv3 and settled since 6.5.2, but it is still someone else's code and the release has to say so |
| `decomp` | the content is derived from one of the OTHER decompilations this repo reads: pokeemerald, pokefirered, pokeheartgold, pokediamond or pokeblack | opened 2026-08-30, and the class exists because the two above did not cover it. Those trees have fed generated tables since the beginning, which is a pin and a renderer and needs no row here; carrying a function BODY across is a different act and this is where it is written down. Name the tree and the file in the anchor, because they are five different upstreams with five different positions, and pokeblack is assembly rather than C |
| `port` | the content is derived from id Software's Quake source (GPLv2 or later; the tree at `~/quake`), for the development build's Quake mode | compatible with our AGPLv3 through the "or later". The code only: Quake's data (its pak files) is never carried, and is read at run time from the tester's own install |

**Why `decomp` is not just `engine` with a different path.** The engine is one
tree, pinned by `mmo/ENGINE_COMMIT`, whose licence position was settled once.
The other five are separate upstreams -- four pret projects and one that force
rewrites its own history -- so a carried region has to say WHICH, or the thing
this file exists to make recoverable is not recoverable. A row that says
"decomp" and nothing else would be worse than no row.

**And it is still a last resort, not a first one.** Everything through
2026-08-30 came across as DATA with a generator and an oracle -- species, moves,
maps, icons, names, terrain -- and that is the cheaper shape: reproducible from
a pin, no licence line item, no clean-room cost. Reach for this class when the
thing needed is behaviour that no table can express, and say in the anchor why
a table could not.

Anything not in this file is either written here or generated at build time from
a source with its own declared pin — the decomp submodules, which are tracked by
`DATA_SOURCES` and `tools/data_surface.sh` rather than here, because a rendered
table is reproducible from a pin and a carried region is not.

**This is not `FIXTURES.md`, and the two axes cross.** That file asks how much a
fixture is worth *as evidence*: a `spec` vector is one read out of retail's
bytecode, a `provisional` one is a round-trip through our own encoder. This file
asks *whose content it is*. A `spec` fixture is retail-origin; a `provisional`
one is not; a `standard` one is neither. Folding the two would make one column
mean two things, so a file can and does carry both markers.

## What is not a carried region

- **The mod sources** (`mods/platrevamp/src/*.c`) call into the engine and describe
  its behaviour at length, but no engine function body was copied into them.
  Naming a symbol you link against is not carrying it.
- **A path or a version string.** Most of the tree mentions `pc/...` or
  `pokeplatinum` because a build rule or a test boots the port. That is a
  reference, which is why the automatic sweep below runs on the retail token set
  only: an engine path token hits thirty-eight files and four of them are real,
  and a check that cries wolf thirty-four times is a check nobody reads.
- **This file**, which names the retail client because
  they are the ledger and the checker. Declaring the ledger inside itself is
  circular; they are exempt below instead.

## The regions

| file | anchor | origin | what was taken, and from where |
|---|---|---|---|
| SURFACES.md | SURFACES.md | retail | the whole page: the screen names are the retail client's own theme files, the class ancestry is its jar's, and both opcode tables are dumped from its dispatch tables |
| src/creator.c | mmo_creator_title | retail | character-select / create titles and the NEW CHARACTER row from 31914 strings 1049, 1050, 1053, 1055–1057 and 1060 |
| include/creator.h | mmo_creator_has_delete | retail | that a delete is confirmed twice, from 31914's own guard (strings 1065-1068), where the second step is typing the character's name; the two-row shape is the engine's idiom, the strength of the guard is what was taken |
| mods/platrevamp/src/platrevamp_lobby.c | platrevamp_lobby_init | engine | main_menu.c Continue cards and focus-border cycle, menu.c ColoredArrow and SE_CONFIRM, SpriteSystem_NewManagedSpriteTrainer for the appearance portrait, gNamingScreenAppTemplate for the name |
| mods/platrevamp/src/platrevamp_widget.c | platrevamp_widget_try_open | engine | the field message box at (2, 19) 27x4, Menu_NewAndCopyToVRAM over a framed Window_Add, and ListMenu_New with maxDisplay below count; driven from a description rather than from one packet |
| mods/platrevamp/src/platrevamp_union.c | platrevamp_union_try_open | engine | communication_club.c join list at (1, 2) 20x10, trainer window at (23, 2) 8x4, FieldMessage choose-join; fed from the link store, not the radio scan |
| mods/platrevamp/src/platrevamp_debug.c | paint_menu | engine | Menu_NewAndCopyToVRAM over a framed Window_AddFromTemplate at the message window's own base tile, the same short list platrevamp_player.c and dialog.c raise, and ListMenu_New with maxDisplay below count for the long ones |
| mods/platrevamp/src/platrevamp_underground.c | descend_task | engine | field_map_change.c's FieldTask_MapChangeToUnderground / FromUnderground state machines and their surface-tile-to-cavern-tile arithmetic, minus the comms prompt, the yes/no and the save |
| mods/platrevamp/src/platrevamp_underground.c | talk_availability | engine | underground/manager.c's UndergroundMan_ProcessInteractEvent peer branch: the predicates the group's net id 0 reads before it will pair two people, in its order, asked of this player instead of a slot; the mid-step one is left out because a sixteen-frame step cannot survive a round trip |
| mods/platrevamp/src/platrevamp_contest.c | platrevamp_contest_start | engine | scrcmd_contests.c's ScrCmd_NewContest player DTO and ScrCmd_EndContest teardown, called directly instead of from the Contest Hall's bytecode |
| mods/platrevamp/src/platrevamp_save_blocks.c | seat_apply, platrevamp_save_blocks_collect | engine | savedata.h's SaveData_SaveTable / SaveTableEntry_BodySize pair, which is how the engine's own save table hands out a block and its width; the shadow-diff shape is platrevamp_script.c's, over whole blocks rather than a bitfield |
| mods/platrevamp/src/platrevamp_contest_link.c | platrevamp_contest_send, platrevamp_contest_sync_state | engine | the contest's own comm table (unk_02095AF0.c's CommCmd_Init at command 22) and CommTiming's barrier contract, answered for two to four seats instead of one console |
| mods/platrevamp/patches/src/scrcmd.c.patch | platrevamp_contest_club_take | engine | ScrCmd_StartBattleClient / _Server's own shape: read the three vars, pause the script, and answer the poll with a COMM_CLUB_RET_* the lobby's bytecode already branches on |
| mods/platrevamp/src/platrevamp_healanim.c | platrevamp_hg_healanim | decomp | pokeheartgold asm/overlay_02_02248728.s: PokecenterAnimCreate/Run's state machine, its machine_pc02 anchor and pc_mb ball, the VecFx32[6] offset table at 0x02253D90, the 12-frame, SE-per-ball cadence, and the tag 0x10/0x20 one-shot pair (the ball's glint on the first placed ball, machine_pc03's lit panel and monitor) played into the fanfare — behaviour no table can express, because the scene IS the choreography |
| mods/platrevamp/src/platrevamp_headbutt_effect.c | platrevamp_headbutt_effect_new, headbutt_init, headbutt_update | decomp | pokeheartgold asm/overlay_02_02248728.s: ScrCmd_560's fourth kind -- ov02_0224D9C0 (the model and two animations loaded from a/1/3/4 members 19, 17, 18 and stood on the tile in front, the camera saved and a half-tile offset chosen by facing, SEQ_SE_GS_ZUTUKI), ov02_0224DB9C (every other frame the camera pushed by that offset or set back, twice, the animations advanced meanwhile, the object hidden when they end) and ov02_0224DC94 (done at state 1), rebuilt on this engine's own obstacle-animation scaffolding (ov6_02248050.c's Easy3D quartet); the members cross through the package, the thud is this game's wall bump |
| mods/platrevamp/src/platrevamp_card.c, mods/platrevamp/patches/src/applications/trainer_case/main.c, sprites.c | platrevamp_card_badge_at, the page and sprite loaders | decomp | pokeheartgold asm/overlay_trainer_card_main.s: ov51_021E6354 (the LEAGUE BADGES page: a/0/4/9 tiles 43, screen 52 or 51, palette 28 onto the bottom screen's layer 2) and ov51_021E7AF4 (sixteen badge sprites from char 46 / palette 30 / cells 58 / animations 59, badge i on sequence i, each at the centre the table at 0x021E801C gives and drawn only when held), rebuilt on this engine's own trainer-case app: the page on its bottom layer in place of the case and lid, the sprites through its sprite system, the centres carried as a table; the members cross through the package unconverted |
| mods/platrevamp/src/platrevamp_fieldmove.c | platrevamp_fieldmove_tree_try | decomp | pokeheartgold src/field/field_control.c: GetInteractedMetatileScript's HEADBUTT branch (a tile of TILE_BEHAVIOR_HEADBUTT starts std_field_headbutt) and FieldSystem_FacingModelIsHeadbuttTree with unk_02054E00.c's MapModel_IsHeadbuttTree (any tile of the matrix cell whose land member is 0xD0), asked after the map's own events as the source asks them; the rest of the file is the wire |
| mods/platrevamp/src/platrevamp_follow_talk.c | the whole file | decomp | pokeheartgold asm/overlay_02_02248728.s, the follower interaction: `Task_FollowMonInteract` (its six task states, the reward arms and the yes/no it runs on the sub screen), `ov02_0224EF94` (the hundred-candidate search order: the world table's first twelve rows, then the map section's thirty, then the world's remaining fifty-eight), `ov02_0224F058` and the ten routines it calls (`ov02_0224F324` the Pokemon's own numbers, `ov02_0224F4BC` the crowd, `ov02_0224F580` the map's unfound hidden items, `ov02_0224F5D0` the weather, `ov02_0224F5FC` the tile under the follower, `ov02_0224F644` the map, `ov02_0224F64C` the hour, `ov02_0224F698` the mood, `ov02_0224F728` the facing, `ov02_0224F76C` the species category, and the three band tables `ov02_0224F79C`/`ov02_0224F820`/`ov02_02253AC0`), `ov02_0224F108` (every condition in its own order and at its own bit positions, the two dead fields included), `ov02_0224F880` and `ov02_0224F8FC` (the five-step reaction interpreter and its eight sub-states), `ov02_02250004` with `ov02_0224FD9C`/`FDF8`/`FE40`/`FF5C`/`FFD8` (the ten-frame animation player), `ov02_02250504` (the mood and friendship deltas and their clamps), `ov02_02250594`/`ov02_02250628`/`ov02_022506D4` (the friendship, mood and species-category bands) and `FollowMon_PlaceholdersSet` (the five string slots a line may name); plus src/follow_mon.c's `FieldSystem_UnkSub108_*` for where a mood lives and how long. The five tables it interprets are the player's own cartridge's and cross unchanged (tools/portfollow.py). The window, the yes/no and the cry are this game's own |
| mods/platrevamp/src/platrevamp_emote.c, mods/platrevamp/patches/src/overlay005/ov5_021F5A10.c.patch | platrevamp_emote_show and the three hooks | decomp | pokeheartgold asm/overlay_01_02203A18.s: `ov01_02203B28` (which members the emote renderer loads -- the model, the frame sequence and the texture, in that order) and `ov01_02209544` (its fourteen (texture, sequence) pairs, so which sheet is which bubble). The fourteen sheets cross unconverted through the package. The MOTION is not carried and was not written: this game's own `ov5_021F5F24` already is `ov01_02203CB8` -- same states, same velocity of six, same gravity of two, same thirty-frame hold, same sound -- so the patch only widens the two-entry resource table its `ov5_021F5C18` picks a bubble out of |
| mods/platrevamp/src/platrevamp_follow.c, mods/platrevamp/src/platrevamp_follow_internal.h | the whole file | decomp | pokeheartgold src/follow_mon.c and src/save_follow_mon.c: `FollowMon_InitMapObject` (the lead that walks: the first alive party member, else the first that is not an egg; the map's permission; the object created hidden ON the player's tile with `FollowMon_CreateMapObject`'s flags, and the CYCLING/SURFING arms), `FollowMon_ChangeMon` (the kept object re-homed on a field restore), `ov01_022059AC` (a lead that stopped being able to walk is put away), `FollowMon_GetPermissionBySpeciesAndMap` (the Diglett and Dugtrio check first, then the header's two-bit `followMode` -- prevent, height-restrict against `FollowMon_GetSizeParamBySpecies`, allow), `FollowMon_SetObjectParams` and the tp_param record behind it (a/1/4/1, carried), the param-2 bit field and its accessors (`sub_02069DC8`..`sub_02069ED4`), `sub_0206A040`/`sub_0206A054` (hidden = this game's HIDE plus flag 19 plus bit 1), and `Save_FollowMon`'s inhibit flag and map number. `struct FollowMon` is include/field_system.h's. The fallback follow mode for this game's own maps, which have no such field, and the settled-frame check that notices a lead the server changed with no menu, are ours (mmo/docs/DIVERGENCE.md) |
| mods/platrevamp/src/platrevamp_follow_move.c | the whole file | decomp | pokeheartgold asm/unk_020658D4.s (the follower's three movement types, 0x30 driven by the player's step, 0x37 polling, 0x38 hidden lockstep: `sub_02065A4C`..`sub_02065DF4`, `sub_020664D8`'s grass effects, the twelve-byte private data and `sub_020659CC`), asm/overlay_01_022053EC.s (the helpers `ov01_0220542C` speed classes, `ov01_022054E0` the ledge hop arc and its table `ov01_02209750`, `ov01_02205720` beside the player, `ov01_02205790` under the player, `ov01_022057C4`/`ov01_022057D0`, `ov01_02205990` the arm, `ov01_02205AEC` the heal hop, `ov01_02205D68` the recall, `ov01_02205EE0`/`ov01_02205F00` the hop into the water, `ov01_0220609C`), asm/overlay_01_021F8D80.s `ov01_021F8FC0` (the walk dip, four twenty-frame blocks against the class byte), asm/unk_0205CB48.s `sub_0205D4B4`/`sub_0205D2D0` (the player's step arms it), src/unk_02055BF0.c `sub_02055DBC` (the warp driver's recall, left-behind mark and arrival), asm/overlay_01_021E90C0.s (doors, stairs, escalators: step in with the player, placed under them on the way out), src/field_use_item.c (the bicycle), asm/overlay_01_021F1AFC.s (surf and rock climb), src/scrcmd_c.c `ScrCmd_596`..`ScrCmd_609`, `ScrCmd_729`, `ScrCmd_730`, `ScrCmd_FollowerPokeIsEventTrigger`, `ScrCmd_GetFollowPokePartyIndex`, `ScrCmd_SetFollowMonInhibitState`, `ScrCmd_LockAll`'s follower clause, and overlay 2's `ov02_0224E0BC` (the swap). The peer-follower half stays in platrevamp_boot.c and is ours |
| mods/platrevamp/src/platrevamp_follow_fx.c | the whole file | decomp | pokeheartgold asm/overlay_01_022031C0.s `ov01_0220329C` and its four flavours (the ball out, the ball in with the white palette and the four-frame shrink, the flash alone, the quiet ball in), renderer 0x11's three members of a/1/0/3 (129, 104, 164, carried). The palette transfer and the model loader are this game's own |
| mods/platrevamp/patches/src/field_map_change.c.patch, mods/platrevamp/patches/src/unk_02056B30.c.patch, mods/platrevamp/patches/src/overlay005/ov5_021D431C.c.patch, mods/platrevamp/patches/src/item_use_functions.c.patch, mods/platrevamp/patches/src/overlay005/ov5_021DFB54.c.patch, mods/platrevamp/patches/src/scrcmd.c.patch, mods/platrevamp/patches/src/overlay005/ov5_021ECE40.c.patch, mods/platrevamp/patches/src/overlay005/ov5_021F2D20.c.patch, mods/platrevamp/patches/src/overlay005/ov5_021F37A8.c.patch | the follower hooks | decomp | the sites named in the row above, each hook placed where HeartGold's own call sits: map create and field restore, the warp driver's three steps, the door and escalator and stairs steps, the bicycle mount and dismount, the surf start and end, the twenty script commands on this game's unused opcodes, the billboard's Y offset, and `ov01_021FF0E4`/`ov01_021FF964` (a grass rustle on a named tile that ends when the object or its facing moves) |
| mods/platrevamp/src/platrevamp_boot.c | g_correct, correction_is_standable, drain_correction | retail | 31914's movement controller, `f/NV0` and `f/FL1`: that a server position for an entity is queued rather than applied (`AX1`), that at most one item is taken a frame and only while the entity has finished the action it is in (`I6` gated on `bj1`), and `FL1.lf`'s three answers -- a state equal to the one held does nothing at all, a destination the legality routine refuses takes the facing and leaves the position, and only an accepted one moves anything. The legality routine itself is NOT carried: `lQ1` asks a rewritten engine's tile objects about height, elevation transitions and occupancy, and this engine answers all of that in `TerrainCollisionManager_WillPlayerCollide` plus `sub_0206326C`, so what crossed is which questions are asked and what is done with a no. The interpolation is not carried either and could not be: that client lerps a float position over a millisecond clock, this one moves a MapObject in whole tiles (mmo/docs/DIVERGENCE.md) |
| mods/platrevamp/src/platrevamp_encounter.c | platrevamp_seat_build_mon (contest half) | engine | pokemon.c's own parameter ids: MON_DATA_COOL..MON_DATA_SHEEN are the six of PokemonDataBlockA after the EVs, and MON_DATA_SUPER_COOL_RIBBON + n is bit n of PokemonDataBlockC's ribbonsDS2, the mapping CalcMonDataRibbon walks |
| include/game.h | mmo_monster contest fields | retail | 31914's own record reader f/tK0.java:141 keeps five bytes after the six EVs into k91.Vx/Ik/TJ/LC/js and discards the sixth; k91.T5(mm0) serves the five back indexed by its contest-type enum |
| mods/platrevamp/src/platrevamp_player.c | platrevamp_player_try_open | engine | FieldMessage at (2, 19) 27x4 and Menu_NewAndCopyToVRAM over a framed Window_Add, the same short choice dialog.c uses for a type-0x31 list |
| mods/platrevamp/src/platrevamp_player.c | ACT_CHALLENGE | retail | 31914 strings 2250–2261 (Challenge, Whisper, Trade, Invite to Link, Add/Remove Friend, Block, Copy Name); Spectate and Whisper Window omitted |
| include/game.h | mmo_game_write_whisper | retail | ChatMessageSendPacket mode 4, target then message, the way ChatService.deliverWhisper reads it |
| include/game.h | mmo_game_write_trade_request | retail | 31914's f/Lpt8.d02 |
| include/game.h | mmo_game_write_block | retail | 31914's f/Um1.d02: name then reason |
| BATTLE.md | BATTLE.md | engine | the 67 command names and numbers from `enum BattleCommand` (`include/constants/battle/battle_controller.h`) |
| tests/battle_cmd_test.sh | battle_cmd_test.sh | engine | re-reads those names out of the engine header and the three s2c lists out of GameProtocol.kt |
| SCRIPTS.md | SCRIPTS.md | engine | the 800 field and 204 frontier command names, and the 78/800 suite baseline, from `include/data/scripts/scrcmd.h`, `frscrcmd.h` and `pc/tests/script-coverage.txt` |
| WIDGETS.md | WIDGETS.md | engine | the seated constructors and the field layouts from `include/field_message.h`, `include/menu.h`, `include/list_menu.h`, `include/render_window.h`, `src/field_message.c` and `src/scrcmd.c`; Gx0's theme name is the retail client's |
| tests/widgets_test.sh | widgets_test.sh | engine | re-reads those constructors out of the engine headers and the seated calls out of `platrevamp_dialog.c` |
| tests/poketch_test.sh | poketch_test.sh | engine | re-reads the SUB_2 window at (2, 2) 24x20 and POKETCH_SCREEN_MIN/MAX out of the engine headers, and the roster names out of `generated/poketch_apps.txt` |
| FIXTURES.md | FIXTURES.md | retail | the `retail` and `spec` rows quote field meanings read out of 31914's own readers; the classification scheme around them is ours |
| include/login.h | MMO_CLIENT_REVISION | retail | 31914 is the retail client's own build revision, which our login request has to put on the wire for the server to accept it |
| include/game.h | mmo_load_entity | retail | the LoadEntity (0x05) layout, transcribed from 31914's own reader rather than from our encoder — the gender byte, the two-bit heading with its 0x08 flag, the SkinSet mask's top-bit override and the bare-string 0x10 tail |
| include/game.h | mmo_chat | retail | the ChatMessage (0x09) layout and the type bytes, transcribed from 31914's `f/lU1.qP1` / `f/XR0` — system (wire 16) is the short form; TEAM (wire 8) is not |
| include/game.h | mmo_battle_entity_delta | retail | the event-stream layouts, walked from 31914's own readers (`f/Y9` 0x16, `f/L80` 0x33, `f/qx0` 0x79, `f/Ln1` 0x31, `f/CO1` 0x32). Switch-in (0x35) has no 31914 body in the playthrough |
| include/game.h | mmo_battle_slot_flag | retail | 0x36 / 0x37 / 0x14: `f/kc1.qP1` (slot then two bytes compared to 1), `f/ZR1.qP1` (kind, short, sub-kind; sub-kind 4 grows a detail), and a bare monster record (`read_monster`) |
| include/battle_anim.h | MMO_BTLCMD_SET_MOVE_ANIMATION | engine | command numbers and sizes from `include/constants/battle/battle_controller.h`, confirmed on a lab fight; the Pound fallback is `BattleAnimSystem_StartMove`'s own |
| src/platform.c | mmo_shm_create / quote_arg / mmo_proc_spawn | engine | the Windows half's shapes from `pc/src/pc_win_ipc.c`: a `Local\` section whose lifetime is its last handle, and one quoted command line because Windows hands a child a single string |
| src/battle_anim.c | mmo_battle_map_move | engine | a move the engine has plays as itself, one it does not plays as Pound; a STAT sub-event plays the WE_SUB stat_boost / stat_drop pair from `generated/battle_sub_animations.txt` |
| src/battle_anim.c | mmo_battle_map_switch | engine | a 0x35 is RETURN then SHOW, a 0x37 catch is OPEN_CAPTURE_BALL, a 0x36 prompt is SHOW_PARTY_MENU, a 0x79 is UPDATE_EXP_GAUGE plus PLAY_LEVEL_UP when the fight also sent stats |
| tests/battle_anim_test.c | battle_anim_tests_run | retail | the 0x33 bodies are the same 31914 fight `retail_test.c` pins |
| tests/battle_anim_test.c | MMO_BTLCMD_SET_MOVE_ANIMATION | engine | command numbers, the 88-byte SET_MOVE_ANIMATION layout and the Pound fallback, measured from a lab fight |
| include/game.h | mmo_battle_select | retail | the 0x32 tails, walked from 31914's own writer (`f/z30.d02`): MOVE short+byte, ITEM short+s64+byte, SWITCH short, RUN nothing |
| src/game.c | mmo_game_write_battle_select | retail | the same tails, written the way that writer writes them |
| src/game.c | mmo_game_read_chat | retail | the same walk: type, then either just the message or sender id, sender name, language, one unknown byte, message |
| src/game.c | mmo_game_read_battle_entity_delta | retail | the same walks: mask-then-groups, source-then-targets, packed prompt, counters, and the three serialized-entry lists |
| include/game.h | mmo_incubators | retail | the breeding and incubator field meanings, and the two constants (8 slots, 500 uses) that come from the retail client's own item and screen text |
| include/game.h | mmo_local_character_delta | retail | the 0x0C walk, transcribed from 31914's `f/cd1.qP1` — S16LE mask, bit 0x1 the cash S32LE written to HT, bit 0x40's kind the PU0.kP byte |
| include/game.h | mmo_shop_catalog | retail | the 0x23 walk, transcribed from 31914's `f/s21.qP1` — S8 kind (-1 closes), flags, currency kind, the groups those flags name, then item/stock/price |
| include/game.h | mmo_dialog_action | retail | the 0x21 walk, transcribed from 31914's `f/iq1.qP1` — S8 flags, S8 actionType, S32LE textId, S64LE entityId, S32LE context, then a U8-prefixed arg list; type 0x23's tail is iq1 case 15 (U8 count then S16LE species); type 0x31's tail is iq1 case 9 (two unused bytes, S16LE bank, U8 count, S16LE entries) |
| src/game.c | mmo_game_read_local_character_delta | retail | the same walk, including the signed-byte status-list length that `new QB[get()]` throws on when negative |
| src/game.c | mmo_game_read_shop_catalog | retail | the same 0x23 walk, including kind 3's extra pair lists |
| src/game.c | mmo_game_read_dialog_action | retail | the same 0x21 walk, including the four named arg tags, a refuse on any other, type 0x23's U8-then-S16LE species tail, and type 0x31's unused-unused-bank-count-entries tail |
| src/game.c | mmo_game_write_dialog_reply | retail | c2s 0x21, written the way 31914's `f/vG1.d02` writes it — flags, then a response byte |
| src/game.c | mmo_game_write_entity_interact | retail | c2s 0x22, written the way 31914's `f/com7.d02` writes it — S64LE entity id, then S64LE token |
| src/game.c | mmo_game_read_dialog_state | retail | s2c 0x0E, walked from 31914's `f/j1.qP1` — one U8, 1 locks, 0 releases |
| include/game.h | mmo_script_move | retail | the 0x0D walk, transcribed from 31914's `f/Qr0.qP1` — S64LE entityId, U8 flag, U8 count, then that many action bytes |
| src/game.c | mmo_game_read_script_move | retail | the same 0x0D walk, including the refuse when the leftover is not exactly the count |
| include/game.h | mmo_objective | retail | the 0xD4 walk, transcribed from 31914's `f/Q60.qP1` — S8 id, S32LE value, S16LE count; 0xD3 is `f/uV1.qP1`'s U8 then that many triples |
| src/game.c | mmo_game_read_objective | retail | the same 0xD4 walk, including the refuse on a leftover byte |
| src/game.c | mmo_game_read_objective_bulk | retail | the same 0xD3 walk, including the refuse when the leftover is not exactly the count |
| include/game.h | mmo_friend | retail | the 0x63 walk, transcribed from 31914's `f/OE0.qP1` — U8 mode, U8 count, then lPt6 rows (S64LE player, S32LE unknown, U8 online, then `QL1`'s Prn); 0x64 is one row (`f/hk.qP1`), 0x65 the id (`f/oo1.qP1`), 0x66 the id and online byte (`f/As.qP1`) |
| src/game.c | read_ql1 | retail | one `f/tK0.QL1` Prn, shared by the friend row, the guild member row and the link member |
| src/game.c | read_friend_row | retail | one lPt6 plus `f/tK0.QL1`, shared by the 0x63 list and the 0x64 insert |
| src/game.c | mmo_game_read_friend | retail | the same 0x64 walk, including the refuse on a leftover byte |
| src/game.c | mmo_game_read_friend_list | retail | the same 0x63 walk, including the refuse when the leftover is not exactly the count |
| src/game.c | mmo_game_read_friend_delete | retail | the same 0x65 walk |
| src/game.c | mmo_game_read_friend_online | retail | the same 0x66 walk |
| src/game.c | mmo_game_write_friend_name | retail | c2s 0x62 / 0x63, written the way 31914's `f/Wp0.d02` and `f/yR.d02` write them |
| include/game.h | mmo_guild_profile | retail | the 0x80 walk, transcribed from 31914's `f/dn0.qP1` — U8 in-guild, then `f/tK0.gs()` (S64LE id, utf16 name, utf16 tag, S32LE founded, utf16 message, S32LE unknown, five S16LE masks, S32LE expiry, U8 then utf16 rank names); 0x81 is gs() alone (`f/Vb.qP1`) |
| src/game.c | read_guild_profile | retail | one `f/tK0.gs()`, shared by 0x80 and 0x81 |
| src/game.c | mmo_game_read_guild_profile | retail | the same 0x81 walk, including the refuse on a leftover byte |
| src/game.c | mmo_game_read_guild_membership | retail | the same 0x80 walk, including the refuse on a leftover byte |
| src/game.c | read_guild_member | retail | one `f/KM` as `f/uI0` / `f/Od0` read it — U8 rank, S64LE id, S32LE joined-at, QL1, U8 online |
| src/game.c | mmo_game_read_guild_member | retail | the same 0x83 walk, including the refuse on a leftover byte |
| src/game.c | mmo_game_read_guild_members | retail | the same 0x88 walk, including the refuse when the leftover is not exactly the count |
| src/game.c | mmo_game_read_guild_rank_change | retail | the same 0x84 walk (`f/Mw.qP1`) — a discarded id, the member id, the rank |
| src/game.c | mmo_game_read_guild_member_drop | retail | the same 0x85 walk (`f/ok.qP1`) — a discarded id then the member id |
| src/game.c | mmo_game_read_guild_presence | retail | the same 0x86 walk (`f/Qs0.qP1`) |
| src/game.c | mmo_game_read_guild_log | retail | the same 0x89 walk (`f/EB1.qP1`) |
| include/game.h | mmo_mail | retail | the 0x97 walk, transcribed from 31914's `f/ih.qP1` — S16LE page, U8 sent, S16LE count, then `f/tK0.bw(sent, false)` rows (three S64LE ids, U8 staff, the other party's utf16 name, S32LE time, utf16 subject, U8 unread, U8 attachments); 0x99 is `f/Ts0.qP1` (present, sent, `bw(sent, true)`), 0x98 is `f/ia0.qP1`, 0x96 is `f/oP1.qP1` |
| src/game.c | read_mail_row | retail | one `f/tK0.bw` row, shared by the 0x97 list and the 0x99 detail; a non-zero attachment count is refused |
| src/game.c | mmo_game_read_mail | retail | the same row walk, including the refuse on a leftover byte |
| src/game.c | mmo_game_read_mail_page | retail | the same 0x97 walk, including the refuse when the leftover is not exactly the count |
| src/game.c | mmo_game_read_mail_detail | retail | the same 0x99 walk |
| src/game.c | mmo_game_read_mail_counts | retail | the same 0x98 walk |
| src/game.c | mmo_game_read_mail_result | retail | the same 0x96 walk |
| src/game.c | mmo_game_write_mail_compose | retail | c2s 0x95, written the way 31914's `f/Ap1.d02` writes a letter with no attachments |
| src/game.c | mmo_game_write_mail_page_req | retail | c2s 0x99, written the way 31914's `f/iR.d02` writes it |
| src/game.c | mmo_game_write_mail_detail_req | retail | c2s 0x96, written the way 31914's `f/f4.d02` writes it |
| src/game.c | mmo_game_write_mail_delete | retail | c2s 0x97, written the way 31914's `f/Tm0.d02` writes it |
| include/game.h | mmo_link_member | retail | the 0xD0 walk, transcribed from 31914's `f/r9.qP1` — U8 present, then S64LE leader, U8 count, then `f/Gc` rows (S64LE id, `QL1`, `Nr1`); 0xD1 is one Gc (`f/dx1.qP1`), 0xD2 two ids (`f/LX0.qP1`), 0xDA the leader (`f/xG.qP1`) |
| src/game.c | read_nr1 | retail | one `f/tK0.Nr1` — U8 count, and when set a type byte then that many m80; the frames are consumed and discarded |
| src/game.c | read_link_member | retail | one `f/Gc` as `f/r9` / `f/dx1` read it — S64LE id, QL1, Nr1 |
| src/game.c | mmo_game_read_link_member | retail | the same 0xD1 walk, including the refuse on a leftover byte |
| src/game.c | mmo_game_read_link_snapshot | retail | the same 0xD0 walk, including the refuse when the leftover is not exactly the count |
| src/game.c | mmo_game_read_link_remove | retail | the same 0xD2 walk |
| src/game.c | mmo_game_read_link_leader | retail | the same 0xDA walk |
| include/game.h | mmo_menu_visibility | retail | the 0x58 walk, transcribed from 31914's `f/AB1.qP1` — U8 shown, then Ew1 when set; only 0 and 1 exist |
| include/game.h | mmo_menu_page | retail | the 0x59 walk, transcribed from 31914's `f/mA0.qP1` — Ew1, U8 present, then a discarded jK1 + Ew1 + byte and a U16LE blob (`f/oM0`) |
| include/game.h | mmo_name_choices | retail | the 0x5A walk, transcribed from 31914's `f/lk1.qP1` — S8 kind, U8 flag, U8 count, then jK1 + utf16 |
| include/game.h | mmo_option_list | retail | the 0x5B walk, transcribed from 31914's `f/Nt0.qP1` — S8 kind, U8 count, then a discarded jK1 + byte and type/sub/five shorts |
| include/game.h | mmo_list_window | retail | the 0x5C walk, transcribed from 31914's `f/B5.qP1` — S32LE id, two U8 page flags, three header bytes, U16LE count, then `f/td` rows |
| include/game.h | mmo_confirm_prompt | retail | the 0xD9 walk, transcribed from 31914's `f/a61.qP1` — U8 visible, then jK1 and two U16LE second counts |
| include/game.h | mmo_menu_prompt | retail | the 0xD6 walk, transcribed from 31914's `f/UU.qP1` — S8 kind, then the tableswitch tail (1–2 a Yr, 3–5 a Yr and a short, 6 a relation list) |
| src/game.c | mmo_game_read_menu_visibility | retail | the same 0x58 walk, including the refuse on an Ew1 that is not 0 or 1 |
| src/game.c | mmo_game_read_menu_page | retail | the same 0x59 walk, including the refuse on an unknown Ew1 |
| src/game.c | mmo_game_read_name_choices | retail | the same 0x5A walk, including the refuse on a leftover byte |
| src/game.c | mmo_game_read_option_list | retail | the same 0x5B walk, including the refuse when the leftover is not exactly the count |
| src/game.c | mmo_game_read_list_window | retail | the same 0x5C walk, including the refuse when the leftover is not exactly the count |
| src/game.c | mmo_game_read_confirm_prompt | retail | the same 0xD9 walk |
| src/game.c | mmo_game_read_menu_prompt_open | retail | the same 0xD6 walk, including kind 6's relation list |
| src/game.c | mmo_game_read_menu_prompt_close | retail | the same 0xD8 walk (`f/CoM8.qP1`) — one Yr byte |
| src/game.c | mmo_game_read_view_scale | retail | the same 0xF1 walk (`f/SI0.qP1`) — one scale byte |
| include/game.h | mmo_digest | retail | the 0xA6 / 0xA7 walk, transcribed from 31914's `f/pg.qP1` and `f/el1.qP1` — U16LE bit count, then a U16LE-prefixed bitset |
| include/game.h | mmo_transfer_begin | retail | the 0xAB walk, transcribed from 31914's `f/gX0.qP1` — S64LE id, S32LE size, U16LE-prefixed signature (`JV.hy1`) |
| include/game.h | mmo_transfer_append | retail | the 0xAC walk, transcribed from 31914's `f/vG.qP1` — one U16LE-prefixed chunk |
| include/game.h | mmo_stream_chunk | retail | the 0x77 walk, transcribed from 31914's `f/cM1.qP1` — jK1 (getLong), U8 last, U16LE-prefixed bytes |
| include/game.h | mmo_image_chunk | retail | the 0xF6 walk, transcribed from 31914's `f/nU0.qP1` — S8 control; when it is not 2, type, U8 index, U8 last, U16LE-prefixed bytes |
| src/game.c | mmo_game_read_digest | retail | the same 0xA6 / 0xA7 walk, including the refuse on a leftover byte |
| src/game.c | mmo_game_read_transfer_begin | retail | the same 0xAB walk |
| src/game.c | mmo_game_read_transfer_append | retail | the same 0xAC walk |
| src/game.c | mmo_game_read_stream_chunk | retail | the same 0x77 walk |
| src/game.c | mmo_game_read_image_chunk | retail | the same 0xF6 walk |
| src/game.c | mmo_game_sync_xor | retail | 31914's `f/JV.tn1` — `{81, -109, 63, -32, 82, 99, 116, -50}` |
| src/game.c | mmo_game_write_digest_empty | retail | c2s 0xA6 / 0xA7 with count 0, written the way 31914's `f/pu.d02` / `f/Kx0.d02` write an empty batch |
| include/game.h | mmo_rentals | retail | the 0x71 walk, transcribed from 31914's `f/zS.qP1` — four bytes, then mode 2's list of two shorts or mode 0's list of whole records |
| include/game.h | mmo_tourney_page | retail | the 0x75 walk, transcribed from 31914's `f/Oa1.qP1` — a tab, a boolean, a page, a total, then JT1 records |
| include/game.h | mmo_tourney_count | retail | the 0x78 walk, transcribed from 31914's `f/sp1.qP1` — a tournament id then two signed shorts |
| include/game.h | mmo_matchups | retail | the 0x7B walk, transcribed from 31914's `f/jo1.qP1` — a U16LE count then bracket slots, the entrant pair only on a set type byte |
| include/game.h | mmo_score_board | retail | the 0xA4 walk, transcribed from 31914's `f/ZT1.qP1` — a category, a discarded int, a count, then rows of Prn |
| src/game.c | mmo_game_read_rentals | retail | the same 0x71 walk, including the modes that carry no list at all |
| src/game.c | read_tourney | retail | 31914's `tK0.v70` field for field, including the two bytes it crosses and drops |
| src/game.c | mmo_game_read_tourney_page | retail | the same 0x75 walk |
| src/game.c | mmo_game_read_tourney_count | retail | the same 0x78 walk |
| src/game.c | mmo_game_read_matchups | retail | the same 0x7B walk |
| src/game.c | read_board_mon | retail | 31914's `tK0.QL1` field for field, including the 10-bit value, the 6-bit second field and the 1023 / 63 absent |
| src/game.c | mmo_game_read_score_board | retail | the same 0xA4 walk |
| src/game.c | mmo_game_write_empty_request | retail | c2s 0x49 / 0x47 / 0x6B / 0x44 / 0x7B, all five empty the way 31914's `f/zx.d02`, `f/zr0.d02`, `f/Od.d02`, `f/pY0.d02` and `f/dK0.d02` write them |
| src/game.c | mmo_game_write_queue_action_tier | retail | c2s 0x4C, written the way 31914's `f/sz0.d02` writes it — the `pm1` byte then that case's own tail |
| src/game.c | mmo_game_write_queue_langs | retail | c2s 0x6C, written the way 31914's `f/ny1.d02` writes it |
| src/game.c | mmo_game_write_tier_select | retail | c2s 0x4A, written the way 31914's `f/Sx0.d02` writes it |
| src/game.c | mmo_game_write_tourney_view | retail | c2s 0x75, written the way 31914's `f/xU1.d02` writes it — the id and the boolean before the short |
| src/game.c | mmo_game_write_tourney_register | retail | c2s 0xC1, written the way 31914's `f/bE0.d02` writes it |
| src/game.c | mmo_game_write_score_board_req | retail | c2s 0x74, written the way 31914's `f/R60.d02` writes it |
| include/game.h | mmo_gm_session | retail | the ZZ record 31914's `f/tK0.kq` builds, all 50 reads in wire order including the 15 it discards |
| include/game.h | mmo_gm_lookup | retail | the 0xA1 walk, transcribed from 31914's `f/sy0.qP1` — a found byte, the session record, a rank, an account block only above rank 0, an optional detail, then U16LE character rows of two strings each |
| include/game.h | mmo_gm_panel | retail | the 0xA2 walk, transcribed from 31914's `f/G7.qP1` — one discriminator byte over the `f/oO` enum and the six bodies it dispatches into |
| include/game.h | mmo_gm_panel_entry | retail | the 0xF7 walk, transcribed from 31914's `f/op.qP1` — a byte, and a label, a value and an int only when it is 0 |
| src/game.c | mmo_game_read_gm_lookup | retail | the same 0xA1 walk |
| src/game.c | mmo_game_read_gm_panel | retail | the same 0xA2 walk, including the three bytes the enum names with no body |
| src/game.c | mmo_game_read_gm_panel_entry | retail | the same 0xF7 walk |
| src/game.c | mmo_game_write_admin_note_add | retail | c2s 0xA2, written the way 31914's `f/QP.d02` writes it — the enum's own byte then that case's tail |
| src/game.c | mmo_game_write_moderation_confirm | retail | c2s 0xA9, written the way 31914's `f/TO1.d02` writes it |
| src/game.c | mmo_game_write_link_invite | retail | c2s 0xD0, written the way 31914's `f/cOm8.d02` writes it |
| src/game.c | mmo_game_write_link_id | retail | c2s 0xD1 / 0xD4, written the way 31914's `f/TP.d02` and `f/KG1.d02` write them |
| src/game.c | mmo_game_write_guild_create | retail | c2s 0x80, written the way 31914's `f/hp1.d02` writes it |
| src/game.c | mmo_game_write_guild_invite | retail | c2s 0x83, written the way 31914's `f/q1.d02` writes it |
| src/game.c | mmo_game_write_guild_leave | retail | c2s 0x82, empty the way 31914's `f/lM1.d02` writes it |
| src/game.c | mmo_game_write_guild_disband | retail | c2s 0x87, written the way 31914's `f/pg0.d02` writes it |
| src/game.c | mmo_game_write_guild_kick | retail | c2s 0x85, written the way 31914's `f/T40.d02` writes it |
| src/game.c | mmo_game_write_guild_rank | retail | c2s 0x84, written the way 31914's `f/QI0.d02` writes it |
| src/game.c | mmo_game_write_guild_motd | retail | c2s 0x81, written the way 31914's `f/xb.d02` writes it |
| src/game.c | mmo_game_write_guild_rank_label | retail | c2s 0x88, written the way 31914's `f/IS.d02` writes it |
| src/game.c | mmo_game_write_guild_perms | retail | c2s 0x86, written the way 31914's `f/uJ.d02` writes it |
| src/game.c | mmo_game_write_guild_log_req | retail | c2s 0x89, written the way 31914's `f/NO0.d02` writes it |
| src/game.c | mmo_game_script_action | retail | 31914's `f/l31` vo0 for m20=false, with the north/south swap the rest of the wire already uses |
| src/game.c | mmo_game_write_shop_buy | retail | c2s 0x23, written the way 31914's `f/Z02.d02` writes it |
| src/game.c | mmo_game_write_shop_sell | retail | c2s 0x24, written the way 31914's `f/ok0.d02` writes it |
| src/game.c | mmo_game_write_item_use | retail | c2s 0x26, written as the captured Potion-on-starter body: U16LE item, S64LE target, S32LE trailer |
| src/game.c | read_skin_set | retail | the SkinSet walk — slot mask, compressed word, and the extra byte the top-bit flag adds per slot — transcribed from 31914's reader |
| src/game.c | read_monster | retail | the monster-record walk, field for field at each field's own width, transcribed from 31914's reader so the walk ends exactly where the client's ends |
| tests/game_test.c | game_tests_run | retail | the `spec` fixture bodies are laid out to 31914's own readers, and the comments name its classes and methods directly (`f/QX.qP1` and four more) |
| tests/login_test.c | login_tests_run | retail | the pinned head is bytes the real 31914 client composed |
| tests/retail_test.c | retail_tests_run | retail | every payload is lifted verbatim from a 31914 client session |
| include/region.h | mmo_region_at | retail | the region roster's membership and the order it is drawn in — Kanto, Johto, Hoenn, Sinnoh, Unova, then the cartridge-free region 10 — from 31914's `f/xq1.java` |
| src/region.c | roster | retail | the same two id sequences as the table itself (`CH0` and `kR`); which rows are selectable and every reason string are ours |
| tests/region_test.c | region_tests_run | retail | the two id sequences it pins are `CH0` and `kR` read straight out of that class |
| include/appearance.h | mmo_appearance_at | engine | graphics ids and the walk-controller set they come from (`generated/object_events_gfx.txt`, `Unk_ov5_021FB97C`); which rows are offered is ours |
| src/appearance.c | catalog | engine | the same graphics ids and walk-controller membership as the table; offered flags and reason strings are ours |
| tests/appearance_test.c | appearance_tests_run | engine | the two default graphics ids (0 and 97) and the walk-controller membership the catalog is built from |
| src/display.c | mmo_display_type_from_wire | retail | the compact type numbering: 31914's own second id per type, `???` at -1 and the seventeen real types packed into 0..16, read out of its type enum |
| src/display.c | mmo_display_string | retail | 31914's catalogue overlay: XML at 110000 / 120000 / 210000 / 220000 wins over the ROM banks those bases fill; the bases were read out of `f/nV0.java` |
| src/display_overlay.gen.h | MMO_DISPLAY_OVERLAY | retail | the 31914 `strings_en.xml` entries at those four bases: Hail as Snowscape, Sturdy's short description, Protean and the rest of the custom 500-block |
| tests/display_test.c | RETAIL_MATCHUP | retail | the 31914 client's own dense type-effectiveness rows and its per-type compact id, read out of the type enum it fills in at class-initialisation time |
| tests/display_test.c | OVERLAY_STURDY_DESC | retail | string 220005, Hail as Snowscape (110258) and Protean (210547), read out of that same catalogue |
| launcher/feed.c | mmo_feed_parse_update | retail | the update feed's document shape and every rule that accepts or drops an entry, transcribed from the retail updater's `FeedManager.parseUpdateFiles` and `Util.sanitize` |
| launcher/feed.c | mmo_feed_should_download | retail | the order a file is decided to be in scope in — the `only_if_not_exists` short circuit, the present-file case that ignores platform, and the absent-file filter — from that updater's `UpdateFile.shouldDownload` |
| launcher/feed.h | mmo_feed_file | retail | the feed's own attribute set and the four document names, which are the retail updater's |
| launcher/launch_gui.c | launch_gui_logingui | retail | the login-window widget tree (username / password side by side, Remember Me, LOGIN, Settings, Exit) and strings 1000–1002, 1008–1009, 1025, read out of 31914 rF0, strings_en.xml and main-widgets.xml logingui. The picture and wordmark are original |
| tests/feed_test.c | feed_tests_run | retail | the two feeds and both detached signatures are the operator's own bytes; see FIXTURES.md |
| tests/surfaces_test.sh | surfaces_test.sh | retail | the four one-sided opcode lists it re-reads out of `SURFACES.md` are the retail client's dispatch tables |
| DIVERGENCE.md | DIVERGENCE.md | retail | the region-to-ROM-to-provider mapping, the five ROM config keys, the ROM labels out of its own string table and every literal the rows are evidenced with, read out of the 31914 client's own classes |
| SETTINGS.md | SETTINGS.md | retail | the 31914 client's config-key namespace by group and its thirty bindable actions with the default key each carries, read out of its own action table and its own keycode names |
| viewer/view_input.c | VIEW_DEFAULT_MAP | retail | the confirm and cancel keys — 31914's KEY_A and KEY_B defaults, which are the opposite way round from the port's |
| src/sprite.c | mmo_sprite_locate | engine | the sprite-archive arithmetic: BuildPokemonSpriteTemplate's default arm transcribed line for line, and the fourteen pl_otherpoke bases read out of that same function into src/sprite_index.gen.h |
| include/view_channel.h | PLATREVAMP_VIEW_VERSION | engine | the frame-page layout, mirrored from the publisher's `pc/include/pc_view.h`; `make viewcheck` compiles the two side by side |
| viewer/view_geom.h | platrevamp_view_upscale | engine | the layout rules, the pen inversion and the EPX/AdvMAME scalers, from `pc/sdl/pcview.c` |
| viewer/view_input.h | view_input_bind | engine | the scancode map's shape, the positional gamepad map and the level-not-event reading, from `pc/sdl/pcview.c`; the confirm and cancel defaults are retail's and declared above |
| viewer/viewer.c | viewer_size_to_frame | engine | the seqlock read, the audio cushion, the layouts and the scalers, from `pc/sdl/pcview.c` |
| viewer/view_ui_game.c | view_ui_game | retail | the whole in-game UI's shape: the HUD bar (`f/x71`, bottom right, 630x42, ten `f/HU` buttons of textWidth+35 floored at 66 by 32, gap 5, border 7), its ten labels and their order (strings 1, 1100–1102, 1116, 1126, 1161, 1471, 2353, 8034), the three popups (`f/NA0.VD`, `.M0`, `f/x71.r81`) entry for entry (1111–1128, 1159, 1649, 2807, 5500, 5670, 7900, 8188, 9150), the frame chrome (`init.xml` resizableframe), four frame sizes (`f/NA0.Kq` 470x320, `.oI1` 485x300, `f/Gx0` 550x370), the social window's tabs, columns and action rows (`f/OA0`; strings 1650–1665, 1682), the player menu's entries in the guest layer's order (`ON0.YC1`, strings 2250–2261) and its removal confirm (1654), the party strip's placement, the HP bar's four fill colours (the mi-hpbar progressImage texels of monster-info.png), the two refusal sentences (3017, 101802) and the default hotkeys (`config/main.properties` `client.controls.gdx.*`). No theme PNG or icon reel is shipped |
| viewer/view_ui_theme.c | view_ui_theme | retail | the default theme's region table, read out of `data/themes/default/gfx.xml` and `gfx_ui.xml`: which sheet each drawn surface is cut from, every cell's xywh, the nine-patch splits, the frame-draggable grid, and the tints the theme applies (`theme.xml` main-color #5db1ff, the hover animation's 0x99 wash, ui-tab's #C5C5C5 rest). The art itself is not carried: the sheets are read at runtime from an extracted retail client the player points the window at, and the window draws primitives without one |
| viewer/view_ui_mail.c | view_ui_mail | retail | the mail screen's shape and its strings: the two boxes and the pager (`f/kW0`, `f/rV0` as a `Cp0(10, 8)` -- ten rows, eight page buttons), the Sender / Recipient / Subject / Date columns and the Read Mail, Delete, Reply, Send Mail, Clear and Re: buttons (strings 5827--5848), the mailbox and unread lines (5839, 5825), the one-way-trade confirm before a send (5903) and the ten answer sentences a compose can come back with (`sj1`'s table is string 5800 + the `Y90` byte `f/oP1` carries). The compose form's three fields are the three strings `f/Ap1` writes |
| viewer/view_ui.c | view_ui_chat_colour | retail | the eleven chat tints: `chat.xml` maps each chat class to a font and `fonts.xml` gives that font its colour |
| mods/platrevamp/src/platrevamp_apps.c | platrevamp_apps_pump | engine | `start_menu.c`'s application-start bodies — StartMenu_Bag, OpenPartyMenu, OpenPokedex (its whole PokedexOverlayArgs fill), TrainerCase and Options — and the frees their exit handlers do, called directly rather than from the start menu's own field task |
| mods/platrevamp/src/platrevamp_pokegear.c, platrevamp_pokegear.h | Pokegear_Init/Main/Exit, PokegearApp_*, PokegearCursorManager_*, PokegearObjectsManager_* | decomp | pokeheartgold src/application/pokegear/main/pokegear_main.c, overlay_100_021E5900.c, overlay_100_021E6914.c, pokegear_cursor.c: the shell -- its two layers and skin sheet, the clock, the app bar's buttons and cursor grids, the touch and key switch between cards, the card-to-card wipe; the package loader and the field glue (the args off this game's avatar, the child process, the Fly hand-off) are ours |
| mods/platrevamp/src/platrevamp_pokegear_map.c | PokegearMap_Init/Main/Exit and the map_* bodies | decomp | pokeheartgold src/application/pokegear/map/pokegear_map.c, overlay_101_021E7FF4.c, overlay_101_021E9270.c, overlay_101_021EB568.c, overlay_101_021ED498.c, overlay_101_021EDCE0.c, fly_map.c: the region plane, its cursor and scroll and zoom, the detail panel and its text, the fly points and the Fly popup; the markings mode, the roamers and the Fly-from-field variant are not carried, and a Fly is this game's FieldTask_ChangeMapChangeFly onto the landing tile |
| mods/platrevamp/src/platrevamp_pokegear_radio.c | PokegearRadio_Init/Main/Exit, the RadioShow_* framework and the twelve shows | decomp | pokeheartgold src/application/pokegear/radio/pokegear_radio.c, overlay_101_021F49F8.c, overlay_101_021F4F34.c, overlay_101_021F57B8.c, shows/*.c: the dial and its hitboxes, the station rule per map, the text printer and jingles, each show's script; the Rocket takeover's signal and the encounter effects are not carried, and the tracks play on this game's player through SndRadio_* |
| mods/platrevamp/src/platrevamp_pokegear_configure.c | PokegearConfigure_Init/Main/Exit | decomp | pokeheartgold src/application/pokegear/configure/*.c: the six skins, the CHANGE/QUIT popup, the swap's two fades; every skin is open and the choice lives for the session |
| mods/platrevamp/src/platrevamp_pokegear_phone.c | PokegearPhone_Init/Main/Exit, the list_*, phone_* and call_* bodies | decomp | pokeheartgold src/application/pokegear/phone/pokegear_phone.c, overlay_101_021EFD20.c, overlay_101_021F017C.c, overlay_101_021F0880.c, overlay_101_021F0F48.c, overlay_101_021F1D74.c, scripts/phone_scripts_*.c, src/phonebook_dat.c: the contact list and its scroll, the Call/Sort/Quit and sort menus, an outgoing call's ring, greeting, lines and hang-up, and each caller's branch folded to the cleared story; incoming calls, the manual sort and every save side effect are not carried |
| mods/platrevamp/src/platrevamp_pokegear_menu.c | PokegearMenu_* | engine | list_menu.c's ListMenu in a standard frame, standing in for HeartGold's TouchscreenListMenu (touchscreen_list_menu.c), whose window and cursor shape it copies |
| mods/platrevamp/src/platrevamp_pokegear_tables.c, platrevamp_pokegear_tables.h, tools/pokegear_tables.py | the generated tables | decomp | pokeheartgold include/constants/maps.h, src/application/pokegear/map/pokegear_map.c (sLocationSpecs), overlay_101_021F79B4.c (gMapFlypointParams), asm/unk_0203BA5C.s (sSpawnMaps), radio/pokegear_radio.c and shows/pokemon_talk.c (the map lists), src/data/map_headers.h (momCallIntroParam), phone/phone_script_defs.c, phone/phone_generic_headers.c (the greetings), src/phonebook_dat.c (the contact banks), phone/scripts/phone_scripts_childhood_friend.c and phone/extra_ethan_lyra_data.c: written by the generator, never by hand |
| mods/platrevamp/patches/src/bg_window.c.patch | CalcTilemapIndexFromCoords | decomp | pokeheartgold src/bg_window.c GetTileMapIndexFromCoords: a 512x512 screen splits into 32x32 blocks only for a text layer; an affine layer with 16-bit entries is one 64-wide map. The engine's copy had the block layout for every type |
| mods/platrevamp/src/platrevamp_fps.c | user_friction, accelerate, air_accelerate, free_step, mouse_scale | port | WinQuake/sv_user.c SV_UserFriction, SV_Accelerate and SV_AirAccelerate, sv_phys.c's gravity, jump speed and step size, cl_input.c CL_BaseMove's speeds and binds, in_win.c IN_MouseMove's m_yaw/m_pitch and sensitivity, view.c V_CalcBob, at PLATREVAMP_Q to this world's units; the collision against tiles and map objects is ours |
| mods/platrevamp/src/platrevamp_quake.c | the weapon, item and damage rules | port | qw-qc/weapons.qc (W_Attack refire times, W_ChangeWeapon and its two refusals, CycleWeaponReverseCommand, W_FireAxe, W_FireShotgun, W_FireSuperShotgun, W_FireRocket, W_FireGrenade, W_FireSpikes, W_FireLightning, W_BestWeapon, W_CycleWeapon, CheatCommand), items.qc (pickup amounts and caps, armour_touch), combat.qc (T_Damage, T_RadiusDamage), client.qc (the landing), WinQuake/sv_main.c PF_aim at sv_aim 0.93; the world they act on -- NPCs, props, tiles -- is the cartridge's |
| mods/platrevamp/src/platrevamp_quake_assets.c | ANORMS, mdl_parse, box_parse, spr_load, pic_load, platrevamp_qmdl_draw_view | port | WinQuake/anorms.h (the normal table, verbatim), modelgen.h/r_alias.c (the MDL layout and onseam), spritegn.h/r_sprite.c, bspfile.h (BSP29 faces and texinfo), wad.c (W_GetLumpName), sbar.c layout positions and Sbar_DrawInventory's counts, draw.c Draw_Character over CONCHARS, console.c Con_DrawNotify; drawn through this engine's geometry commands rather than Quake's renderer |
| mods/platrevamp/src/platrevamp_quake_sound.c | parse_wav, platrevamp_qsound, platrevamp_qmusic_map | port | WinQuake/snd_mem.c GetWavinfo and snd_dma.c SND_Spatialize (ATTN_NORM over sound_nominal_clip_dist), cd_audio's looping track per level; the mixer is a host overlay on this port's ring and the Ogg decoder is stb_vorbis (mmo/third_party, public domain or MIT) |
| mods/platrevamp/src/platrevamp_quake_pak.c | open_pack, open_install | port | WinQuake/common.c COM_LoadPackFile's pack format and COM_AddGameDirectory's pakN order |

## Declared without an in-place marker

Some carried content cannot hold a comment. It is declared by path prefix
instead, and everything under the prefix is covered.

| path | origin | why no marker |
|---|---|---|
| mods/platrevamp/patches/ | engine | a unified diff is engine source by construction — its context and removed lines are the port's own code, and a leading comment line is not something `patch` is guaranteed to skip |

## Exempt

- exempt: ORIGINS.md — the ledger; declaring it in itself is circular
- exempt: DISPLAY.md — the register of what display data has a source and what has none; naming which of the four candidate sources holds a type table is the page's whole content, and it carries none of them
- exempt: include/display.h — describes what the retail client's type space does and does not contain, so a reader knows why the eighteenth type traps; the numbering it describes is carried in src/display.c, which is declared above
- exempt: ASSETS.md — the register of what this client has art for and what nothing here has any; it names the retail client to record what that program ships and where it reads the rest from, and carries none of it
- exempt: ANIM.md — the register of what this engine can play as a move animation and what authoring one would cost; it names the retail client to record that that program does not play these scripts, and carries none of them
- exempt: include/sprite.h — describes what the retail client's asset sources are and are not, so a reader knows why a species past the cartridge's last is refused unless an overlay grew the archive; the arithmetic it fronts is carried in src/sprite.c, which is declared above
- exempt: Makefile — its comment on `display_gen_test.sh` says which of the two type-table checks the retail client is the oracle for; a build rule reaching for no retail content
- exempt: tests/display_gen_test.sh — re-derives the type and data tables from the engine, and the overlay from the 31914 catalogue when that file is present; it names the retail client to say which half it is checking
- exempt: tools/gen_display_data.py — writes the engine fill and, when pointed at it, the 31914 overlay; the carried strings land in src/display_overlay.gen.h, which is declared above
- exempt: launcher/feed_verify.c — RSASSA-PKCS1-v1_5 over SHA-256 is RFC 8017's, and the DigestInfo prefix in it is that document's own; it names the retail client only to say whose feeds the result is tested against
- exempt: FEED.md — the register of what the front door checks before it forks and what it deliberately does not do; it names the retail updater to record where the format came from and which two of its answers are not copied
- exempt: PACKAGE.md — the allowlist for a `make package` folder; it names the 31914 client only to say its bytes stay out of the tarball, and carries none of them
