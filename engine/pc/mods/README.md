# Content mods

A package is a folder you drop next to the ROM. The running game overlays
its files in front of the cartridge. No rebuild, and no `.c` file.

```console
$ PC_MODS=coolhouse ./pc/play.sh                         # Linux
$ PC_MODS=coolhouse ./pc/play-win.sh                     # Windows
$ make -f pc/Makefile cook PC_MODS=coolhouse             # encode PNG / JSON / glTF
$ make -f pc/Makefile port ROM=other.nds OUT=pc/mods/from-hg POKEMON=chikorita
$ make -f pc/Makefile status PC_MODS=coolhouse           # prints modfs: N files, M members, order=[…]
```

`PC_MODS` is a comma- or space-separated list of directory names under
`pc/mods/` (or `PC_MODS_DIR`). Load order is the list order. Later
packages win when two replace the same path, and boot names the loser.

Vanilla `build/pc` is never written. A content-only launch does not
recompile the game. Cook output lives inside the package, under
`.cooked/`.

`MODS=` is a different door. That one compiles C. See the bottom of
this file.

## A package

```
pc/mods/<dirname>/
    mod.toml
    records/
        props/cool_house.json          # allocates a prop id
        gfx/cool_hero.json             # allocates an overworld graphics id
        maps/hub.json                  # allocates a map header id
        species/sprigatito.json        # optional; display-only on platrevamp
    content/
        props/cool_house.gltf          # or a prebuilt .nsbmd
        props/cool_house.png
        people/cool_hero.png
        maps/hub/
            terrain.json               # 32x32 attributes + BDHC plates
            model.gltf                 # or a prebuilt land_data.bin
            events.json                # same schema as res/field/events
            scripts.s
            text.json
        pokemon/sprigatito/            # same layout as res/pokemon/piplup
        text/0042.json                 # one text bank
    replace/
        poketool/pokegra/pl_pokegra.narc/0
        msgdata/pl_msg.narc/0
    plugins/                           # optional, compile-time, see below
    .cooked/                           # written by the cook, not by hand
        fs/<nitro-path>
        narc/<nitro-path>/<idx>
        generated/
        ids.toml                       # frozen numbers for this machine
```

The game never requires you to know a NARC member index. Put a sprite
under `content/pokemon/<species>/`, a person under `content/people/`, a
building under `content/props/`, a map under `content/maps/<name>/`, and
run `make cook`. The cook writes the member the overlay will serve.

`replace/` is the escape hatch: a whole Nitro file, or a NARC member at
`narc/<nitro-path>/<idx>` (that tree is also accepted at the package
root). Use it when you already have the bytes.

## mod.toml

A flat `key = value` file. The loader is not a TOML library. The
filename keeps `.toml` because that is what authors will create.

```
id = "coolhouse"
name = "Cool House"
version = "1.0.0"
authors = ["example"]
requires = []
load_after = []
```

`#` comments and blank lines are ignored. The only keys are the six
above. `id`, `name` and `version` are required (`id` is `[a-z0-9_]+`).
Lists are `[]`, `[a, b]`, or `"a", "b"` on one line. A `[table]` header
is a boot error.

The directory name and the `id` may differ. Load order names the
directory; `requires` and `load_after` name the `id`. A required id that
is not enabled, or a `load_after` that is later in the list, is a boot
error — not a silent reorder. There is no version comparator.

## Cook

```console
$ make -f pc/Makefile cook PC_MODS=coolhouse
```

An empty `PC_MODS` falls through to `pc/mods/loadorder.txt`, the same
way the running game does. Output is `<pkg>/.cooked/`. Boot checks the
digest and refuses a stale tree by name; it does not cook.

| You write | Cook writes |
|---|---|
| `content/pokemon/<species>/` (PNG + `.key` + `.pal`) | `pl_pokegra.narc` members |
| `content/text/<bank>.json` | a `pl_msg.narc` member |
| `content/people/<name>.png` + `records/gfx/` | `mmodel.narc` NSBTX |
| `content/events/<map>.json` | that map's `zone_event` member |
| `content/props/<name>.nsbmd` + `records/props/` | `build_model.narc` |
| `content/props/<name>.gltf` + `records/props/` | the same, through `nitromdl` |
| `content/maps/<name>/land_data.bin` + `records/maps/` | land_data + a 1×1 matrix + a header |
| `content/maps/<name>/{terrain.json,model.gltf,events.json,scripts.s,text.json}` | the same, packed from source |
| `content/narc/<path>/<idx>.png` | that NARC member as NCGR |

A record file allocates a stable id and freezes it in `.cooked/ids.toml`.
A second cook keeps the number. Pinning a vanilla reserved id (the egg
species, for example) is a cook error. A textured glTF and a sloped BDHC
plate refuse by name — those encoders are not in this tree yet.

Sound, fonts and new item icons are not a fixture of this cook. A
package that only replaces or appends NARC members does not rebuild
the port.

## Port from another NDS game

Content comes from a ROM, the same way this client needs one to boot.
A decomp checkout is how the tool knows the Nitro path; it is not the
bytes.

```console
$ python3 pc/modport.py --rom pokeheartgold.us.nds --identify
$ python3 pc/modport.py --rom pokeheartgold.us.nds --out pc/mods/from-hg \
    --pokemon chikorita
$ make -f pc/Makefile port ROM=pokeheartgold.us.nds OUT=pc/mods/from-hg \
    POKEMON=chikorita AS=piplup
```

`--pokemon` reads the source game's sprite NARC (Platinum
`pl_pokegra.narc`, Diamond `pokegra.narc`, HeartGold `a/0/0/4`) and
writes the six members at `narc/poketool/pokegra/pl_pokegra.narc/<id*6+k>`.
`--as` remaps the destination species. `--file` and `--narc --member`
copy raw Nitro bytes. A directory, a loose NARC, or a non-NDS image
is refused by name. Black/White and any unlisted game code refuse
`--pokemon` (their sprite archive is not the Gen-4 2964-member one).
Text banks and maps refuse until a conversion is measured; raw
`--narc` still copies the member.

## Load order

1. `PC_MODS=a,b` (or `--mods a,b`) is the list.
2. If `PC_MODS` is unset, `PC_MODS_DIR/loadorder.txt` is the list
   (`#` comments, blank lines ignored).
3. `PC_MODFS` is extra loose roots applied after every package:
   directories of `fs/<nitro-path>` and `narc/<nitro-path>/<idx>`.

`PC_MODS_DIR` defaults to `pc/mods`. None of these is `MODS` or
`MODS_DIR`. Listing a compile-time plugin (`src/` + `patches/`, or a
`plugins/` nest) in `PC_MODS` is a boot error that says to use `MODS=`.

When two enabled packages replace the same path, later wins and boot
prints both names. Vanilla `build/pc` stays byte-identical: content
does not touch a game or SDK object and does not write
`build/pc/geninclude`.

## Windows

The Windows exe does not inherit the WSL environment. `play-win.sh`
forwards `PC_MODS`, `PC_MODS_DIR` and `PC_MODFS` as `KEY=VALUE`
arguments, and every path must be repo-relative. You can also pass
them yourself:

```console
$ ./build/pc-win32/pokeplatinum.exe PC_ROM=build/rom/pokeplatinum.us.nds \
    PC_MODS=coolhouse PC_MODS_DIR=pc/mods
```

`make -f pc/Makefile.win cook` is the same cook. The overlay is the
same code.

---

## Compile-time plugins

A directory of C sources and patches is still a compile, into
`build/pc-mods` (`build/pc-win32-mods` on Windows). The port is
`-m32 -fno-pie` with identity-mapped guest RAM; a `.so` in that
address space is a different project.

```console
$ make -f pc/Makefile -j$(nproc) MODS="somemod other"
$ make -f pc/Makefile.win -j$(nproc) MODS="somemod"
$ MODS="somemod" ./pc/play.sh
```

`MODS_DIR` moves the lookup. An unknown name refuses at make time.

```
pc/mods/<name>/
    README.md
    patches/<path>.patch     # historical layout, still works
    src/*.c
    include/                 # #include "name.h"
    plugins/                 # additive nest: src/**/*.c, include/, patches/
```

Patches follow `pc/patches`' rules, authored against what the compile
actually consumes (the stripped copy, with the base `pc/patches` diff
already applied). Mod diffs use `patch --fuzz=0`; base `pc/patches`
keep the default fuzz. Header overlays and header patches stage into
the modded build's `modinclude/`. `pc/src` objects run the same compile
rule, so a host-layer patch is not ignored. `pc/hw` does not — that
directory is the 3DS port's.

There is no function-level override. On PE, a same-file caller keeps
calling the original even when a strong definition wins everywhere
else.

A change the port needs to be correct belongs in `pc/patches`, on by
default. The tests and the replay pins measure the vanilla binary.
`build/*-mods/.modstamp` records the enabled set; changing it
recompiles what the patches could have touched.
