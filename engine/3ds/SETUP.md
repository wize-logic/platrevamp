# Pokémon Platinum on an Old 3DS — start to finish

From a clone of this tree to the game running on a real console, in order.
Every command is run from the repository root unless it says otherwise.

This is a **port**, not DS-mode playback. TWiLight Menu++, nds-bootstrap
and TWL_FIRM run the retail cartridge on the 3DS's DS compatibility
hardware; that path already exists and is not this. Here the game's own C
is compiled for the ARM11 and the DS's hardware is modelled in software.

---

## 0. What you need

**A console.** An Old 3DS (or 2DS) running custom firmware, with the
Homebrew Launcher. Luma3DS, FBI and Universal Updater are the usual set
and are all you need — nothing here installs a title or changes how the
console boots.

**Its SD card, mountable on the build machine.** Under WSL a card that
Windows shows as `D:` is `/mnt/d`.

**About 20 GB of disk and an hour** for a first build.

---

## 1. Toolchains

Two, because two different compilers are involved: the retail cartridge
is built with a Metrowerks compiler the decomp brings itself, and the
port is built with GCC for the ARM11.

### devkitPro, for the console

Install the `3ds-dev` group. The official installer wants `/opt/devkitpro`
and root:

```console
$ wget https://apt.devkitpro.org/install-devkitpro-pacman
$ chmod +x install-devkitpro-pacman && sudo ./install-devkitpro-pacman
$ sudo dkp-pacman -S 3ds-dev
```

On a machine without passwordless sudo it can live in your home directory
instead — this one has it at `$HOME/devkitpro`, with the environment in a
small script:

```sh
export DEVKITPRO="${DEVKITPRO:-$HOME/devkitpro}"
export DEVKITARM="${DEVKITARM:-$DEVKITPRO/devkitARM}"
export PATH="$DEVKITPRO/tools/bin:$DEVKITARM/bin:$PATH"
```

**Source it in every shell that builds the port:**

```console
$ . "$HOME/devkitpro/3ds-env.sh"
```

This matters more than it looks. Homebrew also ships an
`arm-none-eabi-gcc` — bare metal, no libctru — and it sits ahead on
`PATH` until the line above runs. The build refuses anything that is not
devkitARM rather than failing later in a confusing place.

Confirm it took:

```console
$ arm-none-eabi-gcc --version | head -1
arm-none-eabi-gcc (devkitARM) 16.1.0
```

### The decomp's own prerequisites

Per the repository's `INSTALL.md`. On Debian or Ubuntu:

```console
$ sudo apt install bison flex g++ gcc-arm-none-eabi git lib32z1 make \
      ninja-build pkg-config python3 p7zip libpng-dev
```

Plus meson **1.12.0 or newer**, which is ahead of what most distributions
and Homebrew ship. The tree vendors its own copy at
`subprojects/meson-1.12.0/meson.py` — the top-level `make` fetches and
uses it — so either put one on `PATH`:

```console
$ pipx install meson==1.12.0
```

or substitute `python3 subprojects/meson-1.12.0/meson.py` for `meson`
in the next section.

---

## 2. The cartridge

The port does not emulate a cartridge — it reads a real ROM image, and
the tree builds one from source. No commercial ROM is needed and none is
committed here.

```console
$ meson setup build/rom --cross-file meson/cross_unix.ini \
      --native-file meson/native.ini --wrap-mode=nopromote -Drevision=1
$ ninja -C build/rom pokeplatinum.us.nds main.nef trainer_ai_script.o
```

**Name those three targets; never run a bare `ninja -C build/rom`.**
meson 1.12 instantiates a subproject a second time for the build machine
when it contains any native target, and the SDK has two — so ninja's
default `all` gains around 1,500 duplicate targets that still carry the
cross compiler's arguments, and it dies within twenty of them. Nothing
links those duplicates; the ROM itself builds cleanly.

The other two targets are not the ROM but the port needs them:
`main.nef` produces the link map the port reads its memory layout out of,
and `trainer_ai_script.o` is compiled data it reuses directly.

Verify what you got:

```console
$ sha1sum build/rom/pokeplatinum.us.nds
0862ec35b24de5c7e2dcb88c9eea0873110d755c  build/rom/pokeplatinum.us.nds
```

That is the North American revision 1 image, and it is the one this port
is developed against.

> **Known break, as of this writing.** Seven files under `src/` call into
> the port's content-package hooks (`pc_modfs.h`) without a guard, and
> the ROM build has no include path that reaches them, so the commands
> above currently fail with `the file 'pc_modfs.h' cannot be opened`.
> That is the mod-loading workstream mid-flight; it is not caused by
> anything under `3ds/` and the port is unaffected. If `build/rom` in
> your tree already holds a `pokeplatinum.us.nds`, that image is the one
> to use and everything below works with it. Fixing it means deciding how
> the retail build should see those hooks, which belongs to that
> workstream.

---

## 3. Build the port

Two steps, and the order is not optional — the second reads generated
headers and tables the first produces.

```console
$ make -f pc/Makefile -j$(nproc)
$ . "$HOME/devkitpro/3ds-env.sh"
$ make -f 3ds/Makefile game link -j$(nproc)       # ~7 minutes from cold
```

`game` compiles the 1,392 translation units for the ARM11 and `link`
puts them together. The last lines should read:

```
C files compiled: 1392  skipped: 0
link: ok
```

Then check the state of things:

```console
$ make -f 3ds/Makefile status
$ 3ds/tests/run.sh
```

The test suite is the port's own, not the decomp's — around 54 checks on
the build machine. Add `TEST_EMU=1` to also boot it in an emulator, if
you have one configured; that is 60 checks and several minutes.

---

## 4. Stage the SD card

With the card mounted:

```console
$ make -f 3ds/Makefile card SD=/mnt/d
```

That writes three things:

| | |
|---|---|
| `/3ds/pokeplatinum.3dsx` | the app, about 5 MB |
| `/3ds/pokeplatinum-MMDD-HHMM.3dsx` | the same build under a stamped name |
| `/3ds/pokeplatinum/pokeplatinum.us.nds` | the cartridge, 128 MB, copied once |

**Two copies of the app on purpose.** Some loaders cache a `.3dsx` by
name and will happily keep running a build from a file that changed
underneath them. Launch the stable name normally; if a change refuses to
appear, launch the stamped one instead.

**The app carries no cartridge.** It finds the image on the card, which
means re-staging after a rebuild moves five megabytes rather than a
hundred and thirty-nine — the copy is skipped when the image already
matches. (There is a build that packs the ROM inside itself, at
`build/3ds/pokeplatinum.3dsx`; it is only worth it on a console whose
card has no image.)

### Sound needs one file this tree cannot ship

libctru loads the DSP firmware from `sdmc:/3ds/dspfirm.cdc`, dumped from
your own console. Without it the game runs silent, and the boot screen
says `NODSP` rather than leaving it to be discovered by listening.

**DSP1 is the dumper.** It is open-source homebrew (zoogie/DSP1); put
`DSP1.3dsx` in `/3ds/` on the card, launch it from the Homebrew Launcher,
press A, and it writes `sdmc:/3ds/dspfirm.cdc` from your own console.
Universal Updater carries it too. Nothing else about the console changes,
and `make card` reports whether the file is there.

The firmware itself cannot be shipped or downloaded — it is Nintendo's,
and the only legitimate copy is the one your console produces.

### Optional: put it on the Home Menu instead

The steps above leave you launching the port from the Homebrew Launcher.
It can also be installed as a title of its own, with an icon on the Home
Menu that survives a reboot.

This needs two tools devkitPro does not ship — `makerom` from
[Project_CTR](https://github.com/3DSGuy/Project_CTR) and any build of
`bannertool` — both on your `PATH`. With them:

```console
$ make -f 3ds/Makefile cia SD=/mnt/d
```

That writes `build/3ds/pokeplatinum.cia` and copies it to the card's
`/cias/` — or `/cia/`, if that is the one your card already has. Install
it with FBI, then delete the `.cia`; the installed title does not need it
any more. Home and sleep work from the Home Menu the same as they do
under the Homebrew Launcher.

| | |
|---|---|
| Title id | `0x000400000FF58200` |
| Size | about 3 MB |

**Everything in section 4 still applies.** The installed title carries no
cartridge either: it reads the same
`/3ds/pokeplatinum/pokeplatinum.us.nds`, writes the save beside it, and
needs the same `dspfirm.cdc` for sound. Installing it is not an
alternative to staging the card, only to launching from hbmenu.

The signature is `makerom`'s own rather than Nintendo's, so only a console
that skips signature checks will install it — which is the same console
that runs the Homebrew Launcher.

---

## 5. On the console

Open the Homebrew Launcher and launch **pokeplatinum**.

The first screen is the port's own diagnostic screen, not the game. It
runs every hardware model's self-test and the top line ends with the
verdict:

```
SLAB 08045000 SELF <n> PASS F:000123
APP 0K/96M HEAP 8296K/54296K LIN 31193K
```

(Those figures are an emulator's. A console under the Homebrew Launcher
reports a 64 MB application region instead of 96.)

`SELF <n> PASS` is what you want. `NODSP` after it means the sound
firmware is missing. Then:

| | |
|---|---|
| **A** | hand the console to the game |
| **Start** or **Select** | back to the Homebrew Launcher |
| **L+R+Y** | draw the fault report over an invented data abort |
| **L+R+B** | stop presenting frames on purpose, so the hang detector fires |

The last two end the process; they exist so the failure paths can be seen
working rather than assumed.

Your save is `/3ds/pokeplatinum/pokeplatinum.us.nds.sav`, in the retail
format. It is interchangeable with the desktop port's file in both
directions — copy one over the other and it continues.

---

## 6. Measure it

A measured run has to drive itself, or the numbers depend on who was
holding the console:

```console
$ make -f 3ds/Makefile card SD=/mnt/d REPLAY=pc/replays/new-game.txt
```

That installs the script as `input.txt`. **The script wins while it is
loaded** — the buttons do nothing until it is taken off again, which is
what `make card SD=/mnt/d` with no `REPLAY=` does.

Launch it, press A once, and leave it. The script walks a cold boot
through the title, the professor's intro, name entry, the bedroom and out
into the first town — 8,820 frames, every scene in the table below out of
one run. On a real console that is roughly half an hour.

Then bring the results back:

```console
$ make -f 3ds/Makefile card-back SD=/mnt/d       # -> build/3ds/hw/
$ 3ds/tests/perf_report.py build/3ds/hw/perf-report.txt
```

### What the console writes

| file | what it answers |
|---|---|
| `perf-report.txt` | one line per 60 frames: mean and worst frame, split into blit, flush, wait, 2D, 3D, and the game's own code |
| `mem-report.txt` | the memory budget, rewritten every 600 frames, so it holds whatever scene the run reached |
| `snd-report.txt` | every source address the game keyed a sound channel with, and whether the SPU could reach it |
| `hang-report.txt` | only if the port stopped presenting frames: for how long, and where it was last seen |
| `present-report.txt` | only with `PRESENT=verify`: how many frames the GPU drew exactly as the old CPU blit would have, and the first pixel that differed |

`perf-report.txt` carries `closed 1` when the run ended through the
teardown rather than being killed. A report without it is missing up to a
window's worth of frames.

### Asking the console whether the picture changed

The PICA draws both screens. The CPU blit it replaced is still in the
binary, and the console can be asked to run both and compare them:

```console
$ make -f 3ds/Makefile card SD=/mnt/d PRESENT=verify REPLAY=pc/replays/new-game.txt
```

Every frame is then composed twice and compared byte for byte, which
costs about as much as the old blit did — so this is a check, not a way
to play. `card-back` brings `present-report.txt` home; `verdict PASS`
with `differing-pixels 0` is what it should say. `PRESENT=cpu` puts the
old path back for a run, and no `PRESENT=` at all is the GPU one.

### Numbers to compare against

These are an emulator's, over the same script:

| Scene | frames | ms/frame | 3D | 2D | game |
|---|---|---|---|---|---|
| Copyright, no 3D | 0–300 | 101.3 | 1.1 | 84.4 | 6.6 |
| Title screen | 420–720 | 178.9 | 86.3 | 66.6 | 11.6 |
| Walking indoors | 8040–8340 | 165.5 | 76.7 | 64.6 | 11.6 |
| First town, outdoors | 9300–9720 | 311.5 | 201.9 | 66.1 | 31.7 |

Expect hardware to be slower: the emulator's tick counter advances about
one tick per emulated instruction and models neither the ARM11's
three-cycle load-to-use latency nor the fact that an Old 3DS has no L2
cache behind its 16 KB L1. If hardware is *not* slower, that counter is
closer to a cycle count than it looks, which is worth knowing too.

The port currently runs the field at a few frames a second because both
DS display engines and the 3D geometry pipeline are software models on
the CPU. Moving them onto the PICA is the work in progress: as of
2026-08-18 the PICA presents the finished picture, and building it there
is what the rest of that work is.

### The memory budget

`mem-report.txt` is the whole of it:

```
slab-bytes            the guest slab: 8 MB of DS memory, taken once
heap-size             what this process was given
heap-used-at-boot     what it had spent before the game started
heap-used-now         ... and at the frame the file was last written
linear-free-now       what is left of the heap the framebuffers come from
app-free-now          the console-wide application region
```

**`app-free` reads 0 under the Homebrew Launcher and that is not a
fault.** The launcher is charged for the whole application region and
this process's heap comes out of that charge, so the budget is
`heap-size` against `heap-used-now`, not the region figure.

---

## 7. Iterating

Once the card is staged, you do not need to touch it again:

```console
$ make -f 3ds/Makefile netload IP=<the 3DS's IPv4>
```

The Homebrew Launcher must be showing and listening — press **Y**, and
it puts its address on screen. This sends the same five-megabyte build,
so it is seconds. (`send` is the other target: it pushes the build with
the cartridge packed inside it, 139 MB over wifi.)

---

## 8. When something goes wrong

**The screen is black and stays black.** Give it twenty seconds. The port
watches its own frame rate on the console's VBlank interrupt, and if no
frame has been presented for twenty seconds it writes
`hang-report.txt`, puts the reason on both screens, and returns to the
Homebrew Launcher. The report names where it was last seen — the 2D
engine, the 3D rasterizer, the game's own code — which is this port's
answer to the program counter a desktop debugger would print.

**A fault screen instead of the game.** It names the faulting address in
the port's own terms: `GUEST 02003F00` is DS memory and translates back,
`NULL+14` means an address translation answered nothing and was used
anyway. Start returns to the launcher.

**`SELF n FAIL`.** The bottom line names the failing model. Every one of
those checks also runs on the build machine, so `3ds/tests/run.sh` will
usually reproduce it somewhere you can attach a debugger.

**The launcher runs an old build.** Launch the stamped copy — some
loaders cache by name.

**Home, sleep and the lid.** These cannot be exercised on an emulator at
all: there is no Home Menu applet and no lid. On a console, Home should
stop the music immediately rather than letting the queued fraction of a
second play over the Home Menu, and the game should resume where it was
with no in-game time having passed — the clock the game seeds its
randomness from counts the port's own frames, not the wall. A Home visit
in the middle of a measured run should leave no enormous frame in
`perf-report.txt`.
