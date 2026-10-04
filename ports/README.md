# ports/

This project's own work on two decompilations, kept the way `engine/` keeps
Platinum's: only our files are tracked here, and the decompilation itself is a
submodule linked in around them.

| port | upstream (submodule) | what is ours |
|---|---|---|
| `pokeheartgold/` | `decomp/pokeheartgold` (pret) | `pc/` (the PC port), `tools/armrec`, `tools/makelcf`, `tools/nitrorom`, `tools/setup_toolchain.sh`, `rom.ini`, and edits to `Makefile`, `common.mk`, `config.mk`, `platform.mk`, `main.lsf`, `INSTALL.md` |
| `pokeblack/` | `decomp/pokeblack` (pokemodding) | the native toolchain (`tools/compstatic`, `makelcf`, `nitrorom`, `tools/ghidra`, the module scripts), `lib/include`, `rom.ini`, and edits to `common.mk`, `platform.mk`, two scripts |

Each builds its ROM natively, byte-identical to the cartridge, with no wine and
no SDK:

```sh
python3 mmo/tools/engine_overlay.py decomp/pokeheartgold ports/pokeheartgold
cd ports/pokeheartgold && tools/setup_toolchain.sh && make
# pokeblack also wants its cartridge as baserom.nds:
ln -s ../../roms/pokeblack.nds ports/pokeblack/baserom.nds
```

`UPSTREAM` is the commit our files were written against; it must match the
submodule. `.overlay-descend` names folders that have to be real copies rather
than links, because a sub-make reads `../../common.mk` from its physical path.
Build outputs inside linked folders land in the submodule's working tree, where
upstream's own `.gitignore` already covers them.

## Syncing with upstream

`ports/sync.sh <name>` fetches upstream and says what moving to its tip would
touch; `--apply` checks the submodule out there, 3-way merges every file we
edit that upstream also changed, rewrites `UPSTREAM` and reruns the overlay.
Our own added files only need a person when upstream adds the same path. Build
and compare the ROM before committing the submodule, `UPSTREAM` and the merged
files together.

Every pinned upstream commit is also pushed to this repository's own remote
as `refs/pins/<name>/<sha>`, because pokemodding rewrites pokeblack's history
rather than adding to it: a rewrite leaves the pin unreachable upstream, and
GitHub eventually drops it. Clones do not fetch `refs/pins/`, so it costs
nothing until it is needed; if `git submodule update` cannot find a pin:

```sh
git -C decomp/pokeblack fetch "$(git remote get-url origin)" refs/pins/pokeblack/<sha>
```

Because the port is files over a pinned commit rather than a branch rebased
onto upstream, a rewrite costs a sync nothing either: `sync.sh` compares
contents between two commits and never needs them to share history.

`decomp/pokeheartgold` is also the tree the server generates Johto and Kanto
from (codegen, `mmo/tools/decomp_dir.sh`), so bumping it moves that data too:
regenerate and read the diff in the same change.
