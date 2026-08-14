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
scope). Every engine fact below cites the source it was measured from, in the
read-only engine tree this project builds against but never edits.

Three of these are large enough to have their own write-up already; this page
summarizes them and points at
[`mods/platrevamp/README.md`](mods/platrevamp/README.md) for the depth.

---

## 1. Many players standing in one place — **handled, capped**

The engine's overworld people are 3D textured billboards bound by a small pool
of resources, not the 128 hardware sprites the numbers first suggest. The field
object system is built with **32 texture slots**
(`TextureResourceManager_New(32, …)`, `src/overlay005/ov5_021ECE40.c`), of which
only `32 − preloadCount − 3` are free for on-demand appearances — as few as **5**
on a map that preloads heavily, at most **29**. Its own multiplayer avatar layer
caps connected players at **8** (`MAX_CONNECTED_PLAYERS`,
`include/communication_system.h:6`), and the map object table holds **64**
objects (`MapObjectMan_New(fieldSystem, 64, 5)`, `src/field_map_change.c:343`).
Overrunning the texture pool is a NULL-write **segfault**, not a dropped sprite:
`TextureResourceManager_AllocTexture` returns NULL and the caller writes straight
through it (`src/resource_collection.c`).

An MMO puts arbitrary crowds on one tile. This client cannot, and cannot raise
the ceiling from outside the read-only engine. It caps visible remote players at
the smaller of the 8-player and free-texture limits, shares one texture across
identical-looking players, and culls loudly before handing the loader more than
it can hold. Eight distinct visible players is the honest first-cut number.
Full detail: README, *How many other players the overworld can draw at once*.

## 2. Free text — names and chat — **handled**

The engine has no free-text entry path at all. Trainer names are **7 characters**
(`TRAINER_NAME_LEN`, `include/constants/string.h:5`) in the engine's private
`charcode_t` encoding, not ASCII or Unicode, and every glyph is looked up
per-character in a ROM font; the DS naming screen is a fixed-charset app, and the
viewer's input channel carries the twelve keys and the pen, no characters
(`pc/include/pc_view.h`). MMO usernames and chat lines are neither 7 characters
nor charcode, and a player must be able to type them.

Handled in two built pieces: a UTF-16 ↔ `charcode_t` bridge (`src/charcode.c`)
that maps both ways against the engine charmap and flags anything unmapped or
over-length rather than silently mangling it, giving long names their own
storage instead of the 7-glyph field; and an on-screen keyboard widget
(`src/osk.c`) drawn in the guest frame and driven by the pad and pen, since that
is how the DS takes text in the first place. One residual limit stands: a code
point with no glyph in the ROM font cannot be drawn, so names outside the font's
coverage render with a substitution marker, never a wrong glyph. Full detail:
README, *Text input*.

## 3. Server-driven UI the engine has no widget for — **planned / partly server-gated**

The engine's menus, windows and prompts are fixed, compiled-in layouts built for
the specific screens the single-player game shows. A server that wants to raise
an arbitrary menu, a custom prompt, an input box or a list the base game never
had has no generic widget to target. The message/dialog box is the one reusable
surface — the server can send a text id and the client renders it in the
engine's own window — but anything beyond that is new client UI.

Planned as a generic server-driven UI layer that maps server menu/prompt/list
descriptions onto engine widgets where they exist and onto new client-drawn ones
where they do not. Some of the surfaces that would drive it (social panels, guild
screens, shop pricing) are **server-side stubs today**, so that portion is
server-gated and does not begin until the server implements them.

## 4. Post-DS content has no assets — **planned (display only) / partly not planned**

The engine's mechanics data is Gen-4 and static. Its type table holds seventeen
real types plus a `TYPE_MYSTERY` placeholder and **no Fairy** type
(`generated/pokemon_types.txt` in the engine build); species typings, move and
ability data, and move animations are all frozen at what the DS era shipped.
Modern play adds an 18th type, retypes species, and introduces moves and
abilities — and animations for them — that the engine has never seen.

Because this client is server-authoritative, the *rules* for all of that belong
to the server, not the client; the client owns only **display**. Planned as a
display-data layer sourced from the server: the Fairy type in the type UI and
its matchup colours, modern typings on retyped species, and the names,
descriptions and types of post-DS moves and abilities. Authoring brand-new move
**animations** for effects the engine never drew is **not planned** — where an
animation does not exist the client falls back to a visible placeholder and
traps loudly rather than inventing one.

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

## 6. The save file the engine believes it owns — **handled**

The engine reads and writes its whole game state through raw pointers into one
RAM-mirrored save image (`SaveData_SaveTable`, `src/savedata.c:107`) and persists
it whole to a `.sav`. It enumerates its state as a table of blocks
(`SAVE_TABLE_ENTRY_MAX` of them, `include/constants/savedata/save_table.h:51`),
self-checks a CRC, and faults if a block it expects is missing. A
server-authoritative client can neither trust that file for game state nor stop
the engine from reading it.

Handled by a save-policy classification (`src/save_policy.c`): every block is
sorted into device-local (settings and hardware config — persisted), server-owned
(party, bag, money, flags, position — held in RAM only and re-seated from the
server each session, never written to disk as truth), or networked-service (trade
and mystery-gift surfaces — inert). The save file still exists because the engine
still expects its backup chip to answer, but it *means* only the local settings
document; the server is the authority for everything else.

## 7. The engine's own network stack is dead here — **handled**

The engine ships a full DS wireless stack — the NitroWiFi TCP/IP surface and the
DWC account layer — and all of it is stubbed out in this build: **154** symbols
are trapped (`pc/stubs.list`). Anything reused from the engine's `comm_*` code
therefore cannot reach real hardware; it has to be fed by this client's socket
instead of by the radio.

Handled for presence: rather than call the radio-bound comm code, this client
reimplements the reconciliation algorithm from `src/comm_player_manager.c` over
the engine's live avatar API, feeds it from server packets, and leaves the entire
DS comm and radio subsystem dark — its globals never initialized, its stubbed
symbols never reached. A thin `platrevamp_*` shim is the only bridge, so a trap
names the shim rather than an unrecognized wireless symbol. Full detail: README,
*The engine already has a presence system*.

## 8. Regions are data for a different interpreter — **open / partly not planned**

Sinnoh is this engine's own region and needs no cross-decomp data. Kanto and
Johto, however, come from a *later* engine generation (`pokeheartgold`) whose
maps are not data this engine can read: it has a different map header, a different
map matrix, and a different field-script command table — `scrcmd_9.h` exists in
that tree and does **not** exist in platinum. Its maps are data for a different
interpreter, not content that simply crosses over.

This is the largest remaining unknown and it is deliberately unresolved: the
honest outcomes include writing a format converter, running a second engine
binary, or Kanto and Johto being out of reach for a long time — and which one is
true has to be **measured** before anything is promised. Unova is gated on a
Gen-5 decomp mature enough to source it. **Hoenn is not planned** — there is no
DS-native official source for it, so it would be original content creation, out
of scope here.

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
ones to read before committing this client to a scope.
