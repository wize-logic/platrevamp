# Replacing the DS layers

The goal is an engine of our own with no Nintendo DS code or hardware model
under it. We get there one layer at a time, and the game stays playable after
every task.

Tick a box when the task meets [Done means](#done-means). Phases are in order
unless a phase says otherwise.

## Progress

| Phase | Replaces | Status |
|---|---|---|
| [0. Groundwork](#phase-0-groundwork) | nothing yet | done |
| [1. 2D screens and text](#phase-1-2d-screens-and-text) | background layers, windows, palettes, fades | done |
| [2. Sprites](#phase-2-sprites) | sprite memory and cell animation | started: 2.1 to 2.4 done |
| [3. Files, memory and system](#phase-3-files-memory-and-system) | the cartridge, heaps, DS system calls | not started |
| [4. Sound](#phase-4-sound) | the DS sound chip and its driver | not started |
| [5. 3D](#phase-5-3d) | the DS geometry engine and model format | not started |
| [6. Multiplayer](#phase-6-multiplayer) | DS wireless and Wi-Fi | not started |
| [7. 64-bit](#phase-7-64-bit) | the 32-bit memory layout | not started |
| [8. Game code](#phase-8-game-code) | the decompilation itself | not started |

## How a layer gets replaced

Most game code does not talk to the DS directly. It calls a shared file, such as
`bg_window.c`, and that file talks to the DS. So for each layer:

1. **Keep the function names the game calls, and write a new file behind them.**
   The callers do not change.
2. **Run old and new side by side** and compare their output, where the layer
   has output to compare.
3. **Move the files that skip the shared file** and call the DS directly.
4. **Switch over, then delete** the old file, its patches and its hardware model.

New code lives in `engine/own/`. It may not include a Nitro header; the thin
adapters that keep the old function names live in `engine/own/compat/` and may.

**Compare before trusting a name.** The game was built on what a function does,
not on what it is called. `GXLayers_DisableEngineALayers` leaves the picture up, and
`GXLayers_EngineAToggleLayers` can turn a layer on when asked to turn it off.

**Write it, do not copy it.** Work from what callers need and what the tests
show, not by editing the decompiled file. A copied file is still pret's file.
If something has to be carried over, mark it as [ORIGINS.md](ORIGINS.md) says.

## Done means

- The game builds, and no suite test fails that passed before.
- The new code has its own test that runs without a ROM.
- `make -C mmo refcheck` passes, or the frames that moved were meant to.
- Any picture or sound that changed was changed on purpose, and the task says so.
- What it replaced is deleted, including patches in `engine/pc/patches/` and
  `mmo/mods/platrevamp/patches/`.

## Phase 0: Groundwork

- [x] **0.1** Fold the four patches on our own `engine/pc/` files into those
  files.
- [x] **0.2** Build 0.1 and 0.4 for Windows, Android and the Anbernic. All three
  link. None has been run on its own machine, and Android stopped at the game
  library, before the APK and its check for symbols missing at launch.
- [x] **0.3** Fix the suite tests that already failed. `font` and `screenshot`
  dialled a closed port that hangs under WSL's mirrored networking instead of
  refusing; `overlay` needed `event.py`, which pret dropped and the port had
  meant to carry.
- [x] **0.4** Create `engine/own/` ([README](../../engine/own/README.md)) and wire
  it into the makefile that the desktop, Windows, Android and Anbernic games
  share.
- [x] **0.5** Add a replacement list, `engine/own/replaced.txt`: a game file named
  there is left out of the build, and ours is linked instead. The build fails if
  a listed file still has a patch.
- [x] **0.6** Write `mmo/tools/ds_usage.py`, which counts the calls into each DS
  layer, and `mmo/tests/ds_usage_test.sh`, which fails when one goes above
  `mmo/DS_USAGE`. Run it with `--update` after a replacement to keep the gain.
- [x] **0.7** Keep Nitro headers out of `engine/own/` outside `compat/`. They are
  not on its include path, and `mmo/tests/own_test.sh` checks for ways around it.
- [x] **0.8** Keep reference frames and compare builds against them:
  `make -C mmo refrecord` and `make -C mmo refcheck`
  (`mmo/tools/ref_frames.py`). 23 stations, 194,136 frames, kept on this machine
  in `mmo/refframes/` and never in git.
- [x] **0.9** Prove the method on the smallest file: `gx_layers.c` (111 lines, 10
  functions). Same register writes over 400,000 random calls, and the same
  picture in a 27,168-frame replay except 12 frames the old build also draws
  differently each run (0.10).
- [x] **0.10** Find why drawing with more than one thread changes about two dozen
  frames at the start of a battle or contest. Two faults, both during the wipes,
  when the game changes registers on every row. Rows are drawn in chunks, and:
  - `compose_chunk_seek` (`pc_gpu2d.c`) starts a chunk with the window bounds of
    row 0, so the first row of each chunk is wrong. One thread also draws in
    chunks, of 48 rows, so its picture has three wrong rows too.
  - `pc_gpu3d_soft_line` (`pc_gpu3d_soft.c`) scrolls a 3D row into one buffer
    that every thread shares, so rows change from run to run.

  With both fixed in a trial build, 1, 2, 3 and 8 threads all drew what a build
  with no chunks draws.
- [x] **0.11** Fix the two faults in 0.10 and record the reference frames again.
  Menus opening and closing had them too. `mmo/tests/threads_test.sh` holds one
  thread and eight to the same picture.

## Phase 1: 2D screens and text

The largest gain for the work: 325 game files draw through `bg_window.c`, and it
is the only game file that asks the DS for background tile memory addresses.

**Build the new renderer**

- [x] **1.1** Define our 2D scene (`engine/own/include/own_scene.h`): two screens
  of any size, each with layers, tile sheets, tilemaps, palettes, scroll,
  priority, blending, clip windows and brightness. Plain data, no hardware
  registers.
- [x] **1.2** Write a software renderer that draws a scene to a picture
  (`engine/own/src/own_render.c`), with tests for each feature.
  `mmo/tests/own_frames_test.sh` rebuilds real frames as scenes and compares:
  804,570 screens from 95 of the engine's test scenes, none wrong. The game does
  not draw with it yet.
- [x] **1.3** Let the 2D and 3D layers mix by priority: the 3D view is a picture
  layer like any other, and its half-clear pixels blend into what is behind.

**Take over the shared files**

- [x] **1.4** Replace the drawing half of `bg_window.c`: `Bitmap_*` and the
  `Window_*` pixel functions, on `engine/own/src/own_canvas.c`.
- [x] **1.5** Replace the layer half: `Bg_*` setup, tilemaps, scrolling and
  affine layers. Every change goes to the scene the adapters keep
  (`engine/own/compat/game_scene.c`) and to the old video memory together.
- [x] **1.6** Add a comparison mode that draws both and reports the first
  different pixel: `PC_SCENE_CHECK`, or `mmo/tools/ref_frames.py calls`. It also
  says which part of the scene was wrong. When it was written 55,531 of 212,076
  screens were right; since 1.11 every screen of all 23 stations of 0.8 is, from
  start to finish. `mmo/tests/own_frames_test.sh` holds the first 5,000 frames of
  five of them there.
- [x] **1.7** Replace `palette.c`, `brightness_controller.c`, `screen_fade.c`,
  `screen_fade_funcs.c` and `hardware_window.c`. The 40 shapes a screen fades
  with are `engine/own/src/own_wipe.c`, one function where the original had 42.
- [x] **1.8** Replace `text.c`, `render_text.c`, `font.c`, `font_manager.c` and
  `render_window.c`, on `engine/own/src/own_font.c`. All 46,053 of the game's
  messages come out as they did (`PC_LAB_TEXT=all`). The client's patches on
  `font.c` and `font_manager.c` are gone: it answers `Font_GlyphIndex` instead.

**Move the direct callers**

- [x] **1.9** Move the 66 files that load video memory themselves. None was
  edited: `engine/own/compat/display_calls.h` renames the DS library's calls
  ahead of every game file, client file and the DS's own 2D library, and
  `display.c` answers them. Palettes and tiles written by address are heard in the
  port's memory calls, and single colours written through a pointer (`main_menu.c`) are
  read back before a frame. Sprite colours and tiles are kept too, for phase 2.
- [x] **1.10** Move the 131 files that set blending, clip windows or brightness
  themselves, the same way, with priorities, scrolls, turns, mosaic and which
  screen is on top. Left to later phases: sprite windows and sprite mosaic (2.1),
  textures and picture capture (phase 3). The blur before some encounters
  (`encounter_effect.c`) shows a captured picture as layer 3, which the scene
  cannot say yet; no station plays it.
- [x] **1.11** Replace per-scanline effects with a row table in the scene
  (`own_screen.rows`): each row's scrolls, turns and clip windows, whether the
  game sets them from a callback or copies a table in row by row. Checked against
  the DS renderer with random settings as well as the stations. It also
  put three pictures right:

  - Effects made with a copied table never showed on this port, because nothing
    did the copying: the ripple before a water battle, the waves of battle moves,
    the Battle Frontier's turning background.
  - A wipe's first row no longer lags behind the rest.
  - Shut doors no longer leave a gap in the first and last row.

**Finish**

- [x] **1.12** Make the new renderer the default for screens with no sprites on
  them (`engine/own/compat/draw_scene.c`). The rest switch in 2.6. A screen also
  stays with the DS renderer while a picture is being captured from it or shows
  one from video memory. `PC_OWN_2D=0` gives every screen back to the DS
  renderer, which still draws all 23 stations as it did before.

  - Pictures moved by rounding only: we blend and fade in 8 bits a channel where
    the DS has 6. Most frames are the same; the largest gap is 5 of 255, or 2
    with smooth fades (`PC_VIEW_DEPTH=8`, the launcher's default).
  - Brightness in the scene is in 2048ths, so smooth fades stay smooth.
  - The sharp 3D view gets what lies behind it from our renderer
    (`own_render_rows_behind`). It was the DS's own answer on every frame of the
    stations' first 5,000 but one: as the PC box opens, some tiles hidden behind
    the 3D view differ.
  - On a PC the 2D part of a frame takes 11% to 19% less time on one thread and
    about 25% less on four. Not measured on a phone or the Anbernic.

## Phase 2: Sprites

- [x] **2.1** Add sprites to the 2D scene: position, frame, flip, rotation,
  scale, palette, priority, blend mode, window and mosaic. Checked with the
  sprites in on every frame of all 23 stations of 0.8: no wrong pixel, whether
  the scene is read back from the DS or kept by the adapters. The DS renderer
  still draws every screen that has sprites, until 2.6.
- [x] **2.2** Write a loader that turns DS cell, animation and tile files into
  our own sprite sheets and frame lists (`engine/own/src/own_ds_art.c`). It read
  all 14,042 such files on the cartridge as the DS library does; two are empty
  palettes, which it refuses.
- [x] **2.3** Replace `sprite.c`, `sprite_resource.c`, `sprite_system.c`,
  `sprite_transfer.c` and `sprite_util.c`. Animations play in
  `engine/own/src/own_player.c` and frames are placed by `own_art.c`. The result
  still goes on the DS's list of sprites, which 2.4 takes away.

  - Sprites made of other sprites (multi-cells) are gone: no file on the
    cartridge holds one.
  - The game still reads its sprite files in the DS's form, because it edits and
    frees them in place. The loader is for art of our own, and shares its reading
    of a frame's parts with `sprite.c`.
  - An animation that begins with a step of no length, as a few files have it,
    goes straight to the next. The original kept the animation before it on the
    screen for a tick.
- [x] **2.4** Replace `char_transfer.c`, `pltt_transfer.c`, `cell_transfer.c`,
  `vram_transfer.c`, `render_oam.c` and `render_view.c`. The DS library's load
  queue and its copying of tiles a frame at a time went with them.

  - Sprites still have to fit in the DS's video memory, because its renderer
    draws them from there. That ends with 2.7.
  - They fit better: a sprite shown a frame at a time gives back all it held, and
    small gaps are used. The original lost some of both.
  - A turned sprite at the edge of the screen is judged by all four of its
    corners. The original mixed two of them up and could hide it too early.
  - `render_oam.c` and `render_view.c` still stand on the DS library's sprite
    list and renderer, which 2.5's screens use directly.
- [ ] **2.5** Move the other files that call the DS 2D library directly
  (`NNS_G2d`, 113 files in all). The PC box icons and Poketch use it most.
- [ ] **2.6** Make the new renderer the default for every screen.
- [ ] **2.7** Delete the 2D hardware model, `engine/pc/hw/pc_gpu2d.c`, and with it
  the limits of its video memory: how many sprites, tiles and palettes a screen
  can have.

Pokemon battle sprites (`pokemon_sprite.c`) and overworld people
(`billboard.c`) are drawn by the 3D chip, so they are in Phase 5.

## Phase 3: Files, memory and system

Can run alongside Phases 1 and 2.

**Files**

- [ ] **3.1** Define an asset store: ask for an asset by name or number, get its
  bytes. It reads the player's cartridge, our content folders and
  cartridge-converted content.
- [ ] **3.2** Replace `narc.c` and `graphics.c` on top of it.
- [ ] **3.3** Move the direct file callers (`FS_ReadFile` and similar) to it.
- [ ] **3.4** Make `hub`, `bodies` and `sprigatito` built-in content instead of
  mods.
- [ ] **3.5** Do the same for the content converted from the player's HeartGold
  and Black cartridges (`hgss`, `imports`, `looks`). The data is still read from
  their cartridges and never shipped.
- [ ] **3.6** Remove the mod loader, `engine/pc/src/pc_modfs.c`.

**Saves**

- [ ] **3.7** Replace the save chip calls (`CARD_`) with ordinary file writes
  that cannot leave a half-written save.
- [ ] **3.8** Test that saves from today's game still load.

**Memory and system**

- [ ] **3.9** Replace `heap.c`. Its patch goes with it.
- [ ] **3.10** Replace the DS memory copy and fill calls (`MI_`, 307 files) with
  standard C.
- [ ] **3.11** Replace `system.c`: input, touch, the frame tick and the frame
  callbacks. Its patch goes with it.
- [ ] **3.12** Replace `rtc.c` with the host clock, keeping the server clock
  online.
- [ ] **3.13** Load everything at start and remove DS overlays
  (`game_overlay.c`, 249 overlay declarations in 64 files). Check that code
  which relied on an overlay reload resetting its variables now resets them.
- [ ] **3.14** Remove DS interrupts, threads and cache calls (`OS_`, `DC_`).

## Phase 4: Sound

Can run alongside other phases. Only four game files touch the DS sound library.

- [ ] **4.1** Write a mixer of our own: streams, volume, pan, pitch and fades.
- [ ] **4.2** Write a sequence player for the game's music and effects, checked
  against `--dump-audio` recordings from today's build.
- [ ] **4.3** Replace `sound.c`, `sound_playback.c` and `sound_system.c`. The
  patches on the first two and on `sound_system.h` go with them.
- [ ] **4.4** Play Pokemon cries through the new mixer, including Chatot's
  recorded one and the Black cries.
- [ ] **4.5** Check that switching between the Platinum, HeartGold and Black
  soundtracks still works.
- [ ] **4.6** Replace or remove DS voice chat (`nintendo_wfc/voice_chat.c`).
- [ ] **4.7** Delete the sound chip model, `engine/pc/hw/pc_spu.c`, and the DS
  sound driver, `engine/pc/arm7snd/`.

## Phase 5: 3D

- [ ] **5.1** Define our 3D scene: camera, lights, fog, and meshes with
  materials and transforms.
- [ ] **5.2** Choose how it draws. Decide whether a software fallback stays,
  after measuring the Anbernic.
- [ ] **5.3** Write a converter from DS models, textures and animations to our
  own mesh format, with a viewer to check them by eye.
- [ ] **5.4** Draw the field map and its buildings with it (`land_data.c`,
  `map_prop.c`, `map_prop_animation.c`, `area_data.c` and `fieldmap.c` in
  `overlay005/`).
- [ ] **5.5** Carry over today's lighting, sun, lamps, weather, wind and water.
- [ ] **5.6** Draw overworld people and followers (`billboard.c`).
- [ ] **5.7** Draw Pokemon in battle (`pokemon_sprite.c`).
- [ ] **5.8** Replace the particle library (`particle_system.c` and `lib/spl`),
  used by battle moves and effects.
- [ ] **5.9** Replace the small model helpers `easy3d.c`, `easy3d_object.c` and
  `simple3d.c`.
- [ ] **5.10** Move the remaining direct callers (`G3_`, 68 files; `NNS_G3d`, 84
  files): title screen, credits, cutscenes and minigames.
- [ ] **5.11** Move our own client code. The mod sources make about 190 `G3_`
  and 180 `GX_` calls of their own.
- [ ] **5.12** Delete the 3D hardware models: `pc_gpu3d.c`, `pc_gpu3d_soft.c`,
  `pc_gpu3d_gl.c` and `pc_gpu3d_gl_tex.c`.

## Phase 6: Multiplayer

- [ ] **6.1** List which DS link features the game still needs (trades, battles,
  contests, Union Room, Underground) and which go.
- [ ] **6.2** Replace the shared link files (`communication_system.c`,
  `communication_information.c`, `comm_manager.c`, `comm_player_manager.c`,
  `field_comm_manager.c`) with a session layer over our own network code. Their
  five patches go too.
- [ ] **6.3** Remove DS wireless (`wireless_manager.c`) and Nintendo Wi-Fi (the
  `DWC_` and `WM_` callers).
- [ ] **6.4** Drop the `NitroWiFi`, `NitroDWC` and `libvct` libraries, and the
  link stubs in `engine/pc/stubs.list` that exist for them.

## Phase 7: 64-bit

The game is 32-bit because its data layouts match the DS. Start once Phases 1
to 6 have removed the code that depends on that.

- [ ] **7.1** Write saves field by field instead of copying memory, so a save
  does not depend on the build. Convert old saves once and keep a backup.
- [ ] **7.2** Do the same for battle and link messages sent as raw memory.
- [ ] **7.3** Read asset files field by field instead of pointing structures at
  their bytes.
- [ ] **7.4** Fix code that stores a pointer in a 32-bit number. The compiler
  can list these.
- [ ] **7.5** Build and pass the suite in 64-bit on Linux, then the other
  platforms.
- [ ] **7.6** Merge the game and its window into one program everywhere. They
  are separate on some builds only because one is 32-bit.
- [ ] **7.7** Remove the 32-bit builds.

## Phase 8: Game code

About 722,000 lines, so this is most of the work. Replace what we most want to
change first; the rest can wait without blocking anything.

- [ ] **8.1** Remove the last Nitro types from the game's headers and drop
  `NitroSDK` and `NitroSystem`.
- [ ] **8.2** Replace fixed-point maths (`FX_`, `VEC_`, `MTX_`) where precision
  does not affect gameplay.
- [ ] **8.3** Rewrite the field: movement, map changes, people and scripts.
- [ ] **8.4** Rewrite the menus: bag, party, PC boxes, Pokedex, trainer card and
  start menu.
- [ ] **8.5** Rewrite battles: rules, trainer AI, scene and move animations.
- [ ] **8.6** Rewrite the side features: contests, Underground, Battle Frontier,
  Poketch and minigames.
- [ ] **8.7** Rewrite the title screen, intro, cutscenes and credits.
- [ ] **8.8** Move `mmo/mods/platrevamp/src/` into the engine and delete
  `mmo/mods/`.
- [ ] **8.9** Remove `decomp/pokeplatinum` from the game build. The server's data
  generator also reads decompilations and needs its own plan.

## Open decisions

Record the answer here when one is made.

- [x] **Before 1.1:** Two screens or one large one? Two, each of any size: the
  game's screens work as they are, and new ones can go wide. (2026-12-26)
- [ ] **Before 5.2:** Which graphics API? It has to cover Windows, Linux, Android
  and the Anbernic.
- [ ] **Before 6.1:** Is playing against a real DS or an emulator a goal? This
  plan assumes not.
- [ ] **Before 8.1:** Which language for new game code? This plan assumes C.

## Appendix: where the DS is used

Where this started; `mmo/tools/ds_usage.py` prints today's numbers.

Counted on 2026-12-26 in `decomp/pokeplatinum/src` at `35ab7ed26`, in `.c` files
by function-name prefix. Text matches, so treat them as sizes, not exact totals.
In all, 568 of 1,013 files call the DS SDK directly.

| Layer | Prefix | Files | Calls |
|---|---|---|---|
| Windows and backgrounds | `Bg_`, `Window_` | 325 | 8,367 |
| Direct 2D hardware | `GX_`, `GXS_`, `G2_`, `G2S_` | 257 | 2,187 |
| DS 2D library | `NNS_G2d` | 113 | 392 |
| Direct 3D commands | `G3_`, `G3X_`, `G3B_`, `G3C_`, `G3S_` | 68 | 569 |
| DS 3D library | `NNS_G3d` | 84 | 650 |
| Archives and graphics loading | `NARC_`, `Graphics_` | 296 | 1,993 |
| DS files | `FS_` | 72 | 627 |
| Save chip | `CARD_` | 4 | 21 |
| Heaps | `Heap_` | 663 | 4,159 |
| Memory copy and fill | `MI_`, `MIi_` | 307 | 1,201 |
| System calls | `OS_`, `DC_`, `IC_` | 159 | 387 |
| Game sound calls | `Sound_` | 271 | 2,490 |
| DS sound library | `NNS_Snd`, `SND_`, `MIC_` | 4 | 92 |
| Wireless and Wi-Fi | `WM_`, `WH_`, `DWC_`, `MB_`, `SOC_`, `NHTTP` | 36 | 362 |
| Fixed-point maths | `FX_`, `MTX_`, `VEC_`, `CP_` | 134 | 1,515 |

`Bg_`, `Window_`, `Graphics_`, `NARC_`, `Heap_` and `Sound_` are the game's own
functions. They are listed because replacing them replaces the DS underneath.
