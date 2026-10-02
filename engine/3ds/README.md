# Platinum on the Old 3DS — an unfinished port

**This is not a working game, and it is not a reference for anything.**
It is a build that boots, draws, and has been walked to the overworld once
on real hardware. Everything past that sentence is caveat.

If you found this looking for a way to play Platinum on a 3DS, close it and
use TWiLight Menu++ with nds-bootstrap, which runs a retail cartridge on the
console's own DS compatibility hardware and works today. This port is native
homebrew — the game's C compiled for the ARM11 — and it is years of work away
from being the better option, if it ever is.

## What actually runs

pret's decompiled Platinum C, all 1,392 translation units, links into one
ELF with no unresolved symbols and boots as 3DS homebrew. Sound plays. It
saves. It has reached the overworld under a human's hands on an Old 3DS, once,
with no visible graphical fault.

That is the whole of the good news, and it is worth less than it sounds.

## Why it is not playable

Measured on an Old 3DS, because the emulator here once understated a cost by
seventeen times and has not earned the benefit of the doubt since:

| | frame time | fps |
|---|---|---|
| Title logo, sitting still | 27.7 ms | 36 |
| Twinleaf Town, outdoors | ~105 ms | 9.5 |

Twinleaf is where a player actually stands, and it is six times over the
16.67 ms budget. Roughly 32 ms of that frame is the 2D engine, 1.4 ms the 3D
engine — both on the console's own GPU — and about 44 ms is the game's own C.
Even with a renderer that cost nothing, the game logic alone is more than two
60 fps budgets on a 268 MHz ARM11. Faster silicon does not close this: a New
3DS is worth four to six times against a requirement near twelve.

Those numbers are also the *good* configuration. The default build rasterizes
the 3D layer in software because that path's picture is finished and the GPU
path's is not, so a stock boot is slower than the table above.

## What has never been done

* **No battle has ever been fought on this port.** Not wild, not trainer.
* **The touch screen has never been tested with a stylus.** Coordinates are
  mapped and the mapping has unit tests, but the calibration was checked with
  arithmetic, not with a finger on glass, and no lower-screen system — the
  Pokétch included — has been driven.
* **No recorded run from a new game to the overworld.** The overworld was
  reached by hand, once. Nothing checks that it still can be.
* **Nothing wireless.** Link, trading, the union room: not started.
* **New 3DS support.** Old 3DS is the target; anything needing a New 3DS is
  a bug here.

## Do not use this as a reference

Not as documentation of the DS, not as a model of how to port this game, and
not as evidence about the decompilation. Concretely:

**It is not an emulator and it is not hardware-accurate.** There is no cycle
timing of any kind. Guest time does not track the wall — a long frame is
skipped, never made up. Any timing you observe here is a fact about this port
on this console and says nothing about a DS.

**A missing piece of the hardware model is silent.** Host hooks the game
calls are weak symbols, and the linker answers a call to an undefined weak
symbol with a `nop` instead of refusing the link. A hook that was never
written does nothing and reports nothing; the game keeps running. Two of them
sat missing across three rounds of work while the renderer quietly covered for
the gap. "It boots" is therefore not an argument that the model underneath it
is complete, and you should not read absence of a crash as presence of a
behaviour.

**The picture is not always the DS's picture.** Most frames are byte-compared
against a software renderer and match exactly, but alpha-blended frames are
only bounded to within one six-bit step — a PICA blend coefficient is a byte
over 255 and the DS's is a sixteenth, and those do not divide. The GPU 3D
rasterizer cannot be byte-identical to the DS's at all. Bitmap backgrounds,
mosaic, mode 1, and capture of a composed frame still fall back to software.

**The binary is not laid out like the retail game.** As the toolchain ships,
ARM11 disagrees with the original compiler on 251 of 3,952 shared structs.
Three compiler flags take that to 10, and 8 of those are inherited from the
desktop port. Ten structs are still wrong relative to the cartridge.

**Hardware conflicts are counted, not refused.** When two VRAM banks claim
one window block or texture slot, this port lets the first claim win and
increments a counter, because on a console there is no stderr and a black
screen is not a bug report. The desktop port aborts. This one carries on.

Everything above is a deliberate trade to get a picture on a screen. None of
it is a description of a Nintendo DS.

## The one thing worth taking

Findings, not code. The struct-layout survey — which flags make ARM11 lay the
game out the way the original compiler did, with the measurement written next
to each one in the Makefile — is expensive to redo and applies to any ARM
host. So does the answer to hosts that cannot own low addresses: guest memory
here is a slab with translated windows over it rather than an identity map at
`0x02000000`. Read those for what they concluded. Do not copy the files.

## Building it

`SETUP.md` is the checklist. In short: devkitARM, then
`make -f 3ds/Makefile game link -j$(nproc)` for the game and the app.
You supply your own cartridge image; nothing here ships one. Sound needs a
`dspfirm.cdc` dumped from your own console.
