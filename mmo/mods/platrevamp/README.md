# platrevamp — the client, as an engine mod

Turns the single-player pokeplatinum `pc/` port into the platrevamp client by
adding client code and stacking authority patches onto the engine's own
build, without editing the engine tree. This directory is the client half of
that build; the engine half is the port's documented mod mechanism
(`pc/mods/README.md`).

For the honest inventory of what this single-player engine has no path for that
a shared online world needs — the player-count ceiling, free text, post-DS
content, region formats and the rest, each with what this client does about it —
read [`../../docs/ENGINE_LIMITS.md`](../../docs/ENGINE_LIMITS.md) first.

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

## Which shape an engine change takes

There are four ways to change how the engine behaves, and the choice is made on
how each one *fails*, because all four work when nothing has moved. The engine
is 803k lines under active development next door — 288 commits and 13,169
changed files in the last 90 days — so the base under any of them moves weekly.

**New behaviour is a mod source.** `src/*.c` compiles as game code, and when a
symbol it calls is renamed or deleted upstream, the link fails naming the file
and the line. That is the loudest failure available here and it is why this is
the default: everything that can be a function in `src/` should be.

**A patch is the smallest possible call into that function, and nothing more.**
Every patch in this tree is that shape — a declaration and a call, listed below —
and they should stay that shape. A patch has two failure modes and only one is loud:

* it stops applying: the compile rule prints one `SKIP` line, drops the object,
  and the link fails on that file's symbols. Loud, and measured.
* its context rots but the default fuzz absorbs it: it lands *somewhere*, the
  build succeeds, and nothing is printed. Silent — and it is not theoretical.
  The encounter patch had been landing on fuzz 1 since it was written, because
  its blank context line had lost its leading space. `make -C mmo patchcheck`
  is what catches that now, and `make -C mmo fused` runs it.

**And the context has to name ONE place.** `patch` finds a hunk by its context;
the line in the `@@` header is only where it starts looking. The TRAVEL hook in
`scrcmd.c` carried three lines of context, `return FALSE;`, `}` and a blank,
which occur at five sites in that one file, one of them thirty lines away and
declaring the identical local, so a shift would have put the hook into every
ordinary script menu and compiled. `tools/patch_sites.py` counts the sites and
`patchcheck` fails on more than one; carry the context out to the function
signature. **Keep the two sides the same length while you do it:** GNU patch
2.7.6 matched a hunk with four leading and three trailing context lines only at
fuzz 1, every line byte-identical, so widening one side alone puts the hunk on
fuzz, which is the thing being fixed. Cut the diff with `diff -u -U<n>`, or
widen both ends by the same amount.

There is one place the loud mode goes quiet: `pc/stubs.list` gives 144 symbols
a weak trap stub, so a dropped object whose symbols are on that list still
*links* and traps at run time instead. **Check that list before patching a new
file**; if it is on there, the change belongs in a mod source or a derived file
where its absence cannot be papered over.

**Derive a file into `mmo/` and own it outright** for host-layer programs we
ship rather than game code — the viewer and the launcher, which came out of
`pc/src/pc_view.c` this way. The cost is real and one-directional: that file
churned 13 commits in 90 days and no check tells us about any of them. Pay it
for programs whose behaviour we are diverging on purpose, not to avoid writing
a patch.

**Do not vendor the engine tree.** 13,169 files changed in 90 days is the merge
this would sign up for, and it buys nothing the three shapes above do not.

**A patch may also make the engine speak.** Two of the ones below add nothing to
what the game does and only make an existing failure audible — `GF_ASSERT` and
`Heap_Alloc`'s `AllocFail` are both written to act only when the DS comm stack is
initialised, so on a host every failed assertion and every exhausted heap in
803k lines was being discarded. That is the cheapest patch there is and the one
with the best return: it found a crowd ceiling nobody had written down.

## Layout

```
mmo/mods/platrevamp/
    README.md              this file
    src/*.c                new client code, compiled with the game's flags/ABI
    patches/<path>.patch   authority cuts, stacked onto the base pc/patches diff
```

`src/` holds the fusion glue: the net pump on the comms hook, connection state
drawn in the guest frame, boot-into-session, and the overworld's crowd
capacities. `patches/` holds the authority inversions as they land, phase by
phase.

## What is patched today, and why each one is a patch

Nothing under `pc/` is patched: this repository owns those files, so a change to
the port goes straight into `engine/pc/`. Patches are only for the decompilation.

Most of these are the same shape, a declaration and a call into `src/` and
nothing more, because that is the only shape whose failure is loud (above).
Some are not, and the test is not how long the hunk is: it is what the body is
built out of. A body that only reaches engine symbols a HEADER exports can move,
and several have: `scrcmd.c`'s two script state machines, the map-prop clone
machinery into `src/platrevamp_propanim.c`, the ported camera offsets and the
distance stance into `src/platrevamp_camera.c`, the A-press cascade and the
northward warp into `src/platrevamp_boot.c`, and `pokemon.c`'s repeated
species-archive hooks into `src/platrevamp_species.c` and `src/platrevamp_sprite.c`.

A body built out of the patched file's OWN statics cannot. `StartMenu_OpenApp`
is assembled from eight of `start_menu.c`'s, and `communication_system.c`'s
hunks from one file-static object. `fishing.c`'s added states are a state machine over `FishingContext`, a
typedef local to that file (the header exports only `void *FishingContext_Init`),
calling two file statics. And `communication_information.c` is not a body at
all: eleven `if (sCommInfo == NULL)` guards on a file static, each of them
shorter than the extern and call that would replace it. Those stay in the diff,
where a name going out from under them is a compile error rather than a link
error.

**Where a moved body needs a signature checked at both ends, declare it in the
engine header the patch already amends** rather than as an `extern` in the
patched source. `include/overlay005/map_prop_animation.h.patch` does this for the
six `platrevamp_prop_anim_*` functions: the engine file and the mod source both
include that header, so a signature that stops matching is a compile error. An
inline `extern` leaves the mod source with no declaration at all and a drift
becomes a silent ABI bug. It is not free, since a header patch rots as quietly
as a source patch, so pay it for pointer-heavy signatures and not for
`int f(void)`.

| file | the call | what it moves |
|---|---|---|
| `src/main.c` | `platrevamp_mod_frame()`, `platrevamp_boot_kind()`, `platrevamp_mixer_apply()`, `platrevamp_field_tex_apply()` | the per-frame client pump, which application a session boot enqueues, the music/sfx scale after SoundSystem_Init, and the field's texture pool and banks asked of the port before the first map |
| `src/sound.c` | `platrevamp_mix_player_volume()` | music and sfx 0–100 compose with cartridge ducking on the eight sequence players |
| `src/applications/title_screen.c` | `platrevamp_title_name()`, `_hold()`, `_present()`, `_leave()`, `_exit()` | the name on the title, that Continue / New Game is not the play path, and that the title leaves for character select (or the field, on a named join) |
| `src/player_move.c` | `platrevamp_player_set_movement()` | a committed tile step or turn goes up; the pad does not |
| `src/overlay005/field_control.c` | `platrevamp_local_encounters_enabled()`, `platrevamp_local_trainer_battles_enabled()`, `platrevamp_allow_local_warp()`, `platrevamp_field_interact_taken()`, `platrevamp_forced_move_taken()`, `platrevamp_warp_north_tile()`/`_taken()`, `platrevamp_fieldmove_tree_try()` | who decides a wild encounter, a trainer lock, a local warp, an A-press, a move the field made rather than one the player walked, and a warp walked into northward |
| `src/overlay005/field_camera.c` | `platrevamp_camera_scale_distance()`, `platrevamp_camera_offset_lookat()` | how far back the host holds the field camera, and the look-at offset a ported template carries; the ported rows themselves stay, being initializers in a file-static array |
| `src/overlay005/map_prop_animation.c` | six `platrevamp_prop_anim_*` declared in the header patch | one animated model placed many times in a room: every placement gets its own clone of the slot's animation object |
| `src/pokemon.c` | `platrevamp_species_member_index()`, `platrevamp_species_sprite_read()`, `platrevamp_species_no_sinnoh_dex()`, `platrevamp_sprite_undrawable()`, `platrevamp_sprite_drawable_species()` | which member of a species-indexed archive to read for a species this cartridge never shipped with, and what a species with no sprite sheet draws |
| `src/script_manager.c` | `platrevamp_allow_local_script()`, `platrevamp_allow_on_frame_script()` | who starts a FieldTask cutscene — and, since the Underground, whether a cavern script starts at all |
| `src/field_map_change.c` | `platrevamp_map_object_capacity()`, `platrevamp_prepare_dynamic_map_features()`, `platrevamp_underground_menu_exit()` | how many people one map may hold, the Distortion World / platform-lift overlay id the cut VM used to write, and the Underground menu's own GO UP |
| `src/overlay005/fieldmap.c` | `platrevamp_texture_slot_capacity()`, `platrevamp_overworld_anim_capacity()`, `platrevamp_heap_size()`, `platrevamp_on_distortion_floor_change()` | how many appearances, how many animating objects, how big the field's own heap is, and a Distortion World floor change |
| `src/field_system.c` | `platrevamp_heap_size()`, `platrevamp_field_heap_destroyed()`, `platrevamp_underground_field_leaving()`, `platrevamp_underground_walks_as_overworld()`, `platrevamp_underground_scramble()` | the other two field heaps, the moment their heap ceases, the Underground taken down with the field it lives in, what walks an underground player, and the two traps that walk them somewhere else |
| `src/system.c` | `platrevamp_heap_resize_templates()` | how much of the main arena the game's screens may have |
| `src/map_object.c` | `platrevamp_map_object_deleting()` | a remote player's avatar, freed with the object it belongs to |
| `src/resource_collection.c` | `platrevamp_texture_pool_full()` | a trap where the texture allocator's NULL was written through |
| `src/error_handling.c` | `platrevamp_engine_assert_failed()` | the engine's own assertions, which this port was discarding |
| `src/heap.c` | `platrevamp_engine_heap_full()` | the same silence one level down, in `AllocFail` |
| `src/trainer_info.c` | `platrevamp_trainer_name_set()`, `..._set_from_string()`, `..._copied()`, `..._new_string()`, `platrevamp_trainer_money_may_write()` | how wide a trainer name may be, a copy into an 8-slot field that had no bound, and whether a live session owns the cash |
| `src/bag.c` | `platrevamp_bag_may_write()` | whether a live session owns the bag |
| `src/overlay007/shop_menu.c` | `platrevamp_shop_buying()`, `platrevamp_shop_price()` | a purchase is an intent; the shelf price is the server's |
| `src/applications/bag/main.c` | `platrevamp_shop_selling()` | a sale is an intent |
| `src/applications/mail_viewer.c` | `platrevamp_mail_paint()` | the three sentence windows print the server letter, not Easy Chat |
| `engine/own/compat/font_manager.c` | `Font_GlyphIndex()`, which takes the place of a weak one there | which glyph stands in for a code point the ROM font cannot draw, and whether anyone is told |
| `engine/own/compat/font.c` | `Font_HasManager()`, no patch | whether a font can be drawn from at all, for a caller that is not part of a screen |
| `src/applications/naming_screen.c` | `NamingScreen_EntryColumn()` | how many glyphs the entry row can hold, once a chat line asks for more than a nickname |
| `src/game_options.c` | `platrevamp_button_mode()` | which of the three pad-level button modes is in force, and that the save no longer decides it |
| `src/battle/battle_controller.c` | `platrevamp_battle_emit()`, `BattleController_SendMessage()` | who supplies the message the battle scene draws from, and the pump's way into the same funnel |
| `src/battle/battle_controller_player.c` | `platrevamp_battle_compute()` | whether the local arithmetic runs at all |
| `src/battle/battle_io_command.c` | `platrevamp_battle_present()`, `platrevamp_battle3d_present()` | what the scene actually executed, as it executes it, and the battle model motion it starts (attack, hit, faint) |
| `src/pokemon_sprite.c` | `platrevamp_battle3d_draw()`, `_drew()`, `_polygon_id()`, `_measure()` | whether a battler with a package model (`battle3d/<species>.nsbmd`) draws that model instead of its sprite quad and shadow, which polygon ID a sprite takes while models are outlined, and the size of the sprite art a model is fitted to |
| `src/battle_anim/battle_anim_system.c` | `platrevamp_battle3d_copy()` | whether a move animation's copy of a battler shows anything: a battler drawn as a model moves by its own motion, so its copies are left clear |
| `src/battle/battle_main.c` | `platrevamp_battle3d_arm()` | that only the battle's own sprite draw may swap in models, so other screens keep their sprites |
| `src/communication_system.c` | `platrevamp_link_battle_net_id()`, `_connected()`, `platrevamp_underground_comm_up()`, `platrevamp_ug_send()`, `platrevamp_ug_net_id()`, `platrevamp_ug_queued()`, `platrevamp_ug_player_connected()`, `platrevamp_underground_set_movement_state()` | which net id a link battle runs under, how many of us there are, that the Underground's top screen may draw the local marker, who is present down there (which is how a talk menu notices the other player has gone), and the pipe every one of the Underground's own commands goes round |
| `src/communication_information.c` | `platrevamp_comm_trainer_info()` and eleven `sCommInfo` guards | who a net id is when the cavern's own text asks for a name, and a link battle result written into a record store the comm boot never made |
| `src/unk_0207A6DC.c` | `platrevamp_link_battle_active()` | the comm command table is not registered for a battle whose transport is our own |
| `src/underground/manager.c` | `platrevamp_underground_talk_interact()` and an `sUndergroundMan` guard | who is standing on the tile an A press faced, when the comm slots hold nobody and the person there is one of the server's entities; and the top screen's per-frame message drain, on a cavern whose comm resources were never allocated |
| `src/underground/player_talk.c` | `UndergroundTalk_IsActive()` | whether either talk menu is on the screen, which is when the field is given back and the other end is told it ended |
| `src/comm_player_manager.c` | `platrevamp_comm_player_is_local_mirror()` | the local player's comm slot is a copy of where their avatar is, not a source of movement |
| `src/comm_manager.c` | three `sCommMan` guards | a group that does not exist cannot be reset, paused or told not to connect |
| `src/wireless_manager.c` | four `sWirelessManager` guards | a radio that was never booted has no callbacks to register and no connection to pause |
| `src/network_icon.c` | `platrevamp_network_icon_wanted()` | the Underground's connection icon, off this client's round trip rather than a signal strength — and its three asset names, which are the cartridge's and not this ROM's |
| `src/item_use_functions.c` | `platrevamp_underground_item_menu()`, `_field()`, `_check()` | the Explorer Kit, from the bag and from the Y button, going both ways |

`src/resource_collection.c`, `src/error_handling.c` and `src/heap.c` are worth
the patch on their own terms: `ErrorHandling_AssertFail` and `AllocFail` are both
written to speak only when the DS comm stack is initialised, which on a host it
never is, so **every** failed `GF_ASSERT` and every exhausted heap in an
803k-line engine was returning in silence. Making those two loud is what found
the overworld animation-manager ceiling.

`src/trainer_info.c` and the two font files are the text ones.
`TRAINER_NAME_LEN` is 7 and the field is `charcode_t name[8]` inside a save block
whose sections are fixed size, so the constant cannot move; what moves is which
of the engine's two name accessors is authoritative. The fixed field keeps its
seven glyphs and every screen, comparison and save write behaves as before, while
`TrainerInfo_NameNewString` — whose type is the engine's own heap-allocated
`String` — carries the whole name. `TrainerInfo_SetName`'s `CharCode_Copy` ran to
`CHAR_EOS` with no bound into that eight-slot array, which is fine for a naming
screen that caps at seven and is a buffer overrun for the first name that comes
off a wire. `FontManager_TryLoadGlyph` is the other half: it substituted '?' in
silence for anything past the font's 509 glyphs, and underflowed to glyph index
0xFFFF for charcode 0. `mmo/tests/name_test.sh` is the check for both.

The three battle ones are the pair that owns a seam rather than a value, and
the cut that stops the other half. A single-player fight already puts a typed
message between the half that computes and the half that draws, and
`SendMessage` is the one funnel every one of them crosses; the hook there may
hand the scene a message from somewhere else entirely, and the one in
`BattleSystem_ExecuteBattlerCommand` says what the scene did with it. The
compute hook sits at the top of `BattleContext_Main` and can skip the
arithmetic for the frame; the next message then goes through
`BattleController_SendMessage`, which is that same funnel, so the ring and the
presenter's clear stay the engine's. The emit hook is the only patch in this
tree that can change what the engine is handed rather than only observe it.
`mods/platrevamp/src/platrevamp_battle.c` records the crossing and can supply it, and
none of that happens in a build nobody asked to measure.
`mmo/tests/battle_seam_test.sh` is the check.

`src/map_object.c` is the odd one out in that it moves no policy: it gives a
remote player's `PlayerAvatar` an owner. The avatar is a separate 192-byte
allocation from the map object it drives, out of a heap that outlives the map, so
dropping the pointer on a map change lost it for good — 2304 bytes per map change
with twelve players on screen. `MapObject_Delete` is the one point every deletion
path reaches, because an ordinary map change *prunes* the object table rather than
rebuilding it. `mmo/tests/heap_test.sh` is the check.

## What you must supply

This client is code stacked onto the pokeplatinum decompilation; it carries no
game content of its own. Everything a person must provide comes from a **built
decomp ROM** — the same one the `pc/` port runs on — and none of it is produced
by anything in this repository. A built decomp lives in the engine tree at
`engine/build/rom/`, produced by the decomp's own toolchain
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

**A release is laid out so step 2 is the one that answers.** `mmo/package.sh`
(also `make -C mmo package`) copies the game, the window, the front door and the
netcode into one directory with the game at `bin/pokeplatinum` and an empty
`rom/` beside it — which is exactly the path step 2 resolves — so a player drops
their ROM in `rom/`, runs `./platrevamp`, and nothing has to be named. The launcher
looks in the same place for the same reason. The release carries no game data and
the packaging refuses to build one that does.

The **save file** is for a single-player boot only: `$PC_SAVE` names it,
defaulting to `<rom>.sav` beside the ROM, with a rolling `.sav.bak`;
`PC_SAVE=none` runs ephemerally. A session (`PLATREVAMP_SESSION` set) forces
`PC_SAVE=none` inside the process before the card is asked, so a player
`.sav` is neither loaded nor written. The engine still has a RAM save
image — every accessor reads it — minted new and seated from the server.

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
$ mmo/build/fused/pokeplatinum --rom engine/build/rom/pokeplatinum.us.nds \
      --view platrevamp &
$ mmo/build/fused/pcview platrevamp
```

**It must be run from a shell that can reach your display** — under WSL, your
own terminal. `engine/pc/play.sh` is the engine's equivalent one-liner but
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
`mmo/ENGINE_COMMIT` (the sha on its last line; the rest is comment): the pret
pokeplatinum commit `engine/` builds against. The port itself is tracked in this
repo, so only that decompilation can drift. Nobody types it: `make -C mmo pin`
reads it out of the decompilation checkout's git and writes the file and
`mmo/ENGINE_SURFACE` together. `make -C mmo enginecheck` compares that
checkout's `git HEAD` to the pin. `make -C mmo
fused` runs that check first, so the drift is the first thing you read, ahead of
any error the changed engine then produces.

**A sha on its own turned out to be a poor question, and this is the measurement
that showed it.** The bump on 2026-08-15 crossed **43 engine commits touching
6,080 files**, of which **three** touched anything this build depends on:
`src/field_map_change.c` and `src/overlay005/field_control.c` (a sound-effect
constant renamed to `SEQ_SE_*_sseq`), and `include/constants/heap.h`
(`HEAP_ID_55` given the name `HEAP_ID_POFFIN_BERRY_SELECTION`, values unmoved).
A banner that fires on the sha is a banner nobody can act on, so after a while
nobody reads it — and the same banner is then there when the drift *does* matter.

`mmo/ENGINE_SURFACE` is the half that can be acted on: every engine path this
build depends on by **content**, with the hash it had when the pin was last
verified. `make -C mmo pincheck` re-computes them. A file we patch is hashed as
what the compile hands our patch — after `strip_asm.py` and the engine's own
`pc/patches` diff (`tools/engine_pipeline.sh`, the one copy of that pipeline);
everything else is hashed as its bytes. `enginecheck` now leads with that answer:
a drift whose surface is clean gets one line, and a drift that reached a file we
patch or a header we include gets the banner.

**This is not the same question as `patchcheck`,** which asks whether our hunks
still land on exact context and fails when they do not. `pincheck` asks whether
anything we depend on changed *at all*, including well away from a hunk — an
early return added above our hook, a heap id renumbered. Those keep every hunk
exact and can still change what the client does.

**Neither check is a gate on an ordinary build,** and `pincheck` is deliberately
not in `make test`. The engine is expected to move; blocking every unrelated run
the moment a stranger's editor touched one of our headers is exactly the
wallpaper this was built to end. They gate a *bump*. (`enginecheck` also SKIPs
cleanly if the engine has no reachable git `HEAD`, and compares committed `HEAD`
only — the engine's uncommitted working-tree changes are `enginewip`'s job.)

### When the pin moves

**Following upstream is deliberate and evidence-driven; there is no schedule and
no commit-count trigger.** The pin moves when one of these is true, and not
otherwise:

* a run needs something upstream — a fix, a symbol, an interface the client is
  about to build on;
* `pincheck` names a surface change that is *not* benign, so the client is
  running against a base it can no longer reason about;
* the surface is clean and a run has the budget: adopting a base that costs
  nothing to adopt is how the next bump stays small.

Rejected: tracking `HEAD` every run (the pin stops meaning "verified" and every
run pays a fused rebuild for churn that never reaches us), and never bumping (the
drift banner becomes wallpaper, and the eventual bump is a diff nobody can read —
which is where this project was at 43 commits).

### What a bump has to prove

1. **`make -C mmo pincheck`, and read the diff of every path it names.** Not the
   6,080-file diff — the two or three that reached this build. `git log
   --oneline <pin>..HEAD -- <path>` in the decompilation checkout is printed for
   each.
2. **`make -C mmo patchcheck`**, every hunk still on exact context and every
   hunk's context still naming ONE site in the file. Fatal, and the one that
   catches a patch landing in the wrong place with the build silent. An offset
   is printed and is not fatal: exact context at another line is what an engine
   that gained a line above the hunk looks like, and ten of ours are there today.
3. **`make -C mmo fused` builds, and the five fused checks in `make test` boot
   it** — `crowd`, `heap`, `name`, `label`, `ceiling`. A clean link is not a boot.
4. **`make -C mmo abicheck`** — the flags the client compiles `-m32` with are
   still the flags the engine compiles with.
5. **Re-read the ceilings a moved file sets.** Anything the client caps itself
   against because the engine does — pool capacities, name lengths, the `main.c`
   pump hook — was read out of engine sources at a point in time. A bump that
   touched those files is a prompt to re-read them, not to assume.
6. **`make -C mmo pin`, then commit the two files it changed together.** It
   re-runs `patchcheck` and `abicheck`, reads the engine's committed `HEAD`, and
   writes `mmo/ENGINE_COMMIT` and `mmo/ENGINE_SURFACE` from it in one step, so
   the two cannot name different commits and no sha is ever typed. It refuses a
   mid-edit engine, because a sha cannot name one. `pincheck` still fails on a
   manifest written for a different sha, in case one file is ever edited alone.
   The bump's reasoning goes in the commit message; the pin file carries no
   changelog, its git log is the changelog.

**Who decides:** whoever bumps it, on the evidence of steps 1–4. A commit that
fails any of them is not pinned; the client stays on the last good one and the
break is investigated first.

**What the manifest cannot cover.** `generated/movement_actions.h` is included by
a mod source and is built into `engine/build/pc/geninclude` from `res/` —
there is no committed path to hash, so `pincheck` reports it as unresolved every
run rather than pretending. If a mod source starts including another generated
header, expect the same line.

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
that the game's overlay cannot hold: the DS naming screen is a 6x13 grid
over five pages whose buffer is 20 charcodes, and the engine's strings are
its own `charcode_t` with per-glyph font lookup, never free ASCII. The
viewer's input back-channel is no help either. Look at what it
carries (`pc/include/pc_view.h`, the `in_*` fields the port samples every
frame): the twelve DS keys, the pen (down, x, y), the window aspect, quit and a
turbo word this client stopped writing. No characters. There is nowhere for a
typed letter to go.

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
(the drawing primitive, too: FONT_SYSTEM, the same cell the HUD now blits), and
lives entirely in this mod — nothing in the read-only
engine's channel protocol changes. Widening the channel would fork that protocol
(the shared-page layout, its version, and the viewer are the engine's, not
ours), teach the viewer a PC affordance the DS UI was never shaped around, and
split the source of truth for input across two trees. The on-screen keyboard is
cheaper to build, cheaper to undo, and testable in this binary alone.

The keyboard widget itself, and the name/text encoding bridge between the
server's UTF-16 and the engine's `charcode_t`, are a later phase; this settles
only that text enters through the guest frame over the input the channel already
has, so no channel version bump is on the roadmap.

**The widget now holds the engine's own grid.** A chat line, a creator name
and a search box share `src/osk.c`, whose layout is generated from
`applications/naming_screen.c` rather than invented. The overlay is still
what a nickname is typed on — it cannot hold 32 UTF-16 units, and it owns
both screens — and the conclusion above is unchanged: no channel version
bump, because the re-hosted grid reads the same twelve keys and the same
pen.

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

- **32 texture slots** on the console, **64 in this client**
  (`TextureResourceManager_New(n, …)`, `n` from the port's `PC_FIELD_TEX_SLOTS`,
  which `platrevamp_field_tex_apply` asks for at boot), split into
  `preloadCount + 3` reserved for the map's own preloaded graphics and
  `n − (preloadCount + 3)` free for everything loaded on demand. `preloadCount`
  is per-map data, 0…24 (`MAX_MAP_OBJECTS_TO_PRELOAD`), so at the console's 32
  the room left for *new distinct appearances* ranged from **29 down to as few
  as 5**; at 64 it is 61 down to 37.
- **8 model-shape slots and 8 frame-sequence slots** (4 reserved / 4 free each).
  Keyed by shape, not by object — every upright human avatar shares one model and
  one walk sequence — so these do not bind for a crowd of ordinary players, but a
  mix of more than four *distinct body shapes or mounts* on screen at once would.
- **64** map-object structs / billboard-list entries / load-queue entries
  (`MapObjectMan_New(fieldSystem, 64, 5)`, `field_map_change.c`), matching the
  object cap.

**The texture slots are not the binder for a crowd, and were exactly the binder
for six looks.** Measured — synthetic crowds spawned through the real glue on
real maps, 6.7.2 — a crowd costs the texture pool *nothing*: it is keyed by
graphics id (`ov5_021ED334` returns early when the id is resident), and while
every remote player wore one of the engine's two trainer models a crowd of sixty
cost two slots. The six-look catalog (`include/appearance.h`, 2026-09-09) ended
that: six players in six looks cost six, and on a map that preloads 24 the
engine's 32 left three, so three of them stood outside the Jubilife Pokemon
Center as shadows with no picture (2026-09-11).

**Why the count could not simply be raised, and where the fix lives.** The
engine keeps the pool's id table inline in its billboard manager,
`int unk_60[32]` (`include/overlay005/struct_ov5_021ED0A4.h`), and
`ov5_021ED7D0` clears exactly 32 of it whatever count went to
`TextureResourceManager_New` — so every pool above 32 walked the reserved and
free searches over the `BillboardList *` behind that array and crashed on the
next map load, and this client's old `PLATREVAMP_TEXTURE_SLOTS` door promised up
to 256 of what the struct could not hold. Growing the array in place is the
rejected fix: the struct is embedded in `MapObjectManager`, which five
translation units size, and neither the port's `pc/patches` nor a mod header
patch can change a header for all of them at once. The fix is the port's
(engine commit `ecaed17085`, `pc/src/pc_field_tex.c`): the table lives
host-side, bound to its manager by pointer, sized by `PC_FIELD_TEX_SLOTS`
(4…128, the console's 32 by default), and the two accessors are pointed at it
by the port's own patch on `ov5_021ECE40.c`. This client asks for 64.

**And the count was the smaller half.** With the pool at 64 and 35 slots free
on Jubilife, the same three players still stood as shadows. A look's walk
sheet is **12,288 bytes** of texture VRAM; the field's 3D textures — the
city's buildings and ground and every sprite sheet — share VRAM banks A and B,
256 KB, out of a linked-list allocator that frees only on a map change; and
`TexRes_AllocVRam` never looked at the keys it got back, so a sheet the banks
had no room for was written into the resident table with the error key and
drew nothing. Measured with the port's ledger (`PC_TRACE_TEX=1`): Jubilife's
own textures take ~111 KB, three 12 KB sheets fit and the fourth found no
room. Bank D is unassigned by the field's plan (its captures go into C), so
`PC_FIELD_TEX_BANKS=3` puts the field's textures on A, B and D — 384 KB — and
all six sheets load with 100,992 bytes to spare. This client asks for three
banks at boot; the port reports a sheet that found no room once per id in
every build (`pc-tex:` on stderr), which the base game never did.

**Two pools do bind, and one of them was not on this list at all.** The map
object table (64) is shared with the map's own NPCs, and the busiest map in the
game authors 51 of them. The **80 overworld animation managers**
(`FieldEffectManager_InitAnimManagerList`, `fieldmap.c:806`) are one per
*animating* object, shared with field effects — nobody had written that down, and
it was found by making the engine's assertions loud and walking maps with a crowd
of 32 on them.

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

**Raising the ceiling is a lever now, and the field heaps no longer hold it
down.** The capacities are constructor arguments and this build owns them
(`src/platrevamp_crowd.c`): the object table is **160**, the animation list
**200** and the main loop's system tasks **512** (80, 88 and the engine's 160
until 2026-10-02). The first two had to move together: 88 objects with the animation list left at 80
killed the busiest maps, and 108 animation managers with the table left at 64 let
a crowd push the map's own NPCs out of it.

These pools are carved from `HEAP_ID_FIELD1` and `HEAP_ID_FIELD2`, at 236 and 232
bytes an entry, and the heaps are `src/platrevamp_heap.c`'s now. Two things that
were written down about them were wrong: the field's FIELD1 is **0xC4000** from
`sMapLoadMode[]`, not the 0x20000 of `HEAP_SIZE_FIELD1` (which only
`clear_game.c` uses), and its free space on a settled map is **69–209 KB** across
nine outdoor maps, not 7 KB — what a raise runs into is the map load's transient
peak, not the steady state. FIELD1 is **+0x1E000** and FIELD2 **+0x4000** here,
out of a **+0x23000** APPLICATION taken from the main arena's unused tail so that
nothing already allocated loses room. At those sizes 160 objects with 200
animation managers load every probe map, where before the raise the second map
aborted on an exhausted heap. **The twelve below is therefore no longer a heap
number**; what it costs the map's own objects is measured, and re-deriving it is
its own sweep.

**Forty-eight remote players are drawn, and sixty-four stand anywhere with
nothing running out** (2026-10-02; twelve before). The re-derivation swept the
forty busiest maps with crowds of 12 to 64 and found the wall nobody had
listed: the main loop's 160 system tasks, one per map object and one per
animation manager, so a bigger object table with the engine's task pool
crashed where a small one asserted. Sized together (the table is in
`src/platrevamp_crowd.c` and `ENGINE_LIMITS.md` entry 1), sixty-four stand on all
forty maps with no assertion. The glue's slot space is
`PLATREVAMP_ENTITY_NETID_CEIL` (64); how many are drawn is the client's
`PLATREVAMP_VISIBLE_PLAYERS` (48, twelve on the handheld), and past it the client
tracks everyone and draws the nearest. A spawn is still refused when the
object table has fewer than four slots free. What a crowd costs past the pools
is loading: a sheet nobody wears yet is read into FIELD1 and freed when it
lands, so `platrevamp_boot.c` puts bodies and followers on two new sheets a frame
and caps the different catalog bodies worn at once at twelve. On Twinleaf Town
forty-eight of them at native run 284.7 fps unpaced (`ENGINE_LIMITS.md` §15).
`tests/crowd_test.sh` is the pool check, `tests/crowd_perf_test.sh` the
frame-cost check, `tests/ceiling_test.sh` the built sizes and
`tests/heap_test.sh` the memory they are drawn from.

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

`Font_HasManager()` was a patch until the engine's fonts became our own. A
nameplate drawn over the world is by definition not part of a screen that loaded
a font, and `Font_TryLoadGlyph` does not check: there is no other way to ask.
