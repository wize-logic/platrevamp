# Content packages

This directory is the content this repository owns. A package is a folder
with a `mod.toml` and no `.c`. The running game overlays its files in
front of the player's image. No ROM rebuild.

The layout is the engine's, not a sibling of it. Read
`$ENGINE_DIR/pc/mods/README.md` and follow that tree. Do not invent a
second schema, do not add a TOML library, and do not write a cook here.

```console
$ make -f $ENGINE_DIR/pc/Makefile cook \
    PC_MODS_DIR=$PWD/mmo/mods PC_MODS=bodies,hub
```

`platrevamp/` is the other door: C sources and patches, compiled with
`MODS=platrevamp`. Listing it in `PC_MODS` is a boot error. Every other
directory here is a runtime package.

```
mmo/mods/<dirname>/
    mod.toml                 # flat key = value; id, name, version required
    records/                 # frozen ids the cook keeps
    content/                 # what you author (people, props, maps, pokemon, text)
    narc/   or replace/      # optional; a ported cartridge member lands here
    .cooked/                 # the cook writes this; gitignored
```

`mod.toml` is the six keys the engine loader reads. `#` comments and
blank lines are ignored. A `[table]` header is a boot error. The
directory name is what `PC_MODS` lists; `requires` and `load_after`
name the `id`.

## What lives here

| directory | kind | what it is |
|---|---|---|
| `hub/` | authored | a map (`content/maps/hub/` + `records/maps/hub.json`) |
| `bodies/` | authored | a person (gfx **276**) and a building (prop **590**) (`content/people/`, `content/props/`) |
| `sprigatito/` | authored | species 496 (`content/pokemon/sprigatito/` + `records/species/`) |
| `imports/` | ported | a recipe, not bytes; `make -C mmo import IMPORT_ROM=<other.nds>` fills `narc/` |
| `platrevamp/` | compile-time | C plugin; see [platrevamp/README.md](platrevamp/README.md) |

Authored packages cook. A ported package does not: the porter writes
members the overlay already serves. Nothing in this tree is copied
from a decomp checkout. `ninja -C build/rom` is not how any of it
ships. `tests/overlay_test.sh` cooks every authored package, boots
with `PC_MODS` set, loads every authored map, and runs the hub's
field scripts through the port's `pc_scrcov.py`. A missing record id
or a text bank that fails to render is a failed `make test`. Import
fill stays `import_test.sh` and needs a second cartridge.

There is no `loadorder.txt`. Enable a package by naming it in
`PC_MODS`. An unset `PC_MODS` loads nothing from this directory, so
a fused boot that never asked for a hub does not get one.

The fused play path forwards both variables. `play.sh` defaults
`PC_MODS_DIR` to this directory (`--mods` / `--mods-dir` override).
The launcher plan emits them from `launcher.cfg` keys `mods` and
`mods-dir`; when `mods-dir` is unset it adopts this directory (or
`mods/` next to the ROM). The compile-time plugin stays `MODS=platrevamp`.

`.cooked/` is per-package and gitignored. Boot checks the digest and
refuses a stale tree by name; it does not cook.
