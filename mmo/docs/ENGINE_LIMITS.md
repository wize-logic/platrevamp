# What this engine will not do

This client is built on the pokeplatinum decompilation — a single-player game
written for one person on a 4 MB handheld. That engine draws, plays, saves and
sounds to a high standard, and none of that is rebuilt here. But a game written
for one player alone assumes things a shared online world breaks, and those
assumptions are not rendering bugs — they are structural, and each one is a wall
some later piece of this client has to get past.

This page is the honest inventory of those walls, read out of the engine
sources rather than guessed from names, so that nothing is promised that the
engine has no path for. Each entry states what the engine actually does, why a
networked multi-player client needs something the engine cannot give, and what
this client does about it: **handled** (already built), **planned** (a known,
priced piece of client work), **server-gated** (waiting on a server feature),
**open** (measured but undecided), or **not planned** (deliberately out of
scope). Every engine fact below cites the source it was measured from. The
engine tree this project builds against is never written into; where a wall here
has been moved, it was moved from this repository, by a mod source and a patch
stacked onto the engine's own build (`mods/platrevamp/`).

**A limits page that lags the tree is worse than none, so the numbers here are
held by checks where they can be.** Every engine number this build *changes* is
quoted from a line that is context in one of our patches, and `make patchcheck`
applies each patch exactly — reword that line upstream and the patch stops
applying, loudly. The headers those numbers are defined in are among the paths
`ENGINE_SURFACE` hashes, so `make pincheck` names one that moves. The numbers
this build itself chose — pool capacities, heap deltas, the cull's reserve, the
charmap's row count — were read back out of the mod sources by
`tests/limits_test.sh` until 2026-08-20, when the doc-consistency suite was
removed. They are still in those sources and still greppable; nothing fails now
when this page and the code disagree. Everything else here is an observation of a
read-only tree at the commit `ENGINE_COMMIT` pins (`78e2942a58`): dated,
re-checkable by grep, and not automatically true tomorrow.

The engine is `engine/` in this repo, building against the pret checkout
pinned by `mmo/ENGINE_COMMIT`; cite a missing pin against those. A second checkout
(`$HOME/pokeplatinum-port`) is a different fork and does not have
it; a measurement against that tree reads like rewritten history.

Three of these are large enough to have their own write-up already; this page
summarizes them and points at
[`mods/platrevamp/README.md`](../mods/platrevamp/README.md) for the depth.

---

## 1. Many players standing in one place — **raised where it could be, measured, and trapped**

The engine's overworld people are 3D textured billboards bound by pools sized at
map load, not the 128 hardware sprites the numbers first suggest. There are
four, and this project's earlier inventory of them was wrong twice over.

**What was wrong.** It named `MAX_CONNECTED_PLAYERS` (**8**,
`include/communication_system.h:6`) as the ceiling on visible players. That
constant is not on this path at all: it is referenced only by
`src/comm_player_manager.c`, `src/communication_*` and the underground, and this
client's remote avatars are built through `PlayerAvatar_New` and the map object
table, which never consult it. It also named the texture pool as the pool a
crowd exhausts; the pool is keyed by **graphics id**
(`ov5_021ED334` returns early when the id is already resident), so a crowd of any
size in one of the engine's two trainer models costs it two slots. It missed the
pool that actually binds.

**What the pools are, measured by putting synthetic crowds on real maps:**

| pool | engine's number | where | what a crowd costs it |
|---|---|---|---|
| map object table | 64 | `MapObjectMan_New(fieldSystem, 64, 5)` — **two sites**, `src/field_map_change.c:345` and `:366`, a fresh map and a reloaded one | one slot per body, shared with the map's own NPCs — the busiest map authors **51** (`res/field/events/events_union_room.json`, of 534 event files) |
| overworld animation managers | 80 | `int v0 = 80`, `src/overlay005/fieldmap.c:806`, passed to `FieldEffectManager_InitAnimManagerList` at `:812` | one per *animating* object, shared with field effects |
| texture pool | 32 | `ov5_021ECC20(…, 32, preload + 3, …)`, `src/overlay005/fieldmap.c:844`; its id table is `int unk_60[32]` in `struct_ov5_021ED0A4.h`, cleared to a literal 32 in `ov5_021ED7D0` | one per distinct appearance: two trainer models if nobody picked a look, one more for each of the six looks on the map |
| billboard queues | follow the object table | `ov5_021EDDAC`/`ov5_021EE320`, `src/overlay005/ov5_021ECE40.c` | 236 bytes of `HEAP_ID_FIELD1` per object-table slot |
| main-loop system tasks | 160 | `MAIN_TASK_MAX`, `src/system.c:14`, carved from the main arena once at boot | one per map object for as long as it exists (its move task, `MapObjectMan_AddMoveTask`), one per animation manager, one per running movement command and field effect — found 2026-10-02, see below |

**80 is not the engine's own ceiling on animation managers.** The same block
raises it to **112** when the map is the Distortion World
(`FieldMap_InDistortionWorld`, `fieldmap.c:808`), so a field that asks for more
than 80 is something the base game already does on one of its own maps.

**What this build does about it.** `mmo/mods/platrevamp/src/platrevamp_crowd.c` holds
the capacities, each overridable per run: **object table 160, animation
managers 200, system tasks 512, texture pool 64** (80 and 88 and the engine's
160 tasks until 2026-10-02) — the texture pool asked of the port since 2026-09-11
(`PC_FIELD_TEX_SLOTS`, set in `platrevamp_field_tex_apply`), when six players in
the six looks cost it six slots on a map that had three to spare. It could not
be raised in this client at all: the engine's id table behind it is a 32-entry
array inside the billboard manager, so the port now keeps the table host-side
(engine commit `ecaed17085`, `pc/src/pc_field_tex.c`). And the count was the
smaller half — texture VRAM was the wall: a look's walk sheet is 12,288 bytes,
the field's 256 KB (banks A and B) held ~111 KB of Jubilife's own textures and
three sheets, and the fourth found no room in silence. `PC_FIELD_TEX_BANKS=3`,
also asked for at boot, adds bank D (384 KB; the field's plan never assigned
it), and the port says so now when a sheet does not fit. **Twelve remote players
walked a map with no pool running out** at 80 and 88 (6.7.2, 2026-08-15), where
the old entry published eight for a reason that was not true; forty-eight are
drawn since 2026-10-02 (below). Both
pools had to move together: at 88 objects with the animation list left alone the
busiest maps died outright, and at 108 animation managers with the table left
alone a crowd pushed the map's own NPCs out of it.

**The field heaps were the ceiling, and they have been raised — with two
corrections to how this entry used to describe them.**

`HEAP_SIZE_FIELD1` is **not** the field's FIELD1. That constant (0x20000) is used
at exactly one site, `src/clear_game.c`, the hall-of-fame sequence. The field
creates its own at `src/overlay005/fieldmap.c:185` from
`fieldSystem->mapLoadMode->unk_04`, which is **0xC4000** for four of the five load
modes in `src/field_map_change.c`'s `sMapLoadMode[]` and 0xA0000 for the fifth.

And FIELD1's free space is not 7 KB. Read back with the engine's own
`HeapExp_FndGetTotalFreeSize` on nine outdoor maps at the engine's own pool sizes,
it ranges from **69,424 bytes** (Canalave, the tightest measured) to 209 KB.
The earlier claim that "the strictest map load leaves ~7 KB of FIELD1" is
**withdrawn as unobserved**: no map this project can drive reproduces it, and the
explanation offered for it — that a transient load peak binds where the steady
state does not — was never measured either.

This build gives FIELD1 **+0x1E000** and FIELD2 **+0x4000**
(`mmo/mods/platrevamp/src/platrevamp_heap.c`, each overridable per run), and takes the
room for both from a **+0x23000 APPLICATION**, which is carved from the main
arena's unused tail rather than from APPLICATION's own spare — so no allocation
that fitted before may stop fitting. The arena had 178,360 bytes untouched and
keeps the 64 KB reserve and a little over 20 KB past it (it kept 71,864 at the first raise,
+0x14000 and +0x1A000, which on 2026-10-04 stopped an online session entering
Jubilife with the hgss package inside the map-texture load; +0x18000 was the
first FIELD1 step that loaded it). Canalave's FIELD1 free goes from 69,424 to 151,344, and 160 map
objects with 200 animation managers loaded all nine probe maps in the run that
made the change, where at the engine's own sizes the second probe aborted on an
exhausted heap. **The twelve above is no longer a heap number, and it was re-derived on
2026-10-02** (below): forty-eight are drawn, and sixty-four stand on every one
of the forty busiest maps. It is also no longer a slideshow at native or
16:9: see §15.

**Re-derived, 2026-10-02: the task pool was the wall nobody had listed.** A
sweep of the forty busiest maps the warp graph reaches (most authored objects
first; Union Room and Fight Area left out because each ends a sweep on its
own), one boot a configuration, a synthetic crowd standing on the player and
stepping, every engine assertion counted:

| objects | anims | tasks | nobody | 12 | 24 | 48 | 64 |
|---|---|---|---|---|---|---|---|
| 80 | 88 | 160 | 27 | 95 | crash | crash | |
| 80 | 88 | 512 | 13 | | 172 | 848 | |
| 160 | 200 | 160 | 40 | crash | crash | crash | |
| 128 | 160 | 512 | | | | 7 | |
| 160 | 200 | 320 | | | | 0 | |
| 160 | 200 | 512 | 0 | | 0 | 0 | 0 |

A bigger table with the engine's 160 tasks was **worse** than a small one,
because every object and every animation manager holds a task; the asserts this
entry used to read as the animation list running out were mostly the task
pool, and a move task that failed left a NULL that `SysTask_Delete`
dereferenced at the next map change (the crashes). With the pool sized
(`patches/src/system.c`, 11 KB of the arena's tail, which keeps 60,600 bytes
nothing touches after boot), 160 objects and 200 managers hold sixty-four
players on all forty maps, and the base game's own overflow on its busiest maps
is gone too. Jubilife's FIELD1 settles at 68,748 bytes free against 119,904 at
the old sizes.

**What runs FIELD1 out now is loading, not residency.** A sheet the field does
not hold yet is read into FIELD1 by a load task and freed when it lands; a join
burst of forty-eight in sixteen different bodies queued thirty-seven reads at
once and stopped the run on the heap trap, and eight peer followers seated in
the frame their peers arrived did the same on their own. Measured resident
cost of a landed body: nothing (68,748 free with 0, 4 or 8 bodies). So the glue
paces it (`platrevamp_boot.c`, the body pump): two new sheets a frame, any number
already landed, followers through the same budget, and at most **twelve
different catalog bodies** worn at once -- past that a peer wears their look's
trainer, because each distinct body is a sheet in texture VRAM (forty-eight in
sixteen bodies with eight followers left 27 KB of the 384). With the pump,
forty-eight in forty-eight bodies with eight followers stand clean.

**More players than are drawn are tracked, and the nearest are drawn.** The
client's model (`mmo/src/entity.c`) keeps up to 256 and draws the nearest
`PLATREVAMP_VISIBLE_PLAYERS` (48 by default, twelve on the handheld) to the local
player, reconsidered twice a second with a three-tile hysteresis so two people
level at the edge do not trade places every rank. Retail draws everyone
(`max_visible_players` -1); this is the field's pools saying how many.

**Nothing this build raised has been shown to be load-bearing, and that is a
measurement, not an omission.** Revert all four ceilings at once — object table
back to 64, animation list to 80, both field heaps to the engine's sizes — and a
crowd of twelve still stands on the new-game map and still walks Jubilife,
Canalave and Oreburgh with nothing reported. So the raises buy headroom that no
map this suite can drive needs; whether a real session needs it is a question
only a played session answers, and it is open. What *is* checked every run
(`tests/ceiling_test.sh`) is that the ceilings are the sizes the engine was
actually **built** with — said from inside its own `Heap_Create` and read back
through its own `MapObjectMan_GetMaxObjects` — and that starving a field heap
stops the run on the heap trap rather than corrupting. Between "fits" and
"`Heap_Alloc` gives up" there is a band that segfaults (FIELD1 at −0x40000): the
heap trap is the outer wall and the engine's own assertion the inner one.

**The busiest maps are short of object slots before anyone else arrives.** On the
five with the most authored objects, the base game at the engine's own capacities
fails to add its own streamed objects — 35 reports over one sweep, with no crowd
on them at all — and 80 slots cut that to 21 rather than removing it. Since
2026-10-02 (160 objects, 200 managers, 512 tasks) the forty busiest maps report
nothing with nobody else there and nothing with sixty-four.

**Nothing here fails silently any more.** The texture pool's NULL is trapped
where the engine used to write through it; a full object table, a full animation
list and an exhausted heap all report through the engine's own `GF_ASSERT` and
`AllocFail`, which on a host were doing nothing at all — both speak only with the
DS comm stack up, and it never comes up. This build prints them with the address
of the check that failed (`PLATREVAMP_ASSERT=fatal` stops on the first), and the
animation-manager ceiling above is a thing that trap found rather than a thing
anyone knew. A heap with no room and the texture pool's NULL stop the process
regardless, because neither is survivable. The client also culls before the
engine can run out: a spawn is refused in `platrevamp_boot.c` and named once when
the map's object table has **4** free slots or fewer
(`PLATREVAMP_MAP_OBJECT_RESERVE`), counted through the engine's own
`MapObjectMan_FindObjectWithStatus` walk. `PLATREVAMP_CROWD_NO_CULL` takes the cull
off, which is how the tests reach the engine's trap on purpose.
**A remote player was leaking 192 bytes of `HEAP_ID_FIELD2` per map change**, and
no heap size makes that survivable. A `PlayerAvatar` is two allocations — a
MapObject in the map's table, which the map change discards, and 192 bytes of
FIELD2 for the avatar itself, which outlives it. Forgetting an avatar meant
dropping the pointer, so with twelve remote players FIELD2 fell 2304 bytes at
every map change and never recovered: about twenty-seven changes from a field
that will not load. `MapObject_Delete` now frees the avatar its object belongs
to — the one point every deletion path reaches, since an ordinary map change
prunes the table rather than rebuilding it.

Checked by `mmo/tests/crowd_test.sh` (sixty-four drawn, no pool exhausted, and
both traps reached with the cull off), `mmo/tests/crowd_perf_test.sh`
(forty-eight on Twinleaf Town at native still above 60 fps), `mmo/tests/heap_test.sh` (three map
changes with twelve on the map leave FIELD2 free space unchanged, and
APPLICATION is raised by the full amount out of the arena's spare) and
`mmo/tests/ceiling_test.sh` (the built sizes, and the starvation traps). Full
detail: README, *How many other players the overworld can draw at once*.

## 2. Free text — names and chat — **handled**

The engine has no free-text entry path at all. Trainer names are **7 characters**
(`TRAINER_NAME_LEN`, `include/constants/string.h:5`) in the engine's private
`charcode_t` encoding, not ASCII or Unicode, and every glyph is looked up
per-character in a ROM font; the DS naming screen is a 6x13 grid over five
pages (upper, lower, others, JP, numpad), and the viewer's input channel
carries the twelve keys and the pen, no characters (`pc/include/pc_view.h`).
MMO usernames and chat lines are neither 7 characters nor charcode, and a
player must be able to type them.

Handled in four built pieces. A UTF-16 and UTF-8 ↔ `charcode_t` bridge
(`src/charcode.c`) maps both ways against the engine charmap and flags anything
unmapped or over-length rather than silently mangling it; its table is generated
from the engine's own `tools/msgenc/charmap.txt` (`src/charcode_glyphs.gen.h`,
166 rows), which matters because the hand-written version of it reached 31 of
those rows and turned the entire accented Latin set into question marks. An
on-screen keyboard widget (`src/osk.c`) re-hosts the naming screen's grid
(`src/osk_layout.gen.h`) in the guest frame and is driven by the pad and pen.
A creator name, a chat line and a search box use that field (`src/entry.c`),
because the engine naming screen's 20-slot buffer cannot hold CreateCharacter's
32 UTF-16 units and because launching the overlay tears both screens down
around every line. When a window is attached the same field also reads the
`.text` page, so a real keyboard types into the guest without widening the
frame channel. The overlay stays for an engine-native name (a nickname, a
box). **A chat line is 64 UTF-16 units**, the field's own cap.

The naming screen's English home row has no button for the numpad page, so
the re-hosted home row puts one in the two SKIP cells and uses that row on
every page, including the numpad, so digits are one tap away and a player
who opens the numpad can leave it. Digits also live on the last row of
upper and lower; that was already true of the overlay.

The chat window itself (`src/chatwin.c`) is the 16-line ring plus that step.
Windowed, the log is the window's own chat box off the hud page (mmo/docs/UI.md);
headless, `platrevamp_chat.c` paints it on the lower host framebuffer while
walking and moves it to the upper strip while composing, beside the engine
grid the keyboard paints. START opens the keyboard and OK / Enter sends. The
lower screen itself is whatever `FieldSystem_InitPoketchScreen` puts there — the engine
Poketch on a character the story has handed one, the unavailable ball on
one it has not (`mods/platrevamp/src/platrevamp_poketch.c` reads the seat's
`FLAG_RECEIVED_POKETCH` and does no more than that). Nothing is seated on
the device any more — the six platrevamp apps that used to be re-pointed onto
the stock roster went with the poketch mods — and the window hides the
second screen for the whole of a settled field, whichever of the two is on
it. `tests/poketch_test.sh` pins that arrangement.

Which nibble of a decompressed glyph is the letter is **not** a constant, and
that is the second thing a caller outside the printer system has to know:
`Text_DecompressGlyph` writes the last text printer's own palette indices
(`engine/own/compat/text.c`), so a nameplate and the chat log say which they want first
(`platrevamp_glyph_colors()`, `mods/platrevamp/src/platrevamp_font.c`). Until they did,
everything this client drew for itself turned the shadow colour the moment a
session passed character select, because the lobby prints a card's name in
`TEXT_COLOR(3, 4, 15)`.

Engine-side, the 7 does not move — it is the width of a field inside a fixed-size
save block, repeated in the journal, the mail, the rankings and every boxed
Pokemon's original-trainer name — so what moved is which accessor is
authoritative (`mods/platrevamp/src/platrevamp_name.c`). `TrainerInfo_Name()` still
returns the 7-glyph field and every screen, comparison and save write is
unchanged; `TrainerInfo_NameNewString()` returns the engine's own heap-allocated
`String`, which now carries the whole name — measured at 16 glyphs out and 7 in
the field in a running boot. The same change bounds a copy that was unbounded:
`TrainerInfo_SetName` wrote to `CHAR_EOS` into an 8-slot array behind an
assertion this port discarded.

Finally the glyph path itself (`mods/platrevamp/src/platrevamp_font.c`): the ROM font
has **509 glyphs**, measured, and the half-width band ends at charcode 0x01EA, so
every character the bridge can produce is drawable. A code point outside the font
still cannot be drawn, but the substitution is now counted and reportable rather
than silent, and charcode 0 no longer underflows to glyph index 0xFFFF.
`tests/name_test.sh` and `tests/charmap_test.sh` are the checks.

**Drawing a name where the engine never drew text is part of the same wall, and
it is down.** The engine has no label over an overworld body — a nameplate is not
a thing a single-player field has. This build projects the avatar's world point
with the engine's own `NNS_G3dWorldPosToScrPos` and paints ROM-font charcodes
into the **host** surface (`mods/platrevamp/src/platrevamp_label.c`), so no engine heap
and no BG layer is spent on it, and the projection lands within **one pixel** of
the billboard the rasterizer actually drew — the polygon list is the oracle, not
the maths. `tests/label_test.sh` is the check, including an accented name drawn
with no substituted glyph.

**What is still standing here.** The join's selected character now seats the
name, gender and id into `TrainerInfo`; `PLATREVAMP_PLAYER_NAME` remains the lab
override that drives a wide name without a session. A label at the
screen edge is clipped rather than pushed inward, and overlapping plates are not
deduped, so a stacked crowd draws twelve on one column. No *screen* has been
driven with a wide name on it, so line breaking and window width for one are
unmeasured. And the store behind `TrainerInfo_NameNewString` is keyed on the
`TrainerInfo` pointer, so a `memcpy` that is not `TrainerInfo_Copy` silently
degrades a name back to seven glyphs. Full detail: README, *Text input*.

## 3. Server-driven UI the engine has no widget for — **catalogued**

The engine's menus, windows and prompts are fixed, compiled-in layouts built for
the specific screens the single-player game shows. That is still true of a
generic description language. It is no longer true of the four boxes a
dialog packet and the link actually raise.

The message box is `FieldMessage_*`, the yes/no is `Menu_MakeYesNoChoice`,
a short species list is `Menu_New`, and the link is `ListMenu_New`. Those
are the field script VM's own constructors (and the communication club's
join list), and a server 0x21 of type 3/4/5/0x23/0x31 and s2c 0xD0 already
use them. The surfaces that genuinely have to be new — retail's `Gx0`
objective tracker, chat, a UTF-16 field, a nameplate — are listed in
[`WIDGETS.md`](WIDGETS.md). The later kit parameterizes the seated four;
it does not invent a fifth message box.

Some of the surfaces that would drive a generic layer (social panels,
guild screens) are **server-side stubs today**, so that portion stays
server-gated.

## 4. Post-DS content has no assets — **planned (display only) / animations priced, not authored**

The engine's mechanics data is Gen-4 and static. Its type table holds seventeen
real types plus a `TYPE_MYSTERY` placeholder and **no Fairy** type — eighteen
names and a `NUM_POKEMON_TYPES` terminator in the engine's committed
`generated/pokemon_types.txt`, with `TYPE_MYSTERY` sitting tenth where a
type-chart row has to be. Species typings, move and ability data, and move
animations are all frozen at what the DS era shipped.
Modern play adds an 18th type, retypes species, and introduces moves and
abilities — and animations for them — that the engine has never seen.

Because this client is server-authoritative, the *rules* for all of that belong
to the server, not the client; the client owns only **display**. The display
layer is in (`mmo_display_string` and the tables behind it): a catalogue
overlay on the engine fill — Hail draws as Snowscape, Protean has a name —
and Fairy, official post-DS move types, and Gen-6 retypings still trap,
because nothing in this tree is a source for them.

Authoring brand-new move **animations** is **priced and not planned**. The
engine can play **467** moves as themselves (StartMove's own bound); a built
`anim_scripts.narc` has **501** members and the extra **33** are ROM-match
debug stubs that clamp never reaches. The overlay names **91** custom moves
and no official post-DS ones. There is no source for a new script and the
retail client does not play these scripts at all, so an unknown id still
falls back to Pound with `fallback` set rather than inventing one. The
register, and the cost of reversing this, is [`ANIM.md`](ANIM.md).

## 5. Memory whose lifetime is tied to maps and overlays — **handled**

The engine runs on fixed named heaps carved out of one DS main arena, checks a
heap canary every frame, and swaps code and data in and out at overlay
boundaries; a map change frees the map's heap wholesale. Anything the client
keeps in a heap the engine owns would be freed under it the first time the player
walked through a door or into a battle.

Handled: client state lives on the process (libc) heap, a separate allocator
from the engine's arena, and a first-frame runtime guard aborts loudly if the
client handle ever lands inside the arena. Server-owned game state is not
persisted through these lifetimes at all — it is re-seated from the server each
session rather than kept across a map change (see the next entry).

**The heaps are sized from here now, and the lifetimes are unchanged.** Every
`Heap_Create` the field makes goes through `mods/platrevamp/src/platrevamp_heap.c`
(entry 1), and `PLATREVAMP_HEAP_REPORT=1` prints arena, APPLICATION and FIELD1-3
free per map with asked-versus-built sizes. That moves the *size* of a heap into
this repository; it does not move a lifetime, and anything the client leaves in
one is still freed under it at the next door. The 192 bytes of `HEAP_ID_FIELD2`
a remote avatar was leaking per map change is what that costs when it is got
wrong — no heap size makes it survivable, and the fix was a lifetime
(`MapObject_Delete` frees the avatar its object belongs to), not a number.

## 6. The save file the engine believes it owns — **handled**

The engine reads and writes its whole game state through raw pointers into one
RAM-mirrored save image (`SaveData_SaveTable`, `src/savedata.c:107`) and persists
it whole to a `.sav`. It enumerates its state as a table of blocks
(`SAVE_TABLE_ENTRY_MAX` of them, `include/constants/savedata/save_table.h:51`),
self-checks a CRC, and faults if a block it expects is missing. A
server-authoritative client can neither trust that file for game state nor stop
the engine from reading it.

Handled by a save-policy classification (`src/save_policy.c`): every block is
sorted into device-local (settings and hardware config), server-owned
(party, bag, money, flags, position — held in RAM only and re-seated from the
server each session), or networked-service (trade and mystery-gift surfaces —
inert). A session (`PLATREVAMP_SESSION` set) forces `PC_SAVE=none` before the
card is asked (`mods/platrevamp/src/platrevamp_save.c`), so there is no player
`.sav` to load or write; the backup chip is an erased RAM image and the
server is the authority. A boot with no session is still the port's, and
still uses the named (or default) file.

## 7. The engine's own network stack is dead here — **handled**

The engine ships a full DS wireless stack — the NitroWiFi TCP/IP surface and the
DWC account layer — and all of it is stubbed out in this build. `pc/stubs.list`
holds **144** entries, not the 154 lines a `wc` of it reports: **126** become
weak functions that trap loudly when called and **18** become zeroed storage, so
"trapped" is true of the functions and not of the data. **96** of the 144 name
wifi or DWC in their own reason field; the rest are other dead single-player
paths. Anything reused from the engine's `comm_*` code therefore cannot reach
real hardware; it has to be fed by this client's socket instead of by the radio.
The list is checked in deliberately — the generator never reads the link log, so
a genuinely missing symbol still breaks the link — and it is one of the paths
`ENGINE_SURFACE` hashes, so `make pincheck` is what notices when the engine
changes it under this page.

Handled for presence: rather than call the radio-bound comm code, this client
reimplements the reconciliation algorithm from `src/comm_player_manager.c` over
the engine's live avatar API, feeds it from server packets, and leaves the entire
DS comm and radio subsystem dark — its globals never initialized, its stubbed
symbols never reached. A thin `platrevamp_*` shim is the only bridge, so a trap
names the shim rather than an unrecognized wireless symbol. Full detail: README,
*The engine already has a presence system*.

## 7b. The Underground is a round trip, not a radio — **built**

Sinnoh's Underground is not a place with multiplayer bolted on; it is a link
session with a map. `CommManUnderground_InitUnderground`
(`src/underground/comm_manager.c:68`) starts the radio before the floor is
drawn, `CommPlayerMan` owns eight players' positions, and — this is the part
that surprises — **the local player walks by receiving a packet from
themselves**. `src/field_system.c:252` sends an underground frame to
`sub_0205805C`, which reaches `CommPlayer_Move`, which reads *this frame's
keypad* out of the comm system's received ring (`sub_02035E84(netId)`,
`src/comm_player_manager.c:731`). The coupling is not thin either:
`src/underground/comm_manager.c` alone names the comm layer **247** times, and
`traps.c` **80**.

**And none of it needs a radio.** That was the finding of 2026-08-22, and it
turned this row from a wall into a queue. Every action the Underground takes is
a packet it sends to *itself*: the menu is `CommSys_SendMessage(27)`, an A press
on a wall is `CommSys_SendDataFixedSize(28, &event)`, and digging, mining,
trapping, base-building and every answer to any of them is another id in the
same hundred-row table (`src/unk_02099500.c`, ids 22 and up). A console alone in
the cavern sends all of them and receives all of them, because `CommSys_IsAlone`
is true and the ring loops into `CommCmd_Callback`. What was missing was never
eight players. It was one round trip.

**Built.** The descent and the climb (the hole animation, the BGM handover, the
map change onto `MAP_HEADER_UNDERGROUND` at the cavern tile under wherever you
were standing, the field-effect renderers, the top-screen radar with your marker
on it, and the way back to the exact tile you left); the Explorer Kit, from the
bag and from the Y button, going both ways; the Underground's own menu — traps,
spheres, goods, treasures, the trainer card and GO UP; mining, spheres, traps,
secret bases and the records, brought up with the map and taken down with it;
and the connection icon, drawn off this client's own round trip rather than a
signal strength. `mmo/mods/platrevamp/src/platrevamp_underground.c` is all of it, and
carries the reasoning.

**Other players come from the server, not from the pipe.** The cavern is region
3 bank 0 map 2 — a 480x480 map with its own terrain and its own vendors, which
the generated Sinnoh set has always carried — so presence, movement and chat work
there exactly as they do anywhere else, and two players see and follow each
other with nothing added.

**And talking to them is built too.** Pressing A on somebody down there is the
first thing the queue had to carry a *peer's* commands for, and it is the same
shape `platrevamp_link.c` gives a link battle. The pairing is retail's own
arbitration by whichever console is net id 0 — recompute the tile in front of
whoever pressed A, look up who is standing there, broadcast the answer to both
(`UndergroundMan_ProcessInteractEvent`) — with this server as that console,
because it is the only party holding both positions. The conversation that
opens is not reimplemented at all: showing each other your Trainer Case, giving
a good away, asking one of the questions and answering it, and saying goodbye
are a pair of cooperating state machines in `src/underground/player_talk.c`
that drive each other with five broadcast commands (75, 76, 78, 80, 82), and
those five cross the wire byte for byte and arrive in the peer's queue as if
their own ring had looped. One byte is rewritten on arrival — the recipient's
net id, because both ends of a pairwise conversation call themselves 0 — and
not one other.

**Not built, and not faked:** the flag game, and being trapped by someone else.
Three more hang off `CommPlayer_Move`, which the local player does not go
through: stepping *onto* a trap does not spring it, walking into a secret base
entrance does not open it, and a hurl trap's multi-tile slide does not play. The
cavern's own scripts stay refused (its on-frame table reaches
`ScrCmd_SetCommPlayerDir` before anything of the Underground's is up).

## 7c. A Super Contest needs no radio; a *link* contest does — **both built**

The contest system is the opposite case, and pleasantly so. `Contest_Init` plus
`FieldTask_InitRunContestTask` (`src/contest/manager.c:148`) run the whole thing out of
overlays 17 and 22 — the visual round, the dance round, the acting round and the
final scoring — and for an OFFICIAL or PRACTICE contest **no part of it touches
the comm layer**: `Contest_StartCommSync` and `Contest_IsSyncState` both return
immediately when `isLinkContest` is false. The Contest Hall lobby's own bytecode
drives all of it, and this client's engine runs that bytecode itself, so the
retail door works as soon as a character can reach Hearthome with a Pokemon.

`CONTEST_MODE_LINK` was the wall: four real players over `CommTiming`, which is
the same dead stack as above. It is **built** now (2026-08-26), and it was never
faked: a link contest run against three engine-generated rivals would have looked
like it worked and been a lie about what the server was doing.

The pipe is the Underground's and the trade table's shape, with two differences
that come from the group being bigger than two. A barrier passes when *every*
seated player has announced it rather than when the other one has. And a
delivered command carries its sender, because `CommCmd_Callback` takes a net id
and four parties cannot infer one the way two can — the server stamps it on
every frame it relays. Loopback is the same as the other two pipes' and is not
optional: **corrected 2026-09-10**, after a headless two-seat drive found that
this file's original "the relay is strictly outbound" left both seats sitting in
`Contest_SetUpLinkContest`'s comm task for ever, with no error on either side.
Every one of the fourteen handlers increments `Contest.unk_568` and the comm
task steps only when `unk_568 >= connectionCount` (`contest.c`, states 3, 7, 11,
15, 19), so a client that never hears itself counts one short; and
`ov6_022489E4`, `ov17_02252CEC` and `sub_02095C98` fill a per-seat slot indexed
by the *net id* with nothing filling this client's own. The sends
(`ov6_02248A64`, `ov6_02248AF0`, `sub_02095B5C`) do not pre-fill anything. The
loop is local, at the queue, so the server still does not echo.
`mods/platrevamp/src/platrevamp_contest_link.c`, four engine patches, and
`server.game/.../ContestService.kt`.

**A link contest hung for good whenever two messages landed in one frame**
(fixed 2026-12-23; a clean local link was enough to do it). The DS delivered at
most one packet per console per frame and the contest keeps its place by that
spacing: the comm task's broadcast loops (`contest.c`, states 19, 27, 35 and 43)
step once on "one or more arrived" and zero the count, the rounds hold one message per seat
(`UnkStruct_ov17_0224F30C.unk_A11`, emptied one a frame), and no barrier stands
between scoring, dance, acting and final scoring, so a quick seat's first
message could reach a slow one still leaving the last round. Commands now wait
for room (`src/contestq.c`), and each seat announces the round it enters as
barrier 33-36, which the engine does not use and an older client ignores. The
dance never waits for a tap: it keeps time by the song. That was a second hang,
since the last turn ends on a beat, and with a second or so of delay between the
players the song was over before it (`ov17_0223DAD0.c`, the vblank callback); the
beat now goes on by itself once the song has stopped.

**A link contest needs `HEAP_ID_COMMUNICATION`, which no radio makes here**
(found the same day, and it killed every seat before the paragraph above could
be reached). `Contest_SetUpLinkContest` registers the contest's command table
through `CommCmd_Init`, which allocates its manager from that heap; with no heap
`Heap_Alloc` asserts, returns NULL and the write through it is a fatal signal
inside the SDK's expanded heap. The trade table made one and kept it, the
Underground made and destroyed one per descent, and the contest made none — so
whichever of the first two ran second also lost, a second `Heap_CreateAtEnd` on
a live id being an assertion. It is one counted owner now
(`mods/platrevamp/src/platrevamp_heap.c`), and the last put frees the dispatcher's
manager before the heap goes, which the Underground never did.

**The surface, measured 2026-08-26 rather than guessed from the mode name.**
`src/contest/comm.c:49` registers the contest's own sixteen-entry command table
through `CommCmd_Init`, based at command 22; fourteen are live (22–37, of which
24 and 25 come from the round overlays, `ov17_0224F18C.c:146` and
`ov17_0224CFB8.c:546`). The barriers are `CommTiming` sync numbers 0, 2, 3, 4,
5–18 (the comm task `sub_02093C6C`) and 19–26 (the lobby script). The widest
single message is the Chatot cry at 1,005 bytes, and 1024 is the engine's own
ceiling on one: `sub_02095B04` asserts it and reassembles into
`Contest.unk_969[4][1024]`. **Two, three or four real players all work** —
`Contest_SetUpLinkContest` sets `npcCount = CONTEST_NUM_PARTICIPANTS -
connectionCount` and the engine fills the rest — so a queue need not wait for a
fourth.

**The stage draws the cartridge's own sprites, whatever package is loaded**
(2026-09-10). Overlay 17 seats a contestant at a fixed position plus the
species' height byte, and the seats recede 32 rows per contestant
(`ov17_022413D8.c:501`), chosen for the cartridge's art -- small and centred in
its 80x80 cell. A Black loop from the Gen 5 fill is fitted to the whole cell, so
at the back seat it was cut off by the top of the screen (owner's report;
verified by A/B on one character). Rather than re-seat a screen the cartridge
laid out, `Contest_Init` masks the fill's claims on `pl_pokegra.narc` and
`height.narc` for the members the ROM has (494 species: 2964 and 1976), and
`Contest_Free` lifts it -- `pc_modfs_set_claim_mask`, one predicate in the mod's
own `pc_modfs.c` patch, consulted in the single lookup every member read goes
through, so every NARC hook takes its ROM branch without knowing. The live
compositor stays out of those sheets for the same span. A Gen 5 contestant keeps
the fill, since past that index the ROM has nothing.

**A Gen 5 Pokemon cannot finish a contest, and could not before tonight either**
(found 2026-09-10 while proving the mask leaves the fill alone past species
493). The acting round's portrait is not the Platinum sprite: `ov22_02259098.c`
builds it with `Pokemon_BuildSpriteTemplateDP` and seats it by
`Pokemon_DPSpriteYOffset` -- the Diamond/Pearl archive and the DP height table,
which Platinum ships beside its own because the contest was written against DP
art. The Gen 5 fill claims `pl_pokegra.narc` and `height.narc` only, so for
species 501 both reads index past the ROM's tables, the engine asserts three
times and the heap trap stops the run. The visual and dance rounds draw the
contestant from `pl_pokegra` and are fine. Filling the DP pair from the same
composed frames is the fix; it belongs to portsprites.py and the live composer,
not to the contest.

**A link contest awards no ribbon**, which reorders what depends on what.
`Contest_EndContest`'s ribbon branch is under `isLinkContest == FALSE`; the link
mode's stake is `LinkContestRecords`, two game-record counters and a journal
entry. So the rank ladder is the *official* contest against the engine's own
rivals, and the link contest is a separate board — which is why the persistence
below is the feature and this wall is the topping.

**What a contest writes is kept now** (2026-08-26, `fc5d78a` and `21fe22d`).
The five contest conditions, sheen and the twenty Super Contest ribbon bits are
fields of the monster record — the conditions and sheen in bytes the record has
always carried, the ribbons in one entry of its trailing list — and the fashion
case, the winner portraits, the poffin case, the ball capsules and the link
contest board are whole save blocks on the script-state op
(`mods/platrevamp/src/platrevamp_save_blocks.c`). Before that the ribbon lasted one
session, and since the party menu refuses a contest rank above the number of
that type's ribbons a monster holds (`applications/party_menu/main.c:1149`),
every character restarted at Normal rank however many contests they won.

One measured trap, since it cost a run: `NewContest` accepts only four
competition types (`CONTEST_COMPETITION_LINK_OR_OFFICIAL` and the three
`PRACTICE_` ones). The bare `_VISUAL` / `_DANCE` / `_ACTING` values are the
running contest's own internal states; handing one to `Contest_Init` picks the
other branch of the rival filter (`src/contest/logic.c:338`), which then cannot
find four eligible rivals for the rank and asserts before a frame is drawn.

## 7d. The GTS is an HTTP client; the trade table is a radio screen — **measured and decided**

Measured 2026-08-24 for the trade link (Phase 18.6). Two different walls, and
they got two different answers.

**The GTS application** (`src/gts_application/`, 13 files, ~9,600 lines) is the
single most reusable multiplayer surface in the engine, for an unusual reason:
retail's GTS was already a client/server HTTP application, not a radio one.
Nine of its ten screens never touch the network; the whole wire surface is 15
functions in `networking.c`, POSTing fixed-size structs
(`GTSPokemonListing`, 292 bytes — confirmed by disassembly of the fused
object) and reading them back by response length. It bottoms out in six DWC
GHTTP symbols plus the GameSpy `ghttp*` layer, all weak traps here, behind a
`WiFiList_HasValidLogin` gate and a 958-line WFC connect screen. All of it
compiles and links in the fused build already; none of it is pinned by
`ENGINE_SURFACE`.

**Decided:** not repointed. The screens are barter-shaped — a listing is a
species/gender/level *criteria* pair, "what I have for what I want", with no
price anywhere in `GTSPokemonListing` — and the shelf this server keeps is
priced listings, retail-MMO-shaped. Repointing them would mean shimming the
transport *and* redesigning what every screen shows, which is more than
building the list the data actually looks like. The GTL's windowed face is
retail's broker window, drawn by the viewer (`viewer/view_ui_gtl.c`) over the
hud page; the guest's own list screen (`mods/platrevamp/src/platrevamp_gtl.c`)
remains the windowless face. Owner-blessed 2026-08-24.
What would reopen it: wanting the deposit/search charpad flow itself, whose
pickers are genuinely good and genuinely detachable.

**The direct trade table** (`overlay088`, ~2,600 lines, plus `overlay095`'s
trade animation) is a comm screen, but a light one: 14 comm call sites against
the Underground's 247 — the whole exchange is commands 22 (a whole party), 28
(the Pal Pad), 29, 32, one variable single-byte command, and three
`CommTiming` sync barriers (19, 80, 81). That is the same shape 7b already
seated for the Underground: a pipe answering `CommSys_Send*` into the local
queue, with the server as the second end. **Decided (owner, 2026-08-24): a
player trade is this scene** — the two engines run retail's own table and
animation between them, the way link battles run, and the server writes the
swap only from both sides' mirrored reports. The seating is planned work; the
wire and the settlement under it are built and proven headless
(`platrevamp-client trade`), and the window meanwhile can only answer or decline
an offer.

## 8. Regions are data for a different interpreter — **measured, then converted: Johto crosses whole**

Sinnoh is this engine's own region and needs no cross-decomp data. Kanto and
Johto, however, come from a *later* engine generation (`pokeheartgold`, a
tree this repository reads through tools/decomp_dir.sh) whose maps are
not data this engine can read: it has a different map header, a different map
matrix, and a different field-script command table — `include/scrcmd_9.h` exists
in that tree and there is no file of that name anywhere in platinum. Its maps are
data for a different interpreter, not content that simply crosses over.

**The two halves of this entry have both moved since it was written.**

*The world mismatch is smaller than it was.* This page used to say the server
generated no Sinnoh at all. It does now: `codegen/build.gradle.kts` carries a
second map, `ndsRegionSources`, with `sinnoh → pokeplatinum`, and **593 Sinnoh
maps and 686 dialog banks are generated** into `codegen/build/generated`. The
qualifier that remains is the one the comment above that map states — *only the
map generator reads it*, so trainers, scripts and story flags still come from
the two GBA decomps. So the client and the server now share a region's geography
and do not yet share its content, which is a different and much smaller problem
than the one this paragraph used to describe.

*And the converter question was answered no, then answered yes, on the arrival
of the thing that was missing.* The first answer was **no converter**, and it
was right for its own reasons: 26 terrain-behaviour bytes over a tenth of
HeartGold's tiles had **no oracle at either end**, and a converted map would
stand, look right, and lie about its walls. Then both Gen 4 trees named their
behaviours upstream, `mmo/data/TERRAIN_MAP` was generated from the two enums, and the
oracle existed. `mmo/tools/portmap.py` is the converter. Since 2026-08-30 it
takes **regions** rather than a map: `--region johto,kanto` carries all 538
maps HeartGold's own headers put in one region or the other, out of the
player's cartridge, onto one matrix per region for the outdoor halves and one
each for the rooms and caves behind their doors. Both in one package, because
that is the only way the doors between them work. The server generates the same maps and the same walkable
surface from the same decomp and the same table, so both halves agree about
where a wall is without either reading the other.

**Two engine numbers had to move, and both are patches this repository owns.** A
city was well inside them; a region is two orders of magnitude more world.

| number | engine | here | why |
|---|---|---|---|
| `PC_MODFS_MAX_MAPS` | 16 | **1024** | one cooked row per map, and Johto and Kanto are 538. Host-side static, 84 bytes a row, so 1024 costs 86 KB of the port's own image and nothing of the DS heaps. The lookup became a sorted binary search at the same time, because `map_header.c` asks it for every field of every header it is handed |
| `MAX_MAP_PROP_MODEL_FILES` | 768 | **1152** | the engine loads a prop by ABSOLUTE model id — `mapPropModelFiles[mapPropModelID]` — so an appended model needs a slot of its own, and the two regions append 529 on top of the 590 this game ships. The array is pointers inside one `AreaDataManager`, one allocation from `HEAP_ID_FIELD1`, so the raise costs 1,536 bytes of a heap this client already builds 0x1E000 larger than the engine does |
| `NUM_FLAGS` | 2912 | **3840** | a defeated-trainer flag is `TRAINER_DEFEATED_FLAGS_START + trainer` and that block is exactly 928 flags for exactly 928 trainers, with `FLAG_BAG_ACQUIRED` at 2400 right behind it. A ported trainer numbers from 928, so the engine's arithmetic walks out of the block and sets a flag of this game's story. The array grows at its **top**, where it renumbers nothing, and `Script_*TrainerDefeated` sends a ported number there. The added space is two declared bands: 160 for the SYNTHETIC ids this client already hands out for engine state outside `VarsFlags`, then 768 for ported trainers — all 738 HeartGold has. It costs 116 bytes of `VarsFlags` and nothing on the wire: both directions of 0xCB carry flags as a sparse list of ids |

`mmo/tests/mapformat_test.sh` holds the porter's own copy of these numbers to
the patches, in both directions: a porter believing 768 props would refuse a map
that loads, one believing more than the patch grants would write past an array,
and a flag ceiling that drifted from the patched one is a defeated flag landing
in this game's own story. The last of those is also a compile error — the
`MMO_SCRIPT_FLAG_MAX == NUM_FLAGS` assertion in `platrevamp_script.c` — because a
wire constant and an engine array that disagree about how many flags there are
is not a thing to find at run time.

**The synthetic band is why the ported one does not start at 2912.** This
client already hands out flag ids past the engine's last one for state the
engine keeps *outside* `VarsFlags` — the running shoes are a `PlayerData`
boolean, and without a row in the server's record a rejoin walked everywhere
again. That was "ids just past NUM_FLAGS", a sentence rather than a number, and
the ported block was written across it: `MMO_SCRIPT_FLAG_RUNNING_SHOES` is
3000, so beating one particular ported trainer would have granted the running
shoes instead of being remembered — and a synthetic id is diverted **by id** on
the way in, so nothing would have reported the swap. The band is declared now
(2912..3071), the ported block starts after it, and `platrevamp_script.c` will not
compile if a synthetic id leaves it.

Black is still shut, and for the older reason: there is no Gen 5 source in this
tree to name anything, and walkability itself is unnamed, with three candidate
bits sitting at 41.3%, 47.2% and 52.4% and nothing to choose between them. That
price fails *silently*, which is the tie-break. The measurement is
[MAPFORMATS.md](MAPFORMATS.md) and `tests/mapformat_test.sh` re-derives it from
the cartridge on every run.

**Scripts were the one thing still shut, and half of that opened on
2026-08-30.** The oracle turned out to be the two assemblers: both games state
the exact operand widths of every command, the two sequences line up as the
same table with a few insertions, and 73 macro names spelt identically in both
trees confirm the runs or veto them. `mmo/data/SCRCMD` is that alignment and
`tools/portscript.py` uses it — not to remap a script but to **fold** one,
because a ported region is a world where the source's story has not happened
and every read of one of its flags or variables therefore has a known answer.
1,148 of the two regions' 2,476 script entries fold whole and **964 of their
people and signs say their piece**; the text they say crosses for nothing, the two
charmaps being identical. [MAPFORMATS.md](MAPFORMATS.md) carries the evidence
and the refusals.

**Trainers were on that list and came off it the same day**, and the reason is
that they never needed a script. Both games turn an object event's script id
into a trainer number with the same arithmetic off the same two bases — 3000
and 5000, from both trees' own constants — and this game's own
`Battles_Trainer` common script does the whole encounter off it. So what a
ported trainer takes is its data: `trdata` is 20 bytes field for field in both,
`trpoke` is the same length for all 22 shapes either game uses and crosses
verbatim, and `trmsg` is read with the same six lines on both sides.
`tools/porttrainers.py` appends the 390 of them Johto and Kanto stand on the
ground, and `mmo/data/TRAINER_CLASS` pairs 287 of their classes on two oracles and
stands the rest in. What is still shut inside that: a *scripted* battle — a gym
leader or a rival, 48 scripts — whose command carries two operands more than
this game's; arrival scripts; sound effects inside a script; and the story
itself — 367 flags and 174 variables of Johto's against 103 unused flags and 20
unused variables here, so carrying them rather than folding them needs a store
of the port's own. **Unova** is gated on a Gen-5
decomp mature enough to source it. **Hoenn is not planned** — there is no
DS-native official source, so it would be original content creation, out of
scope here.

**What would open the rest:** a flag and variable store belonging to the port,
which `mods/platrevamp/src/platrevamp_script.c` is already most of the way to — it
shadows the whole `VarsFlags` block every frame and reports what moved, so the
block is already this client's to answer for. With one, a ported script would
branch on Johto's own story instead of on the fact that it has not happened.

## 9. Battle mechanics are Gen-4 and hardcoded — **handled by design**

The engine's battle math — the type chart, move data, critical-hit constants —
is baked into static tables that encode DS-era rules, which do not match the
modern mechanics an online server runs. The engine cannot be made to compute
modern outcomes by editing data alone.

Handled by the client's shape rather than by touching those tables: the server
owns every battle rule and computes every outcome, and the engine is used only as
a **presenter**, grafted onto its existing compute-versus-present split (the same
seam its own link battles already run over). The hardcoded mechanics tables are
never consulted for an outcome; they are display data at most, and the
display-data gaps are entry 4's concern.

## 10. The wide margins are 3D-or-black — **measured and decided**

A wide frame is at most **684** columns (`PLATREVAMP_VIEW_WIDE_MAX`, raised from
the engine's 342 by the mod's `pc_view.h` patch so an adaptive aspect can
follow a window past 16:9, up to 32:9); 16:9 asks for
**340**. Those extra columns exist only in the 3D layer. They are not a place
the 2D engine can draw, and copying `pc_gpu2d.c` to compose more than 256
columns does not change that.

**Measured 2026-08-19** on the fused build at
`~/decomp/pokeplatinum`, `--aspect 16:9`,
`PC_WIDE_DEBUG=1`, picture read from the view channel (wide refuses
`--dump-frames`):

* A title boot publishes 340 columns with the 3D gate closed (`live=0`). Both
  screens fill every panel pixel and **zero** of the 16,128 margin pixels. The
  2D engine's picture stops at column 255.
* A `BOOT_WORLD` boot into Twinleaf bedroom publishes 340 columns with the 3D
  gate open (`live=1`, `dispcnt=00011f18`). The top panel has hundreds of
  colours; the extra columns stay black because this room's geometry does not
  reach them (polygon dump, frames 280–299: screen-space X **113–273**, none
  in 0–41 or 298–339). Engine B's margins are forced black either way
  (`d1[x] = 0` in `pc/src/pc_view.c`).
* Sprite X is signed nine bits, **-256..255** (`pc/hw/pc_gpu2d.c`). The OBJ
  scanline is `objline[256]`. The composed surface is `PC_VIDEO_WIDTH` **256**.
  This client's host overlay (ROM-font HUD and nameplates) clips at that
  width and writes the 256-wide surface *before* the wide compose, so it
  cannot reach the margins either.

**Decision.** The published extra columns hold 3D world, or black. Do not copy
pc_gpu2d.c. UI that has to stay legible at a modern size scales the
256-column panel. The window fits that 256×192 layout (times the
internal-resolution multiple). Extra published columns do not take layout space:
a 16:9 frame and a 4:3 frame occupy the same dest in the same window, and chat,
party and a server-driven menu live in the panel and enlarge with it. 2D chrome in the extra columns would be a hook after the
wide compose, or viewer-side, and is a different task. Interiors stop
short of the extra columns (bedroom poly X 113–273). Outdoor geometry
fills them; the cartridge field camera is the default stance (see §12).

`tests/wide_margin_test.sh` is the check: it re-reads those bounds and boots
both scenes.

**What would reopen it:** sprite X no longer signed nine bits, a 2D scanline
wider than 256, `PC_VIDEO_WIDTH` no longer 256, or the wide compose writing
the 256-wide surface into the extra columns.

## 11. Host-surface text is the ROM font's 16px cell — **measured and decided**

The ROM font is a **16px** cell, charcode-indexed, with a per-glyph advance
(`isMonospace` is FALSE for all four banks; FONT_SYSTEM maxLetterHeight 16,
maxLetterWidth 11). Half-width Latin — the band our names and HUD ASCII
use — advances **6** (measured: `I` and `W` both 6, `Wanderer` 48). The
engine printer already walks that table. Nameplates and the chat strip
already blit it onto the host RGB surface.

The leftover second font was a 5×7 overlay in `platrevamp_boot.c`, same 6px
pitch, 7px ink, drawn at scale 2 for 14px. It could not draw the names the
wire already carries, and SETTLED §6's falsifier has fired: an overlay-safe
engine-text path exists (nameplates, chat). The HUD and the no-device
keyboard now blit FONT_SYSTEM through `platrevamp_font_draw_utf8`. Host-surface
text is the **ROM font**, not a second 5x7.

A 2× blit of that cell onto the 256-wide surface was rejected: 16.2 already
scales the panel, and a 32px nameplate is as tall as the sprite it sits on.
An outline / FreeType face was rejected: that is a second renderer, and
retail's NotoSans does not transfer (there is a DS glyph bank here).

`tests/font_test.sh` is the check: it re-reads the cell and dumps the NET
strip of a session title, which must carry the ROM glyph's shadow.

**What would reopen it:** FONT_SYSTEM's maxLetterHeight no longer 16, the
HUD painting a 7-row bitmap again, or a dest-resolution text path landing
in the viewer so host-surface glyphs are no longer the panel's 16px cell.

## 12. The field camera stays the cartridge's — **measured and decided**

Draw distance, vertical FOV and framing stay the cartridge table in
`src/overlay005/field_camera.c`. DEFAULT is **667** units at **8.09°**,
looking down **59°**, game aspect **4:3**. The engine already widens the
horizontal frustum for a wide publish by scaling the clip matrix's X
column (`pc_gpu3d_set_wide`): the centre 256 columns are the native
picture, and the extra columns are world that was always there.

**Measured 2026-08-19** on the fused build at
`~/decomp/pokeplatinum`. Twinleaf Town
(header **411**, first-respawn tile **116, 886**), lab-warp, `--aspect 16:9`
and `4:3`:

* 16:9, frames 2000–2180: 3D gate live, poly X **0–340**, **16080 / 16128**
  extra-column pixels lit on engine A (every row), **84 of 84** mid-row
  margin pixels. Engine B's margins stay black. 0 assertions.
* 4:3, same warp: published **256×192**, poly X **0–256**, no extra
  columns. The extra world is the wide frustum, not a different camera.
* Bedroom at the same 16:9 (16.1): poly X **113–273**, **zero** extra-column
  pixels. The room is small; the 3D gate being live is not enough.
* Land data loads **four 32×32** chunks (`QUADRANT_COUNT`). That bound is
  past what 16:9 asks for: the outdoor dump already reaches both published
  edges.

**Decision, reopened 2026-08-23 and resettled.** The cartridge field camera
is the **default**, not the ceiling. The owner asked to see more world than
the fixed 192 rows show, and the one lever those rows leave is distance, so
`field_camera.c.patch` now scales the table's distance by
`PLATREVAMP_CAMERA_DISTANCE` (the launcher's `camera-distance`, 100–130
percent) at FieldCamera_Create, sliding the far plane by the same span.
Everything else in the old decision stands: the angles, FOVs and near
planes are not touched, no FOV is widened, and with the variable unset or
100 the built camera is bit-for-bit the cartridge's. Measured on the same
16:9 Twinleaf lab-warp: retail 109 black pixels of 65,280; **130% is 93,
with 4 at the edges**; **200% is 851, with 659 at the edges** — the far
corners begin to show world past the loaded map. The ceiling is **130**
(narrowed from 200 on 2026-08-24, the owner's call): it is the farthest
stance the measurement above finds no darker than the cartridge's own, and
everything between it and 200 trades world for corners that are not
there. A cutscene's own absolute `Camera_SetDistance`
still lands exactly where it was authored.

`tests/camera_test.sh` is the check: it re-reads those bounds, holds the
patch to distance-and-far-plane-only, and lab-warps Twinleaf Town at 16:9
twice — retail, and the 130% ceiling, expecting a farther camera that still
fills the frame to within those measured margins.

**What would reopen it:** DEFAULT no longer 667 units at 8.09°, the game
camera no longer 4:3, land data no longer four 32×32 chunks, a 16:9
Twinleaf Town whose extra columns stay black, or the patch reaching past
distance and far plane into angle, FOV or near plane.

## 13. The game ticks once per VBlank; present is decoupled — **measured and decided**

The console ran at **59.8261 Hz**. The port's guest audio still does:
`pc_audio_advance(560190)` is one frame of the 33,513,982 Hz clock
(`pc/src/pc_os_lite.c`), and the host pacer is the same number:
`pc/src/pc_view.c` sleeps **16_715_113 ns** (560190 cycles, **59.8261 Hz**)
after each publish, unless the display's own refresh paces it, when `PC_PACE` is not 0 — and only then, because `pc_view_publish` returns
before the sleep when there is no `PC_VIEW` channel. Headless is unthrottled
on purpose. One `OS_Halt` is one VBlank is one game frame; the whole engine
is written against that. Input is sampled once per VBlank at the publish
point, one frame after a scripted line would apply — the same ordering a
console's ARM7 refresh gives its ARM9 reader. The window polls keys and the
pen every present and publishes on change, before the picture, so a press
during this wait reaches the next sample rather than the one after it.

**Measured 2026-08-19**, when the pacer still slept 16_666_667 ns, on
`~/decomp/pokeplatinum` and the window
in this repository:

* Engine pacer: 16_666_667 ns, and only on a `PC_VIEW` channel. Guest
  audio: 59.8261 Hz. They are not the same clock, and they never were:
  the pacer is host sleep, the audio is guest cycles per VBlank. 120
  VBlanks with no channel finish in a fraction of a second, paced or
  not. The same 120 with a channel take two seconds when paced.
* Dummy-driver window, software renderer, no vsync: "paced by the clock".
  The fallback claimed 59.83 Hz and implemented 16 ms plus 1 ms every
  third present (**61.22 Hz**). It is 16+17+17 ms now (**60.07 Hz** over
  12.3 s, 736 presents). Present still copies the last published frame.
* Vsync, when the backend grants it, already presents at the display rate
  and repeats the last published frame. That is decoupled present. A
  144 Hz panel does not make the game tick 144 times a second.
* The mouse is the stylus. It is polled every present and latched; the
  game still samples at VBlank. There is no cursor in the overworld.
  A live UP written onto the page at `frame_lo` 2100 was consumed at
  VBlank **2101** (`PC_RECORD_INPUT`). One frame.
* 60 VBlanks on a `PC_VIEW` channel with the pacer on: **1.02 s**.

**Decision.** Keep the **game on VBlank**. Do not interpolate published
frames. Do not drive the game from the display clock. Present stays
decoupled: vsync at the panel's rate, and a clock fallback of **60.000 Hz**
(`platrevamp_view_pace_ms`: 16+17+17 ms). A
millisecond delay cannot hit 59.8261 Hz.

`tests/pace_test.sh` is the check: it re-reads those clocks, refuses a
published-frame interpolator, and times a paced fused boot plus a dummy
window.

**What would reopen it:** the engine pacer no longer 16_715_113 ns, the
clock fallback no longer 16+17+17, a second published frame blended in
the window, or the game ticking from the display's vsync.

## 14. Sound stays on the engine's sequence mixer — **measured and decided**

Sixteen SPU channels and eight sequence players share them, from the
live archive (`playerInfo` in `res/sound/pl_sound_data.json`). Cries
occupy channels 14 and 15. A battle pauses field BGM.

| player | id | channels | what |
|---|---|---|---|
| PLAYER_PV | 0 | 14, 15 (`0xC000`) | cries — two SPU channels |
| PLAYER_FIELD | 1 | 0–10 (`0x7FF`) | field BGM |
| PLAYER_ME | 2 | 0–10 | fanfares |
| PLAYER_SE_1..4 | 3–6 | 11, 12, 14, 15 (`0xD800`) | effects |
| PLAYER_BGM | 7 | 0–10 | non-field BGM |

Title (`SEQ_TITLE00`, 1172) keys on channels **4, 5, 6, 7** at start —
already past two. The live archive names **1013** sequences (2133 slots):
226 music (FIELD + BGM + ME) + 782 SE + 5 PV. The audio lab's title /
silence pin is still `065ddcf69f6fc88d` peak 1570 against
`61678e1cf6f040d5` peak 0. A sequence already carries volume **0–127**
and pan **0–127**. Battle anims pan; the field does not pan by tile.

**Measured 2026-08-19** on
`~/decomp/pokeplatinum` and the fused
build in this repository:

* `PC_LAB_AUDIO=pin` on `mmo/build/fused/pokeplatinum`: named=1013,
  played=8, failed=0, 0.08 s. Title and silence hashes match the
  port's audio-lab pin.
* `Sound_Impl_PauseOrStopFieldBGM` pauses `PLAYER_FIELD` when a battle
  starts (`SOUND_SCENE_BATTLE`). A map change fades (`Sound_FadeOutBGM`)
  and `Sound_Impl_PlayFieldBGM` returns early only when the sequence id
  is unchanged.
* The host surface is the stereo ring at the rate the page advertises:
  32,728 Hz, the console's, or 48,000 with cubic interpolation when the
  engine's `PC_AUDIO_RATE` / `PC_AUDIO_INTERP` ask for it, which every
  session this client starts does -- the engine's default stays the
  console's, because the oracle and the pins are, and the finer output is
  not a setting on this side any more. `launcher.cfg`
  already had `audio` on/off. The engine already had
  `Sound_SetPlayerVolume` (0–127) and cartridge ducking uses it.

**Decision.** Keep the **engine's sequence mixer**. Do not add a second
synthesizer. Do not invent 3D position — pan 0–127 is what a sequence
can express. Battle pauses field BGM; a map change replaces it when the
sequence id changes. A mixer a player can set is **music and sfx 0–100**
(default 100) on those players, composed with ducking, via
`platrevamp_mixer.c` and `PLATREVAMP_MUSIC` / `PLATREVAMP_SFX`.

**The one exception (owner, 2026-10-05): the development build's Quake
mode.** The owner asked for that joke mode to be completely Quake, its
sounds and soundtrack included, so `platrevamp_quake_sound.c` (with its Ogg
decoder in `platrevamp_quake_vorbis.c`) mixes Quake's effects and music out of
the tester's own install on the host, laid over the console's mix as it
enters the ring (`pc_audio_set_overlay`). It runs only while that mode is on,
in a development build, offline, and its music mutes FIELD/BGM/ME through the
mixer's own scale while it plays. The game's sound is still the engine's
sequence mixer and nothing else; the exception is those two files and is not
a precedent for anything outside them.

`tests/sound_test.sh` is the check: it re-reads those bounds, refuses a
foreign player anywhere but those two files, and runs the audio lab at
default, music=0 and sfx=0.

**What would reopen it:** the SPU no longer 16 channels, the archive no
longer 8 players / 1013 named sequences, pan no longer 0–127, a second
synthesizer in the window or the mod, interpolated 3D position, or
music/sfx no longer scaling FIELD/BGM/ME apart from SE/PV.

## 15. Forty-eight remotes at native are not a slideshow — **measured and decided**

`PC_BENCH` names four spans (3D rasterize, 2D compose, publish, audio
mix); the rest of the frame is "elsewhere", which is the guest. The
engine's default bench is 9,000 frames of the recorded new-game replay,
one player, native, no server. Pointed at the fused build
(`make -C mmo portbench`) on 2026-08-19:

* 9,000 frames in 31.54 s — **285.3 fps** unpaced (4.76× realtime).
* 3D 1,721 µs/frame (49.1 %), 2D 1,344 µs (38.3 %), audio 197 µs,
  elsewhere 243 µs. Publish is 0 without a `PC_VIEW` channel.

That replay is mostly 2D title. A crowd on screen is a settled outdoor
field. Twinleaf Town (header **411**, tile **116, 886**), continue from
a lab-minted save, 3,000 frames unpaced, synthetic remotes through
`PLATREVAMP_FAKE_CROWD` on
`~/decomp/pokeplatinum`:

| remotes | shape | fps | × 60 | 3D µs | 3D alone |
|---|---|---|---|---|---|
| 0 | native | 136.6 | 2.28 | 4,174 | 240 |
| 4 | native | 131.7 | 2.20 | 4,365 | 229 |
| 12 | native | 124.3 | 2.07 | 4,670 | 214 |
| 0 | 16:9 | 111.9 | 1.87 | 5,781 | 173 |
| 12 | 16:9 | 103.4 | 1.72 | 6,285 | 159 |
| 0 | `--hd3d 2` | 56.9 | 0.95 | 14,377 | 70 |
| 12 | `--hd3d 2` | 51.6 | 0.86 | 15,946 | 63 |
| 12 | 16:9 + `--hd3d 2` | 40.1 | 0.67 | 21,490 | 47 |

A crowd of twelve on Twinleaf Town at native is **not a slideshow**.
Twelve remotes cost about **12 fps** there (~1 fps each); 2D compose
does not move. The bedroom (`PLATREVAMP_BOOT_WORLD`) is cheaper still:
279.8 fps alone, 244.4 with twelve.

**`--hd3d 2` on that outdoor map drops below 60 fps with nobody else
there.** The crowd is not what does it. Measured 2026-08-19, tried as
the launcher default on 2026-08-20, and taken back the same evening: a
windowed session on Route 201 with one other player reported *157 of
300 frames late and skipped* -- the port's own pacer saying it cannot
draw half of them. The default is **1** (`PC_HD3D` unset); 2 and 3 stay
one click away in the launcher's graphics panel, for a machine that can
hold them. The launcher stops at 3 (2026-08-23): at 4 the measured
Windows machine dropped half its frames and drew a smeared 3D layer — a
fault measured to sit downstream of the rasterizer (its threaded output
matched a serial re-render pixel for pixel while the smear stayed on
screen) and still open. The port itself still takes a hand-set
`PC_HD3D=4`. 16:9 with twelve is still 1.72× realtime at native 3D.

**HD costs the host surface, and that is not a performance question.**
From `--hd3d 2` up the port re-composes the 256-column panel out of the
2D engine's own recorded state for every pixel the 3D layer is showing
at (`pc_view.c` `view_compose_hd` → `pc_gpu2d_hd3d_row`). Over the
world that is every pixel, so anything painted onto the guest surface
after the renderer — which is where a nameplate used to be drawn — is
thrown away before the frame is published. Measured on a live pair the
day the default moved to 2: the client reported 1,007 plates drawn and
0 projected off screen, and the window showed none of them. Host-drawn
overworld overlays therefore belong in the window, off the `.hud` page,
not on the guest surface; `platrevamp_label.c` says the same from the
other end.

**Re-measured 2026-10-02, when the drawn crowd went to forty-eight**
(entry 1): the same Twinleaf Town save and recipe, the fused build of
that day, native, 3,000 frames unpaced, on the same host:

| remotes | fps | × 60 | 3D µs/frame |
|---|---|---|---|
| 0 | 439.1 | 7.32 | 736 |
| 12 | 376.4 | 6.27 | 795 |
| 48 | 284.7 | 4.75 | 904 |

About **0.03 ms a remote a frame** -- most of it the guest walking and
drawing map objects, not the rasterizer -- so forty-eight is 1.4 ms on
a desktop. The handheld is the machine that cannot spare it: about
4.8 ms of slack at hd3d 2 (2026-09-12) on a CPU several times slower,
so it keeps twelve (`PLATREVAMP_VISIBLE_PLAYERS`, set in
`mmo_android_main.c`) until a device measurement says otherwise.

**Decision.** Keep **forty-eight visible remotes** on a desktop, twelve
on the handheld. Do not lower the ceiling to buy HD. Default HD is 1.
Do not skip remote billboards. Nothing of ours needs HD any more
either: the nameplates that used to be lost to the HD compose are the
window's now.

`tests/crowd_perf_test.sh` is the check: it re-reads that decision, and
times forty-eight remotes on Twinleaf Town at native against a 60 fps
floor.

**What would reopen it:** forty-eight remotes at native on Twinleaf
Town dropping below 60 fps unpaced, or the handheld measuring what one
costs there.

## 16. Presentation is a screenshot pin — **measured**

Properties (margins black, dest size, glyph shadow, outdoor extra
columns lit) do not notice the picture moving inside those bounds.
The pin is four published pictures and two composed window sizes,
compared by hash:

* Native session title, `PC_DUMP_FRAMES` digest of frame 200
  (`AB12E413EC7B743D`). HUD and ROM-font NET line live here.
* 16:9 attract, both published planes. Extra columns stay black
  (the 2D title). `--dump-frames` is refused beside `--aspect`, so
  the picture is a P6 of the view channel packed at width 340.
* 16:9 session title, both published planes. The HUD is on this
  frame; a sliver of the left extra columns is lit (142 pixels at
  x 26–41). That is the session picture, not the attract.
* That leftover page presented stacked at --scale 1 and --scale 2
  (`platrevamp-view --shot`). Dest is **256×384** and **512×768** — the
  256-column panel, not 340. Extra published columns do not take
  layout space.
* 16:9 Twinleaf bedroom (`BOOT_WORLD`), both published planes.
  Extra columns stay black. Outdoor extra-column *fill* stays
  `camera_test.sh`.

Sound, pacing and crowd fps have no picture.

`tests/screenshot_test.sh` is the check.

**What would reopen it:** any of those hashes moving, or a 16:9
stacked `--scale 2` shot whose dest is 680 wide.

---

**How to read this list.** The *handled* entries are load-bearing decisions this
client has already committed to and can be checked. The *planned* entries are
known work with a known shape. The *open* and *not planned* entries — the region
format question above all — are where a promise would be a guess, and are the
ones to read before committing this client to a scope. Where an entry has moved
because a wall fell, it names the check that keeps it down; where a number this
page used to publish turned out not to be reproducible, it says so and stays
withdrawn rather than quietly disappearing.
