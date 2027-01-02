# engine/own

The engine this project is writing to replace the Nintendo DS layers, one at a
time. The plan and its checklist are in
[mmo/docs/OWN_ENGINE.md](../../mmo/docs/OWN_ENGINE.md).

| Path | What it holds |
|---|---|
| `include/`, `src/` | Our engine. Standard C only; game and Nitro headers are not on its include path, so using one does not compile. |
| `compat/` | Adapters: the function names the game already calls, answered by our engine. These may include game and Nitro headers. |
| `compat/display_calls.h`, `display.c` | The DS library's own display calls, answered for every game file at once: colours, tiles, maps, blending, clip windows, priorities, brightness. The header renames them ahead of each file. |
| `compat/game_scene.*` | The scene the adapters keep: what the game has asked them for, in our own terms. |
| `compat/draw_scene.c` | Draws that scene on every screen that has no sprites on it. The DS renderer draws the rest, and everything with `PC_OWN_2D=0`. |
| `include/own_art.h`, `own_player.h`, `own_ds_art.h` | Sprites' frames and animations: placing them, playing them, and loading them from the DS's files. |
| `compat/vram_transfer.c` | Every load into the display's memory, at once (`vram_load.h`) or queued. `char_transfer.c`, `pltt_transfer.c` and `cell_transfer.c` decide where sprites' tiles and colours go. |
| `compat/ds_*` | Reads the DS's display as one of our scenes, and compares our renderer with the DS one on real frames (`PC_OWN_CHECK`, `make -C mmo test ONLY=own_frames`). With `PC_SCENE_CHECK` it draws `game_scene` instead, and says which part of it is not what the DS was told (`mmo/tools/ref_frames.py calls`). |
| `tests/` | One program per `*_test.c`, run without a ROM. |
| `replaced.txt` | The game files the adapters replace. |

## Replacing a game file

1. Write what it does in `src/`, with a test in `tests/`.
2. Write `compat/<path>` for `src/<path>`, from the header and its callers. Do
   not copy the decompiled file.
3. Compare the two. Link the old object and the new one to the same stubs, send
   both the same random calls, and compare every register write and result. The
   original's oddities are part of what the game relies on: `gx_layers.c` had
   two that its function names hide.
   Include calls that reach past every edge, and state that disagrees with
   itself: the game does both. It also hands over buffers smaller than full (a
   battle has 14 sprite palettes, not 16) and asks for layers already taken down.
4. Play it: `make -C mmo refcheck`. `bg_window.c`'s functions matched in 200,000
   random calls and still broke a contest and the place-name sign.
5. Delete any patch on the file, then add the file to `replaced.txt`. To replace part of a file, cut
   that part out with a patch in `engine/pc/patches/`.

A game file that calls the DS library itself needs no replacing for that alone:
if `display_calls.h` has the call, it already comes here. To answer another one,
add it there and in `display.c`.

A picture that changes on its way down the screen is a row table in the scene
(`own_screen.rows`): each row's scrolls, turns and clip windows. The game makes
one with a callback after each row, or with a table of register values copied in
a row at a time, and `display.c` hears both.

`make -C mmo test ONLY=own` runs the tests.
