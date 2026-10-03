# What a `make package` artifact may carry

`package.sh` lays out one directory a person can run. This page is the
allowlist for that directory: whose bytes may be in it, whose may not, and
what the person who unpacked it still has to supply. It is not a public
release of the client. The engine's own packager says the same thing about
the fused binary, measured at
`engine/pc/mkdist.py` on
`~/decomp/pokeplatinum`: the zip is
something you build for yourself and never something that gets uploaded.

**The folder is the game and what the game opens, and nothing else.** A file
is in it only if the program in it runs or reads that file — the one
program, the two pictures the front door draws, `revision.txt` the feed reads,
and the two empty directories the player fills. No README, no manifest, no
credits file, no licence text, and not the headless client either: every one
of those was a file a player had to be told to ignore on the way to the game,
and every one of them is said better here, in the tree, where the person who
needs it is already reading. The hashes are written *beside* the archive as
`platrevamp-<version>-<platform>.sha256`, so what a folder is checked against is
not a file the folder carries.

`tests/package_test.sh` holds the exact file list independently of
`package.sh` — four files on each host — and checks the ones
that left by name, so a re-added README or manifest says which it was rather
than only moving a count. This page holds the classes. A new kind of file is
a decision here first, then a line in both lists.

There are two artifacts and one allowlist. `make package` writes the Linux
tarball and `make -f Makefile.win package` writes the Windows zip, out of the
same script; the host changes the `.exe` suffix, the one DLL, the front door
and the archive format, and changes nothing about whose bytes may be in the
folder. Anything below that is refused is refused on both.

`make dist` (`dist.sh`) is the third door onto the same script: it builds both
trees and writes both releases as zips -- `--archive` overrides the host's own
format, and nothing else about the package changes -- then unpacks each one and
starts it before it counts as written. Handing someone a release is the case
this page exists for, and an archive nobody opened is how three of them went
out broken.

**The `.sha256` goes up beside the zip, every time.** `dist.sh` writes it and
names it in its closing report, and it is the one file in a release that
matters most on the day it is missing: our binaries are unsigned and brand
new, and the launcher downloads files and then replaces its own executables,
which is the shape of a self-updating program and also the shape of a thing a
scanner is built to catch. Every browser and Windows Defender flagged the
first Windows release (PlatRevamp-DS#12), and the player it happened to had
nothing to check the download against, because the hashes had been generated
and not uploaded. Signing is the durable answer and is a cost decision; the
hash costs nothing and is the difference between "your machine says this is
hostile" and "your machine says this is hostile, and here is what it should
be".

## Which server a zip dials, and whose signature it trusts

Neither build takes the Makefile's `127.0.0.1`, because on Windows loopback is
the *player's* machine and that zip ends every session at the login connect.
With no `SERVER_HOST` in the environment the two profiles want two different
answers and get them:

| | dials | trusts | why |
|---|---|---|---|
| `--release` (default) | `40.160.252.107`, `RELEASE_HOST` in dist.sh | `RELEASE_ROOT_KEY`, the live server's own | it is for players |
| `--debug` | this machine's default-route address (under WSL2, the one Windows reaches) | `SERVER_ROOT_KEY` in mmo/Makefile, this tree's own | it is for testing against the servers in this WSL |

The detected address moves across reboots, so a debug run says it out loud; when
none can be read the run skips the windows half and still writes the linux zip,
an explicit `--host windows` is refused instead, and `--loopback` builds it
anyway (dist.sh's header has the reasoning).

The key is the second half because the servers generate their keypair per
machine (`keys/build.gradle.kts`, gitignored), so the live server's is not the
one this tree carries and a client that pins the wrong one gets no further than

    session failed: ServerHello signature does not verify: this client was
    built for another server

with the address, the ports and the account all correct -- which is a whole
release spent on a line nobody can act on. So a release pins both, `dist.sh`
prints both, and a build that dials a machine other than this one while trusting
this tree's key is warned about by name. `mmo/tools/rootkey.sh` turns a server's
`game.public.pem` (or `game.private.pem`, or a hex point) into the bytes for
either variable. When the live server moves or rotates its key, the two lines
that move with it are `RELEASE_HOST` and `RELEASE_ROOT_KEY` in `mmo/dist.sh`.

## What a release is compiled like

`RELEASE=1`, which `dist.sh` sets and `make package RELEASE=1` honours. Our own
four programs compile at `-O2` with no debug info instead of the working build's
`-O1 -g`.

The game does not. Compiling the engine harder was tried and benched --
9000 frames of the recorded replay, three runs each -- and `-O1` and `-O2` came
out one distribution: 583.9 / 578.2 / 587.6 fps against 576.2 / 588.1 / 583.7.
Its `pc/hw` (the two hardware models) is already `-O3 -msse2` and the bench puts
three quarters of a frame inside them, so `-O2` over the remaining fraction had
nothing to reach. The release therefore keeps the configuration the engine's own
suite is run against, and `ENGINE_OPT=-O2` stays available for anyone who wants
to measure it again on a different scene.

`NDEBUG` is never defined: the engine ships `-DPM_KEEP_ASSERTS` either way, so a
release that dropped its own checks would disagree with half of the program it
is part of.

A release builds in a tree of its own (`build-release`, `build/win-release`).
None of these flags is a prerequisite of anything, so one tree would let a
release object be reused by the next working build without either saying so --
and it keeps a `dist` run from leaving the binaries you play with locally
compiled with the server pinned and `SERVER_SETTABLE=0`.

The staged copies are then `strip --strip-debug`'d, which is most of the
download: the Linux game goes from 53 MB to 10. Not `-s`. The program
reads its OWN `.symtab` at runtime -- `pc/src/pc_sym.c` resolves the overlay
statics that a reload has to reset by name, and says outright that the cost of
that design is a binary which is not stripped -- so the debugging sections go
and the symbol table stays, which also leaves the names in a crash backtrace.

## The four positions, as they actually sit

Four licences share one folder and they are not interchangeable. None of
their texts is in the folder: the terms are named here and set out in full in
the git trees the programs are built from.

| what | whose | in the artifact? |
|---|---|---|
| `platrevamp` (`PlatRevamp.exe` on Windows), the one program: the game, the front door and the window in one process (`include/inproc.h`) | the pokeplatinum `pc/` port (GPLv3) fused with this repository (AGPLv3). GPLv3 §13 permits the combination | yes — it is the game; without it the folder does not run. It is at the top of the folder, with nothing in front of it: no script, no shortcut, no `bin/` |
| `platrevamp-client`, the netcode driven with no window | this repository, AGPLv3 | **no** — nothing in the folder starts it and no player runs it; it is a tool, and a tool belongs in a build tree |
| the AGPLv3 and GPLv3 texts | the two licences the folder's object code is under | **no** — named on this page, in full in the two git trees |
| `README.md`, `MANIFEST`, `res/launcher/CREDITS`, the `PUT-…-HERE.txt` notes | this repository | **no** — none of them is opened by a program in the folder. What they said is this page's, and the hashes are the `.sha256` beside the archive |
| SDL2, raylib and freetype | zlib (SDL2, raylib) and FreeType's own licence. Libraries, not game data | yes, **inside the program** — linked static on both hosts, so no `SDL2.dll` or `libraylib.so` travels beside it. zlib attaches its notice to *source* distribution and this is object code |
| launcher `bg.png` / `wordmark.png` | public-domain Bierstadt scan; wordmark drawn here (DejaVu/Bitstream Vera); raygui is zlib, notice in the tree's `res/launcher/CREDITS` | yes — the launcher loads both at startup, and they are rights we hold or that require only a notice |
| `revision.txt` | this repository's commit count (`git rev-list --count HEAD`) | yes — the launcher's feed reads it as the install revision |
| `mods/` and `rom/` | this repository | yes, as two EMPTY directories — they are where the player puts their own, and each program looks in its own one. What may go in `mods/` is the two rows below |
| `logs/` | this repository | yes, EMPTY, and only as a signpost. Every log the client writes goes here — the session trace, the window's ledger, a crash report — so being asked for one is a folder to zip rather than three temp-directory paths. The programs make it themselves at run time (`mmo_plat_log_dir`), which they must: a feed lists files and cannot carry an empty directory, so an install that auto-updated into this build would otherwise never have one |
| `rom/*.nds` | Nintendo's three cartridge images: Platinum (~128 MB), Heart Gold (~128 MB) and Black (~256 MB) | **no** — the player's own legal backups, dropped in `rom/` under any names; the front door refuses to start without all three |
| cooked overlay of an authored package (hub, bodies, a magenta placeholder species) | this repository | **may** — it goes in `mods/`; 21.3 is the unit that ships one, and this tarball does not yet |
| cooked overlay filled from a player ROM (`mods/imports`, a ported Johto map, a Gen 4/5 face, any NARC member the porter wrote) | the cartridge the player supplied | **no** — the import stays on the machine that filled it. `mods/` is where the player puts their own; this script never fills it. Since 2026-09-09 the client fills `imports` ITSELF at the first Play, out of the player's own Black and Platinum, which is why shipping it empty stopped meaning shipping the content missing |
| a Gen-5 (or any later) species face taken from a commercial image | Nintendo | **no** — the player who owns that cartridge imports it; this client refuses the id until an overlay the player built actually serves it |
| the 31914 client's bytes, captures, decompiled tree | the retail client | **no** — `artifacts/`, `decompiled/` and `tools/` stay gitignored; ported *logic* is compiled into our programs and declared in `ORIGINS.md` |
| corresponding source for the fused binary | this repository (the port is `engine/`) plus pret/pokeplatinum at `mmo/ENGINE_COMMIT` | **no** — the tarball is programs; source is the two git trees, not an attachment |

The decomp checkout the server reads has no top-level licence.
It is a data source for the server, not a file this artifact copies. The
player's ROM is the runtime image the fused binary reads; 6.5.6 measured
that a live game maps its own ELF, 32-bit libc, `/dev/shm`
and `rom/pokeplatinum.us.nds`, and nothing under `engine/`. The Windows
exe reads the same cartridge out of the same `rom/` and needs no `/dev/shm`
of its own: its shared page is a `Local\` section, which is a name and not a
file, so nothing extra has to travel for it.

## What the player supplies

1. **Three cartridge images** in `rom/`: legal backups of the player's own
   Platinum, Heart Gold and Black cartridges, under any file names (the
   launcher reads the header code of each; SoulSilver and White stand in
   for the last two). The game runs on the Platinum one; the other two
   fill the packages a working build cooks. Play refuses until all three
   are there. The launcher and the game both look in `rom/` when nothing
   else names one.
2. **Nothing about the server.** The address is not the player's to name:
   it is compiled into the programs (`SERVER_HOST`, `mmo/docs/PLAY.md`), so a
   package is a client for one world. Whoever runs `mmo/dist.sh` supplies
   it, and the login server there advertises the game address
   (`GAME_SERVER_PUBLIC_IPV4`).
3. **A 32-bit desktop stack** on Linux, because the program is i386 -- the
   game always was, and the front door and the window now run inside it. The
   program names only libc and libm; SDL and GLFW load the rest at run time:
   32-bit `libX11`, `libGL` (Mesa or the driver's own), and `libasound` or
   `libpulse` for sound. A machine with Steam installed already has all of
   them; on Debian or Ubuntu they are `libc6:i386 libx11-6:i386
   libxext6:i386 libxcursor1:i386 libxrandr2:i386 libxi6:i386 libgl1:i386
   libglx-mesa0:i386 libasound2t64:i386 libpulse0:i386`. Missing the 32-bit
   loader looks like a missing file. On Windows, nothing: the program is
   `-static` with everything in it, so what the player supplies there is only
   permission to run an unsigned program.
4. **Any foreign sprite they want drawn**, by pointing the engine porter
   at a cartridge they own. That output is not this tarball.

## What this does not decide

Putting the tarball or the zip on a public mirror, attaching one to a
GitHub release, or offering corresponding source as a 3-year written offer
is a person's act. This page says what the folder may contain when `make
package` writes it. It does not publish the folder.

An authored package becoming a second artifact a player installs is
later work. The rule it inherits is the table above: our art may travel,
cartridge art may not.
