# The port's instruments, pointed at this client

The engine this client is built on ships a harness: its own test suite, a
per-frame benchmark, ASan and UBSan trees, a melonDS differential, a reach
probe, a map sweep. Every one of them takes the binary it measures as an input,
so every one of them can be pointed at the **fused** build — the engine and this
client in one process — instead of the base game's.

This file is what each one is worth **over an engine this client changed on
purpose**, which of them cannot be pointed here at all, and what each cost when
it was last measured. All of it was measured on 2026-08-15 against the fused
build, on a 24-core box; nothing below is inferred from a name.

Every target keeps its artifacts under `mmo/build`. None of them is the
engine's own target run as it stands, because those build into the engine
checkout and this project does not write there — see "The view" below, which is
the whole of the trick.

## Wired

| target | what it does | last measured |
|---|---|---|
| `make -C mmo porttest` | 18 of the engine suite's tests over the fused build | 18 passed, 0 failed, 2m14 |
| `make -C mmo portubsan` | UBSan tree, engine subset + this client's four fused checks | one known report, ~5 min — **then blocked, see below** |
| `make -C mmo portasan` | ASan tree, the same runs | one known report, ~7 min — **then blocked, see below** |
| `make -C mmo portbench` | where a frame's time goes, over the fused build | 9,000-frame new-game: 285.3 fps; outdoor crowd costs are `tests/crowd_perf_test.sh` |
| `make -C mmo portreach` | how far the fused build gets and what stopped it | 3,000 frames clean in 11 s; the default cap is 26,000 |
| `make -C mmo portdiff` | the melonDS differential, through the view | runs; says nothing about us yet — see below |
| `make -C mmo portmelon` | builds the differential's oracle into `mmo/build/melon` | ~4 min, once |
| `make -C mmo portroot` | the view every instrument above is run through | instant |
| `make -C mmo portscope` | which engine sources this client changes | instant |
| `make -C mmo portbattle` | start a fight from a cold boot via the port's battle lab | six kinds start, ~14 s parallel; one fight ~8 s |

`PLATREVAMP_VIEW_TRACE=1` in the window's environment makes it print, every 300
presents, where a presented frame's own time went — the seqlock copy out of
the page, the CPU prescale, the texture upload, and the present with its
vsync wait. The engine's `PC_TRACE_PACE` answers for the game; this answers
for the window, which is the half no engine trace can see.

In the one program the window takes the S-times frames straight out of the
slot the game composed them into (the `pc_view.c` patch's handoff inside one
process; the game logs `pc-view: a window in this process takes the S-times
frames` once when it goes live), so `copy` reads 0.00 there whenever HD is
on, and PC_BENCH's `publish` is the page's header alone. Measured 2026-10-02
on this box: the 6,000-frame new-game at `--hd3d 4` and 16:9 went from 189 to
234 fps unpaced, and the window's copy from 1.55 ms a present to 0.00.
`PC_VIEW_INPROC_CHECK=1` on the bare game stands a reader thread up where the
window would be and checks that no frame changed while it was held
(`tests/inproc_view_test.sh`); `PC_VIEW_INPROC_CHECK=take` is the same reader
checking nothing, for a `PC_BENCH` run set against one without it.

`PORT_TESTS=`, `BENCH_FRAMES=`, `REACH_FRAMES=`, `DIFF_ARGS=`,
`PORT_SAN_TESTS=`, `BATTLE=`, `BATTLE_AT=`, `BATTLE_FRAMES=` and `USE_ITEM=`
narrow or redirect a run. No default any of those scripts owns is repeated
here; the Makefile forwards an override and nothing more.

`portbattle` is the on-demand form of `tests/battle_lab_test.sh`. The lab
itself is the port's (`--battle KIND ARGS`, `--battle-at N`, `--use-item
SLOT ITEM`, `--key-item ITEM`, `--key-item-at N[,N...]`, `--lab`); this
tree only drives it. The default fight is
`wild 25 5` at frame 2600. `USE_ITEM=0\ 50` spends a rare candy on the
lead instead of starting a fight. Artifacts land under `mmo/build/battle-lab/`.

`--key-item` is the one that reaches a KEY item's field effect, which is
otherwise behind the bag menu and so behind a person: `PC_LAB_KEY_ITEM=450
PC_LAB_KEY_ITEM_AT=5000,30000` mounts the bicycle and dismounts it again,
and the same door opens a rod (445/446/447) and the Explorer Kit (428).
It works inside a live session as well as off a minted save, which is how
the chosen-body rules are checked against a real server (`DIVERGENCE.md`,
"what a character looks like"). The bag it adds to is LOCAL: a session's
bag is seated from the server at every join, so ask the server for the item
when the round trip is the thing under test.

## The view, and why there is one

`mmo/tools/port_root.sh` builds `mmo/build/portroot`: every top-level entry of
the engine checkout symlinked, with a real `build/` of our own underneath, whose
`build/pc/pokeplatinum` is the fused binary and whose `build/rom` points back at
the engine's ROM.

Four of the harness's programs — `pc/reach.sh`, `pc/diff/pcdiff.py`,
`pc/tests/pc_sweep.py` and `pc/tests/run_tests.py` — find the tree they belong
to from their own path, and everything else underneath it. Three facts make the
view necessary rather than tidy, and each one cost a failed run to find:

* `reach.sh`, `pcdiff.py`, `pc_sweep.py`, `pc_save.py` and `pc_trainers.py` name
  `build/pc/pokeplatinum` with **no override between them**. `run_tests.py` and
  `pc_lab.py` do take `PC_BIN`; the others do not.
* `pc_corpus.py` builds the port's environment by **stripping every `PC_`
  variable**, deliberately, so a station is reproducible. `PC_ROM` cannot reach
  the port that way, and the port takes its ROM at a path relative to the
  working directory — so a suite run from the wrong directory fails eight boots
  with "cannot open the ROM image", which reads like a missing ROM and is not.
* The suite **writes what it computes**: minted saves into `build/pc/lab`, the
  save layout into `build/pc/save-layout.json`. Run against the engine's own
  root — which is what taking the shortest path here looks like — that is
  writing into a checkout this project does not write into. Measuring this file
  did exactly that once, and rewrote 27 files under the engine's
  `build/pc/lab` before the view existed. They are regenerated caches in a
  gitignored build directory and the engine re-mints them as soon as its own
  binary is newer, so nothing was lost; the view is why it cannot happen again.

`build/pc` as a whole is deliberately **not** symlinked into the view, because
those written paths are inside it. Only three read-only inputs are linked in by
name — `geninclude`, `unresolved.txt`, `defined.txt` — plus everything sitting
beside the binary being measured, because `pc_save.py` reads the save layout out
of the DWARF in `build/pc/obj/game` and the objects that describe *this* binary
are the ones next to it.

## The engine can be mid-edit, and that looks like a bug here

The engine's own work happens in that checkout beside ours, so its sources can
be **half-changed** at the moment a fused build is taken. On 2026-08-15 a build
taken during one of those windows stopped booting at all — exit 2, no message,
straight after a line from a feature that had been in the tree for minutes —
and all four fused checks went red. Three controls placed it: the engine's own
binary booted, an unmodified build of the same sources **in our tree** booted,
and only the fused build did not. Rebuilding twenty minutes later, after that
tree moved on, fixed it with no change here at all.

`make -C mmo enginecheck` now says so: it prints `MID-EDIT` and the first eight
uncommitted engine paths whenever that checkout is dirty, and `fused` runs it
first. It is not a gate — a dirty engine builds fine almost always, and a
stranger's editor does not get a veto over this build — but the sentence in the
log is the difference between twenty minutes and an afternoon.

A stale sanitizer tree is the same story with a longer fuse. The engine
generates several tables per `BUILD` directory (`overlay_statics.c`, `stubs.c`,
`lcf_syms.c`) and they do not always regenerate when the generator behind them
changes, so after an engine bump `rm -rf mmo/build/asan mmo/build/ubsan` before
believing either. With ccache warm a whole tree is under a minute.

### Both sanitizer targets are blocked today, and not by anything here

`portasan` and `portubsan` were measured working on 2026-08-15 — one known
report each, all four fused checks passing under both. Later the same morning
the engine gained a generated **overlay-statics table**, and both sanitizer
builds stopped working. Neither failure involves this client: run the engine's
own build with **no mods at all** and it fails identically.

    UBSan, at build:  gen_overlay_statics: writable name(s) live in more than
                      one overlay; the runtime lookup cannot tell them apart:
                      v0.0, v0.13, v0.3, v1.0, v2.0, v3.1
    ASan,  at boot:   pc_ov: more than 256 writable overlay statics   (exit 2)

Both are the same cause seen twice: a sanitizer build emits more distinct
file-scope statics than the ship build, and the new table's uniqueness rule and
its 256-slot ceiling were sized for the ship build. There is nothing to fix
here. Re-run both targets when that feature settles in the engine; if they still
fail, that message is the thread to pull and it belongs to the port.

## What a modified engine cannot answer

**`replay` — the pinned 25,000-frame memory image.** Not in `PORT_TESTS`, and
not because it is broken. Over the fused build the **final frame digest matches
the pin exactly** and **3 of 13 guest regions move**: DTCM (`027E0000`), the
port window (`02A00000`) and VRAM main OBJ (`06400000`). The engine's own binary
passes the same test on the same day, so the difference is ours — and it is not
recoverable by turning the client's changes off: with `PLATREVAMP_HEAP_*_EXTRA=0`
the fused build cannot reach the end of the replay at all, because it stops on
its own heap-full trap. The client's raised heaps are load-bearing, so a memory
image pinned to the engine's heap layout is not an oracle for us. **The picture
still is**, which is why `polys`, `determinism`, `widescreen`, `hd3d` and
`state_digest` are all in `PORT_TESTS` and all pass.

**The melonDS differential says nothing about this client yet.** It runs — 300
frames, every span scored — but the base port and the console already disagree
on `main-RAM`, `shared-work`, `I/O` and all four VRAM spans by frame 50, and the
**fused build scores identically to the unmodified port at the same settings**.
Until the port's own agreement improves, this instrument cannot distinguish a
client change from the port's existing divergence. When it can, its blind spot
is what `make -C mmo portscope` prints: the engine sources this client patches,
the translation units it adds, and everything downstream of what those decide —
heap sizes, the overworld's pool capacities, who decides an encounter, name
width. Paths that touch none of that — boot, rendering, sound, save I/O, the
script VM, battle math — are the ones a differential can arbitrate for us.

## Cannot be pointed here at all

* **`make -f pc/Makefile progress`** reads the engine project's own working
  documents under `pc/`. It measures that project's progress and there is no
  version of it that measures this one.
* **The suite's tree tests** — `viewer`, `pclaunch`, `mods`, `dist`,
  `patch_headers`, `sync_gate`, `ci`, `ppwlobby`, `arm7_excluded`,
  `abi_layout`, `win_frames`, `long_parity`, and the document tests `plan`,
  `milestones`, `mirror`. Each either shells `make` back into the engine tree or
  reads the engine repo's own files; none of them is about a binary. They are
  the engine's to run.
* **`save_backup`** skips itself without `PC_TEST_LONG=1` (three minutes of
  replay to reach a save). Left as the engine leaves it.
* **`make -f pc/Makefile asan|ubsan|o2|melon|diff|reach` as targets.** Every one
  of them hardcodes a `BUILD` inside the engine checkout. The wired targets pass
  the same `ASAN=1` / `UBSAN=1` / `melon` to the same Makefile with `BUILD=`
  pointed here, which is the same build in a tree we own. `o2` is the one shape
  not wired: it is `portubsan` with `OPT=-O2` and no sanitizer, and nothing in
  this client has an optimizer question yet — copy the rule when one arrives.

## The two known sanitizer reports

Both detectors run in the engine's **catalogue** mode (`ASAN_HALT=0`,
`UBSAN_HALT=0`) rather than its halting one, and `tools/port_sanitize.sh` fails
on any report whose *kind and function* are not one of two:

    global-buffer-overflow in BerryPatches_Init
    Task_ThrowTrainerBall: index N out of bounds for type 's16 [6][2]'

**`BerryPatches_Init`** (`src/berry_patches.c`) loops to `MAX_BERRY_PATCHES`
(128) while the table it is given (`include/data/berry_init.h`) holds 118
entries and its caller passes 118 as the size — the condition is
`i < MAX_BERRY_PATCHES || i < initSize`, an OR — so the last ten patches on a
new save are read out of whatever the linker put after the table. It fires on
**every boot that mints a save**, which is every one of this client's four fused
checks.

**`Task_ThrowTrainerBall`** (`src/battle/battle_display.c:2936`) indexes a
`s16[6][2]` at 6 on **every ball thrown**, so every corpus station with a battle
in it crosses it.

Neither is ours, and neither was assumed to be: a sanitizer build of the engine
**with no mods at all** reports both at the same function, and neither file is
one this client patches. Changing either would change what the base game does.
Halting on either ends the boot before the thing under test happens — a halting
ASan never reaches the field, a halting UBSan never gets past the first fight —
which is the whole reason catalogue mode is what is wired. Signatures are
matched on kind and function and never on line, because a report names the
position in the file the build compiled (`.o.stripped.c`, `.o.patched.c`) rather
than in the source, and that moves with the mod stack.

With the two allowlisted, all four fused checks and the engine subset pass under
both sanitizers (2026-08-15) — the first time anything has looked at
`mods/platrevamp/src/*.c` that way.

## Cost, measured

| run | wall clock |
|---|---|
| `porttest` (18 tests, 8 workers) | 2m14 |
| a fused sanitizer build (ccache warm) | ~45 s |
| the four fused checks, no sanitizer | ~35 s |
| the four fused checks under ASan | ~4m30 |
| `portmelon` (melonDS core + host) | ~4 min, once |
| `portdiff` at 300 frames | 3 s |
| `portreach` at 3,000 frames | 11 s |
