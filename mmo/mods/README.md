# Content packages

This directory is the content this repository owns. A package is a folder
with a `mod.toml` and no `.c`. The running game overlays its files in
front of the player's image. No ROM rebuild.

The layout is the engine's, not a sibling of it. Read
`engine/pc/mods/README.md` and follow that tree. Do not invent a
second schema, do not add a TOML library, and do not write a cook here.

```console
$ make -f engine/pc/Makefile cook \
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
| `imports/` | ported | a recipe, not bytes. The Gen 5 content in it -- 156 species, their sheets, 92 moves, 41 abilities, the cries -- is composed by the CLIENT at the first Play out of the player's own Black and Platinum (`mmo_speciescompose_ensure`), which is the only way it reaches a machine that is not this one; `make -C mmo import IMPORT_ROM=<other.nds>` fills the recipe's own five lines |
| `hgss/` | ported | the whole world Heart Gold draws — Johto and Kanto — out of a Heart Gold or SoulSilver cartridge: `make -C mmo import IMPORT_PKG=mods/hgss IMPORT_ROM=<heartgold.nds>` fills `.cooked/` with 538 maps, their ground, their buildings, their people, their doors, their text, 82 tracks and a folded script for 964 of the people and signs. Its recipe is one `region` line each; [../docs/MAPFORMATS.md](../docs/MAPFORMATS.md) is what crosses and what does not |
| `looks/` | ported | the four player trainers the creator offers past Platinum's own two -- HeartGold's Ethan and Lyra, Black's Hilbert and Hilda -- as overworld sheets, battle fronts and backs with the throw, and card faces, composed by the CLIENT at Play out of the player's own HeartGold, Black and Platinum (`lookcompose.c`; `tools/portlooks.py` is the oracle it is held to). Its bases are allocated past every other loaded package's claims, which is why it is one package for three cartridges and why `followcompose` skips it when allocating its own |
| `platrevamp/` | compile-time | C plugin; see [platrevamp/README.md](platrevamp/README.md) |

Authored packages cook. A ported package does not: the porter writes
members the overlay already serves — a region port writes them under
`.cooked/` rather than `narc/`, because a map header table and a
billboard list are cooked artifacts and there is nothing to cook them
from here. Nothing in this tree is copied
from a decomp checkout. `ninja -C build/rom` is not how any of it
ships. `tests/overlay_test.sh` cooks every authored package, boots
with `PC_MODS` set, loads every authored map, and runs the hub's
field scripts through the port's `pc_scrcov.py`. A missing record id
or a text bank that fails to render is a failed `make test`. Import
fill stays `import_test.sh` and needs a second cartridge.

**Two ported packages do not stack.** A package's appended members have
to start at the built image's own counts and run without a gap, so
every ported package starts at the same number: `hgss` and the
authored `hub` both take map matrix 289, and loading both means the
later one wins, silently. Name one. (Johto and Kanto are one package
for that reason, not two.) (Authored packages are cooked
against each other and do stack; this is a ported-package rule.)

There is no `loadorder.txt`. Enable a package by naming it in
`PC_MODS`. An unset `PC_MODS` loads nothing from this directory, so
a fused boot that never asked for a hub does not get one.

The fused play path forwards both variables. `play.sh` defaults
`PC_MODS_DIR` to this directory (`--mods` / `--mods-dir` override).
The launcher plan emits them from `launcher.cfg` keys `mods` and
`mods-dir`; when `mods-dir` is unset it adopts this directory (or
`mods/` next to the ROM). The compile-time plugin stays `MODS=platrevamp`.

`make -C mmo worldcheck` boots a landmark of every kind in `hgss`
headless and says what each drew; `make -C mmo world` fills what
needs filling, starts what is down and opens the window there;
`make -C mmo where` is the list of places and what to look at.
Neither of the first two is in `make test`, because both need a
payload that is the player's cartridge's rather than this
repository's.

`.cooked/` is per-package and gitignored. Boot checks the digest and
refuses a stale tree by name; it does not cook.
