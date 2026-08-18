# Assets: what this client has a picture of, and what it refuses to draw

A server-authoritative client draws what the server names. When the server names
something this client has no art for, there are three things it can do: draw the
wrong thing, draw a placeholder and say nothing, or refuse. The engine does the
first two — one on each of its two sprite paths — and this client does the third.

This page is the register of where the pictures run out, and what it would cost
to extend them. It is [DISPLAY.md](DISPLAY.md)'s shape one layer down: that page
is the data behind a screen, this one is the images.

Everything below was measured on 2026-08-15, against the built ROM and the fused
build, and against the decompiled 31914 client's own shipped files. Nothing here
is inferred from a name.

## The engine's pipeline, as it actually is

A species' art lives in `res/pokemon/<name>/` — **496 directories**, one for
every species id including `none`, `egg` and `bad_egg`. Each holds
`male_front.png`, `male_back.png`, `female_front.png`, `female_back.png`,
`normal.pal`, `shiny.pal`, `icon.png`, `footprint.png`, `cry.wav`, a
`sprite_data.json` (per-face y-offset, animation id, cry delay, ten frame
entries, shadow size) and a `meson.build` naming which of those goes into which
archive. So **adding a species is authoring, not patching**: eight images, two
palettes, a cry, an animation script, and a line in each of the archive lists in
`res/pokemon/meson.build`, before anything in code changes.

The build turns those into NARCs, and the ROM's own member counts are the
ceiling this client is bounded by:

| archive | members | holds |
|---|---|---|
| `poketool/pokegra/pl_pokegra.narc` | **2964** | every species with a single form, six members each — back female, back male, front female, front male, normal palette, shiny palette. 2964 = 494 x 6, so ids 0..493 and nothing after |
| `poketool/pokegra/pl_otherpoke.narc` | **253** | the fourteen special cases — twelve species with alternate forms, plus both egg slots. No stride: each has its own base and its own way of counting, reaching member 247 at most |

Which two members hold a given picture is arithmetic the engine writes out
longhand in `BuildPokemonSpriteTemplate` (`src/pokemon.c`): a default arm of
`species * 6 + face + (gender != GENDER_FEMALE)` and `species * 6 + 4 + shiny`,
and fourteen special cases. `tools/gen_sprite_index.py` reads all of it into
`src/sprite_index.gen.h`; `src/sprite.c` answers from it. The whole space is
**6,732 drawable combinations** — 496 species, 65 alternate forms between the
fourteen special cases, three genders, two shiny states, two faces.

Faces are numbered 0 (back) and 2 (front), not 0 and 1, because both arms use
the value itself. A boolean passed there is a real bug, so it is refused.

## Where it stops, and what the engine does there — measured

Booting the fused build with `PLATREVAMP_SPRITE_DUMP=1` and asking the engine's own
functions about species past its last one gives two different failures, and the
quiet one is the dangerous one:

    probe 496  sprite pokegra 2979 2980   icon 7 0
    probe 500  sprite pokegra 3003 3004   icon 7 0
    probe 649  sprite pokegra 3897 3898   icon 7 0
    probe 1000 sprite pokegra 6003 6004   icon 7 0

* **The battle-sprite path does not bound the species at all.**
  `BuildPokemonSpriteTemplate` is arithmetic with no ceiling in it: species 496
  asks for member 2979 of an archive with 2964, and 1000 asks for 6003. The NARC
  read that follows is guarded by `GF_ASSERT(fileCount > memberIndex)` alone —
  an assertion this port discarded until `platrevamp_engine_assert_failed()` began
  reporting it — and the code continues into the read afterwards either way.
* **The icon path bounds it and says nothing.** `PokeIconSpriteIndex` maps
  anything past `NATIONAL_DEX_COUNT` to `SPECIES_NONE`, which is icon member 7
  with palette 0 — the same placeholder every out-of-range species above
  resolves to. A Gen 5 party member would draw as a "?" and nothing anywhere
  would record that it had.

Neither is usable when the id came off a wire rather than out of a save. The
client refuses instead, with a reason naming which sources were checked, and
`tests/sprite_oracle_test.sh` re-measures both behaviours so a claim about them
is never older than the last `make test`.

**Alternate forms are the same problem one level in.** `Pokemon_SanitizeFormId`
clamps a form past its species' count to 0 — but it only knows the thirteen
species it lists, and the default arm has no form term at all, so a form 5
Bulbasaur passes straight through and draws form 0's picture. For a form the
*server* chose, that is drawing the wrong Pokemon silently, so a form the
archives do not distinguish is refused here as well.

## What retail does, and what that is worth to us

The decompiled 31914 client is the specification for what a client sends. It is
**not** a source of post-Gen-4 art, and measuring it is what settles that:

* **Its Pokemon graphics come from the player's ROMs — five of them.**
  `data/offsets/` holds nine tables — `BPRD BPRE BPRF BPRI BPRS BPED BPEF BPEI
  BPES` — one per GBA ROM build it knows the layout of, each that build's
  four-character id followed by a list of ROM addresses. Every one is FireRed or
  Emerald, **and they bound the GBA path only**: the same client takes three more
  ROM paths (`client.roms.nds`, `nds2`, `nds3` — Heart Gold/SoulSilver, Black/
  White and Platinum by its own labels) and reads their NARCs directly. Its
  Black/White reader walks that ROM's `/a/0/0/4` as 712 slots at a stride of 20,
  which is a Gen 5 species table. So **retail draws more species than this engine,
  not fewer** — an earlier reading of this page said the opposite from the offset
  tables alone, and `DIVERGENCE.md` records the correction and the measurement.
* **The art it does ship is its own, and it is people, not Pokemon.**
  `data/sprites/addons.pak` is 11.8 MB holding **34,128 PNGs in exactly two
  sizes** — 26,008 at 57x56 and 8,120 at 80x80 — and the ones sampled are player
  character bodies: the base layers a costume system draws over. That is
  PokeMMO's own artwork for a system this engine does not have.

So the hybrid does not help here, and the reason is not that retail has less: it
is that **retail ships no Pokemon art at all.** What it draws is the player's
cartridge, looked up live, so there is nothing in that program to take. From
retail we take protocol and logic. `artifacts/` stays gitignored and none of
those PNGs enter this tree.

## What would have to happen to draw a Gen 5 species

Nothing in this repository can be rearranged into one. The engine's `res/` has no
art for it; `decomp/pokeblack` is two item JSON files rather than a
decompilation, so the server's trees hold none either — the same dead end
`DISPLAY.md` recorded for the eighteenth type, for the same reason.

What the correction above does change is that a *method* is now known rather than
absent: retail draws Gen 5 species by reading the player's Black/White ROM. It is
**not** the method the section below builds, though — pointing this engine's
porter at a Black image is measured, further down, and the archive it finds is a
different shape rather than a longer one. That method also costs a fifth
commercial cartridge as a runtime dependency, which is precisely the kind of
thing this page does not decide. Sourcing art instead means an asset directory
authored to the layout above. Both are content and licence decisions rather than
code ones. **Neither is decided here** — what an artifact may carry is 15.6's
question and this page does not pre-empt it. What is decided is the behaviour
until then: the client refuses, loudly, at the one place that knows.

## Art out of a second cartridge, measured 2026-08-18

The method the section above calls known is now built, for Gen 4 sources. The
engine port's `modport.py` reads a second image's sprite archive and writes the
six members a species draws from into a content package; the overlay serves that
package in front of the player's own image, with no rebuild and no cook.
`mmo/mods/imports` is such a package, and it tracks a recipe rather than bytes:

```console
$ make -C mmo import IMPORT_ROM=~/pokeheartgold.us.nds
$ PC_MODS_DIR=$PWD/mmo/mods PC_MODS=imports mmo/build/fused/pokeplatinum
```

What was measured, over the fused build and the game's own NARC readers
(`tests/import_test.sh`):

* A species' six members are four character sheets — front and back for each
  gender — and two palettes, normal and shiny, at `<species>*6 .. +5`. That
  arithmetic is the client's own (`sprite --species N`, no engine present) and
  the porter's destination table agrees with it for all three lines.
* The ported member arrives at that index and `NARC_ReadWholeMember` answers the
  package's bytes. The archive stays **2964** members: a sprite import is a
  replacement, where the hub's map is an append.
* The NCGR header the sprite loader reads — magic, section, tile dimensions —
  is **byte-identical** to the cartridge member it covers, and 6,384 of 6,448
  bytes underneath it are not. Same-shaped resource, different picture.
* The player's Platinum image does not move, and `build/pc` is not written.

**This does not extend the species bound.** Every destination is a species this
engine already draws: `--as` takes a name out of the destination game's own
table, so `--as sprigatito` is `unknown species` and 496 has no name to ask for.
Black refuses the porter outright, and what is behind that refusal is the next
section.
Text banks and maps refuse for a different reason, written up in
[MAPFORMATS.md](MAPFORMATS.md): no oracle for the formats, so no conversion.

## Why a Gen 5 cartridge refuses, measured 2026-08-18

The porter's answer for Black is a member count — `IRBO (black): Gen-5 pokegra
(a/0/0/4 has 14285 members, not the Gen-4 2964)` — and a count reads like a
bound somebody could widen. It is not one. Read through the porter's own NARC
reader, against `pokeblack.nds` (IRBO) and the built Platinum image (CPUE):

| | Platinum `pl_pokegra.narc` | Black `a/0/0/4` |
|---|---|---|
| members | 2964 = 494 x 6 | 14285 = 20 x 714 + 5 |
| a species occupies | **6** members | **20** members |
| member 0 | `RGCN`, 6,448 bytes, stored bare | LZ11-compressed (`11 30 12 00`), 443 bytes on disk |
| member 4 | `RLCN`, the normal palette | `RECN` — a cell resource |
| member 6 | the next species' first sheet | `RCMN` — still inside the first species |
| kinds present | `RGCN` (1,812), `RLCN` (988), 164 empty | adds `RECN`, `RCMN`, `RAMN` at 1,426 each, and 4,697 LZ11 blobs |

So three separate things are in the way, and the count is only the first:

* **The stride is 20, not 6.** `species * 6 + face`, which is the arithmetic
  `BuildPokemonSpriteTemplate` writes out longhand and this client mirrors, does
  not address a Gen 5 species at all. 14285 is not even a multiple of six.
* **The character sheets are compressed.** Every sheet is behind an LZ11 header;
  the engine's sprite loader is handed a bare `RGCN`. Decompressing member 0 by
  hand gives a 4,656-byte `RGCN` whose version word is `fffe0101`, where every
  Gen 4 member reads `fffe0001` — a different revision of the resource, not the
  same one at a different size.
* **Most of a block is resources this path cannot consume.** The 20 members are
  two nine-member halves, one per gender, and then the two palettes. Each half
  is two sheets, two slots that are usually empty, an `NCER` cell bank, a
  compressed `NANR`, an `NMCR`, an `NMAR`, and a 64-byte record this measurement
  does not name. So six of the twenty are what a Gen 4 block is made of and
  eight are cell and animation resources: Gen 5 sprites are assembled and
  animated out of cells, where a Gen 4 battle sprite is one sheet and a palette.
  Nothing on the Gen 4 sprite path reads any of them, and no decompiled Gen 4
  source says how they are meant to be read.

The first two have oracles — the stride is arithmetic, and the extended LZ
format is one the engine port already decodes: `MI_UncompressLZ8`
(`pc/src/pc_mi.c`) reads the header's low nibble as the extended-format flag and
has a self-test behind `PC_MI_SELFTEST`. **The third does not**, in
exactly the sense [MAPFORMATS.md](MAPFORMATS.md) found for terrain behaviours
and script opcodes: no Gen 4 decompilation names a consumer for these, so
anything written here would be a guess wearing a converter's clothes. That is
why the refusal stands rather than being widened, and it is a shape rather than
a bound.

`tests/import_test.sh` re-derives the count, the stride and the two member kinds
from the cartridge on every run, so a claim here that stops being true fails.
It SKIPs whole without a Gen 5 image (`PLATREVAMP_GEN5_ROM`).

**Whose bytes those are is not decided here either.** The payload is made on the
machine that has the cartridge, from that cartridge, and is not committed —
`.gitignore` names the two paths. That is a working arrangement, not an answer to
what a shipped artifact may carry, which is still 15.6's.

## Deliberately not here yet

* **The icon archive's own indexing.** `PokeIconSpriteIndex` has its own bases
  (`ICON_UNOWN_B` and friends, out of `pl_poke_icon.naix`) and this client does
  not reproduce them; it only bounds the species and the form, which is the same
  bound both paths need. The fused dump prints the engine's icon answers beside
  the sprite ones, so the day a screen needs them the measurement exists.
* **Item icons.** `Item_Load` clamps an item past `NUM_ITEMS` to `ITEM_NONE`,
  silently, and `Item_LoadName` does not clamp at all — both read in
  `src/item.c`, **neither observed in the running port yet**. Items are Phase 8's
  and the measurement belongs with them.
* **Trainer, overworld and UI graphics.** Nothing has asked for a bound on them.
