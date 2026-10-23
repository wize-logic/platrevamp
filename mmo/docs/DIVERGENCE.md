# Where the retail client's answer does not transfer

<!-- origin: retail | DIVERGENCE.md — the region-to-ROM-to-provider mapping, the
     ROM config keys and labels, and every literal a row is evidenced with are
     read out of the 31914 client's own classes and shipped data; see ORIGINS.md -->

This project treats the decompiled PokeMMO 31914 client as the specification for
what a client **sends and expects**, and that is right: the wire is retail's, and
where our server disagrees the server is what gets corrected.

It does not follow that retail's answer to any *other* question is ours. Retail
is a rewritten engine with no decompilation of the games behind it, so it finds
every table, sprite, tileset and song at an offset inside a cartridge image the
player supplies. This client is the game's own code, built from a decompilation,
drawing out of a ROM it builds itself. Most of what retail does about assets,
maps, rendering, text and sound follows from the first sentence and answers a
question we do not have.

So this page exists to stop "the retail client does X" from being an argument on
its own. It is the sibling of [SURFACES.md](SURFACES.md) — that page is where
retail *is* the specification, this one is where it is not — and it is the place
the earlier registers point when they refuse to copy something.

**The test, applied to every row below.** Two questions, and either one is enough
to disqualify the argument:

1. **Does X follow from retail having no decompilation?** Its offset tables, its
   five ROM slots, its ROM-corruption dialogs and its per-ROM-build fallbacks are
   all the same answer to a problem we solved differently at build time.
2. **Is X dated?** 31914 is frozen here on purpose ([FIXTURES.md](FIXTURES.md))
   and is a pre-Fairy build against a protocol the live servers moved past. An
   absence in it can be an absence in 2023 rather than a decision.

What is left after both — the wire, the screens, the key defaults, the feed
format — is retail as specification, and the last two sections say so.

## How this was measured

The frozen 31914 jar, extracted and decompiled, in the lab tree that is not part
of this repository — third-party bytes, gitignored, and nothing in the build
reads from them. Every retail claim below names the class and the literal it was
read from, so re-checking one is a grep in that tree. Our side is read out of
this repository. `tests/divergence_test.sh` re-checked that half on every
`make test` until 2026-08-20; the doc-consistency suite was removed then, so the
anchors below are a reading list rather than a gate.

Nothing here is inferred from a name. Where a reading is incomplete it says so.

## Retail reads five commercial ROMs; that is the root of nearly all of it

`f/eR0.java` is the client's config class, and it declares **five** ROM path keys
— `client.roms.fr`, `client.roms.em`, `client.roms.nds`, `client.roms.nds2`,
`client.roms.nds3`. Its own UI text names them (`data/strings/strings_en.xml`,
string ids 90–94): **Fire Red, Emerald, Black/White, Platinum, Heart
Gold/SoulSilver**. `f/Zm.java`'s import switch assigns slots 0–4 in that order,
and labels slot `i` with string `90 + i`. `f/l21.java`'s `bP0`/`fG` dispatch then
reads back which provider serves each **region id on the wire** — the same id
space `common/enums/Region.kt` already carries on our side, and the same one
`src/game.c`'s `load_map_is_nds_region` splits:

| region id | region | ROM slot | provider class |
|---|---|---|---|
| 0 | Kanto | Fire Red | `Ve0` (GBA, offset-driven) |
| 1 | Hoenn | Emerald | `Ve0` (GBA, offset-driven) |
| 2 | Unova | Black/White | `f/ZH.java` (NARC) |
| 3 | Sinnoh | Platinum | `f/CoM2.java` (NARC, named paths) |
| 4 | Johto | Heart Gold/SoulSilver | `f/kl.java` (NARC) |
| 10 | "PokeMMO" (string 250010) | **none** | its own `.pm3d` map files |

Region 10 is the one row with no cartridge behind it, and `f/l21.java`'s `fG`
answers `true` for it before it looks at anything.

The two GBA providers are driven by three layers, and the 2026-08-18 re-read
found the first one is more interesting than this page said. `f/A41.java`
registers two parent tables (`BPR`, `BPE`) and **eleven** builds under them —
Fire Red USA v1.0 and v1.1, plus FR and Emerald in French, German, Spanish and
Italian — against `f/ZD0.java`'s numbered offset slots, 151 named constants
running to id 155, and a slot does not hold a number. It holds a resolver: a
literal address (`f/Jy1.java`), a GBA pointer to dereference (`f/et1.java`), or a
**byte-signature scan of the whole ROM with `XX` wildcards** (`f/hW.java`;
the patterns, such as `CE204000844203D9004803E0`, are registered in
`f/A41.java`), memoised after the first hit. On top of that `f/DK.java` is 993
lines of literal per-build overrides, **867** of them — 77 slots for each of the
five Fire Red builds and 81 for each of the five Emerald ones. And under both, `data/offsets/`'s nine
`.dat` files are **not** per-build address lists: each is a 4-byte game code, a
version byte, a count and that many `(int,int)` pairs, the key sets are
*near-identical within a family* (3,600 keys common to all five Fire Red files
out of a union of 3,608; 6,160 of 6,161 for Emerald) while the values differ, and
the two USA v1.0 builds have no file at all. They are **rebase maps from a
reference build to one localisation**. All of that is what a program does when it
has no source for the thing it is reading — but it is a considered answer to that
problem, not a pile
of constants, and the signature scan in particular is the part worth knowing
exists. The three DS providers need none of it: `f/ZH.java` and `f/kl.java` are
lists of `/a/0/0/4`-style archive numbers, and `f/CoM2.java` reads Platinum's by
name (`/poketool/trainer/trdata.narc`).

**We have the sources those offsets are guesses about.** The engine's `res/` is
the data, `mmo/data/DATA_SOURCES` pins the decomp checkouts the server reads the same
tables out of, and the ROM this client draws from is one this project builds. No
row below is about retail being sloppy; each is about it paying a cost we do not
have to pay, and arriving somewhere we should not follow by default.

## The rows

| question | retail's answer | why it does not transfer | ours |
|---|---|---|---|
| where game data comes from | five player-supplied retail cartridges, read at runtime by offset or by NARC path | it has no decompilation; we do, and `res/` plus the decomp trees are the same data with names on it | the engine's own build output, and `mmo/data/TABLES` / `mmo/data/DATA_SOURCES` on the server side |
| what bounds drawable content | whichever ROMs the player imported — up to Gen 5, from the Black/White reader | the ceiling is a property of the player's disk, not of the program; ours is a property of the archive we built, grown by a runtime overlay | the built ROM's archive member counts, refused past the live end (`src/sprite.c`) |
| map geography | three generations of map format at once, because three generations of ROM are open | the wire keeps the region/bank/map triple that comes from, and we carry it verbatim — but drawing a GBA map body is a second interpreter, not a consequence | one region drawn, the triple carried as sent (`include/game.h`, `include/client.h`) |
| the renderer | libGDX over LWJGL — GLFW, OpenGL, OpenAL, twelve GLSL shaders in `data/shaders`, `client.graphics.width` defaulting to 1024x768 | it wrote a renderer, so resolution and field of view are its own free parameters; ours are the DS hardware's, emulated — a wide frame is a wider 3D frustum, not a bigger 2D engine | a 256x192 dual-screen frame page the window scales; 16:9 publishes 340 columns and the extra ones are 3D-or-black (`include/view_channel.h`) |
| text drawing | FreeType over `NotoSans-Medium.ttf` / `NotoSans-Bold.ttf` (`f/Kd.java`) | there is no DS glyph bank in that program to be bound by; there is in this one, and the seven-character name field is a real constraint here | the engine's FONT_SYSTEM 16px cell, blitted onto host surfaces (`mods/platrevamp/src/platrevamp_font.c`); not a second 5x7, not NotoSans |
| UI text | its own string catalogue, `data/strings/strings_*.xml`, ten languages beside English | a rewritten client has to carry its own UI text; ours resolves a server text id into the engine's own banks | `src/idmap.c`'s bank/entry mapping — **and see below: this is one retail may be right about** |
| music | two ROM-native players it ships as native libraries: `Agbplayj` for GBA sequences and `Sseqj.loadSDAT` for the DS ones (`f/ze.java`) | it needs a player because the music is inside somebody else's binary; the port already plays the DS sequence data | the engine's 16-channel sequence mixer (1013 named sseq); `music`/`sfx` 0–100 scale its players (`platrevamp_mixer.c`). Pan 0–127 is the positional bound |
| the front door | a signed update feed and an in-place patcher over its own installed files | it distributes binaries and must update them; we verify an install and deliberately do not fetch (SETTLED §46) | `launcher/feed.c` verify-and-refuse, `mmo/docs/FEED.md` |
| a region the player cannot enter | dropped from the list: `C6.java` walks `xq1.CH0` and only adds a region its ROM dispatch answers for, so an unimported region is simply not there | it is choosing between worlds a player already owns; we are choosing between worlds that exist and worlds that are not built, and a list of one says the wrong thing about what this is | every region is listed and greyed with the reason it cannot be picked (`src/region.c`), and a join into an undrawable one ends in that sentence rather than an empty map |
| what a character looks like | twelve cosmetic slots composited over a custom mesh (hair, hat, top, …) | it wrote those garments; this engine draws one object-event sprite per body, with a palette baked into the texture, so a slot's type and colour have no picture here | gender picks a trainer model; a type at or above 512 is our catalog index into the sprites the engine already ships (`src/appearance.c`); types below that are kept and not drawn. **Four of those sprites are withheld**: the swimmers and the tubers are drawn to a waterline and have no legs on land, which no engine field distinguishes -- they share a walk controller, a billboard model and a flags row with every body that walks -- so the list is a measurement, all 117 rows seated on pavement and photographed (2026-09-07). They are undrawable as well as unoffered, so a character already wearing one falls back to their gender's trainer. **And an animation a body does not have is skipped rather than read.** The engine gives the player a different graphics id per state (bike, fishing, the Poketch, saving) while every catalog body carries `BILLBOARD_FRAME_SEQ_GENERIC_WALK`, four animations, one per facing; `Billboard_GetAnimAt` is `anims + index` with no bound, so wearing a body used to mean either being replaced by Lucas for the whole action or reading off the end of a four-entry table. The body now stays for every state but surfing (a mount owns that sprite), and the animation gives way instead: a run is its own facing's walk, because the engine's own tables make it exact -- walk is `{0,1,2,3}` and run is `{4,5,6,7}` over the same four facings -- so they walk at the speed the movement action already set, and a cast or a hop, which has no walk underneath it, is simply not played (`patches/src/billboard.c.patch`, `mods/platrevamp/src/platrevamp_boot.c`) |
| content of its own | a second, non-cartridge pipeline: `data/maps/*.pm3d` (`f/pD1.java`) | this one is a precedent to follow, not to reject — see below | packages under `mmo/mods/` (hub, bodies, sprigatito, imports); the C plugin stays `mmo/mods/platrevamp`. How a package is released is still open |
| which cartridge is required | **Black or White, and only that one**: `f/l21.java` sets its "no usable ROMs" flag and returns the moment that slot is empty, because `/a/0/0/4` is where every Pokemon picture in every region comes from. The other four only add their region | our species art is in the image the player builds, so the question does not arise; what does transfer is that a missing source should name the thing it makes undrawable rather than failing at boot | every region listed and greyed with its reason (`src/region.c`) |
| what Platinum is for | a **region**: 32 named paths — maps, `build_model`, `mmodel`, `zone_event`, `map_matrix`, `land_data`, items, trainers, text, font, SDAT — and `pl_pokegra`/`pl_otherpoke`/`pl_poke_icon` never opened at all | we build that cartridge, so it is our whole world and our species source both; retail's split is a consequence of owning five and needing one to be the modern one | one image, every archive |
| adding a map to a region it did not author | ships the **target format raw** in the mod zip — `world_map_headers/<bank>.<map>.bin` and `world_map_footers/<region>-<id>.bin` for the GBA regions, `maps/<id>.tmx` (Tiled XML) for its own region 10 | writing the target format directly is exactly what our cook does; the transferable half is that an authored map is an *editor's* output plus a record, not a converted foreign map — which is also why `MAPFORMATS.md`'s converter question stays closed | `content/maps/<name>/` + `records/maps/` (17.4) |
| confirming a character deletion | the character's own name, typed into a box: "Please type the name of the character you want to delete" and "Please type \"{01}\" in the box below to confirm deletion" (strings 1065–1068) | a typed confirmation needs a keyboard that is always to hand; ours is a 3,358-line overlay that tears the screen down and builds it again, and putting one between a player and a row they may have only mis-selected is worse than the misselection | two menus, both away from the list and both naming the character: PLAY AS / DELETE, then KEEP / DELETE with the cursor on KEEP (`src/creator.c`) |
| a name inside a line of dialog | nothing: retail's four message-arg tags (`f/iq1.qP1`) fill a species or a creature slot, and its own text is a catalogue it writes with the name already in it | a DS line is the cartridge's, and it addresses its names by slot — `{STRVAR_1 3, 1, 0}` is slot 1, filled by a `BufferPlayerName` / `BufferRivalName` the cartridge answers off its save. The save is this server's, and no tag retail has can carry a name, so this is one the wire had to grow rather than one it can be corrected to | a fifth tag on the same list: a U8 slot and one UTF-16 name, formatted into the line by the engine's own `StringTemplate` (`include/game.h`, `mods/platrevamp/src/platrevamp_dialog.c`) |
| who runs a cutscene | the **server**: 31914 has no "run script id" packet at all — its server sends a box (s2c 0x21), a movement sequence (0x0D) and a script lock (0x0E), and the client only ever replies to one | this is the one row where retail's wire is right about retail and wrong about us. Its client is a rewrite with no game code in it, so a cutscene *has* to be sent; ours is the game's own code and already carries the VM, the **1,124** bytecode files and the **800**-command dispatch table that ran the cartridge's scenes. Re-deriving those scenes as server primitives meant a primitive per command and re-learning every engine rule about movement types, spawn rows and task state one bug at a time — see the register in `SCRIPTS.md` | the client's own VM runs the scene, and the server keeps the record: a seat (s2c 0xCB) ahead of the map and a report (c2s 0xCB) of what the VM wrote, with a warp arrival on 0xCC and, on 0xCD, the session saying which of the two is running the scene at all — a client with no VM leaves them to the server, which is how the headless CLI used to reach a cutscene at all. That corpus was deleted on 2026-08-20 and 0xCD now only ever says "mine"; the packet stays because the question is real and a second client will ask it again. Three opcodes in the 0xCB–0xCF block, which is ours (`include/game.h`, `mods/platrevamp/src/platrevamp_script.c`, `server.game/.../LocalScriptService.kt`). What a scene *grants* — party, bag, money, badges, a trainer battle — stays the server's and keeps its own wire, but read that carefully: the wire is ours and the *number on it is the client's*, because the grant is a report like everything else in the block (`BagDelta`, `MoneyDelta`, `ScriptGrant`, `BattleOutcome`). Nothing arriving there can be verified while a claim carries no script id, and that is the thing to fix next: the same bytecode the map generator already reads names, per script, the flags, items, money and species that script may touch, and the client's `ScriptManager_Set` hook is handed the id and drops it. Until then what holds is the shape of honest play. Every gain is counted against a per-character window (`GrantBudget`); experience is held to the band its reported level names, so a row cannot stand still and put two billion behind it; levels, contest conditions and Super Contest ribbons spend from that window too, the last two because a contest is scored against other players rather than against the game, and one packet used to take every condition to its ceiling and claim the whole ribbon set; a monster may only move the way a fight moves it and never past the hp its stats allow; a report is read once per monster and only as wide as the client's own reporter will send; an item id has to be an item; and cash moves as a delta inside the store's own update rather than as a total worked out beside it, which is what let a report undo a purchase it overlapped |
| the registered key item | lives in the cartridge Bag and never crosses 31914's wire, because that client keeps its own bag UI and its server owns the save | here the bag is a display of the server's and the save is the server's record, so a register that stays client-side lasts exactly one session -- the first bug report the public tracker ever got about persistence | a report (c2s 0xDC) when the bag screen registers or clears, and an absolute seat (s2c 0xDD) behind the bag at join. One body both ways; two ids because DD-DF spent the last ids free in both directions of both tables (`SURFACES.md`). The server refuses a register of anything but a key item the character holds (`server.game/.../LocalScriptService.kt`, `Items.kt`) |
| a save file coming back online | **nothing**: 31914 has no offline play. Its save IS the server's record and its client holds no game state of its own, so there is nothing on that wire to carry a file in either direction | offline play is the whole of the release the owner set on 2026-09-03, and the two homes it creates need one crossing each: a session written out to a save file (`OFFLINE.md` O2) and a save file offered back as a character (O3). The second is a whole character at once -- six in the party, eighteen boxes of thirty, a bag, the Pokedex and thirteen other engine save blocks -- and no packet on either wire is that shape | **one blob in numbered pieces, c2s 0xCA, answered once on s2c 0xCE.** The client reads its own save with the engine's own getters and writes the pieces' contents down beside it (`mods/platrevamp/src/platrevamp_import.c`, `src/offline_import.c`), so what a player can inspect on disk and what crosses the wire are one encoding. Nothing in it is trusted: every field is what the FILE said, and `server.game/.../OfflineImportLegality.kt` is the only thing that decides what any of it means. Two ids for one exchange, the same split `RegisteredItem` makes and for the same reason -- no id is free in both directions of both tables, so the report takes one 31914's c2s table leaves free and the answer one its s2c table leaves free, and neither is in retail's s2c 06 / E0-EF entity-update family. **The same pair carries two more blobs and no third id**: the chain of session records offered as evidence for a save (`OFFLINE.md` O6), and the offline copy a session sends as it leaves so the server holds the image that chain starts from, each open with their own four-byte magic, so which blob has arrived is read off the joined bytes rather than off a discriminator the transport had to carry |
| a compressed archive member | decompressed inline by the reader when byte 0 is `0x10`/`0x11` (`f/Mq1.java`) | not a divergence, a confirmation: `MI_UncompressLZ8` does the same on our side, so compression is not what stops the Gen 5 import (`ASSETS.md`) | the port's own `MI_UncompressLZ8` |
| who computes a PvP battle | the **server**: 31914's duel is one server-side simulation streamed to two presenters — its client draws a fight the way it draws any other battle-event stream, and there is no link battle on that wire at all. The *offer* is retail's: a yes/no in front of the challenged player (s2c 0x50, c2s 0x16, s2c 0x51), and only an accept starts anything | the same reason as the cutscene row: its client has no game code, so a fight *has* to be computed for it; ours carries the engine's own link battle — one side (net id 0) runs the whole simulation and the other presents the message stream it emits, the way two linked DS systems fought. Re-deriving Gen 4's damage arithmetic in Kotlin was the alternative, and the server-side turn engine that exists is the measured cost of it | the challenge trio is spoken as retail sent it; an accepted one opens `BATTLE_TYPE_LINK` on both clients, seated by 0xC6 (which net id you are, the opponent's party, and the body they walk as, so the trainer across the field is the person you challenged rather than the game's own player) and carried by 0xC7 — the engine's own link traffic relayed byte-for-byte, with the server as the wire and the recorded result the only thing it reads (`include/game.h`, `mods/platrevamp/src/platrevamp_link.c`, `server.game/.../DuelService.kt`). No experience and no HP writeback: the engine's own link-battle rule, kept. Sessions without the engine fall back to the server turn engine |
| talking to another player underground | **nothing at all**: 31914 has no Underground. Its wire has no packet for the place, and no screen of its client draws it | the cavern is the engine's, and so is everything in it — the map, the mining walls, the traps, the bases and the twenty source files that drive them. All of that is a link session with a map: each action is a comm command the console sends and receives back, and a console alone loops them to itself, which is how every solitary part of the place already works here. The parts that are *about another person* are the ones where that loop has to reach a second machine, and pressing A on somebody is the first of them | the retail arbitration, with this server as the console that does it: it is the only party holding both players' positions, so it recomputes who is on the tile and answers with the engine's own `enum TalkResult` (0xC9, `KIND_REQUEST`/`KIND_RESULT`). The conversation that opens — the Trainer Case exchange, a good given away, a question asked and answered, the goodbye — is not reimplemented: the two engines drive each other with five broadcast commands (75, 76, 78, 80, 82) and those cross verbatim on the same opcode, unread, exactly as a link battle's blobs do. One byte is put into the reader's frame on arrival, the recipient net id, because both ends of a pairwise conversation call themselves 0 (`include/game.h`, `mods/platrevamp/src/platrevamp_underground.c`, `server.game/.../UndergroundTalkService.kt`). 0xC9 is the last of the three ids free in both directions of both tables and outside retail's s2c 06 / E0–EF entity-update family |
| fishing | **nothing**: 31914's client has no rods, and its server rolls every wild encounter off a step | the engine's own fishing is a minigame wrapped round a roll it makes before the line is cast (`overlay005/fishing.c`, `WildEncounters_TryFishingEncounter`: the rod's table rate out of a hundred, a slot by the rod's weights), and here every wild roll is the server's, from the same tables it already serves for all three rods | the roll stays the server's and the minigame stays the engine's: the cast goes up with its rod, the server checks the facing tile is water and the rod is in the bag, rolls, HOLDS what bit and answers only whether anything did; the reel-in that lands asks for the battle the hold becomes, and a fish that got away drops it. Four kinds on 0xC9 (`KIND_FISHING_CAST`, `_HOOKED`, `_LOST`, `_VERDICT`), because that is the one bidirectional opcode we own with a kind byte to spare (`mods/platrevamp/src/platrevamp_fishing.c`, `patches/src/overlay005/fishing.c.patch`, `server.game/.../EncounterService.kt`). The lead's Suction Cups and Sticky Hold doubling is not carried yet |

| where a follower Pokemon may walk | **the wire does not say, and whether its client decides is unread.** 31914's `LoadEntity` carries a follower — flags bit `0x04` and a `followerDexId` — and there is a `FollowerAdvance` (s2c `0x2B`) beside it, so *that* a player has one and *which species* are both retail's and are spoken as retail sends them. Nothing on that wire is a per-map rule, and this project has not read 31914 for one of its own | HeartGold has the rule as a map-header field, `MapHeader_GetFollowMode`, with three values (prevent / height-restrict / allow) — and Platinum's map headers have no such field, nor does `pc_modfs_map_header`'s twenty columns. So there is nothing to port and nothing on the wire to obey: the question has to be answered here or not at all, and left unanswered a Steelix walks into a Pokemon Centre | **a ported map answers in its own game's words, and only this game's maps keep a rule of ours.** HeartGold's `followMode` is two bits on every one of its map headers and it crosses per source header (`tools/portfollow.py`), so a ported map prevents a follower, height-restricts it, or allows it exactly as its own cartridge says — 42 of them take none at all and 320 take only the small ones, which no predicate was going to arrive at. The Bell Tower's refusal of a Diglett and a Dugtrio rides the same byte. A map of THIS game has no such field for one to be ported into and keeps a rule that is ours, shaped like the source's byte: prevent in the union room, the two colosseum rooms, the Battle Tower's six rooms, the hall of fame and the global terminal's floor (the kinds of room HeartGold prevents in), allow outdoors and in a cave, height-restrict everywhere else (`platinum_follow_mode`, `mods/platrevamp/src/platrevamp_follow.c`). Large-or-small is the cartridge's own tp_param byte, carried per sprite, which is what `FollowMon_GetSizeParamBySpecies` reads there. The Underground needs no clause: it is its own application and not a field map |
| what a follower LOOKS like | **a dex id, and that is the whole field.** 31914's `LoadEntity` says which species walks behind a player (flags `0x04`, `followerDexId`, S16) and says nothing else about it: no form, no gender, no shiny bit. So a Rotom is a Rotom in whichever of its six shapes, a female Pikachu wears the male coat, and a shiny one is drawn ordinary | HeartGold picks the picture with all four (`FollowMon_GetSpriteID` takes species, form and gender; `FollowMon_SetObjectParams` takes the shiny bit), and the art carries them: a species owns a RUN of consecutive sprite ids for its forms and its female coat, and every member ships two palettes, normal and shiny. The package this client fills carries all 566 of them plus a second band for the shiny coat, so the client is ready before the wire is | **a flag bit of our own, `0x20`, and it goes LAST.** Three more bytes -- form, female, shiny -- behind every one of retail's conditional trailers, so a retail packet still decodes byte for byte and `retail_test.c`'s own capture is unmoved. Absent, all three read as zero, which is the ordinary male non-shiny coat: the picture retail would have drawn. `MapLoadService` fills them from the party record and derives the gender the cartridge's own way, off the low byte of the personality against the species' gender ratio |
| which party member follows | **the first one.** 31914's server sends `party.first()` and its client has no rule of its own | HeartGold's is the first that is not FAINTED, and -- when the whole party has fainted -- the first that is not an EGG, so a trainer who has just blacked out still has somebody behind them (`FollowMon_InitMapObject`). A party of nothing but eggs has nobody | HeartGold's, on both halves: the server picks the follower it publishes that way (`MapLoadService.followerOf`) and the client seats its own that way (`platrevamp_follow.c`). The two agree because they implement one rule, not because either tells the other. **One trigger is ours:** HeartGold asks the question only when its own party menu closes, and here the party can change with no menu at all (a trade, a box move, a faint the server settled), so the client asks once a settled frame whether the lead is still the seated one and, when it is not, runs the source's own two answers (`FollowMon_ChangeMon` on an existing object, `FollowMon_InitMapObject` for none) |
| a peer's follower, moving | **`FollowerAdvance` (s2c `0x2B`), which is registered and never sent.** The packet exists on 31914's wire -- entity id, step, direction, a flag -- and this server has no sender for it, so nothing on the wire ever says where somebody else's Pokemon is standing | HeartGold has no peers at all. Its own follower rides `MOVEMENT_TYPE_FOLLOW_PLAYER`, whose move task watches the LOCAL avatar (`MapObjectMan_GetPlayerMapObject`), so the engine's answer cannot be pointed at anybody else | derived from the steps we already have. A peer's follower steps onto the tile that peer was standing on before its last step, at the pace that step was timed at -- which is `sub_02069D8C`'s rule with the target swapped, and the client already tracks every peer's rendered tile. `0x2B` would be accepted as a correction the day it is sent; waiting for it would mean a Pokemon that only moves when the server remembers to mention it |
| how many followers are drawn at once | **no ceiling, because no peer of 31914's draws one.** Its wire says a player HAS a follower and its client is not read to draw one | not a question HeartGold can be asked: one player, one follower | ours, and it is a texture ceiling rather than a taste. Twelve remote players cost the overworld's texture pool two slots, because a crowd wears one of two trainer models and the pool is keyed by graphics id; twelve of their followers cost up to twelve, because no two players carry the same Pokemon. The pool was 32 and the map keeps `preload + 3`, so eight was the number a busy map could pay for; the pool is 64 since 2026-09-11 (`PC_FIELD_TEX_SLOTS`, asked of the port at boot, with bank D under the field's textures beside it; the six looks needed both) and the eight is now the client's own cull, `PLATREVAMP_PEER_FOLLOWERS_DRAWN`, left where it was because raising it is a taste question now rather than a ceiling. The thirteenth peer still walks, alone -- and a follower is refused BEFORE a player is, held to the crowd's own object reserve plus room for every player who could still arrive (`platrevamp_boot.c`) |
| talking to your follower | **nothing.** 31914's client has no follower on its map at all, so there is nothing to press A at | HeartGold's whole answer is DATA, and it crosses: a condition table (`a/2/2/0`, one world table of 70 rows and one of 30 per map section) whose rows say "if the mood is this and the tile is that, say reaction N"; 1,023 reactions (`a/2/2/1`) of up to five steps of animation, cry, emote and line; 108 animations (`a/2/2/2`); a per-species category byte (`a/2/3/1`); and 759 lines (msg_0265). The interpreter is derived from `Task_FollowMonInteract` and the six routines under it | carried whole and interpreted (`platrevamp_follow_talk.c`, `tools/portfollow.py --talk`). **Three things this game cannot answer for, and none of them is defaulted quietly:** the POKEATHLON stat 96 rows ask about does not exist here, so the answer is "none" and those rows never fire; the five SHINY LEAF reactions say their line and hand nothing over, because `MON_DATA_SHINY_LEAF_A..E` are not data this game's Pokemon carry (the accessory reward does land -- this game has a Fashion Case); and a HeartGold STORY FLAG, which 208 rows are gated on, reads as SET, because the world here is the one after the story (`mmo/data/STORYEND`) and this client's own flags are a different numbering answering to a different authority. The fourteenth thing a step can name, the EMOTE, is its own row below |
| a follower's mood | **nothing**: no field of 31914's record is one | `MON_DATA_MOOD` is 187 in HeartGold, is stored on the monster, moves one step towards neutral every field frame and is what half the talk's condition table reads. Platinum has no such field | kept where HeartGold keeps its own bookkeeping rather than added to the record. `FieldSystemUnkSub108` is allocated with the field, remembers one (species, personality) pair and RESETS the mood to zero the moment the lead is a different Pokemon -- so a mood never outlives the lead it belongs to, and a static with the same three fields has the same lifetime. No save block, no column, no wire |
| a follower on a bike, or on the water | **nothing**: no packet of 31914's says a follower is put away, because its client draws none | HeartGold recalls it into its ball when the bicycle comes out (`ov01_02205D68`: the palette goes white, the picture shrinks toward the player over four frames, the ball plays, the object is hidden) and sets it back down under the player, in its ball until the next step, when the bicycle goes away; on the water it hops in behind the player (`ov01_02205EE0`) or is recalled, and rides hidden in lockstep (movement type 0x38) until the shore, where it is put back under the player facing south. A map entered on the bicycle or the water seats it hidden in lockstep (`FollowMon_InitMapObject`'s CYCLING and SURFING arms) | HeartGold's, whole: `platrevamp_follow_move.c` carries the recall and hop-in tasks and the lockstep type, hooked where the source hooks them (the bicycle's mount and dismount, the surf task's start and the walk state's return). Both games number the player's states the same way (walking 0, cycling 1, surfing 2) |
| a scene that wants the follower out of the way, or moved, or asked about | **nothing** | HeartGold's scripts drive the follower with twenty commands of their own (596..609, 698, 727, 729, 730, 783 and `ScrCmd_109 253, N` for its three gaits): park it, let it go, put it beside the player, face the player, hop into the ball for a heal, swap places, ask whether it is out or large or which slot it is, and hide it for a scene (`SetFollowMonInhibitState`, cleared by every warp). The fold used to DROP them, so a ported scene played with the Pokemon standing wherever it was | **HeartGold's, on opcodes this game never used.** Its command table has twenty `ScrCmd_Unused_*` slots no script of this game reaches (4..0x10, 0x13, 0x17..0x19, 0x6A, 0x6E) and no HeartGold script uses those numbers, so `tools/gen_scripts.py` pairs each follower command with one (`PLATREVAMP_ROWS`, the widths HeartGold's) and `patches/src/scrcmd.c.patch` gives the slot the follower's body (`platrevamp_follow_move.c`). Not 0x2A: that "unused" body is `SetOrCopyVar`'s and the fold emits it. **One answer is this game's rather than the cartridge's:** `FollowerPokeIsEventTrigger` (698) asks whether a party member is the Pichu, Celebi or Arceus of a Wonder Card, and no Pokemon here carries Wonder Card metadata, so it answers no, which is what a party without one answers there too |
| the bubble over its head | **nothing**: 31914 draws no follower and no emote over anybody | HeartGold pops one of FOURTEEN bubbles above a follower while it talks -- a heart, a question, a silence, a temper -- through its own field-effect renderer 18: one model, one four-step frame sequence, and fourteen two-texture sheets (`a/1/0/3` members 130, 150 and 2..15). This game has TWO, `!` and `!!`, and they are not two of those fourteen | the fourteen PICTURES cross and the MOTION does not, because the motion is already here and is already HeartGold's: `ov5_021F5F24` and `ov01_02203CB8` are the same routine with the same constants -- created hidden, shown on the third frame with the same sound, rising on a velocity of six against a gravity of two, holding thirty frames. So the effect stays this game's own and only the sheet is carried (`tools/portfollow.py` appends sixteen members to `data/mmodel/fldeff.narc`). **What IS invented, in one sentence:** HeartGold keeps one billboard and swaps the texture under it with a VRAM transfer every time the bubble changes; this game looks its bubble up by an index into a table of resource ids, so `mods/platrevamp/src/platrevamp_emote.c` registers ONE resource at four slots of its own (20, all four pools measured free) and rebuilds it when a different bubble is asked for. One bubble is live at a time either way, which is HeartGold's own rule. The bubble sits the flat 32 units above the object that both games put it at, over a short Pokemon too: a lowering of ours by the art's empty rows was tried and taken out on 2026-09-11, because the source draws no such thing. **One thing left behind:** HeartGold suppresses the bubble on three of its own tile behaviours (113, 114, 46); those are that game's numbers and a ported map's tiles reach this one through the porter's mapping, so there is nothing to compare and the bubble draws everywhere |

| what a contest leaves on a Pokemon | **five of it, and it keeps them.** 31914's own record reader (`f/tK0.java:141`, `wG`) reads five bytes straight after the six EVs into `k91.Vx/Ik/TJ/LC/js`, discards exactly one, then reads three it keeps; `k91.T5(mm0)` serves those five back indexed by `mm0`, its five-value contest-type enum. So the conditions are retail's own fields, and the byte it throws away is the one Gen 4 gives sheen. What it has no field for anywhere is the ribbon | Gen 4 puts cool/beauty/cute/smart/tough and sheen in `PokemonDataBlockA` immediately after the same six EVs, and the Super Contest ribbons in `PokemonDataBlockC`'s `ribbonsDS2` — a `u64` with twenty bits used. The conditions are what two of the three rounds score on and the ribbon is the contest *rank gate* (`applications/party_menu/main.c:1149` refuses a rank above the count of that type's ribbons), so all seven values have to survive a session or the feature does not exist | **the conditions and sheen go in retail's own bytes**, which costs no divergence at all, and only the ribbon mask needed somewhere: it rides one tag/length/value entry in the record's trailing `U8`-counted list, which retail reads as a list of one-byte enum values and this server has never written. A monster with no ribbons writes no entry, so every record sent before this is byte-for-byte unchanged. **The order within the five is ours**, and had to be: 31914 ships no strings for the contest types at all (ids 380–400 are absent from `data/strings/strings_en.xml`, and none of its 6,499 strings is Cool, Beauty, Cute, Smart or Tough), so which type its enum calls 0 is unrecoverable from the frozen build. We are the only writer, and the order taken is the game's own `CONTEST_TYPE_COOL = 0` (`include/game.h`, `mods/platrevamp/src/platrevamp_encounter.c`, `V13`) |
| where a Pokemon was caught | **nowhere.** 31914's record reader crosses a `caughtAt` timestamp (`f/tK0.java`) and no place at all: its client draws a monster's origin nowhere, because the screen that would draw it is the cartridge summary screen and 31914 does not have one | Gen 4 keeps `metLocation` in `PokemonDataBlockD` and the summary screen prints it through `StringTemplate_SetMetLocationName`; a zero there is the string the game itself calls Mystery Zone. Because the party is rebuilt from the server's records at every join, a place the record does not carry is one the engine has no way to know — so every Pokemon anyone owned said it was met there | **the place rides the same trailing list the ribbon mask does**, tag 2, six bytes: region, bank and map as the server holds them, which is the triple the id map already crosses into an engine map header. The engine's own location *label* is one `MapHeader_GetMapLabelTextID` further on and stays the client's to work out, so the server keeps only what it knows. A monster caught before `V15` carries no entry and keeps the honest Mystery Zone: where it was really caught is not recoverable. A monster brought across from a save file needed a second entry, tag 4, two bytes: the file keeps the label the catch stamped and no map at all, and 593 headers share 125 labels, so nothing reverses one into the other. A record carries one of the two and the seat prefers the label (`mods/platrevamp/src/platrevamp_encounter.c`, `V15`, `V25`) |
| what a Pokemon is carrying | **nowhere.** 31914's record reader crosses every field of the record at its own width and not one of them is an item: the two id-like fields left over are a `PokemonType` (optional, absent when negative) and a small cosmetic-variant enum, and the client's summary has no held-item label to draw one on | Gen 4 keeps `heldItem` in `PokemonDataBlockA` and half the game reads it. An Everstone stops an evolution (`Pokemon_GetEvolutionTargetSpecies` refuses unless the species is Kadabra or the trigger is a stone), a Razor Claw or an Electirizer IS the trigger for one, Leftovers heal a little each turn and an Exp. Share pays a monster that never came out. The party is rebuilt from the server's records at every join, so an item the record does not carry is an item the engine cannot apply, and every one of those rules was dead | **the item rides the same trailing list the ribbon mask and the catch place do**, tag 3, two bytes: the wire item id, the same numbering the bag and the shop use. A monster carrying nothing writes no entry, so every record sent before this is byte-for-byte unchanged. The bag half of a GIVE or a TAKE is not carried here. It is already a `BagDelta` of its own, and deriving it from this as well would move the bag twice for every GIVE (`include/game.h`, `mods/platrevamp/src/platrevamp_encounter.c`, `V18`) |
| a save block with no feature packet | **nothing**: 31914 has no save blocks. Its client holds no game state of its own, so there is no shape there for "the game wrote this struct and somebody has to keep it" | the engine's save image is the working copy of everything the client's own screens write, and `mmo/src/save_policy.c` has said since it was written that a class of those blocks belongs to the server. Four of them never had a wire: the fashion case and the contest hall's winner portraits (`IMAGE_CLIPS`), the poffin case, the ball capsules, the link contest board. Each is a struct the game defines and neither end has any reason to read a field of — a fashion case is a bitfield of what a player owns — so a per-field op would be invention, not protocol | **whole blocks as opaque bytes, on the script-state op** (`0xCB`), which already carries an absolute seat down and a report of what changed up, for the same reason: the client runs the scene that writes them. A block is a `U8` engine `SaveTableEntryID`, a `U16LE` length and the bytes; a seat whose length disagrees with what this build says the block is gets refused rather than half-written. Adding a block is one line of a list (`mods/platrevamp/src/platrevamp_save_blocks.c`, `server.game/.../SaveBlockRepository.kt`, `V14`). This is also why there was no new opcode: DD–DF were the last ids free in both directions and `RegisteredItem` already had to split across two tables |
| four players in one contest | **a contest of its own, and it is a battle.** 31914 has a contest — `f/Xn0.java` builds a `contestgui` over `sz extends tc`, the battle-state class, when the battle type says contest, and `f/hz.java` errors on an undefined `ContestSkillEffect`. So retail's contest is a server-run scene streamed to a presenter, on the battle wire, exactly the shape its PvP has | the same reason as the PvP row: its client has no game code, so a contest *has* to be computed for it. Ours is the engine's own Super Contest — three rounds, the judging, the scoring, out of two overlays — and the link mode of it wants a group of two to four consoles that can broadcast fourteen commands and step through a shared barrier. Rebuilding the judging in Kotlin to reach retail's shape would throw away a contest system the engine ships whole | this server as that group: a queue keyed by rank and type, a lobby that seats two to four, and a relay that does not read a byte (`mods/platrevamp/src/platrevamp_contest_link.c`, `server.game/.../ContestService.kt`). One packet across **c2s 0xC6 and s2c 0xCC** — no id is free in both directions of both tables any more and `RegisteredItem` already splits the same way; both halves are free in the direction used and outside retail's `s2c 06 / E0–EF` family. The result is taken by **agreement**: every client computes the whole contest from the same relayed inputs, so the placements are written only when every seat still present reports the same vector, and a disagreement records nothing rather than picking a winner |
| travelling between regions | **the town map**: 31914 flies from a map screen of its own, and a region is reached by its own transport (`SURFACES.md`); there is no PC option and no packet for one | a Sinnoh character reaches Johto and Kanto only by standing in them, and nothing on the retail wire says how a player gets from one region's ground to another's -- the ported regions are ours (`WORLD.md`), so the way in is too | **the sea.** Canalave is Sinnoh's harbour and Olivine Johto's, and a boat sails between them. Eldritch's menu at Canalave carries one more row than the cartridge's, named by Olivine City's own label, and picking it plays his Iron Island boarding with the ship's course changed to the S.S. Aqua's gangway at Olivine's port (`mods/platrevamp/src/platrevamp_ferry.c`, hooked in `patches/src/scrcmd.c.patch`). The gangway's own HeartGold boarding sails back: the porter lowers `ScrCmd_723` out of Olivine to Platinum's `TakeShipToCanalave` (`tools/portscript.py`, `SHIP_BOARD`). The server takes a boat's landing when it is exactly one of the trips in `server.game/.../world/SeaLanes.kt` -- Platinum's own boats and these two -- since no warp tile joins a harbour to where it sails. Travel between PCs, the earlier answer, is gone. A working build's crossing: a release client builds no Olivine row (`DEV_FEATURES`) and carries no Johto to land in |
| flying, and the rest of the Pokegear | **the town map**: 31914 flies from a map screen of its own (`SURFACES.md`); it has no phone and no radio, because the trainer phone is a cartridge conceit | a ported region's screens are its own cartridge's, and HeartGold's Pokegear is four cards in one application -- the map that flies, the phone, the radio, the skins -- none of which the wire knows | **HeartGold's Pokegear, derived** (`mods/platrevamp/src/platrevamp_pokegear*.c`, marked `decomp`), with no HUD button or key in any build (owner, 2026-10-23). A Fly is a client warp onto the town's landing tile, reported to the server the way a door is; every town is open (the visited flags are a save's); the map's markings and roamers, the field's own Fly map, the radio's Rocket signal and encounter effects, incoming calls, the manual contact sort and every side effect a call has on a save are not carried. The contacts are the story's own callers, always present, and each caller's lines fold to the cleared story like the scripts do (Mom's savings talk and the Johto dex evaluation go with them). Sound effects are this game's nearest (`PokegearApp_PlaySE`), and the skin lives for the session A working build's screen: a release is a Sinnoh client and builds no Pokegear |
| boarding a Pokemon at the day care | **a container and no gesture.** 31914's join block carries seven monster containers and `DAYCARE` is the fourth of them (byte `0x03`, measured live against both servers), so retail's wire has somewhere for a boarder to stand. What it has nowhere for is the act: both opcode tables were swept for a "deposit into the day care" packet and an egg-step packet and neither holds one. An egg there is a monster record with the egg flag set, and a hatch is that flag coming off a re-sent container | the building is the engine's -- two slots, a bill that grows with the levels it gives, a pair that eventually finds an egg -- and it keeps all of that in its own save block. Left there the boarder existed only in the local save, so a rejoin either lost it or, after the party seat put it back, handed the player two of it | **the hand-over is the move gesture already on the wire**: `PokemonMovePacket` names the day care's own container byte the way it names the PC's, and the server keeps custody of the row (`server.game/.../PokemonStorageService.kt`). The engine's block rides the save-block list on `0xCB` like the poffin case, so the steps, the levels and the bill come home whole; the fee is the script's own `RemoveMoney2`, which the money gate already reports. **Conceiving one is still refused**, out loud and by name: nothing on this wire says a record has BECOME an egg, so one the building found here would be wiped by the next seat and one reported as an ordinary grant would put a hatched monster in the player's hands. The pair board and grow and the day care never finds an egg until the server can say that. The other half of the question is answered: a party egg is seated with `MON_DATA_IS_EGG` set and its remaining cycles in the friendship byte, which is where `Egg_CreateEgg` keeps them too, the engine counts them off and runs its own hatch, and the outcome report carries the bit back -- falling only, because nothing turns a monster back into an egg (`mods/platrevamp/src/platrevamp_pc.c`, `platrevamp_save_blocks.c`, `patches/src/overlay005/daycare.c`, `patches/src/scrcmd_daycare.c`) |
| what the Pokedex can record | **everything it is shown.** 31914 carries the dex as two id lists on the wire (`pokedexSeen`, `pokedexCaught`, S16 each) with no ceiling below the wire's own, so a species it can hold is a species it can record | the ENGINE's dex is 493 entries and bounds-checks every entry point against `NATIONAL_DEX_COUNT`. Measured in the battle lab 2026-09-06 against a wild Excadrill: a Gen 5 species trips `GF_ASSERT` twice per encounter, once from `BattleSystem_DexFlagSeen` -> `SpeciesInvalid` when the battle marks it seen, and once from `BattleSystem_HasCaughtSpecies` -> `Pokedex_HasCaughtSpecies` when the health box asks whether to draw the caught-ball icon. Both are the RANGE check and not the integrity one: both return before touching the array, so nothing reads off the end of the block and nothing writes an out-of-range species into a save. The Gen 4 controls (Starly, Garchomp) fire neither | **left refused, loudly, and written down here rather than quietened.** A ported species is seen and fought and caught and boxed, and the dex does not know it: no seen flag, no caught flag, and no caught-ball icon beside its health bar. Making it know would mean widening a save block that is already full at fifteen entries plus the clock (`platrevamp_save_blocks.c`), which is a bigger question than the encounter tables that made this common. The assertions are the engine complaining correctly about something this port now does routinely; they are noise in a log rather than a fault, and silencing them would remove the only signal that the dex is missing content |
| what lives in Sinnoh's grass | **Platinum's own encounter archive, and nothing else.** 31914 reads `encdata` out of the player's cartridge and rolls against it; no wild table in that program carries a species the cartridge did not put there, and a Unova animal reaches a player only in the Unova it hosts separately | this is the one row on this page where retail's answer transfers perfectly and we are choosing differently anyway, so it is here to be argued with rather than to be relied on. One region is drawn by this engine (`WORLD.md`), so a player who wants a Sewaddle cannot go to Unova and get one; meanwhile all 156 of Black's species already have their data, learnset, icon, name, cry and an animated battle sheet in this client, filled from the Black cartridge the launcher already refuses to start without (`ASSETS.md`, `include/species_port.h`, `tools/portsprites.py`). They were catchable in a trade, on the GTL and in a link battle, and reachable nowhere in the ground | **the cartridge's table, then ours, in that order** (`codegen/src/main/kotlin/de/fiereu/platrevamp/maps/WildExpansion.kt`). A Sinnoh map is sorted by name into a habitat or a shore, the habitat names three to five Unova families, and their slots are APPENDED to whatever the cartridge's table produced -- after the hour, swarm, radar, second cartridge and daily-pair swaps have run, because every one of those writes into the twelve by a hardcoded index and a five-slot water table grown to eight before the marsh's daily write would have taken it on an appended slot. Level band and pick weight are read off the map's own slots, so no level here is a number anybody chose; which stage of a family shows up is the evolution table's plain level-up chain, so one line of data is Blitzle on Route 206 and Zebstrika on Coronet's hillside. EVERY UNOVA ENCOUNTER IS RARE (owner, 2026-09-06), and the rarity is written in the cartridge's own terms rather than as a fraction somebody picked: its rarest tiers are weight 4 and weight 1 out of a hundred, so a habitat's signature family carries 2 and every other carries 1. A habitat totals 4 to 6, which is about one wild meeting in twenty, and a particular species nearer one in fifty. The pick weight is DERIVED from the family's rank rather than being the rank, because the rank is what borrows a level band from the native slots and a table keeps its highest levels on its rarest ones: squashing the two together would have made the additions the strongest thing on the map at the same time as making them rare. No starter, no fossil, no legendary and no finished pseudo-legendary. One deliberate exception to habitat-only placement, and it is marked as such in the source: Drilbur is on Route 228 because Sand Rush and Sand Force need a sandstorm and that is Sinnoh's only map that runs one, so without it those two abilities were implemented and unwitnessable in a wild fight. Nothing reaches a ported map: Johto and Kanto keep their own cartridge's animals |

## What retail is right about, including one we have not taken

Naming the divergences is only half the point; the other half is that the list is
short, and everything off it is still retail's call.

* **The wire.** Every opcode, layout and field meaning. That is `SURFACES.md`,
  `FIXTURES.md`'s `retail` and `spec` classes, and the standing rule that our
  server gets corrected when it disagrees. The one exception is the row above:
  the 0xCB–0xCF block is ours, because there is no retail opcode to be corrected
  *to* — a client with no game code in it cannot run a cutscene, so 31914 never
  needed a packet for one that does. Every other id on that wire is still
  retail's, and a second block of ours would want the same argument made again.
* **The screens.** What an MMO client has that a single-player game does not — a
  broker, a guild window, a chat surface, a nameplate layer.
* **Its input defaults**, already taken: retail confirms with Z and cancels with
  X, the opposite way round from the base port, and `SETTINGS.md` says so.
* **The feed format**, transcribed rather than invented, in `launcher/feed.c`.
* **A content pipeline outside the cartridge, with a region id of its own.**
  `data/maps/1.pm3d` is 1.1 MB of map in retail's own format, loaded by name in
  `f/pD1.java` and `f/Fk1.java`, next to a client that otherwise reads maps out
  of ROMs. It is region **10**, named "PokeMMO" in its own strings, and it is the
  one region its ROM-provider dispatch answers for without a ROM. That is exactly
  the shape Phase 17 wants — loose authored content, no cartridge, addressed on
  the same wire as everything else — arrived at independently, and our own
  `load_map_is_nds_region` already lets region 10 through. 17.1/17.2 should treat
  it as evidence the shape works and as the id to build on.
* **Its own content ships through its own public mod format.**
  `data/resources.zip` is a zip whose manifest reads `name="PokeMMO Base
  Resources" author="PokeMMO"` — the same `info.xml` schema as the
  `example_mod.zip` shipped beside it — and `f/Kg0.java` loads it and the
  contents of `data/mods/` through **the same method**, one boolean apart. There
  is no private pipeline behind the public one. Ours has two doors already
  (`mmo/mods/<pkg>` for content, `mmo/mods/platrevamp` for C, SETTLED §71); what
  this adds is that the *first-party* content should go through the content door
  too, and 17.1's packages already do.
* **A reserved id range rather than a bigger cartridge.** Retail's own art is
  addressed by ids the cartridge does not have: battle sprites and monster icons
  at **1000–1052**, item icons at `-1`, sparsely across **1000–1903**, and in
  decade blocks **30010–30115**, all served out of that zip as `1042-front-n.gif`
  and friends. The range is backed by data too — `data/data.pak`'s tenth section
  is 53 fixed 24-byte records with exactly the ids 1000–1052, two type bytes and
  a six-field stat line each — so a client-defined species is a number in one
  shipped file and a picture in another, with no cartridge in either. An id past the cartridge's
  end is the signal to look in the package, not an error. That is the same shape
  as 17.8's "species 496, not 494" and it says the range should be *reserved and
  documented*, not "first free at cook time". That is 21.1.
* **One cartridge's sprites lent to another cartridge's region.**
  `f/kl.java`'s `gB(region, spriteId, frame)` answers a Kanto or Hoenn overworld
  sprite id with a HeartGold sprite, through **229 hand-written id-to-id
  mappings** — 125 for Kanto, 104 for Hoenn, the only two regions in its table —
  and one of three fixed frame-order tables, behind the setting
  `client.graphics.nds.hgss_sprites_enabled_in_gba`. It is the smallest
  mechanism in that program with the largest visible effect, and nothing about
  it needs a format converter — it is a table.
* **Baking an expensive conversion once, to disk.**
  `cache/region-models-<romId>.bin` is every building model in a ROM, converted
  to retail's own mesh format and memory-mapped — 52, 38 and 53 MB for the three
  DS ROMs on the install measured. `f/iV1.java` writes ten models per boot-loop
  poll and two settings control regeneration. We have no equivalent because our
  engine reads its own models natively; the pattern matters the day 15.x cooks
  something slow.
* **A server-driven string catalogue.** Retail carries its own UI text in ten
  languages and does not ask the ROM for it. Move and ability text is the
  same shape: ROM banks at four fixed bases, then `strings_en.xml` on top.
  This client now does that lookup (`mmo_display_string`). The rest of the
  UI catalogue is still the engine's banks.

## Where retail is simply wrong, and we did not copy it

Distinct from the rows above: these are defects, not consequences. 6.9.5 found
both while transcribing the feed and left them here to be listed.

* **`needsRepair` is inverted at the source.** The retail updater decides a file
  needs repairing when its size is at or *above* the expected floor, so an
  intact file repairs and a truncated one does not. `launcher/feed.c` implements
  the intended test, and `mmo/docs/FEED.md` records the divergence at the function.
* **It accepts any non-empty string as a sha256.** Ours requires 64 hex digits,
  because a feed entry whose hash is the word `unknown` must not verify.

Neither is dated and neither follows from any architecture. They are bugs, and
"retail does it" is at its weakest here.

* **A ServerHello's signature covers only the ephemeral point.** `f/rN0.X91`
  passes `Po1` — the 65-byte point and nothing else — to the ECDSA verify, so
  the other two things a ServerHello decides are unsigned: the checksum size,
  and which ClientHello it answers. Handshake frames are plaintext and carry no
  tag of their own, so on that client anything on the path can rewrite the size
  byte in flight, and a ServerHello recorded from one session verifies in
  another. Ours signs `point ‖ size ‖ big-endian hello timestamp`
  (`HandshakeSignature.kt`, `MMO_HS_SIGNED` in `mmo/include/session.h`), and the
  client refuses a negotiated size under four bytes on top. **This is the one
  place on this page where we deliberately do not speak retail's wire**: the
  frame layout is unchanged and a retail client still parses a ServerHello of
  ours, but it would not verify one, so the 31914 client can no longer complete
  a handshake against our servers. It is a signature-coverage change, not a
  format change, and both of our ends move together.

## Dated rather than architectural

* **31914 has no eighteenth type.** Fairy is Gen 6; this build predates it
  everywhere in the tree ([DISPLAY.md](DISPLAY.md), SETTLED §45). "Retail does not
  have Fairy" says nothing about what a client should do with one.
* **The live servers are past this revision.** `MMO_CLIENT_REVISION` is 31914
  because that is the build our captures came from; a surface retail added later
  is invisible here and its absence is not evidence.

## The correction this page makes

`ASSETS.md` said the 31914 client "can draw at most Gen 3's 386 species — fewer
than this engine's 493, not more", reasoning from the nine GBA offset tables. The
offset tables bound the **GBA** path only. The same client opens three DS ROMs,
and `f/ZH.java` — the provider `l21.bP0` returns for region 2, Unova, whose ROM
slot is Black/White — walks `/a/0/0/4` as **712 slots at a stride of 20**, which
is that ROM's own Pokemon graphics archive. Retail draws Gen 5 species; it reads
them out of the player's cartridge.

What survives, and is the part that mattered: **retail ships no Pokemon art at
all**, so it is not a source this project can take art from, and `ASSETS.md`'s
refusals stand unchanged. What changes is the shape of the option in front of
17.6 — drawing a Gen 5 species has a known method (read the player's Black/White
ROM the way retail reads it, against a decompilation of that ROM the server
already has as a submodule), and it costs a fifth commercial cartridge. That is a
content and licence decision, still not a code one.

## Where the wire had no measured retail answer, and ours is written down

The trade cluster (group 15 of the packet sweep) is registered end to end in
31914's protocol, but several of its bodies were never captured with meaning.
Both ends of this wire are ours, so the gaps are filled by definition rather
than by measurement, and this is the list of what was defined (2026-08-24):

* **The trade session state rides s2c 0x6A**, a slot 31914 leaves empty on the
  s2c side. Retail's trade screen speaks only 0x50/0x52 (SURFACES.md row
  `Dt0`), so where its session state travels is unmeasured; ours is one state
  byte (open / peer-confirmed / cancelled / done) and a name.
* **TradeActionPacket's byte (c2s 0x50)** has no measured values. Ours: 0
  cancel, 1 accept, 2 confirm. A re-pick (c2s 0x52) clears both confirmations
  on both ends — that rule is ours too.
* **Creating a listing is retail's own c2s 0x9A** (`bb`: S8 kind, S64LE
  subject id, S32LE unit price, S16LE quantity) since 2026-08-24; the 0xE1
  tail this register used to define is retired — retail's 0xE1 is a
  template search, and this server now ignores it.
* **Claim rides c2s 0x54 and a price change c2s 0x55** — ours. Retail's
  claim (0x9E `Op`) and reprice (0xE3 `Xc`) sit on opcodes this registry
  already spends on battle packets, so the shapes are retail's (a U8-counted
  S64LE id list; an S64LE id and S32LE new price) on slots of ours.
* **Every shelf verb answers on s2c 0xAF** — ours; retail's result codes ride
  its 0x9C. The body is S8 code + S64LE + S32LE, the code map is retail's
  `kE0` (1 listed, 4 bought, 7 canceled, 8 unsettled, 9 repriced, 10
  cooldown, 11 claimed, 12 floor, 13 funds, 15 room, 20/21 sold, 22 no
  lower), and the two wide fields fill the sentence's blanks.
* **The world's clock rides the save-block list on s2c 0xCB** (block id
  0xC2, six bytes: years since 2000, month, day, hour, minute, second).
  Retail has no such packet and needs none -- a cartridge asks the console
  it is sitting in. This client cannot: the port's modeled chip starts at a
  fixed epoch and its asynchronous refresh never completes a second time on
  a host, so before 2026-08-31 every session was the same permanent
  mid-morning, in every region, with dusk and night and the turning of the
  months unreachable. The server states its `WorldClock` at the seat, which
  is the same clock its night encounter tables and its seasonal daylight
  curve already roll against, so the hour a player sees is the hour the
  world is in. It is not a save block, is never reported back, and rides
  that list only because the game wire has no op left to spend.
* **The GTL economics are a constants pair**, not wire: fee = unitPrice/40
  floored at $100 and capped at $50,000 (times quantity, never refunded),
  price floors $3 (items) / $100 (monsters), a 10-minute reprice cooldown,
  16 standing listings, 7-day duration. Server (`GtlService`) and window
  (`view_ui_gtl.c`) each state them; retail carries them on s2c 0xF3, which
  this server does not send.
* **Own-listings rows on a 0x9B page** were never captured non-empty. Ours
  are the self-describing row codec plus a tail retail never showed: S8
  state (0 active / 1 sold / 2 closed), S16LE units still up, S16LE sold
  units whose money waits for Claim.
* **The 0xFE board row** (`TradeListing`) is an aggregate whose fields no
  capture names. Ours is one row per listing: the type id names the species
  or item, and the single entry carries price, quantity, and the listing id
  in its wide field.
* **The trade log's reply (s2c 0x5E)** is empty in the one capture. Ours is
  one SceneObjectState per fill: the object id is the sale's, the type packs
  direction and kind (0 sold-monster, 1 sold-item, 2 bought-monster, 3
  bought-item), frame 0 is what / how many (or the level) / the whole
  fill's money / the direction flag, and frame 1's wide field is the moment
  in unix seconds.
* **The 0xDC flag bytes** are 822 category switches this server zeroes; only
  the packet's arrival means anything to this client.
* **How far a step went rides two spare bits of the movement state byte**
  (c2s 0x06), `(tiles - 1) << 2`, since 2026-09-04. The 225 captured retail
  bodies read `direction in state & 3` and `run in 0x80` and leave the rest
  clear, and `tiles` of 1 writes them clear, so a body that meant one tile
  still says one tile. Retail's own world has nothing longer: a GBA-era map
  hops a ledge and nothing else. A Sinnoh map has two moves that are not one
  tile, and the server works both out of its own terrain rather than off this
  field -- a ledge is two tiles over a `JUMP_<dir>` tile, a Distortion World
  gap three over a `JUMP_<dir>_TWICE` one. What the terrain cannot settle is a
  bike ramp, which throws a rider three tiles in the top cycling gear and one
  in the lower, off the same tile in the same direction; the gear is engine
  state no packet carries, so on those 24 tiles the client says which jump it
  played and the server takes the answer clamped to those two lengths.

  On the ten Distortion World maps that is the whole of it: the surface there is
  a stack of floating platforms the engine asks by three coordinates, and the
  plane behind the map header is a flattening of the stack that agrees with the
  floor a player is standing on in neither direction. Driven on B1F on
  2026-09-04 the engine walked two tiles that plane calls impassable and bumped
  into one it calls clear, within six tiles of each other. So on those maps this
  server stops answering about collision at all and takes the step the client
  reports, bounded to the three tiles a movement action covers and to the map;
  the engine's own collision is what keeps a player on the platforms, which on
  those maps is where it kept them in the cartridge. Generating the platform
  planes, one per map and height, is what would take this back.

* **The LoginRequest's installationRevision carries a number retail's never
  holds** (2026-09-04). Retail's two revision fields are one series: `f/yT`
  writes the compiled-in build revision, then `f/lL.y61`, which is that same
  constant unless `revision.txt` beside the install reads HIGHER, in which case
  it is the file's. Both are therefore at or above 31914, and the feed's
  `<min_revision>` is written in the same series, which is what lets a login
  server compare them.

  Ours are two series. The compiled-in `MMO_CLIENT_REVISION` is the wire
  format's provenance and never moves; the installed revision `package.sh`
  writes is a commit count, three orders of magnitude below it. So this client
  keeps retail's value in `clientRevision` and puts the install's own revision
  in `installationRevision` whenever there is one at all, rather than only when
  it is higher: "only when higher" is retail's rule for one series and would
  have discarded every revision this project can produce. A tree with no
  published revision still sends the compiled-in one, so the capture the
  encoder is pinned against is unchanged, and a client driven out of a checkout
  sits above every floor an operator could set.

* **The Great Marsh's Safari game is the server's, and the counters on
  CharacterInfo are what it keeps it in** (2026-09-06). `remainingSafariSteps`
  and `remainingSafariBalls` are retail's own fields (`CharacterInfoCodec`,
  S16LE then S8), and the only thing 31914 does with them is print "Safari
  Steps" on a staff panel (`f/E4.java`) -- so the wire says the server owns
  them and says nothing about what a Safari game is. The Great Marsh is not
  retail's problem at all: it is Sinnoh's, and this client's own engine
  implements the whole of it (the attendant's script, `Field_UpdateSafari`,
  `FieldBattleDTO_NewSafari`, the daily pair, the binoculars, the tram).

  The engine's version was NOT taken, and the reason is the catch. A safari
  battle the client runs is a monster the client decides it caught, and there
  is nothing on this wire that would let the server tell a real one from a
  claimed one; the Distortion World precedent (`MapEventLayout`) does not carry,
  because a walkable surface is a picture and a caught Pokemon is the economy.
  So the counters are the server's: walking into one of the six areas hands out
  the cartridge's own allowance (30 balls, 500 steps, read off
  `ScrCmd_StartEndSafariGame` and `Field_UpdateSafari`), every accepted step
  spends one, running out of either ends the game and warps to the tile all
  four endings of `scripts_safari_game.s` warp to, and a marsh battle refuses a
  move and takes its ball out of the allowance rather than the bag.

  Three things of the cartridge's are therefore NOT ours yet, and each is
  named rather than approximated: **bait and mud** have no wire message and no
  capture, so a marsh battle offers a ball, a run and nothing else; **the
  daily marsh pair** over slots 6 and 7 comes out of a separate archive
  (`encdata_ex` groups 9 and 10) that this server does not generate, so the
  marsh rolls its authored table; and **the entrance fee** is charged by the
  client's own script because the entrance is a script, not a shop.

* **A swarm is the world's day, a second cartridge slot is the world's, and a
  radar patch is nobody's** (2026-09-06). A wild table's conditional slots
  (`WildEncounters.slotsAt`) are the cartridge's, applied at the cartridge's own
  positions -- the hour over 2 and 3, the swarm over 0 and 1, the second GBA
  cartridge over 8 and 9, the Poke Radar over 4, 5, 10 and 11 -- but what makes
  each hold is state a cartridge reads off one console's save and one console's
  slot two, and there is no such thing here.

  So: the swarm's twenty-two maps are `sSwarmMapIdTable` verbatim and only the
  roll is ours, derived from the date rather than from a save's RNG so that
  every session agrees without shared state and a restart does not move it. The
  second slot is one server-wide setting (`PLATREVAMP_GBA_SLOT`), empty by default
  and refused loudly when it names a cartridge that is not one, because the wire
  carries no cartridge field and inventing a per-player one would be inventing a
  console per player. The radar's swap is written and tested and applied by
  nothing: the patch is drawn by the client's own field code off a chain the
  client keeps, so a step into one arrives here as an ordinary step, and a
  server that took the client's word for "this one shook" would be taking its
  word for which four species it met.

## The correction model is retail's now, and three parts of it could not cross

Taken 2026-09-16, after reading `f/NV0`, `f/FL1`, `f/pC`, `f/Tp0` and `f/ln1.bI`
end to end. The decision logic is ported and declared in `ORIGINS.md`: a server
position is queued rather than applied, drained only while the avatar has
finished the action it is in, a no-op when it names the tile already held, and
refused for a destination the engine's own collision predicate will not stand on.
What follows is the part of that client's answer that is not ours to take.

* **The one-tile walk-in is not carried, and cannot be.** `FL1.lf` sets a render
  source so that every correction, however far, is DRAWN as a single tile of
  walking, and `AY1` lerps a float position toward it over `mm` milliseconds.
  Our avatar is a `MapObject` that moves in whole tiles under a movement action,
  with no float position to lerp and no way to express a partial tile. A
  correction inside the loaded land is therefore a seat here and a glide there.
  The jank that mattered was never the glide: it was the seat landing on a step
  in flight, which the queue and the gate now prevent.
* **One slot, not a FIFO.** That client's queue carries scripted movement as
  well as positions, so it must keep order. Ours carries positions only, where
  the newest supersedes every older one by definition, so a correction arriving
  before the last is taken replaces it. Keeping a list would mean replaying
  stale positions the server has already moved past.
* **Elevation is on their wire and not on ours, so the client derives it.**
  `f/pC` reads an elevation byte whenever the opcode's mask sets bit 3, and
  `f/Tp0` (s2c 0x11) always carries one; that value feeds the elevation
  transition rules in `lQ1`. Our two hand-written members of that family
  (`EntityMovePacket` at 0xE4, `GbaEntityMovePacket` at 0xEA) cannot express the
  other fourteen masks at all -- `SURFACES.md` has the reading -- and 0xE4, which
  is what a Sinnoh correction actually rides, has no slot for the byte. The
  client asks the terrain instead, which on this engine is the better source:
  it holds the BDHC the server has never had.

**The server's half is retail's too** (2026-10-04, `MovementService`). That
client sends c2s 0x06 for a step it has already committed, and for a wall bump,
from the tile it left, and expects nothing back (`ln1.bI`; `FL1.lf` would restart
its step timer on any echo). So a step from the server's tile is taken or kept as
a turn, silently either way; a step from any other tile is answered with the hard
seat on s2c 0x11 (`Tp0` -> `NV0.yN0`); and nothing counts how fast steps arrive,
because that client paces itself (`NV0.bj1`) and has no answer for a refusal on
timing. The step-rate ceiling and the face-turn and position snap-backs it
replaced are gone. A step under a script's lock changes nothing and is not
answered, as retail's client sends none under s2c 0x0E.

**And one thing this server does that 31914 has no packet for.** A correction
that names a tile this client refuses ends with the client re-reporting its own
position. That client simply keeps its position and says nothing, because it has
nowhere to say it; our local-play block gives us somewhere, so a disagreement
that would otherwise stand for the rest of the session gets one report to settle
it. It is one report per falling-out, not per step (`g_told_where`), because each
one is an `IMPOSSIBLE_POSITION` on the character's violation tally.

**Rejected: sending a server-declared reposition on s2c 0x11.** `Tp0` is that
client's hard teleport and 0x11 is already bound here as `NpcUpdatePacket` with
the right shape, so the split is available. It was not taken because the client
already makes the same soft/hard decision with strictly better information: the
server knows the tile it wants, the client knows which ground the streamer has
actually loaded, and that is the question the split turns on. Cost of the
rejection: a server that knows it has moved a player across a map cannot say so
in one packet, and relies on the client measuring the distance itself.

## The anchors

These were re-read against this repository by `tests/divergence_test.sh` until
2026-08-20. The `retail` half never was a check: that tree is not part of this
repository and nothing in the build may read from it, so a check over it would
gate nothing on a clean checkout. What the check did require was both
columns to still parse and to still be there, so the evidence cannot quietly go
missing from the page.

    ours   src/sprite.c              mmo_sprite_locate
    ours   include/game.h            MMO_GAME_OP_GBA_MOVE
    ours   include/game.h            MMO_DIALOG_STRVAR_MAX
    ours   include/client.h          is_nds
    ours   include/view_channel.h    PLATREVAMP_VIEW_W
    ours   src/game.c                load_map_is_nds_region
    ours   src/region.c              mmo_region_undrawable_reason
    ours   src/appearance.c          MMO_APPEAR_BODY_TYPE_BASE
    ours   src/idmap.c               mmo_id_text_from_server
    ours   src/display.c             mmo_display_type_from_wire
    ours   src/display.c             mmo_display_string
    ours   include/game.h            MMO_GAME_OP_SCRIPT_STATE
    ours   mods/platrevamp/src/platrevamp_script.c  platrevamp_script_state_tick
    ours   include/login.h           MMO_CLIENT_REVISION
    ours   launcher/feed.c           mmo_feed_should_download
    ours   launcher/launch_plan.c    mmo_launch_check
    retail f/eR0.java                client.roms.nds2
    retail f/eR0.java                client.graphics.width
    retail f/bc0.java                data/offsets/
    retail f/DK.java                 BPRE
    retail f/ZH.java                 /a/0/0/4
    retail f/l21.java                bP0
    retail f/xq1.java                CH0
    retail f/ze.java                 Sseqj.loadSDAT
    retail f/ze.java                 com.pokeemu.agbplayj.Agbplayj
    retail f/Kd.java                 NotoSans-Medium.ttf
    retail f/pD1.java                .pm3d
    retail f/A41.java                Fire Red v1.1 USA
    retail f/A41.java                CE204000844203D9004803E0
    retail f/Mq1.java                Tn1
    retail f/kl.java                 gB
    retail f/Kg0.java                data/resources.zip
    retail f/EP.java                 world_map_footers
    retail f/iV1.java                build_model
    retail f/nK.java                 cache/region-models-
    retail f/CoM2.java               /fielddata/land_data/land_data.narc
    retail f/F90.java                data/sprites/addons.pak

## What this page cannot see

* **It is a reading of one build.** Every retail row is 31914's. A row can rot by
  retail changing, and nothing here would notice; the check only catches our half
  moving.
* **Which provider serves which asset is only partly read.** The generation-id
  dispatch is measured and so is the Black/White sprite archive; the full
  per-asset routing across the five ROMs is not, and no row above depends on it.
* **Nothing here was run.** The lab client is driven headfully elsewhere; these
  are readings of its code and its shipped data, not observations of a session.
