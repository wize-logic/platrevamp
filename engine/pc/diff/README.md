# The differential runner

`pcdiff.py` runs the port and melonDS over **the same ROM this tree builds**,
aligns the two traces, and reports where they agree.

That "the same ROM" is the whole point. A port compared against an emulator
normally compares a decompilation against somebody else's dump and has to live
with every difference that follows from the two not being the same program.
Here both sides execute the same image, so a divergence is the port's.

```console
$ make -f pc/Makefile melon                # builds build/pc/pcdiff-melon
$ make -f pc/Makefile diff FRAMES=600
$ pc/diff/pcdiff.py --frames 1200 --every 10
$ pc/diff/pcdiff.py --frames 3000 --input pc/replays/new-game.txt
```

`melon` needs a melonDS checkout. It looks in `~/melonDS` by default;
`make -f pc/Makefile melon MELONDS=/path/to/melonDS` points it elsewhere. The
core is built with `-DENABLE_JIT=OFF -DENABLE_OGLRENDERER=OFF
-DENABLE_GDBSTUB=OFF`, and all three matter — the last one because melonDS
turns the stub on with a directory-scoped `add_definitions`, so a consumer
outside its CMake project does not inherit the macro and then disagrees with
`libcore.a` about `sizeof(ARM)`. `melon_host.cpp` checks for that at startup
and says so.

## What is comparable, and what is not

**The game's variables are not in guest memory.** Every decompiled global is a
host object the host linker placed, so there is no guest address to line them
up against. What lives in guest memory here is what the hardware sees — VRAM,
the palettes, OAM, the I/O window — plus whatever the game allocates out of its
arenas in main RAM. The arenas hold host pointers wherever the game stored the
address of a static, so they diverge for a reason that is not a bug.

Rather than decide that in advance, the port writes a digest for **every**
region its memory map has and the report says which ones agree. It also says
which ones *moved*: a region neither side wrote agrees with itself, and
counting that as agreement is the easiest way to believe a comparison is
working when it is measuring nothing.

## The alignment

The two `boot` checkpoints are not the same instant. The oracle's is before the
ARM9's first instruction; the port's is at the game's entry point, with the
cartridge boot already done by the host. So the traces are aligned by their
pictures and the offset is printed. As measured, **the port reaches the
console's frame N+140 at its own frame N.**

If several offsets score the same the report says AMBIGUOUS, which is what a
run too short to draw anything distinguishing looks like.

## Files

| | |
|---|---|
| `pcdiff.py` | runs both programs, aligns the traces, prints the report |
| `melon_host.cpp` | the oracle: melonDS's core, headless, writing the same trace |
| `melon_platform.cpp` | melonDS's `Platform` layer with no Qt and no host clock |

The port's half is `pc/src/pc_diff.c` and the flags `--diff-spans` /
`--diff-trace` / `--diff-every`. `test_diff` in `pc/tests/run_tests.py` is the
test: it checks the harness rather than today's divergences, because a test
that pinned those would fail every time the port improved.

## Licence

melonDS is GPLv3-or-later. `melon_host.cpp` and `melon_platform.cpp` are
written against its headers and linked with its core, so they are GPLv3 works —
as is this port already, which carries melonDS-derived hardware models in
`pc/hw/`. Nothing of melonDS's is copied into this repository; the core is
compiled from the checkout you point `MELONDS` at, which keeps its copyright
headers where they are and keeps rebasing on upstream trivial.

Neither program is distributed with game data. Both take the ROM this tree
builds, and melonDS boots it with its own FreeBIOS and generated firmware, so
no console files are needed either.
