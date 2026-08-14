# platrevamp — the client, as an engine mod

Turns the single-player pokeplatinum `pc/` port into the MonMMO client by
adding client code and stacking authority patches onto the engine's own
build, without editing the engine tree. This directory is the client half of
that build; the engine half is the port's documented mod mechanism
(`pc/mods/README.md`).

For the honest inventory of what this single-player engine has no path for that
a shared online world needs — the player-count ceiling, free text, post-DS
content, region formats and the rest, each with what this client does about it —
read [`../../ENGINE_LIMITS.md`](../../ENGINE_LIMITS.md) first.

## Why a mod

The port already draws both DS GPUs in software, ships an SDL2 viewer, plays,
saves and pumps a comms hook at the top of every frame. The client is not a
second program next to it — it is code and patches compiled *into* that binary,
with the game's own flags, headers and ABI. The port has exactly one supported
way to do that without touching its tree: a mod. A mod compiles new `src/*.c`
as game code and stacks `patches/<path>.patch` onto existing sources (after the
base `pc/patches` diff), which is precisely the shape the authority inversions
need — e.g. the movement-commit override lands as
`patches/src/player_move.c.patch`.

## Layout

```
mmo/mods/platrevamp/
    README.md              this file
    src/*.c                new client code, compiled with the game's flags/ABI
    patches/<path>.patch   authority cuts, stacked onto the base pc/patches diff
```

`src/` holds the fusion glue: the net pump on the comms hook, connection state
drawn in the guest frame, boot-into-session. `patches/` holds the authority
inversions as they land, phase by phase.

## What you must supply

This client is code stacked onto the pokeplatinum decompilation; it carries no
game content of its own. Everything a person must provide comes from a **built
decomp ROM** — the same one the `pc/` port runs on — and none of it is produced
by anything in this repository. A built decomp lives in the engine tree at
`$ENGINE_DIR/build/rom/`, produced by the decomp's own toolchain
(`configure` then `ninja -C build/rom`); this project only reads it.

**At build time**, `make fused` runs the engine's build, which reads two files
out of that directory and stops with a clear message if either is absent:

- `build/rom/main.nef.xMAP` — the ROM link map. The engine lifts linker-script
  symbols (arena bounds, stack sizes, overlay digest) from it. Missing:
  `pc/Makefile: … main.nef.xMAP missing -- configure and ninja build/rom first`.
- `build/rom/trainer_ai_script.o` — the trainer-AI bytecode, lifted into a C
  table and linked in (a zeroed stub here crashes the first battle). Missing:
  `pc/Makefile: … trainer_ai_script.o missing -- ninja -C build/rom first`.

The engine's generated game headers likewise come from that configured build
dir. In short: **build the decomp ROM once, in the engine tree, before
`make fused`** — the fused build refuses rather than guesses without it.

**At run time**, the binary reads the ROM image itself,
`pokeplatinum.us.nds` (~128 MB), for every asset, map, sprite and string; it is
memory-mapped as the cartridge. The port resolves its path in this order:

1. `$PC_ROM` (or the `--rom <path>` flag, which sets it);
2. `<dir of the executable>/../rom/pokeplatinum.us.nds`;
3. `build/rom/pokeplatinum.us.nds`, relative to the working directory.

Missing at every step, it refuses and exits: `pokeplatinum-pc: cannot open the
ROM image at <path>` / `(build it: ninja -C build/rom; or set PC_ROM)`.

**The fused binary needs `--rom`/`PC_ROM` explicitly**, because it lands in
`mmo/build/fused/` — step 2 resolves to `mmo/build/rom/`, which does not exist —
so only an explicit path or a working directory holding `build/rom/` finds it.
That is why the run example below passes `--rom` outright.

The **save file** is optional and auto-created: `$PC_SAVE` names it, defaulting
to `<rom>.sav` beside the ROM, with a rolling `.sav.bak`; `PC_SAVE=none` runs
ephemerally. A server-authoritative client will not keep authority here (that is
Phase 2.6's save-shim question), but the engine still expects the backup chip to
answer, so the file is written unless suppressed.

**On distribution.** The ROM and its build products are copyrighted game data;
this repository ships none of them and the build reads them from the engine tree
in place. What a *built client* may bundle or distribute is a licensing question
for a person to decide, not this build — out of scope here.

## Building it

```console
$ make -C mmo fused
```

That is the whole thing. It builds `libplatrevamp.a`, then runs the *engine's own*
build with three overrides — `MODS_DIR` pointing its mod mechanism at this
directory, `MODS=platrevamp`, and `EXTRA_OBJS` putting the archive on the same
link — and lands everything in `mmo/build/fused/`. The engine tree is only read.

To open the window, run the port and the port's viewer (they are two processes
on purpose — the port is `-m32` and the host's SDL2 is 64-bit, so they meet in a
shared-memory page, not in a link):

```console
$ mmo/build/fused/pokeplatinum --rom $ENGINE_DIR/build/rom/pokeplatinum.us.nds \
      --view platrevamp &
$ mmo/build/fused/pcview platrevamp
```

**It must be run from a shell that can reach your display** — under WSL, your
own terminal. `$ENGINE_DIR/pc/play.sh` is the engine's equivalent one-liner but
it looks in `build/pc-mods` and follows neither override, so it does not run an
out-of-tree build.

Without a window, `--frames N --dump-frames DIR` writes a PNG per frame, which
is how the fused build is checked in an automated shell.

## Pinning the engine, and knowing when it moves

The fused build stacks this mod onto the engine's own sources, and those
sources advance in the engine repo next door under their own development — the
build is authored against a base that moves. Left unpinned, that rot is silent:
a fused build breaks one day with a compile error deep in an engine source, and
nothing says the base changed rather than the client.

So the commit the fused build is *known* to build against is recorded in
`mmo/ENGINE_COMMIT` (the sha on its last line; the rest is comment). `make -C
mmo enginecheck` compares `$ENGINE_DIR`'s `git HEAD` to that pin and, on a
mismatch, prints a loud banner naming both commits and what to do. `make -C mmo
fused` runs that check first, so the drift is the first thing you read, ahead of
any error the changed engine then produces.

**The check is a warning, never a gate.** The engine is expected to move — most
moves don't break the fused build — and blocking on every one would make `make
fused` unusable while the base is under active development. The banner is
context for when a build *does* break; it never stops a build that would
otherwise succeed. (It also SKIPs cleanly if the engine has no reachable git
`HEAD`, and compares committed `HEAD` only — the engine's uncommitted
working-tree changes are not captured.)

**Bumping the pin — what gets re-measured, re-patched, and who decides.** When
the engine has moved and you want this client to adopt the newer base:

1. **Re-measure the build.** `make -C mmo fused` must link *and* boot against the
   new commit — the guard verifies neither, only that a pin exists, so this is
   the real check. Boot far enough to draw (the `--frames N --dump-frames DIR`
   oracle, no display needed) rather than trusting a clean link alone.
2. **Re-check the patches.** Every `patches/<path>.patch` here stacks onto an
   engine source by line context; an engine edit to a patched file can make a
   hunk apply to the wrong place or fail outright. If a patched file moved,
   confirm the patch still lands where the authority cut intends. (Today there
   are no authority patches yet — the first lands in Phase 4 — so this step is a
   no-op until one exists, but it is why the pin matters more as the client
   grows.)
3. **Re-measure the ceilings the engine set.** Anything the client caps itself
   against because the engine does — the comm-player and texture-slot limits, the
   name lengths, the save-block layout, the `main.c` pump hook — was read out of
   engine sources at a point in time. A bump that touches those files is a
   prompt to re-read them, not to assume.
4. **Update `mmo/ENGINE_COMMIT`** to the new sha once the above holds.

**Who decides:** whoever bumps it, on the evidence of step 1 — a bump is adopting
a base that demonstrably still builds and boots, not a routine sync. A commit
that fails step 1 is not pinned; the client stays on the last good one and the
break is investigated first.

## How the engine reaches a mod that is not in its tree

The port used to resolve every mod under the hardcoded `$(ROOT)/pc/mods/<name>`.
It now takes `MODS_DIR ?= $(ROOT)/pc/mods`, substituted at the six sites that
spelled that path — the existence check, the source glob, the object mapping,
the change-detection `find`, the patch path and the object rule — and normalized
with `abspath`, because the mod object rule matches its prerequisite textually.
The default is the port as it was; only an override moves the lookup.

Two things were measured here rather than assumed, because both are ways this
could have worked in appearance only:

- **Change detection follows an out-of-tree mod.** Editing a file here moves
  `build/.modstamp`, so the game objects a mod patch could have touched rebuild.
  This is exactly what a symlink from `$(ROOT)/pc/mods/platrevamp` into this tree
  did *not* do — the stamp's `find <mod> -type f` does not descend a symlinked
  root, so edits stopped triggering recompiles, silently. (The symlink would
  also have been a write into the read-only engine repo.)
- **Patches resolve out of tree.** A `patches/<path>.patch` here is found,
  stacked after the base `pc/patches` diff, and its code is in the object — the
  mechanism the authority cuts are authored against.

A mod source compiles with the game's include path only, so this directory's
sources reach the client's own headers by relative path
(`#include "../../../include/client.h"`).

## Text input: an on-screen keyboard, not a wider channel

The client will eventually need free text — chat lines, a trade-search box —
that the game has no path for: the DS naming screen is a fixed-charset app, and
the engine's strings are its own `charcode_t` with per-glyph font lookup, never
free ASCII. The viewer's input back-channel is no help either. Look at what it
carries (`pc/include/pc_view.h`, the `in_*` fields the port samples every
frame): the twelve DS keys, the pen (down, x, y), the window aspect, quit and a
held turbo key. No characters. There is nowhere for a typed letter to go.

There are two ways to close that gap, and this client takes the first:

1. **Draw an on-screen keyboard in the guest frame** and drive it with the pad
   and pen the channel already delivers — a key grid the player thumbs through,
   or taps. Text is assembled inside the guest process; the channel never sees a
   character.
2. **Widen the channel** — add a text field to the shared page, bump its version,
   and have the viewer capture the host keyboard's text events into it.

The first is chosen, and it is not a workaround — it is how the DS does text at
all. The console has no keyboard; every game that takes a name or a message
paints a key grid on the touch screen and reads the pen. Building one here keeps
the client on the platform's own idiom, uses input the channel already carries
(the drawing primitive, too: the same 5×7 font `src/platrevamp_boot.c` paints the
connection HUD with), and lives entirely in this mod — nothing in the read-only
engine's channel protocol changes. Widening the channel would fork that protocol
(the shared-page layout, its version, and the viewer are the engine's, not
ours), teach the viewer a PC affordance the DS UI was never shaped around, and
split the source of truth for input across two trees. The on-screen keyboard is
cheaper to build, cheaper to undo, and testable in this binary alone.

The keyboard widget itself, and the name/text encoding bridge between the
server's UTF-16 and the engine's `charcode_t`, are a later phase; this settles
only that text enters through the guest frame over the input the channel already
has, so no channel version bump is on the roadmap.

## How many other players the overworld can draw at once

A shared world puts many players on one map square, and the engine has a hard
ceiling on that the client has to stay under. It is not the ceiling the obvious
numbers suggest, and the difference matters, so it was traced through the
engine's field-object code rather than guessed from the sprite counts.

**Overworld people are 3D textured billboards, not 2D sprites.** Every NPC —
and every remote player, since the engine's own multiplayer avatars reuse the
same path — is a camera-facing quad textured by the field-object subsystem
(`src/overlay005/ov5_021ECE40.c`), fed by the 3D geometry engine. The 128-entry
hardware OAM and the field's 2D OBJ character-VRAM pool (`RenderOam_Init(…,124,…)`
and the 20-task / 32 KB `CharTransfer` set up in `src/overlay005/fieldmap.c`) are
a *different* subsystem — the HUD, map-name popup, and field effects — and do not
gate people. Sizing a player budget against 128 sprites would be sizing against
the wrong pool.

The field-object subsystem is built once per map, in
`ov5_021ECC20(mapObjMan, 32, preloadCount + 3, ids, throttle)`
(`fieldmap.c`), with these pools:

- **32 texture slots** (`TextureResourceManager_New(32, …)`), split into
  `preloadCount + 3` reserved for the map's own preloaded graphics and
  `32 − (preloadCount + 3)` free for everything loaded on demand. `preloadCount`
  is per-map data, 0…24 (`MAX_MAP_OBJECTS_TO_PRELOAD`), so the room left for
  *new distinct appearances* ranges from **29 down to as few as 5** depending on
  how much the map preloads.
- **8 model-shape slots and 8 frame-sequence slots** (4 reserved / 4 free each).
  Keyed by shape, not by object — every upright human avatar shares one model and
  one walk sequence — so these do not bind for a crowd of ordinary players, but a
  mix of more than four *distinct body shapes or mounts* on screen at once would.
- **64** map-object structs / billboard-list entries / load-queue entries
  (`MapObjectMan_New(fieldSystem, 64, 5)`, `field_map_change.c`), matching the
  object cap.

**So the binder is the 32 texture slots, effectively `32 − preloadCount − 3`.**
Distinct-*looking* players are the cost: thirty players sharing one skin need one
texture slot and fit easily; thirty players with thirty distinct skins, mounts or
outfits overrun the budget on a busy map. Textures must be shared across
identical-looking players, and the count of distinct on-screen appearances capped
under the free budget, on the client side before the field-object system is asked
to load them.

**Overrunning it is not graceful.** When every slot is taken,
`TextureResourceManager_AllocTexture` returns `NULL` (`src/resource_collection.c`)
and the caller writes straight through it with no null check
(`texResource->mode = mode`), so on the host this is a NULL-write **segfault**,
and on DS a write to address 0 — a crash or memory corruption, never a dropped or
placeholdered sprite. (A second, size-dependent limit sits underneath: the raw 3D
texture/palette VRAM byte pool, allocated per texture in `TexRes_AllocVRam`, is
never checked against `NNS_GFD_ALLOC_ERROR`, so if the byte pool empties before
the slot count it fails silently.) There is no soft-fail here to lean on: the
client must not hand the engine more distinct appearances than the free budget,
and the presence code that spawns remote players needs its own loud cap-and-cull
in front of the field-object loader before it can safely oversubscribe.

Raising the ceiling in the engine is not the lever available here. The `32` is a
single constructor argument, but it draws on finite 3D texture VRAM; bumping the
slot count without more VRAM just moves the wall to the silent byte-pool failure,
and the engine tree is read-only to this client in any case. The lever is the
client-side cap plus texture sharing across look-alike players — which is also
what keeps a crowded city cheap.

## The engine already has a presence system — half of it is the client's

The engine is not blank on multiplayer. `src/comm_player_manager.c` is a
complete, server-authoritative overworld presence system: it spawns remote
players as real field avatars (`PlayerAvatar_New` into the map's object
manager), tracks each with a *pair* of positions — an authoritative
`playerLocationServer[]` and a client-visible `playerLocation[]` — and slides the
avatar one tile at a time toward the client-visible target, timer-gated per
player, with a hard-snap resync when it has to catch up. Players are added and
removed by `netId`. It is built for the Underground and for the Union/Colosseum
battle room, and it is where the remote-player rendering this client needs
already lives. It was traced rather than reasoned about, because its shape
decides how much of presence is inherited and how much is new.

The system splits cleanly in two, gated on whether the local machine is the host
(`CommSys_CurNetId() == 0`):

- The **host-authority half** — stepping every player's authoritative position,
  forced ice/trap slides, checking one player against another's position, and a
  lockstep barrier that advances everyone in sync — only runs on the host. In
  this client that authority belongs to the server, so **none of that half
  runs**: the client never simulates another player's movement or collision.
- The **client-reconciliation half** — spawn, despawn, the incoming-position
  handlers (which take an already-deserialized buffer, not anything wireless),
  the tile-slide toward the target, and the hard-snap — is the design the client
  keeps. It is nearly all of what drawing other players walking requires.

But tracing how that half actually *runs* found it cannot be driven live from
the socket, and that is worth stating plainly. The incoming-position handlers
spawn an avatar synchronously, but the per-frame slide toward the target is a
file-local (`static`) function reachable only from the manager's frame task —
and that task runs the DS-radio *send* path on every tick and is gated behind the
comm system being initialized (which boots the radio) and per-slot on the comm
system's own connection state. The render half and the radio-send half share one
task body; there is no way to run the slide without also reaching for hardware
that is not here. So the client does not call this code. It **reimplements the
reconciliation algorithm** — the server/client position pair, the per-slot slide
timer, the opposite-facing on arrival, the hard-snap — in its own file, reading
`comm_player_manager.c` as the reference, and drives the engine's live,
radio-free avatar and map-object API directly (creating an avatar, facing it,
reading and setting tile positions, deleting its map object). The DS comm and
radio subsystems are never initialized: their globals stay null, nothing calls
into them, and the wireless stack that the port stubs out stays stubbed. A small
shim, all of whose entry points are named `platrevamp_*`, answers the two questions
the reimplemented code needs — which slot is the local player, and each remote's
appearance (gender, version, name) from server state — so that if it ever traps,
the trap names the shim rather than a wireless symbol nobody recognises. The
local player's own moves go up the client's socket, not through any of this.

Two engine assumptions do not survive a shared world and are handled on the
client side rather than in the engine:

- **`netId` is a raw array index into fixed slots.** The engine uses it directly
  to index every per-player array and derives each avatar's map-object id
  arithmetically from it. The server's entity ids are unbounded and are not slot
  indices, so the client maps server ids onto a small pool of slots.
- **That pool is 8** (`MAX_CONNECTED_PLAYERS`), and widening it means editing the
  read-only engine (the constant sizes structs, and much of the comm layer spells
  the same bound as bare `8`/`(7 + 1)` literals). Eight is also *under* the free
  texture budget from the previous section on some maps and over it on others, so
  the client caps visible remote players at the smaller of the two and culls
  loudly before handing the field-object loader anything — the loud cap-and-cull
  the previous section calls for. Eight concurrent visible players is honest for a
  first cut; a wider client-side table, if play needs one, is a later phase.

The net of it: the client reimplements this system's reconciliation algorithm
over the engine's live avatar API, feeds it from server packets, leaves its
host-authority half and the whole DS comm/radio subsystem dark, and keeps its own
`platrevamp_*` shim as the only bridge — the reconciliation *design* is inherited,
its wireless-bound *code* is not.
