# What a `make package` artifact may carry

`package.sh` lays out one directory a person can run. This page is the
allowlist for that directory: whose bytes may be in it, whose may not, and
what the person who unpacked it still has to supply. It is not a public
release of the client. The engine's own packager says the same thing about
the fused binary, measured at
`$ENGINE_DIR/pc/mkdist.py` on
`~/decomp/pokeplatinum`: the zip is
something you build for yourself and never something that gets uploaded.

`tests/package_test.sh` holds the exact file list independently of
`package.sh`. This page holds the classes. A new kind of file is a decision
here first, then a line in both lists.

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

## The four positions, as they actually sit

Four licences share one folder and they are not interchangeable.

| what | whose | in the artifact? |
|---|---|---|
| `bin/platrevamp-client`, `bin/platrevamp-launch`, `bin/platrevamp-view`, and the front door (`platrevamp`, or `PlatRevamp.cmd` on Windows) | this repository, AGPLv3 (`LICENSE`) | yes — programs we compiled |
| `bin/pokeplatinum` | the pokeplatinum `pc/` port (GPLv3) fused with this repository (AGPLv3). GPLv3 §13 permits the combination | yes — it is the game; without it the folder does not run |
| `LICENSE.GPL-3.0` | the GNU GPLv3 text, required to accompany the fused object code | yes |
| `bin/SDL2.dll`, Windows only | SDL2, zlib licence. A library, not game data | yes — the one library a `-static` exe cannot absorb, and the window does not open without it. zlib attaches its notice to *source* distribution and this is object code, but `CREDITS` names it anyway |
| launcher `bg.png` / `wordmark.png` / `CREDITS` | public-domain Bierstadt scan; wordmark drawn here (DejaVu/Bitstream Vera); raygui is zlib, notice in CREDITS | yes — rights we hold or that require only a notice |
| `revision.txt` | this repository's commit count (`git rev-list --count HEAD`) | yes — the front door reads it as the install revision |
| `mods/PUT-PACKAGES-HERE.txt` | this repository | yes — the folder a player drops content packages into, and the note saying nothing loads until `loadorder.txt` names it. The folder ships EMPTY; what may go in it is the two rows below |
| `rom/pokeplatinum.us.nds` | Nintendo's cartridge image, ~128 MB | **no** — the player builds it and drops it in `rom/` |
| cooked overlay of an authored package (hub, bodies, a magenta placeholder species) | this repository | **may** — it goes in `mods/`; 21.3 is the unit that ships one, and this tarball does not yet |
| cooked overlay filled from a player ROM (`mods/imports`, a ported Johto map, a Gen 4/5 face, any NARC member the porter wrote) | the cartridge the player supplied | **no** — the import stays on the machine that filled it. `mods/` is where the player puts their own; this script never fills it |
| a Gen-5 (or any later) species face taken from a commercial image | Nintendo | **no** — the player who owns that cartridge imports it; this client refuses the id until an overlay the player built actually serves it |
| the 31914 client's bytes, captures, decompiled tree | the retail client | **no** — `artifacts/`, `decompiled/` and `tools/` stay gitignored; ported *logic* is compiled into our programs and declared in `ORIGINS.md` |
| corresponding source for the fused binary | this repository plus `$ENGINE_DIR` | **no** — the tarball is programs and text; source is the two git trees, not an attachment |

The decomp checkout the server reads has no top-level licence.
It is a data source for the server, not a file this artifact copies. The
player's ROM is the runtime image the fused binary reads; 6.5.6 measured
that a live `bin/pokeplatinum` maps its own ELF, 32-bit libc, `/dev/shm`
and `rom/pokeplatinum.us.nds`, and nothing under `$ENGINE_DIR`. The Windows
exe reads the same cartridge out of the same `rom/` and needs no `/dev/shm`
of its own: its shared page is a `Local\` section, which is a name and not a
file, so nothing extra has to travel for it.

## What the player supplies

1. **The cartridge image**, `rom/pokeplatinum.us.nds`, built from the
   pokeplatinum decompilation. The launcher and the game both look in
   `rom/` when nothing else names one.
2. **Nothing about the server.** The address is not the player's to name:
   it is compiled into the programs (`SERVER_HOST`, `mmo/PLAY.md`), so a
   package is a client for one world. Whoever runs `mmo/dist.sh` supplies
   it, and the login server there advertises the game address
   (`GAME_SERVER_PUBLIC_IPV4`).
3. **32-bit libc and SDL2** on Linux, because `bin/pokeplatinum` is i386 and
   the window is SDL2. Missing the 32-bit loader looks like a missing file.
   On Windows, nothing: the exes are `-static` and the DLL is in the box, so
   what the player supplies there is only permission to run an unsigned
   program.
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
