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
charmap's row count — are read back out of the mod sources by
`tests/limits_test.sh` in `make test`, which fails when this page and the code
disagree about one of them. Everything else here is an observation of a
read-only tree at the commit `ENGINE_COMMIT` pins (`020d5ca5f9`): dated,
re-checkable by grep, and not automatically true tomorrow.

**One caveat as of 2026-08-18: that pin does not currently resolve.** The engine
checkout has no object `020d5ca5f9` on any branch, so `make pincheck` cannot
re-read the paths this page cites and the observations below cannot be checked
against the tree they were taken from. They are not withdrawn — they were
measured — but until the pin names a commit that exists, treat every engine
number here as dated rather than verified.

Three of these are large enough to have their own write-up already; this page
summarizes them and points at
[`mods/platrevamp/README.md`](mods/platrevamp/README.md) for the depth.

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
| map object table | 64 | `MapObjectMan_New(fieldSystem, 64, 5)` — **two sites**, `src/field_map_change.c:343` and `:364`, a fresh map and a reloaded one | one slot per body, shared with the map's own NPCs — the busiest map authors **51** (`res/field/events/events_union_room.json`, of 534 event files) |
| overworld animation managers | 80 | `int v0 = 80`, `src/overlay005/fieldmap.c:806`, passed to `FieldEffectManager_InitAnimManagerList` at `:812` | one per *animating* object, shared with field effects |
| texture pool | 32 | `ov5_021ECC20(…, 32, preload + 3, …)`, `src/overlay005/fieldmap.c:844` | one per distinct appearance: two trainer models if nobody picked a body, one more for each different catalog sprite |
| billboard queues | follow the object table | `ov5_021EDDAC`/`ov5_021EE320`, `src/overlay005/ov5_021ECE40.c` | 236 bytes of `HEAP_ID_FIELD1` per object-table slot |

**80 is not the engine's own ceiling on animation managers.** The same block
raises it to **112** when the map is the Distortion World
(`FieldMap_InDistortionWorld`, `fieldmap.c:808`), so a field that asks for more
than 80 is something the base game already does on one of its own maps.

**What this build does about it.** `mmo/mods/platrevamp/src/platrevamp_crowd.c` holds
all three capacities, each overridable per run: **object table 80, animation
managers 88, texture pool 32** — the last left at the engine's own number,
because a crowd costs it two slots however large it is. **Twelve remote players
walk a map with no pool running out**, where the old entry published eight for a
reason that was not true. Both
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

This build gives FIELD1 **+0x14000** and FIELD2 **+0x4000**
(`mmo/mods/platrevamp/src/platrevamp_heap.c`, each overridable per run), and takes the
room for both from a **+0x1A000 APPLICATION**, which is carved from the main
arena's unused tail rather than from APPLICATION's own spare — so no allocation
that fitted before may stop fitting. The arena had 178,360 bytes untouched and
keeps 71,864. Canalave's FIELD1 free goes from 69,424 to 151,344, and 160 map
objects with 200 animation managers loaded all nine probe maps in the run that
made the change, where at the engine's own sizes the second probe aborted on an
exhausted heap. **The twelve above is no longer a heap number; re-deriving it
against the raised pools is a measurement nobody has made.**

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
on them at all — and this build's 80 slots cut that to 21 rather than removing
it. A crowd on those maps costs the map its own NPCs, and no client-side cull can
fix it, because the table is filled after the crowd is placed.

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

Checked by `mmo/tests/crowd_test.sh` (twelve drawn, no pool exhausted, and both
traps reached with the cull off), `mmo/tests/heap_test.sh` (three map changes
with twelve on the map leave FIELD2 free space unchanged, and APPLICATION is
raised by the full amount out of the arena's spare) and
`mmo/tests/ceiling_test.sh` (the built sizes, and the starvation traps). Full
detail: README, *How many other players the overworld can draw at once*.

## 2. Free text — names and chat — **handled**

The engine has no free-text entry path at all. Trainer names are **7 characters**
(`TRAINER_NAME_LEN`, `include/constants/string.h:5`) in the engine's private
`charcode_t` encoding, not ASCII or Unicode, and every glyph is looked up
per-character in a ROM font; the DS naming screen is a fixed-charset app, and the
viewer's input channel carries the twelve keys and the pen, no characters
(`pc/include/pc_view.h`). MMO usernames and chat lines are neither 7 characters
nor charcode, and a player must be able to type them.

Handled in four built pieces. A UTF-16 and UTF-8 ↔ `charcode_t` bridge
(`src/charcode.c`) maps both ways against the engine charmap and flags anything
unmapped or over-length rather than silently mangling it; its table is generated
from the engine's own `tools/msgenc/charmap.txt` (`src/charcode_glyphs.gen.h`,
166 rows), which matters because the hand-written version of it reached 31 of
those rows and turned the entire accented Latin set into question marks. An
on-screen keyboard widget (`src/osk.c`) is drawn in the guest frame and driven by
the pad and pen, since that is how the DS takes text in the first place. A
creator name and a search box use that field (`src/entry.c`), because the engine
naming screen's 20-slot buffer cannot hold CreateCharacter's 32 UTF-16 units.
When a window is attached the same field also reads the `.text` page, so a real
keyboard types into the guest without widening the frame channel.

**A chat line does not use it.** It goes to the engine's own keyboard — the
naming-screen overlay the lobby has been launching for a character name all
along — over the field, on the field's own task path
(`mods/platrevamp/src/platrevamp_chat_entry.c`; `sub_0203DE98` is the engine
nicknaming a Pokemon by the same four states). That is an owner's call about
which of two working keyboards a player should meet, and the ceiling comes with
it: **a chat line is 19 glyphs**, because `NamingScreenArgs::nameInputRaw` is
twenty charcodes including its terminator, in a struct every caller of the
overlay allocates, filled whether a caller reads it or not. The row those glyphs
are drawn in was the tighter limit, at twelve — the entry window starts ten tile
columns in to leave room for an icon, and only fourteen 12-pixel cells fit after
it. That one moved: `patches/src/applications/naming_screen.c.patch` slides the
row left over the icon's columns exactly as far as it overruns, hides the icon
that was standing there, and leaves the prompt box empty, since all eight prompt
strings in the archive ask for a name and there is no ninth to add without
rebuilding the cartridge's text. A caller asking for twelve glyphs or fewer
computes the same numbers it always did, so every screen in the cartridge is
untouched.

The chat window itself (`src/chatwin.c`) is the 16-line ring plus that step,
painted with the ROM font onto the host surfaces so a map change does not tear
it down: the log on the lower screen while walking, a strip on the upper screen
while composing. START opens the keyboard and closing it sends. The lower screen
itself is the engine Poketch (`mods/platrevamp/src/platrevamp_poketch.c`): a session
enables the device before the field starts, so `ov5_021EA728` loads the Poketch
overlay instead of the unavailable ball. Chat paints a strip over the bottom of
that screen.

Which nibble of a decompressed glyph is the letter is **not** a constant, and
that is the second thing a caller outside the printer system has to know:
`Text_DecompressGlyph` writes the last text printer's own palette indices
(`text.c:271`), so a nameplate and the chat log say which they want first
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
inert). A session (`PLATREVAMP_SERVER` set) forces `PC_SAVE=none` before the
card is asked (`mods/platrevamp/src/platrevamp_save.c`), so there is no player
`.sav` to load or write; the backup chip is an erased RAM image and the
server is the authority. A boot with no server is still the port's, and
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

## 8. Regions are data for a different interpreter — **measured and answered: no converter**

Sinnoh is this engine's own region and needs no cross-decomp data. Kanto and
Johto, however, come from a *later* engine generation (`pokeheartgold`, a
populated submodule of this repository at `decomp/pokeheartgold`) whose maps are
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

*And the converter question is answered, not open.* It was measured on both
source generations and the answer is **no converter**: a foreign region is
refused rather than translated. HeartGold's container is twenty lines away and
its matrix and collision bit are free, but 26 terrain-behaviour bytes over a
tenth of its tiles and 853 renumbered script opcodes have **no oracle at either
end** — a converted map would stand, look right, and lie about its walls. Black
is worse: there is no Gen 5 source in this tree to name anything, and walkability
itself is unnamed, with three candidate bits sitting at 41.3%, 47.2% and 52.4%
and nothing to choose between them. Both prices fail *silently*, which is the
tie-break. The measurement is [MAPFORMATS.md](MAPFORMATS.md) and
`tests/mapformat_test.sh` re-derives it from the cartridge on every run.

So the option set is two rather than three — **host what this engine natively
draws, or author** — and foreign cartridge content enters only where it has an
oracle: a sprite does, because the engine's own loader reads the ported member
back, which is why [ASSETS.md](ASSETS.md) has an import path and this page has no
map one. **Unova** is gated on a Gen-5 decomp mature enough to source it.
**Hoenn is not planned** — there is no DS-native official source, so it would be
original content creation, out of scope here.

**What would reopen it:** a source that *names* these bytes where a check can
read it — a terrain-behaviour enum in either Gen 4 checkout
(`tests/mapformat_test.sh` watches for exactly that and fails when it appears),
or a Gen 5 decomp with a map struct in it. That turns a table of guesses into a
table that can be checked, and the question comes back with an oracle behind it.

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

---

**How to read this list.** The *handled* entries are load-bearing decisions this
client has already committed to and can be checked. The *planned* entries are
known work with a known shape. The *open* and *not planned* entries — the region
format question above all — are where a promise would be a guess, and are the
ones to read before committing this client to a scope. Where an entry has moved
because a wall fell, it names the check that keeps it down; where a number this
page used to publish turned out not to be reproducible, it says so and stays
withdrawn rather than quietly disappearing.
