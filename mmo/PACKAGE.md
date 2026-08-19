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

## The four positions, as they actually sit

Four licences share one folder and they are not interchangeable.

| what | whose | in the artifact? |
|---|---|---|
| `bin/platrevamp-client`, `bin/platrevamp-launch`, `bin/platrevamp-view`, `platrevamp` | this repository, AGPLv3 (`LICENSE`) | yes — programs we compiled |
| `bin/pokeplatinum` | the pokeplatinum `pc/` port (GPLv3) fused with this repository (AGPLv3). GPLv3 §13 permits the combination | yes — it is the game; without it the folder does not run |
| `LICENSE.GPL-3.0` | the GNU GPLv3 text, required to accompany the fused object code | yes |
| launcher `bg.png` / `wordmark.png` / `CREDITS` | public-domain Bierstadt scan; wordmark drawn here (DejaVu/Bitstream Vera); raygui is zlib, notice in CREDITS | yes — rights we hold or that require only a notice |
| `revision.txt` | this repository's commit count (`git rev-list --count HEAD`) | yes — the front door reads it as the install revision |
| `rom/pokeplatinum.us.nds` | Nintendo's cartridge image, ~128 MB | **no** — the player builds it and drops it in `rom/` |
| cooked overlay of an authored package (hub, bodies, a magenta placeholder species) | this repository | **may** — 21.3 is the unit that ships one; this tarball does not yet |
| cooked overlay filled from a player ROM (`mods/imports`, a Gen 4/5 face, any NARC member the porter wrote) | the cartridge the player supplied | **no** — the import stays on the machine that filled it |
| a Gen-5 (or any later) species face taken from a commercial image | Nintendo | **no** — the player who owns that cartridge imports it; this client refuses the id until an overlay the player built actually serves it |
| the 31914 client's bytes, captures, decompiled tree | the retail client | **no** — `artifacts/`, `decompiled/` and `tools/` stay gitignored; ported *logic* is compiled into our programs and declared in `ORIGINS.md` |
| corresponding source for the fused binary | this repository plus `$ENGINE_DIR` | **no** — the tarball is programs and text; source is the two git trees, not an attachment |

The decomp checkout under `decomp/pokeplatinum` has no top-level licence.
It is a data source for the server, not a file this artifact copies. The
player's ROM is the runtime image the fused binary reads; 6.5.6 measured
that a live `bin/pokeplatinum` maps its own ELF, 32-bit libc, `/dev/shm`
and `rom/pokeplatinum.us.nds`, and nothing under `$ENGINE_DIR`.

## What the player supplies

1. **The cartridge image**, `rom/pokeplatinum.us.nds`, built from the
   pokeplatinum decompilation. The launcher and the game both look in
   `rom/` when nothing else names one.
2. **A server.** Name the login host (port 2106). The login server then
   advertises the game address (`GAME_SERVER_PUBLIC_IPV4`).
3. **32-bit libc and SDL2**, because `bin/pokeplatinum` is i386 and the
   window is SDL2. Missing the 32-bit loader looks like a missing file.
4. **Any foreign sprite they want drawn**, by pointing the engine porter
   at a cartridge they own. That output is not this tarball.

## What this does not decide

Putting the tarball on a public mirror, attaching it to a GitHub release,
or offering corresponding source as a 3-year written offer is a person's
act. This page says what the folder may contain when `make package`
writes it. It does not publish the folder.

An authored package becoming a second artifact a player installs is
later work. The rule it inherits is the table above: our art may travel,
cartridge art may not.
