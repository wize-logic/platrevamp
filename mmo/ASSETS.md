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

That path rebuilds the 128 MiB image. Content this repository owns does
not take it. A species, a person, a building or a map authored here is a
directory under [`mods/`](mods/README.md) — `mod.toml` plus `content/`
plus `records/`, laid out as `$ENGINE_DIR/pc/mods/README.md` specifies —
and the engine cook writes NARC members the overlay serves in front of
the player's existing image. `ninja -C build/rom` is not on that path.

The build turns those into NARCs, and the ROM's own member counts are the
ceiling the cartridge is bounded by. A runtime overlay can grow `pl_pokegra`
past that ceiling; `src/sprite.c` lifts its refuse only as far as the live
count. The meson path below is how the ROM is rebuilt. It is not how content
this repository owns ships.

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

* **The battle-sprite path did not bound the species at all, and now does.**
  `BuildPokemonSpriteTemplate` was arithmetic with no ceiling in it: species 496
  asked for member 2979 of an archive with 2964, and 1000 asked for 6003. The
  NARC read that follows is guarded by `GF_ASSERT(fileCount > memberIndex)`
  alone — an assertion this port discarded until
  `platrevamp_engine_assert_failed()` began reporting it — and the code continued
  into the read afterwards either way. That was unreachable while both halves
  stopped at the same species; the server's table reached Black's 649 on
  2026-08-30, so a patch on `src/pokemon.c` asks `platrevamp_sprite_undrawable`
  first and clamps to `SPECIES_NONE`, which is what the icon path below has
  always done. `tests/sprite_oracle_test.sh` measures the clamp now instead of
  the overrun.
* **The icon path bounds it and says nothing.** `PokeIconSpriteIndex` maps
  anything past `NATIONAL_DEX_COUNT` to `SPECIES_NONE`, which is icon member 7
  with palette 0 — the same placeholder every out-of-range species above
  resolves to. A Gen 5 party member would draw as a "?" and nothing anywhere
  would record that it had.

Neither is usable when the id came off a wire rather than out of a save. The
client refuses instead, with a reason naming which sources were checked, and
`tests/sprite_oracle_test.sh` re-measures both behaviours so a claim about them
is never older than the last `make test`.

**An overlay grows the bound, and only that far.** `mmo_sprite_set_pokegra_members`
is how the fused plugin tells the index what `pc_modfs_narc_file_count` measured
on `poketool/pokegra/pl_pokegra.narc`. On the cartridge that count is **2964**.
`mods/sprigatito` grows it to **2982**: species **496** is members 2976..2981
(the default arm, `species*6`), and 2964..2975 are empty hole-fill because 494
and 495 live in `pl_otherpoke`. `PC_LAB_SPRITE=496` answers through that overlay
(`failed=0`). `platrevamp-client sprite --species 496` still refuses until it is
told the grown count; `--pokegra-members 2970` (hole only) still refuses 496;
`--pokegra-members 2982` locates front-male 496 at character 2979 / palette 2980.
A species past that count still traps. The icon clamp at the engine's
`src/pokemon_icon.c:87` is unchanged — a leftover silent `?`, not a picture this
client invents.

**Alternate forms are the same problem one level in.** `Pokemon_SanitizeFormId`
clamps a form past its species' count to 0 — but it only knows the thirteen
species it lists, and the default arm has no form term at all, so a form 5
Bulbasaur passes straight through and draws form 0's picture. For a form the
*server* chose, that is drawing the wrong Pokemon silently, so a form the
archives do not distinguish is refused here as well.

## What retail does, and what that is worth to us

The decompiled 31914 client is the specification for what a client sends. It is
**not** a source of post-Gen-4 art, and measuring it is what settles that. Read
again in full on 2026-08-18, against the decompiled tree and the extracted
install; what follows replaces a two-bullet reading with the shape of the whole
pipeline, because most of what is useful to us is in the seams rather than in
the art.

**Every picture it draws comes out of a cartridge or out of a zip, and it is a
different cartridge per subject.** Five ROM slots, five ids, and the ids are the
region ids already on our wire:

| id | region | ROM | reader | what retail takes from it |
|---|---|---|---|---|
| 0 | Kanto | Fire Red | `f/Ve0.java` | maps, sprites, text, music — by resolved offset |
| 1 | Hoenn | Emerald | `f/Ve0.java` | the same, second offset table |
| 2 | Unova | Black/White | `f/ZH.java` | **every Pokemon picture in the game**, plus battle graphics, fonts, items, moves |
| 3 | Sinnoh | Platinum | `f/CoM2.java` | maps, buildings, overworld models, items, trainers, text, fonts, music |
| 4 | Johto | HeartGold/SoulSilver | `f/kl.java` | Johto, and overworld sprites lent to regions 0 and 1 |
| 10 | its own | **none** | `f/Fk1.java` | `.pm3d` maps, and the zip below |

**Black or White is the one that is not optional.** `f/l21.java`'s loader returns
early with its "no usable ROMs" flag set the moment the Black/White slot is
empty, before it builds a single lookup table; every other slot missing only
removes that slot's region from the list. That is not a preference — the species
archive that answers *for all five regions* is Black/White's `/a/0/0/4`.

**Platinum is a region, not a species source.** Thirty-two named paths in the
whole tree are Platinum's, and they are maps, `build_model`, `mmodel`,
`zone_event`, `map_matrix`, `land_data`, `pl_item_data`, `trdata`, `pl_msg`,
`pl_font`, `pl_sound_data.sdat` and the town map. **`pl_pokegra.narc`,
`pl_otherpoke.narc` and `pl_poke_icon.narc` are never opened by that client.**
So the one cartridge this project already builds is, in retail's hands, the
cartridge it asks the *fewest* pictures of.

**The reader is more capable than ours at exactly the place ours stops.**
`f/Mq1.java`'s member read decompresses a member whose first byte is `0x10` or
`0x11` before handing it on. Compression is not a wall in a client written this
way — which matters below, where this page counts LZ11 sheets among Gen 5's
three obstacles.

**Its GBA offsets are resolvers, not addresses.** `data/offsets/` was read here
as "nine tables of ROM addresses". It is not. `f/A41.java` registers two parent
tables and **eleven** builds under them, against `f/ZD0.java`'s numbered slots
(151 named constants, running to id 155), and a slot holds one of three things:
a literal address, a pointer to dereference, or a **byte-signature scan with
`XX` wildcards** — `f/hW.java`, with patterns like `CE204000844203D9004803E0`
registered in `f/A41.java` — whose match is memoised after the first hit. On top
of those, `f/DK.java` is 993 lines of literal per-build overrides, **867** of
them: 77 slots for each of the five Fire Red builds and 81 for each of the five
Emerald ones.

The nine `.dat` files are the residue, and their format is trivial: 4-byte game
code, 1 version byte, a count, then that many `(int,int)` pairs. Within a family
the **key sets are near-identical and the values are not** — 3,600 keys common
to all five Fire Red files out of a union of 3,608, and 6,160 of 6,161 for
Emerald — and the two USA v1.0 builds have no file at all. They are **rebase maps
from one reference build to one localisation**, not per-build address lists. One
authored table, eleven builds.

**Music is two emulators, shipped as native libraries.** `Sseqj` takes each DS
ROM's whole SDAT and plays sequences out of it; `Agbplayj` does the same for the
GBA ROMs. Volume, pan, per-track mute and pitch shift are per player, and the
mixer's buffer array is sized for eleven ROM ids — room to id 10.

**It bakes what it reads.** `cache/region-models-<id>.bin` is a converted copy of
one ROM's building models in retail's own mesh format — 52 MB, 38 MB and 53 MB
for ids 2, 3 and 4 on the install measured. `f/iV1.java` writes it ten models at
a time from a boot-loop poll, length-prefixing each record into a memory-mapped
file, and two settings (`client.cache.model_cache.enable`, `.regenerate`) control
it. A handful of HeartGold model indices are flagged by hand inside that loop, so
the conversion is not purely mechanical.

**It lends one cartridge's sprites to another cartridge's region.**
`f/kl.java`'s `gB(region, spriteId, frame)` answers a *foreign* region's
overworld sprite id with a HeartGold sprite, through **229 hand-written
id-to-id mappings** — 125 for Kanto and 104 for Hoenn, the only two regions its
table has — and one of three fixed frame-order tables chosen by how many frames
the HeartGold sprite has. It is behind one
setting, `client.graphics.nds.hgss_sprites_enabled_in_gba`, and region 10 is
excluded by name. So Kanto and Hoenn can be walked with DS-era characters on
GBA maps. That is the clearest statement in that program of what a
multi-cartridge client is *for*, and the mechanism — a per-region translation
table plus a frame remap — is small enough to copy.

**The art it does ship is its own, and it is people, not Pokemon.**
`data/sprites/addons.pak` is 11.8 MB holding **34,128 PNGs in exactly two
sizes** — 26,008 at 57x56 and 8,120 at 80x80 — behind a `07 "POKEMMO"` magic and
a `<uint32 length><PNG>` record chain grouped by one-byte counts. It is the
character-customisation wardrobe, read into a `[3][5][52]` array. That same
magic covers `data/data.pak` (gzip, version 135, sixteen typed sections) and
`data/sprites/game.pak` (twelve length-prefixed PNGs), while `models.pak` and
`particles.pak` are plain zips, `overlays.pak` is a single PNG and `sp.pak` is
something else again: **five container formats behind one extension.**

So the hybrid does not help us with Pokemon art, and the reason is not that
retail has less: it is that **retail ships no Pokemon art at all.** What it draws
is the player's cartridge, looked up live, so there is nothing in that program to
take. From retail we take protocol, logic and — below — pipeline shape.
`artifacts/` stays gitignored and none of those PNGs enter this tree.

## How retail ships the art no cartridge has

This is the half of the question the page had not asked, and it is the half with
something in it for us. Retail *does* draw things no cartridge has: alternate
forms, its own items, its own region. None of it arrives as engine data.

**Their own content ships through their own public mod format.**
`data/resources.zip` is a zip whose `info.xml` says `name="PokeMMO Base
Resources" author="PokeMMO"` — the same manifest schema as the `example_mod.zip`
shipped beside it — and `f/Kg0.java` loads it and the contents of `data/mods/`
through **the same method**, one boolean apart. There is no private pipeline: the
base content and a player's mod are the same kind of object.

**Two ideas do all the work, and neither needs the cartridge to grow:**

* **A reserved id range, backed by data as well as art.** The cartridge owns the
  low ids; PokeMMO owns the high ones. `sprites/battlesprites/<id>-front|back-n|s.gif`
  covers **ids 1000–1052** and nothing below (52 ids, 1023 absent); monster icons
  the same range (50 ids). And `data/data.pak`'s tenth section is **53 fixed
  24-byte records with exactly those ids**, 1052 down to 1000, each carrying two
  type bytes and six 16-bit fields that read as a stat line — id 1051 is
  90/150/85/160/110/85, total 680. So the range is not a sprite convention: it is
  a species space the client defines itself, with the numbers in one file and the
  pictures in another, and no cartridge involved in either.
  Item icons are `-1` for the empty slot, then sparsely across **1000–1903**, then
  in tidy decade blocks **30010–30016, 30020–30025, ... 30110–30115** — a
  structured id scheme, not a running counter. An id past the cartridge's end is
  not an error; it is the signal to look in the zip.
* **A region with no cartridge behind it.** Region **10** is `PokeMMO` in its own
  strings. Its maps are `data/maps/<id>.pm3d` in a format of their own (version
  2, memory-mapped, length-prefixed submaps); its overworld sprites, trainer
  sprites and music live in the zip under `.../10/`. Its map loader hardcodes the
  region byte. And the pm3d loader can still cite **models out of ROM 2, 3 or
  4** — their own geometry, the player's models.

**The mod contract itself is the interesting artifact.** A mod may carry
`sprites/{battlesprites,monstericons,itemicons,eggsprites,overworldsprites,`
`trainersprites,followsprites,overlays,glowoverlay,sprite_atlas}`, `sounds/`,
`cries/`, `maps/*.tmx`, `world_map_headers/`, `world_map_footers/`, `strings/`,
`themes/`, `theme_extensions/`, and five `table-*.txt` files for sprite scales,
timings and coordinate offsets. Two of those entries are worth naming:

* **`maps/<id>.tmx` is Tiled XML**, keyed by a map footer id. Authored maps are
  an editor's native output, not a built archive.
* **`world_map_headers/<bank>.<map>.bin` and `world_map_footers/<region>-<id>.bin`
  are the GBA structures shipped raw.** That is how PokeMMO adds maps to Kanto
  and Hoenn: not by converting a format, but by writing the target format
  directly and dropping it in a zip. Decoded from the shipped bytes: a header is
  **14 bytes** — the GBA map header with its four pointers replaced by ids, first
  field the footer id — and **all 38** shipped headers are bank 43 and every one
  names a footer that is also shipped. A footer is **`20 + 2*w*h + 8` bytes and
  all 40 fit that exactly**: width, height, **two live Fire Red ROM pointers**
  (`0x082d4a94` and `0x082d4e24`, the same two tilesets in every file), border
  2x2, then `w*h` block entries, then the four border entries. So an added GBA
  map is authored block data plus a *citation of two tilesets in the player's
  cartridge*. Nothing is converted, and that is the same call `MAPFORMATS.md`
  makes from the other side.
* **The map factory layers three overrides**, and the order is worth copying.
  `f/Tp1.java` takes the header from a table a package may have replaced, the
  footer from a second table a package may have replaced, and then asks whether a
  package registered a **`.tmx` for that footer id** — loading the Tiled map
  instead of the cartridge's blocks if so. The base resources ship headers and
  footers and no `.tmx`, so their added maps draw with cartridge tilesets; only a
  package that wants its own graphics pays for them. Our cook writes a header,
  a matrix entry and land data for an authored map (17.4) — the same three
  layers, decided at cook time instead of at load time.

**Collisions are warned, not refused.** A mod declares which directories it
overlays in `info.xml`; overlaying an undeclared one warns, overlaying `strings`
or `themes` wholesale is deprecated in favour of `theme_extensions`, and two mods
overlaying the same directory warn and both load. A `.lock` file beside a mod
deletes it. That is a much looser conflict model than ours, and it is a
deliberate trade for a content pipeline aimed at players.

**What is worth taking, and what is not.** The reserved id range and the
no-cartridge region are the two we already want — `mmo/mods` has the packages and
Phase 17 authors it and Phase 21 ships it. What retail has and we do not is the
property that a
package needs **no cook and no id allocation**: a file named `1042-front-n.gif`
is the whole registration. Ours allocates through `.cooked/ids.toml` because our
overlay serves NARC members to an engine that addresses by index, and that is the
right trade for an engine we did not write — but it means our packages are built
artifacts where theirs are dropped files, and any claim that our door is "the
same shape" should say so.

## What would have to happen to draw a Gen 5 species

Nothing in this repository can be rearranged into one. The engine's `res/` has no
art for it; `codegen/items` is two item JSON files rather than a
decompilation, so the server's trees hold none either — the same dead end
`DISPLAY.md` recorded for the eighteenth type, for the same reason.

What the correction above does change is that a *method* is now known rather than
absent: retail draws Gen 5 species by reading the player's Black/White ROM. It is
**not** the method the section below builds, though — pointing this engine's
porter at a Black image is measured, further down, and the archive it finds is a
different shape rather than a longer one. That method also costs a fifth
commercial cartridge as a runtime dependency, which is precisely the kind of
thing this page does not decide. Sourcing art instead means an asset directory
authored to the layout above. A commercial face does not go in a
`make package` folder: `PACKAGE.md` refuses cartridge art, including a
Gen-5 sprite, and keeps the import on the machine that filled it.
Authored art (a placeholder species, a hub, a body) may. Until an overlay
the player built actually serves the id, the client still refuses,
loudly, at the one place that knows.

**As of 2026-08-30 that refusal has traffic to refuse.** The server's species
table runs to 649 and its move table to 559: `mmo/tools/gen5_tables.py` reads
Black's own personal, move, learnset, evolution and name archives and commits
them under `codegen/gen5`, so the rules of a Gen 5 species are now in the game
even though its face is not. Nothing above changes -- the art is still a
cartridge import this engine's porter refuses on a measured layout difference,
and the refusal is still the honest answer -- but the gap is no longer
hypothetical, and `mmo/TABLES` carries it as 156 species and 92 moves the server
holds and the client does not. `/box`, which seats a monster in a named PC slot,
says so in its reply rather than leaving a player looking at a slot that came up
empty.

## Art out of a second cartridge, measured 2026-08-18

The porter and the overlay live in the pokeplatinum checkout at
`$HOME/decomp/pokeplatinum` (`pc/modport.py`,
`pc/modcook.py`, `pc/src/pc_modfs.c`). A second checkout on this machine
(`$HOME/pokeplatinum-port`) is a different fork and does not have
them. Print `$ENGINE_DIR` before measuring that tree. `tests/import_test.sh`
and `tests/overlay_test.sh` run against the first.

The method the section above calls known is now built, for Gen 4 sources. The
engine port's `modport.py` reads a second image's sprite archive and writes the
six members a species draws from into a content package; the overlay serves that
package in front of the player's own image, with no rebuild and no cook.
`mmo/mods/imports` is such a package, and it tracks a recipe rather than bytes:

```console
$ make -C mmo import IMPORT_ROM=~/pokeheartgold.us.nds
$ ./mmo/play.sh --mods imports
# or: PC_MODS_DIR=$PWD/mmo/mods PC_MODS=imports mmo/build/fused/pokeplatinum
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

## Music, measured 2026-08-21 — and refused

Retail plays every cartridge's music by shipping two software synthesisers, one
per console generation, and its own tracks as `.ogg`. We need neither: the
engine port already plays Platinum's sequence data natively, which is strictly
better. What we do not have is any way in for a *foreign* track, and the reason
is the container.

Read through the porter's own reader, on this machine:

| | Platinum `pl_sound_data.sdat` | HeartGold `gs_sound_data.sdat` |
|---|---|---|
| size | 7,947,008 | 8,660,096 |
| sequences (SSEQ) | 2,133 | 2,379 |
| banks (BANK) | 771 | 778 |
| wave archives (SWAR) | 771 | 778 |
| players / groups | 8 / 17 | 9 / 17 |

Both are the ordinary four-block SDAT — `SYMB`, `INFO`, `FAT `, `FILE` — and
`SYMB` means every record is named, so the graph is readable rather than opaque.
That is also what makes the refusal precise rather than a shrug: **every
reference inside an SDAT is an index into its own tables.** A sequence names the
bank it plays through; a bank names up to four wave archives. Platinum's bank 400
and HeartGold's bank 400 are different instruments.

So there are exactly two ways a foreign track could arrive, and neither is a
port:

* **One sequence.** It needs its bank and that bank's wave archives carried in
  beside ours and every reference renumbered — which is writing an SDAT, not
  copying a member. Nothing here and nothing in the engine port is an SDAT
  writer, so `music` is refused by name in `port.recipe`, the way `map` and
  `text` are.
* **The whole container.** A package *can* replace a whole Nitro file, so
  swapping the SDAT is mechanically available today. It is not a track import:
  the game asks for sequences by id and HeartGold numbers them its own way, so
  every sound in Sinnoh becomes whatever Johto had at that number. That is
  §83's problem again, arriving through the speakers.

An aside from the same read: Platinum's `data/sound/sound_data.sdat` is
byte-identical to HeartGold's `pbr/sound_data.sdat`. Both ship the same Battle
Revolution bank.

Phase 16.6 owns sound as presentation. This is only the question of where a
foreign one could come from, and the answer for now is nowhere.

### The writer exists now, and the wall moved — measured 2026-08-21

"Nothing here and nothing in the engine port is an SDAT writer" was the whole
of the first bullet, and it named a MISSING TOOL rather than a missing oracle —
which is what always made this refusal different in kind from the script and
Gen 5 ones beside it. `tools/portmusic.py` is that writer.

It reads the destination SDAT whole, appends the transitive closure of one
**named** sequence — the SSEQ, its bank, that bank's wave archives — renumbers
the appended records' references, and writes the container back. **Nothing
already in the destination moves**: every existing sequence, bank and wave
archive keeps its number, so no sound in Sinnoh changes. That is precisely the
distinction the second bullet drew, and it is now on the right side of it.

Two things it is held to:

* **Round trip.** Rebuilding Platinum's own SDAT with nothing added returns all
  2,133 sequence records, 771 banks, 771 wave archives, every name and all
  2,009 files byte-identical. (Deriving a record's length from the gap to the
  next offset was tried first and is wrong for the LAST record of every kind,
  where the span comes back thousands of bytes long; the sizes are named
  instead, and GROUP is read from its own count.)
* **The track carries its own instruments, and only the ones it plays.** This
  took three attempts and the first two are worth keeping because they are two
  different wrong answers. Carrying the source's whole `WAVE_ARC_BASIC` beside
  the destination's is 431 KB and played SILENCE — no player heap takes it.
  Reusing the destination's by NAME plays, and is a substitution: a bank's note
  def is an *index* into that archive, and the two BASICs are byte-identical at
  **4 of 158 indices**, so 76 of the 77 note defs Goldenrod's theme can reach
  were sounding whatever Sinnoh keeps at that number. It was loud and it was not
  the track.

  What it does instead is a closure with an identity test in it. Walk the
  sequence for the instruments it selects and the notes it plays on each — a
  drum kit is one wave per note and a track that hits two of its twelve needs
  two. A wave that is **byte-identical** to one in an archive the destination
  also names is not carried: it is already resident and it is the same bytes, so
  pointing at it is exact rather than approximate. Everything else is carried
  into one archive of the track's own and the note defs are renumbered onto it.

  Measured on the two Goldenrod tracks:

  | | instruments | note defs | waves | already here | carried |
  |---|---|---|---|---|---|
  | `SEQ_GS_C_KOGANE` | 9 of 105 | 21 | 20 | 2 | 18, 48,468 B |
  | `SEQ_GS_POKESEN` | 6 of 121 | 23 | 21 | 3 | 18, 49,696 B |

  Against 431 KB for the whole archive, and against this game's own largest BGM
  bank at 34,312 B of non-BASIC waves. **The size is a real bound, not a
  preference:** the sound heap refused 133,584 B and 89,800 B and took 70,972 B,
  so a closure that is merely correct is not enough — it has to be narrow.

  And the fidelity is checkable rather than asserted. For every note the two
  sequences play — 116 and 87 of them — the wave the ported bank resolves to is
  **byte-identical to the wave the source game's own bank names**. Under the
  substitution that was true of exactly one note in each.

  The narrowing has a guard. The walk follows every track and every branch with
  its own program and transpose, and reports whether every track ENDED rather
  than stopping on a byte it does not know the length of; on a walk that did not
  finish the porter widens back to every note def of every selected instrument
  and says so, because narrowing on a partial answer is how a track loses a note
  to silence.

**What still refuses, and it is no longer the container.** The ported track is
silent in game. `Sound_GetPlayerForSequence` gets NULL from
`NNS_SndArcGetSeqParam(2133)` and returns 0xFF, which is neither `PLAYER_BGM`
nor `PLAYER_FIELD`, so `Sound_PlayBGM` asserts. The reason is that the sound
archive never reaches the mod filesystem: `sound_system.c` opens it by name
through `NNS_SndArcInit("data/sound/pl_sound_data.sdat", ...)`, and **replacing
that file with one whose magic is `XXXX` still plays normal audio** — the
strongest possible evidence that nothing the package supplies is being read
there. `modfs` registers the file (`1 files`); the sound path does not ask it.

That step is taken. `NNS_SndArcInit` reached the archive with
`FS_ConvertPathToFileID` + `FS_OpenFileFast`, and the fast path takes a file
*id*, so a replaced file is invisible to it; `FS_OpenFile` is the one that asks
`pc_modfs`. A mod patch swaps the two opens (`patches/subprojects/
NitroSystem-071126.1/libraries/snd/src/sndarc.c.patch`), and with no
replacement present `FS_OpenFile` is that same pair of calls, so a stock boot
is unchanged.

**Both Goldenrod tracks play, through the port's own audio lab:**

    seq=2133 SEQ_GS_C_KOGANE_PORTED  peak 12746  voices_left=0  failures 0
    seq=2134 SEQ_GS_POKESEN_PORTED   peak 22684  voices_left=0  failures 0

against **silence** before the `sndarc.c` patch, and against "did not start"
while the closure was too big for the sound heap.

One thing still warns, and it is the engine's own assumption rather than the
port's. `Sound_LoadSoundDataForFieldBGM` ends with

```c
u16 newBankID = Sound_GetBankIDFromSequenceID(*newFieldBGM);
if (newBankID != BANK_BGM_FIELD_sbnk && newBankID != BANK_BGM_DUNGEON_sbnk) {
    SoundSystem_LoadSequenceEx(seqID, NNS_SND_ARC_LOAD_WAVE);
    GF_ASSERT(FALSE);
}
```

— field music is assumed to come from one of exactly **two** banks, and a
ported one is neither. Note that it loads the wave data first and asserts
after, which is why the track sounds at all; under `PLATREVAMP_ASSERT=warn` it
warns and plays on, and on an asserting build it would stop.

### Field music may come from any bank now — 2026-08-22

That check is widened, and it was the decision the note above said it would be:
**a field track may live in a bank of its own.** `patches/src/sound.c.patch`
takes both places the two-bank rule is written down.

Reading the branch closely is what made it a small change rather than a risky
one. The bank was already loaded, four lines earlier and for the field BGM
whatever its number is; the two-bank test only chose whose WAVES to load — the
field BGM's, or the sequence about to start — and those are the same archives
whenever the field BGM *is* that sequence, which is every ordinary arrival on a
map. So the else branch was right in both cases and the assert was the rule
rather than a diagnosis. The patch loads the field BGM's waves unconditionally,
and adds the load the retail branch could not need: a **different** sequence
started over a ported bank — surf music, a jingle — has to bring its own waves,
because Sinnoh's two banks share theirs and a carried bank holds only its own
instruments.

`Sound_Impl_ResumeAndSwitchFieldBGM` had the same shape with a worse
consequence: its two-bank branch loaded waves **and the bank**, and its
third-bank branch loaded only waves, so a ported track came back from a battle
or a menu playing through whatever bank was resident. It now loads the bank in
both cases.

Measured through the port's own audio lab, which starts a sequence and reports
what came out of the mixer:

    seq=2133 (ported)         peak 22381  voices_left=0  failures 0
    seq=1001 SILENCE_FIELD    peak 34     voices_left=0  failures 0

and the engine assertion the map load used to raise is gone from the log.

**What this does not fix**, because it is retail's design and not a bug:
`Sound_Impl_PlayFieldBGM` starts a sequence through `bank(*newFieldBGM)`
explicitly, which is how Sinnoh plays surf music over a town's bank. On a ported
map that override names the carried bank, so a Sinnoh sequence started while
standing there is played by a bank that holds one track's instruments and has
had the other hundred cleared — it comes out thin or silent rather than wrong,
which is the better of the two failures but still a failure. Fixing it properly
means the heap holding two banks at once, which is a bigger change than a ported
city justifies today.

*(Since 2026-08-25 that override is gone: `patches/src/sound_playback.c.patch`
starts every field sequence through its own bank and loads it first, which on a
stock map names the very bank retail would have picked and everywhere else names
the right one. The two-bank branches in `sound.c` load the bank with the waves
now for the same reason. The soundtrack section below is why.)*

## The soundtrack switch — measured and built 2026-08-25

The `soundtrack` launcher key plays Sinnoh against Heart Gold's or Black and
White's whole sound: their tracks where the map names one, and their
INSTRUMENTS under everything Platinum still renders. The first measurement
pass concluded a font swap had no oracle — Platinum's banks carry 33 key
splits where HeartGold's carry 39, the two BASIC archives agree at 4 of 158
indices, Black keeps one self-contained bank per track — and that conclusion
was WRONG, overturned by looking at the layout instead of the bytes; the
next section is the font. What stands from the first pass: a *wholesale*
bank-number swap is still the substitution the Goldenrod port measured, and
the track side of the switch works the same either way.

The track side is a composed archive: `tools/soundtrack.py` reads `mmo/SOUNDTRACKS`
(one row per Platinum track, one cell per game), appends each foreign track's
closure — its sequence, its bank narrowed to what the walk says it plays, one
wave archive of its own, byte-identical per note — and rewrites the PLATINUM
SEQUENCE RECORD IN PLACE: file and bank become the appended track's, volume
becomes the foreign track's, player and priorities stay Platinum's. No record
moves, no id changes, and the engine keeps asking for its own sequence ids.
Fanfares, jingles, sound effects and cries are deliberately unmapped: they play
out of resident banks rather than per track, and system sounds staying constant
is what keeps the switch reading as a soundtrack. The composed file lands in a
content package (`mods/soundtrack_hg`, `mods/soundtrack_bw`) whose one claim
replaces `data/sound/pl_sound_data.sdat` through the `sndarc.c` patch that
already routes the archive open through `pc_modfs`.

Three walls fell on the way, each on a measurement:

* **The sound heap.** Retail's `SOUND_SYSTEM_HEAP_SIZE` (0xBBC00) left ~72 KB
  of closure room, and Black's re-recorded samples are big — its wild battle
  theme is 190,316 bytes, its biggest mapped closure 232,468. The fused build
  raises the heap by 256 KB (`patches/include/sound_system.h.patch`); the
  compose caps a track at 240,000 bytes and says so when one stays Platinum.
* **The player's sequence buffer.** A player with a heap of its own copies each
  sequence into it before starting, and Platinum sized `PLAYER_FIELD`'s at
  15,500 bytes for its own longest track. Black's Driftveil arrangement is
  17,420 bytes of SSEQ and DID NOT START, by the audio lab's own line. The
  archive owns the PLAYER records, so the compose grows the buffer to its own
  longest carried sequence (15,500 → 24,772 for Black) and prints the change.
* **The field start's bank override** — the note above; the playback patch
  closes it.

Composed on this machine from the retail client's own images: 147 of 147 rows
for Heart Gold (96 closures, 6.4 MB carried, 15.1 MB archive), 142 of 142 for
Black (85 closures, 13.3 MB, 22.0 MB). `tests/soundtrack_test.sh` plays every
replaced sequence through the port's audio lab under the package's claim — 289
tracks started, mixed, released, none silent — with the title pin riding in
every batch: a track the map does not name has to hash exactly what the stock
archive hashes, which is what proves the compose moved nothing else. Gen 5
sequence data walks the Gen 4 opcode table clean (0 partial walks across all
2,076 Black sequences), which is why the same sequencer plays all three games.

HeartGold's chiptune renditions (`SEQ_GS_P_*`, the GB Sounds set, 141 tracks
over `BANK_GAMEBOY`) would make a fourth option through the same rows the day
somebody wants one.

## The font crosses too — measured and built 2026-08-25, second pass

"No mechanical instrument mapping with an oracle behind it" did not survive
its own follow-up. The byte-level comparison that damned the idea was asking
the wrong question; asking about LAYOUT instead gave three measurements that
carry the whole feature:

* **Each game has ONE master program list.** Platinum's six music banks
  agree wherever two of them define the same program (83 of 85 defined);
  HeartGold's 38 agree the same way outside its per-family extras at
  programs 60..66. A bank is a trim of its game's master list, not its own
  world.
* **Gen 5 did NOT keep the ancestral numbering, and believing it did was
  this feature's one ear-caught defect.** The seventeen byte-identical
  programs at offset zero were the carried-over Gen 4 trims (Black's
  Cynthia theme is Platinum's battle bank cut down); Black's OWN banks
  number their instruments per song, so the identity-plus-majority mapping
  put acoustically unrelated donors under 46 of 66 programs — two of them
  drum kits under melodies — and the owner heard it at once. The mapping
  is byte anchors plus a full-catalog recording-correlation search now, a
  kit never answers for a melody, and 21 programs keep Platinum outright
  rather than guess. The same premise was pulled from the cross-pair
  refont: carried Black tracks keep their own voices under a pinned font
  until an acoustic chain earns the swap.
* **HeartGold rearranged but did not scramble** -- and the alignment that
  fact suggested was still not evidence. Block offsets and articulation
  equality filled 26 of its rows on structure rather than sound, and the
  owner heard those too: audited afterwards, 16 donors were acoustically
  unrelated and six were kits under melodies. Position never decides a row
  now, in either column.

**One matcher, one rule, both games** (`match_by_evidence`): byte anchors
first, then a full-catalog recording-correlation search over every
(program, variant) candidate the donor game defines, a kit never answering
for a melody, and a row that clears neither KEEPING PLATINUM out loud. A
cell pins the exact donor variant it measured, `program@bank`, because a
canonical vote is a position argument wearing a different hat.

**The voice is the donor's; the performance stays Platinum's.** Every
defect the owner heard through three rounds was an ENVELOPE, not a
timbre: brass swelling into a plucked lead, a note holding where Sinnoh's
decayed away (+84 dB on one Black row, sustain 1 against 110), a note
dying where Sinnoh's held (sustain 1 against 122). The sequences were
written for Platinum's envelopes -- note lengths, phrasing and balance
all assume them -- so a donor now lends only what it IS, its sample and
the root note that sample is cut at, and the instrument it replaces keeps
how a note BEHAVES: attack, decay, sustain, release and pan, region by
region. What remains after that is the donor sample's own level, and a
cell's optional `/percent` scales the sustain to seat it, attenuate-only
and floored at 1 because level 0 in this format is not quiet, it is
silence (rounding to it deleted instruments once). Measured after: the
swapped voices sit at a median 0.2 dB from the stock instruments they
replace, inside a 7 dB spread, against 84 dB before.

The same split governs a carried track re-voiced under a pinned font: the
sequence's own game wrote its envelopes, so those stay and only the voice
crosses.

**Correlation alone was still not enough, and the Pokemon Center is where
it showed.** `rec_corr` slides up to 100 ms to find alignment, so a
plucked lead and a slow brass swell score well on the sustain they share
while the attack that tells them apart slides out of the window: the owner
heard trumpets answering for a soft lead. Two bounds fix it, both needed
and both measured on the rows that failed -- attack within about 3x, and
brightness (energy above 2 kHz) within 1.8x. They are filters INSIDE the
search rather than a check on its answer, so a donor that fails them is
never a candidate and a better one can still win, and they apply to the
primary voice as well as per wave pair: a split instrument was winning on
a secondary region while the voice a melody sits in was a different kind
of sound entirely. Measured after: Heart Gold 22 bytes / 14 recording / 34
keep, Black 19 / 15 / 36, with zero rows violating either bound. The
keeps roughly doubled, which is the honest shape of it -- half of each
donor font has no counterpart for what Sinnoh plays, and saying so sounds
better than reaching.

`tools/soundfont.py survey` computes the mapping and writes `mmo/SOUNDFONTS`
— one row per master program, both games' cells, the evidence tier in the
comment — plus a pt/donor WAV pair per uncertain row, so the weak tiers get
ears without booting anything. The table is generated once and then curated;
regenerating takes `--force`. PSG programs (squares and noise) are synth
settings on identical hardware and always stay Platinum's.

`tools/soundfont.py compose` rewrites banks 700..705 of the archive: a
mapped program becomes the donor's instrument whole — kind, regions,
boundaries, ADSR, waves — and a drum kit that does not cover the notes the
music actually plays stays Platinum, said out loud. The shared wave archive
is NEVER rebuilt, only APPENDED to: every SE bank in the game indexes it
too, and the first version reordered it and turned every sound effect into
some other wave — caught by the test's SE pin, which now rides every lab
batch as the proof the compose reached nothing it should not. The archive
grows from 458,564 bytes to 642,928 (HeartGold) or 1,397,548 (Black's PCM16
samples), which is what the sound heap's 0xF0000 slice is for.

The player has the same door since 2026-08-25: the launcher carries the
whole apply pipeline in C (`launcher/soundcompose.c`, the two tables
compiled in as `src/soundtables.gen.h`), finds the other cartridges beside
the player's Platinum one by header code, and composes the chosen pair at
Play in about a second, cached under the tables' hash. The research half —
the matching, the survey, the previews — stays in the python tools, and
`tests/soundtrack_test.sh` composes one cross pair both ways and requires
every musical sequence to render to the same mixer hash, which is the gate
that caught a folded hash key losing walker branches, a kit-coverage rule
stricter than the shipped one, and a refont chain narrower than the one
that plays.

The font pass runs FIRST and the track pass composes on its output, on
purpose: a ported track's closure reuses waves already byte-identical in
the archive it lands in, and after the font pass those are the donor game's
— Heart Gold's track closures shrank from 6.4 MB to 3.7 MB the moment the
order flipped. `tests/soundtrack_test.sh` plays all 220 musical sequences
per package through the audio lab (started, mixed, released, nothing
silent), and a full new-game boot dumps byte-identical audio with no
package while diverging 0.2 s in — the title itself — with one.

Gen 4 sprite character data is not stored plainly, and the engine's own build
tool is where that is written down: `tools/nitrogfx/gfx.c`, `Decode` and
`Encode`. The data is XORed against a linear congruential generator —
`v = v * 1103515245 + 24691`, against the **low** 16 bits of the state — walked
in one of two directions:

* **mode 1**, back to front, seeded from the last `u16`.
* **mode 2**, front to back, seeded from the first.

Read species 1's front sheet out of each image and score it by how much of the
canvas is palette index 0 (noise sits at 1/16):

| image | decodes with | background after decoding |
|---|---|---|
| Platinum | mode 2 | **85.9%** |
| Diamond | mode 1 | **85.9%** |
| Black `a/0/0/4` | not scrambled at all | 90.8% |

**That is the whole of "Diamond extracts and does not draw."** Same `RGCN`
container, same `RAHC` section, same 4bpp depth, same 20×10 tiles, same 72-byte
palette — and the opposite direction, which Platinum's loader reads as noise.

So a fill from Diamond now re-encodes: decode with the source game's direction,
re-encode with this one's. `mmo/CARTRIDGES` carries a `sprite <code> <mode>` row
per game, `tools/rescramble.py` does the work, and the palettes are copied
untouched because they are not scrambled. Re-encoding mode 2 is exact rather
than a search: the first ciphertext word *is* the seed, so it XORs itself to
zero, which fixes plaintext[0] = 0 and leaves the seed free.

The oracle is the one the sprite kind already has — `PC_LAB_SPRITE` draws the
ported species — and the suite adds a cheaper one on every fill: each sheet that
lands must read as this game's direction and **not** as the direction it came
from. A sheet that still read as Diamond's would load and draw a blank, which is
the failure this replaces.

Diamond's status in `mmo/CARTRIDGES` moved from `extracts` to `read` on that
measurement. Nothing else did: the porter still warns, and that warning is still
a refusal for every image whose scramble this cannot account for.

### The mode belongs to the archive, not the cartridge — measured 2026-08-21

Two more Gen 4 images were handed to this repository, and measuring them moved
the claim above from "the two Gen 4 games do not agree" to something narrower:

| image | archive read | index 0 after decode | mode |
|---|---|---|---|
| Platinum | `pl_pokegra.narc` | 85.9% | **2** |
| Platinum | `pokegra.narc` | 85.9% | **1** |
| Diamond | `pokegra.narc` | 85.9% | 1 |
| Pearl | `pokegra.narc` | 85.9% | 1 |
| HeartGold | `a/0/0/4` | 87.3% | 2 |
| SoulSilver | `a/0/0/4` | 87.3% | 2 |

**Platinum carries both directions.** Beside its own `pl_pokegra.narc` it ships
a DP-format `pokegra.narc`, and that one is mode 1 — the engine chooses between
them on `preferDP` (`Pokemon_BuildSpriteTemplateDP`). So the direction is a
property of the archive a fill reads, not of the game code, and a `sprite` row
in `mmo/CARTRIDGES` is the mode of *the archive this porter reads for that
slot*: `pokegra` for the DP pair, `a/0/0/4` for the HGSS pair.

**And the twins carry no new art.** Pearl's `pokegra` is byte-identical to
Diamond's across all 2,964 members, and SoulSilver's `a/0/0/4`, `a/0/1/8` and
`a/0/5/8` are byte-identical to HeartGold's — 0 members differ in any of the
four comparisons. Between the families it is a real difference: only 808 of
2,964 members are shared. So reading Pearl and SoulSilver is worth doing because
a player owns one cartridge and not the other, which is the same reason retail
keeps a slot per build — it is **not** more content, and the rows say so.

A fill proves it rather than asserting it: a package filled from Pearl is
byte-identical to the same package filled from Diamond, all eighteen members,
and Diamond's is the one `PC_LAB_SPRITE` already draws.

## The kinds a recipe can ask for, measured 2026-08-21

`pokemon` was the only kind, and its header said it was the only kind there was
going to be. That was written when the alternatives on the table were maps and
text, which have no oracle and are correctly refused. It was wrong about the
middle of the range: HeartGold is Gen 4, and the archives it holds for items and
trainers are the same resource kinds this engine's own loaders read every frame.

Read through the porter's own NARC reader, Platinum against HeartGold:

| kind | destination | members | donor | members | identical at the same index |
|---|---|---|---|---|---|
| item icons | `itemtool/itemdata/item_icon.narc` | 711 | `a/0/1/8` | 797 | **701** |
| trainer fronts | `poketool/trgra/trfgra.narc` | 525 | `a/0/5/8` | 645 | 257 |
| overworld people | `data/mmodel/mmodel.narc` | 470 | `a/0/8/1` | 863 | 11 |
| buildings | `fielddata/build_model/build_model.narc` | 590 | `bm_field` + `bm_room` | 562 | 1 |

Two of those are now recipe kinds, each with its own oracle and its own table:

* **`item_icon`** — two members, a sheet and a palette. HeartGold's archive is
  Platinum's with 86 appended, so 701 of 711 members are already the same bytes;
  what is worth taking is the rest. `mmo/ITEM_ICONS` pairs the two name spaces.
  A destination whose palette other items share is refused, because that line
  would repaint them too.
* **`trainer`** — five consecutive members: sheet, palette, cell bank,
  animation bank, scan sheet. Both games index them at `class * 5`, Platinum has
  105 classes and HeartGold 129 (its archive is 645 members; the phone-contact
  constants that share the namespace index past it and are refused on the
  porter's own bound). `mmo/TRAINER_GFX` names the classes on each side.

**The oracle is not the same sentence for both, and that is a measurement.** A
species sheet is 6,448 bytes for everybody and an item icon 560, so for those
the ported member's NCGR header is byte-identical to the one it covers. A
trainer sheet is as big as the trainer — Platinum's Youngster is 3,248 bytes and
HeartGold's Falkner 9,648 — so what has to match is what the loader reads: the
magic, the `RAHC` section, the tile dimensions and the 4bpp depth. The two
length fields differ, and if they did not it would be the same picture.

**The other three are refused by name, each on a measurement.** Not
unrecognised: an unrecognised kind is indistinguishable from a gap, which is the
whole reason these are spelled out. `port.recipe` turns each down with the
reason and a pointer back here.

* **`mmodel`** — the two archives are the same *mixture* (Platinum 421 `BTX0`,
  24 `BMD0`, 4 LZ77 in 470; HeartGold 832 / 14 / 3 in 863) and share 108
  members' content while agreeing on only 11 indices, so a table is needed. What
  is missing is anything to build it from. An item's two members and a trainer's
  five are a function of a named id in a tree we can read; an overworld person's
  are not — Platinum reaches 470 members from its 278 `OBJ_EVENT_GFX` ids
  through a lookup that lives in undecompiled overlay 5. HeartGold names 917
  `SPRITE_*` ids, so the donor half is ready and the destination half is not.
  **The day that lookup is named, this becomes a kind.**
* **`build_model`** — Platinum keeps one 590-member archive where HeartGold has
  two (`bm_field` 340 + `bm_room` 222), and they share four members in total. The
  harder objection is that a building's textures are not in the archive at all:
  they come from the area texture set the map names, so a ported model draws
  untextured. `mods/bodies`' own untextured prop is what that looks like.
* **`cry`** — a cry is one record inside the SDAT, so it is the music refusal
  above. It is named separately because a player asking for a cry is not asking
  for a track and should not have to work out that they got the same answer.

`mmo/CARTRIDGES` records which cartridge serves which kind, so a line asking a
slot for one it does not serve stops before the image is opened.

### Followers are the part of `mmodel` that is a function of a named id

**2026-08-26, measured against IPGE and `pokeheartgold` at HEAD. `mmo/FOLLOWERS`
is the table, `tools/gen_followers.py` writes it, `tests/import_test.sh` gates
it both ways.**

The `mmodel` refusal above turns on the destination half: nothing we can read
says which of Platinum's 470 members answers for one of HeartGold's 863, because
Platinum reaches its own through a lookup in undecompiled overlay 5. A follower
does not need that answer. It is **appended**, with an `OBJ_EVENT_GFX` id of its
own, exactly as a ported person already is — so the question is only which
member draws which species, and HeartGold wrote that down as arithmetic:
`FollowMon_GetSpriteID` is `SPRITE_FOLLOWER_MON_BULBASAUR` plus
`sModelIndexLUT[species]`, plus the form or the female bit. **This does not
retire the `mmodel` kind**, which is still refused for the reason above; it
carves out the one part of that archive whose members a readable tree names.

**The arithmetic tiles its own range, which is the first oracle.** Over all 493
species the three tables emit **566** sprite ids covering **428..993** with no
gap and no id twice, and that set is exactly the set `constants/sprites.h` and
`constants/mmodel.h` agree on a member for. 481 species own one sprite, 12 own a
second for the female, and 11 own one per alternate form (Arceus owns 18).

**The oracle a carried person gets cannot fire here.** A person's member is
trusted because its TEX0 names its palette after the sprite; every follower
calls its palettes `tsure_poke0` and `tsure_poke1`, so the name says nothing
about which Pokemon it is. Two measurements replace it:

* **The shape is an identity.** A follower member is an NSBTX of exactly 8
  textures, all square, all one size, 4bpp, with exactly those two palettes.
  **572 of the archive's 863 pass** and every one is follower art: the 566 the
  tables reach plus members 201..206, the `SPRITE_FOLLOWER_MON` and `_2`..`_6`
  spare slots (three 32x32, three 64x64) no species maps to. A 573rd would mean
  the shape had stopped being specific, so the count is checked and not assumed.
* **The cartridge's own size flag agrees with the art.**
  `fielddata/tsurepoke/tp_param` (`a/1/4/1`) is 566 four-byte records, one per
  follower sprite, and byte 1 is what `FollowMon_GetSizeParamBySpecies` reads to
  keep a big Pokemon out of a small room. It is set for exactly the **31**
  sprites whose textures are 64x64 and clear for exactly the **535** that are
  32x32. 566 for 566, no disagreements.

Sizes: a 32x32 member is 4,544 bytes and a 64x64 one 16,832, so the whole set is
about 2.9 MB — an append, and nothing here is committed, like every other
cartridge byte.

**A follower is 8 frames where a Sinnoh person is 16, and that is the work the
table does not do.** Platinum's own overworld Pokemon (Monferno, Machop) are 16
textures on `BILLBOARD_FRAME_SEQ_GENERIC_WALK`; a follower is 8, four facings of
a two-frame cycle. That sequence is **data in the same archive** rather than
something to re-derive: HeartGold's members 280..296 are billboard gfx sequences
in the format `src/billboard_gfx_sequence.c` reads, member 280 is Platinum's own
`generic_walk.bin` step for step (which is what says the format crosses), and
member **294** is the follower's. `--verify` finds it by its shape rather than
by its index, and refuses if the archive does not hold exactly one.

Worth recording for later: member 293 ships a **non-zero `plttIdx` list**, so
per-step palette selection is used in shipped data. That is what makes the shiny
coat a palette index on a sequence rather than a second archive, whenever the
wire carries enough to ask for one.

**The refusals are reached on purpose.** `--break person|notbtx|sizeflag|
nosequence|stray` doctors the image in memory so each check above is seen to
fire, the same argument `tests/datacheck_test.sh` makes about its own tool.

**The fill is `tools/portfollow.py`, and it is not a recipe line.** A
`port.recipe` line is a PAIRING — this item's icon onto that item's — and a
follower fill is not one: there is no Sinnoh follower for a Johto one to land
on, all 566 cross at once because appended members must run without a gap, and
what a species gets is a graphics id that did not exist before. That is the same
shape as a map and a music track, and it gets the same answer: its own tool,
with `modport.sh` refusing the kind by name and pointing here. A filled package
is 568 mmodel members (566 art, two sequences) and about 3 MB of the player's
own cartridge, uncommitted like every other ported byte.

Followers land at graphics id **1024** and up rather than at `portmap.py`'s 276.
Ported and authored people grow upward from 276 a few at a time; a fill that
takes 566 ids in one go — 1,132 with the shiny band — would put the whole of
that growth room inside one package's block. 1024 is clear of it and below 4096,
where the engine starts giving an id a meaning of its own.

**The MEMBER base is allocated at fill time, and the graphics band is not.**
The two numbers pull in opposite directions and it is worth saying why. A
graphics id is this project's to hand out and nothing else competes for 1024,
so it is a constant. An mmodel MEMBER is not: `pc_modfs` claims one by absolute
index and refuses both a collision and a gap, and `hgss` already takes 470..658
for Johto and Kanto's ported people. A follower fill pinned at 470 overwrote
189 of them, silently enough that the game still booted and Johto's people drew
as Pokemon; a fill pinned at 659 would refuse to boot wherever `hgss` was not
loaded, because 470..658 would then be a hole. So the base is one past the
highest member any package loaded BESIDE this one claims, and the image's own
count when none of them claims anything -- `--after <pkg-dir>` here,
`mmo_followcompose_base` in the launcher, and the same arithmetic on both sides
because `tests/import_test.sh` fills at a moved base both ways and diffs. Only
the packages actually LOADED count: allocating around one the player does not
load leaves the gap it would have filled.

**A player never runs this tool.** The fill they get is the launcher's own
(`mmo/launcher/followcompose.c`), out of the cartridge the front door already
made them supply, at Play and once. This tool stays the developer's door and
the oracle the other is held to; what a player's machine cannot do -- the three
answers that come from a decompilation rather than a cartridge -- is frozen by
`portfollow.py --fill-header` into `mmo/src/follower_fill.gen.h`.

**The shiny coat crosses now, ahead of any wire that can ask for one.** It is
the same 566 members read through a second sequence whose per-step palette bytes
are 1 instead of 0, so it costs 68 bytes and a second band of graphics ids, and
`LoadEntityPacket` still carries a dex id and no more. That the engine honours
the palette index at all is measured rather than assumed: two otherwise
identical headless boots of the same Bulbasaur, one on each band, differ in
**71 pixels** confined to a 13x9 box at the peer's tile, a sample of which goes
from `(69,158,85)` to `(117,158,52)`.

## Where a translation table lives, decided 2026-08-21

Two Gen 4 games hold the same kinds of resource and number them differently, so
every kind past `pokemon` needs somewhere to write down which member on one
cartridge answers for which on the other. Retail's answer is a hand-written
array of 229 `(foreignId, hgssId)` pairs in its own source; there was never an
algorithm behind those numbers and there is not going to be one here either.

**Ours is a generated table at `mmo/`, one per kind, tagged by side.**
`mmo/ITEM_ICONS` is the first: `pl` rows come from the engine's own item id map
and `hg` rows from HeartGold's own `sItemNarcIds`, so neither column is derived
and both are regenerated by a check. The two rejected homes and why:

* **A column in `port.recipe`.** The recipe is what a *package* asks for; a
  member number is a property of the two games. Putting it on the line would
  make every package that wants the same art carry its own copy of the mapping,
  and the first one to be edited would be the one that is wrong.
* **A record under the package's `records/`.** Same objection, plus it would
  travel with a package that ships (Phase 21) and start claiming things about a
  cartridge on a machine that has never had one.

**An id with no row is refused by name, and the refusal says which game was
asked.** Never a fallback to entry 0: retail's own lookup returns null there and
draws nothing, which is indistinguishable from a gap. `modport.sh` turns down a
line naming an item one side does not have with the side, the cartridge and the
name that was not found, before the image is opened -- the table is committed,
so a bad line costs no cartridge read at all.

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
  two nine-member halves, one per gender (the front and the back, it turned
  out -- 2026-08-30, below), and then the two palettes. Each half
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

**Retail agrees on the first two and says nothing about the third.** Its NARC
member read (`f/Mq1.java`) decompresses an `0x10`/`0x11` member inline, so
compression is a step in that client rather than a wall — the same conclusion the
paragraph above reaches from `MI_UncompressLZ8`, reached independently. And its
Gen 5 reader consumes those twenty members with Gen 5 code, not with a Gen 4
sprite path: it is not evidence that the eight cell-and-animation members can be
read by one. So the third obstacle is unchanged by anything measured in that
program, and it is still the one the refusal is about.

### The third obstacle, read properly — measured 2026-08-21

"No decompiled Gen 4 source says how they are meant to be read" was true and
vague. It is now specific. Reading species 1's whole block through the porter's
own NARC reader and the port's LZ decoder:

| member | what it is |
|---|---|
| +0 | LZ11 → 4,656 `RGCN`, **12x12 tiles, `tiled=0`**, 21 of 144 tiles non-blank |
| +2 | LZ11 → 16,448 `RGCN`, 32x16 tiles, `tiled=1`, 108 of 512 non-blank |
| +4 | `RECN` — 11 cells |
| +5..+7 | `RNAN` (LZ11), `RCMN` 2 multi-cells, `RAMN` |
| +8 | 544 bytes, unnamed |
| +9..+17 | the same nine again -- the BACK, read as the other gender until 2026-08-30 |
| +18, +19 | `RLCN`, 72 bytes each — normal and shiny |

Three things follow, and together they are the shape of the obstacle:

* **Neither sheet is a picture.** Rendered as its own header describes it, the
  96x96 still is Bulbasaur in recognisable pieces scattered across the canvas,
  and the 256x128 animation sheet is the same in repeating column groups. Both
  are OBJ tile pools. A Gen 4 sheet, by contrast, *is* the picture — which is
  why one is six members and the other twenty.
* **The still sheet's own header does not describe itself.** It declares a file
  size of 8,240 bytes and carries 4,656. The decompression is not at fault: run
  uncapped, LZ11 consumes all 565 input bytes and emits exactly 4,656, and
  `dataSize` (4,608 = 144 tiles) agrees with the bytes present. The declared
  size is the VRAM allocation, not the payload.
* **The engine's own tool stops at the same place we do.** `nitrogfx` has a full
  cell reader and an `ApplyCellsToImage` that is precisely this composition —
  and `ReadNtrCell_CEBK` takes `mappingType` from `KBEC+0x10`, where Black's
  cell bank says **4**, while `ApplyCellsToImage`'s switch handles 0, 1, 2 and 3.
  The multi-cell parses cleanly (two entries of ten nodes, one per gender, each
  node a `u16` cell index and a signed x/y), and the second one indexes cells
  10..19 of a bank holding eleven — so a second bank is in play as well.

Composing through the cell bank was tried across both pools, either order, and
tile-index multipliers of 1, 2, 4 and 8; none assembles the sprite. So the
refusal is unchanged, but it is now a named next step — resolve mapping type 4
and the second cell bank — rather than an unread container.

#### The second cell bank was a parse artefact -- measured 2026-08-30

There is no second bank. A multi-cell node is **eight** bytes, not six: `u16`
cell index, `s16` x, `s16` y, `u16` attributes. Reading it at six put the cell
index one field further along on every node after the first, which is what
produced indices like 65533 and 1568, and with them the reading that "the second
one indexes cells 10..19 of a bank holding eleven".

At eight, every multi-cell is a contiguous run of ten cells and each one is a
FRAME. Charmander has three and they are exactly that:

    multicell 0: cells  0..9   at (4,-27) (10,-4) (11,-4) (7,-23) (5,-12) ...
    multicell 1: cells 10..19  at the same offsets, one node swapped
    multicell 2: cells 20..29  at the same offsets again

Ten cells, one bank, three frames. Cells 0 and 1 of a bank also share two of
their four OAMs and differ in the other two, which is the same animation seen
one level down.

So the named next step is smaller and different now: **which pool does a
CharName index, and at what multiplier**. Composing multi-cell 0's ten cells
against the 96x96 pool at `CharName * 64` puts recognisable Bulbasaur-coloured
geometry on the canvas, green and teal in roughly the right places, where the
256x128 pool gives scattered noise. It is not yet a picture: the pieces overlap
and sit wrong, so either both pools are in play per OAM or the multiplier is not
uniform. Nothing in `mmo/tools/` composes one yet; this note and the scratch
script it was run from are the whole of it.

`ApplyCellsToImage` in the engine's own `tools/nitrogfx/gfx.c` is the code that
wants lifting: it already walks a cell bank and blits OAMs, and its
`mappingType` switch has arms for 0, 1, 2 and 3 (`CharName * 32/64/128/256`) and
none for the 4 these banks declare. An engine-class carry under mmo/ORIGINS.md,
rather than a converter written from nothing.

#### And the canonical arithmetic was in the tree all along

Neither the assembly nor nitrogfx is the authority here. `NitroSystem-071126.1`
sits in `$ENGINE_DIR/subprojects` with sources, and it is the library BOTH games
call. `g2d_RendererCore.c` spells the rule out:

    shift  = (REG_GX_DISPCNT_EXOBJ_MASK & mappingType) >> REG_GX_DISPCNT_EXOBJ_SHIFT
    offset = charName << (5 + shift)

`REG_GX_DISPCNT_EXOBJ_MASK` is `0x00700000` -- **three** bits, not two. So the
register holds 0..7 even though `GXOBJVRamModeChar` only names four modes, and a
stored 4 is representable: `charName << 9`, a multiplier of 512. nitrogfx stops
at 3 because the ENUM does, not because the hardware does.

**Tried, with the corrected eight-byte node parse: it is not 512.** Composing
multi-cell 0 at 512 draws nothing at all, and 128 and 256 draw almost nothing.
64 is still the only multiplier that puts Bulbasaur-coloured geometry in
Bulbasaur-shaped places.

And 64 says where to look next. At 64 a good share of the OAM char names run
PAST the 96x96 pool's 144 tiles -- cell 1 alone asks for char 180, which is byte
11,520 -- so those OAMs are skipped and only part of the sprite draws. No single
pool at any single multiplier can serve these cells. The next hypothesis is
therefore that **the two pools are one character space**: the game loads the
still sheet and the animation sheet into OBJ VRAM together and a char name
indexes the concatenation. That is one line to test in a composer and it has not
been tested.

#### Composed -- measured 2026-08-30, third pass

The still is assembled now, out of the cartridge alone, and `tools/portsprites.py`
writes it into `pl_pokegra.narc` and `height.narc` for all 156 species. Four
readings above were wrong, and each was one measurement from being right:

* **Mapping type 4 is 2D.** Not `charName << 9`: NitroSystem's own
  `NNSG2dCharacterDataMappingType` (`fmt/g2d_Character_data.h`) counts `1D_32,
  1D_64, 1D_128, 1D_256, 2D`, so the stored 4 names the one mode nitrogfx never
  gave an arm. A character name is a position on a map 32 tiles wide -- row
  `name / 32`, column `name % 32` -- and every char name in every cell bank has a
  column under 16, which said so before the enum did.
* **The 256x128 sheet IS the map, and it is a bitmap.** Its header's flag bit
  says linear, and read as a linear 4bpp bitmap 256 wide it is the whole
  character map. The 96x96 "still" is a 16-wide copy of part of it, and every
  earlier composition read both as runs of 8x8 tiles, which cut the picture up
  before it started. A char name past the map's 16 rows is transparent
  (Hydreigon, the one ported frame that has one).
* **A multi-cell node names a cell animation, not a cell.**
  `NNSG2dMultiCellHierarchyData.animSequenceIdx` indexes the cell animation bank
  at +5, and that sequence's frame names the cell, with a scale, a turn and an
  offset when the frame carries them. Read as a cell index the node composes
  599 of 649 fronts and scatters the rest -- Onix's first frame names sequences
  15..29, Cubone's 10..19 -- and through the banks it is 649 of 649, front and
  back. 42 of the 312 ported faces carry a scaled or turned node at rest:
  Volcarona's wings at 1.02, a flame mirrored, Koffing's smoke at a tenth. The
  resting picture is the multi-cell animation's (+7) first frame; the sheet's
  second frame is the same animation one step on.
* **The two halves are the front and the back**, not the two genders. The second
  half of Snivy's block is Snivy from behind, at one to one where the game draws
  it at two. A female picture is a separate block past 649 and is not addressed
  yet.

Two more facts the fill rests on, both proven on this game's own members first:
a Platinum sheet is a linear 160x80 4bpp bitmap (`flags` bit 0 again), and
`height.narc`'s byte is the count of blank rows under frame 0 -- 954 of 954
sheets agree, Bulbasaur's 18/18/20/20 among them. 80 of the 312 ported pictures
are wider or taller than 80 once both frames share one placement; those are
scaled to fit by area average, and the rest land pixel for pixel with their feet
on the frame's bottom edge, where the cartridge's own origin puts them.

**Two of the ids are already spoken for.** The engine's `SPECIES_EGG` and
`SPECIES_BAD_EGG` are 494 and 495, which Black gives to Victini and Snivy, and
the engine's own sprite lab showed it: species 495 came back from
`pl_otherpoke` as the egg. It is not only the picture -- `species == SPECIES_EGG`
is a test in a dozen battle files, so a monster held under 494 cannot be sent
out, and the name bank keeps EGG at 494. So inside the engine those two live at
**650 and 651**, past Genesect (`mmo/include/species_port.h`,
`mmo_species_port_engine_id` / `_wire_id`): the wire keeps Black's numbers, the
translation happens where a record becomes an engine monster and where one is
reported back, the fill puts their sheets at 3900 and 3906 and their heights at
2600 and 2604, and the egg ids' slots are hole-filled. Measured after: 494 and
495 still draw the egg, 650 and 651 draw Victini and Snivy from the appended
members, and an egg is no longer one name-bank redirect away from being called
VICTINI.

**Black's loops, for every species -- built 2026-08-30, late.** The owner chose
Black's look for the client outright, as retail shows it, so the fill no longer
stops at two frames or at species 494. Black never stops animating a sprite:
its multi-cell animation switches poses on a schedule of ticks and inside each
the nodes run their own sequences and start over at the next switch
(NitroSystem re-sets the multi-cell on every frame advance, no same-index guard
-- `ApplyCurrentAnimResult_`). Measured over all 649: 3 to 7 multi-cell frames a
face is typical, loops run 288 to 504 ticks, and most of the motion is inside
the long frames, which is why sampling at frame starts gave 819 faces a single
picture. So `tools/portsprites.py` samples every node keyframe of one period,
merges identical neighbours, keeps at most eight (the first always, the rest
nearest even eighths of the period, each holding until the next) and stacks
them as 160x80 pairs in one sheet: the first pair IS a Platinum sheet, so the
summary screen and the box read frame 0 unchanged, and a trailer after the
pixel data (`MMOA`, count, ticks) says the rest. Retail's own asset counts --
8,120 sprites at 80x80 for 649 species -- are about six frames a face, so eight
is on par. Every face came out with eight to choose from.

The engine copies a two-frame sheet into a texture page and picks a frame by
texture coordinate, so nothing in it re-buffers on a flip. The plugin plays the
loop the same way the engine already handles a horizontal flip or a fade: when
the page is buffered it decrypts the whole strip (the engine's own decrypt stops
at one pair, and the LCG is a prefix code, so every other reader of frame 0 is
untouched) and lays the current frame into both halves of the first pair; once
a frame's ticks run out it asks for the page again (`platrevamp_sprite_strip_*`,
two hunks on `src/pokemon_sprite.c`). Females are members +1 and +3 of a block
(+10 and +12 for the back): a second still and a second character map over the
same cells and animation -- 96 species have one and get their own frames and
height byte. Thirteen species keep Platinum's art: the twelve this engine draws
out of `pl_otherpoke` and Spinda, whose spots the engine paints at Platinum's
coordinates. Black's form blocks sit at 650..713 (Unown's 27 at 652..678 and
Deoxys' three at 682..684 identify themselves by palette) and are the next
mapping.

**A tick is a sixtieth of a second, and this game's frame is two of them,
measured 2026-09-13.** The durations in these banks are NitroSystem's own
units. Over all 649 species the modal cell animation frame holds for 6 ticks
(173,399 of 367,331 frames), a tenth of a second at sixty and a fifth at
thirty, and about one frame in fifty holds for 1 or 2, which can mean nothing
at all at thirty. Every application that draws one of these waits two vblanks
a tick: `PC_FIELD_HZ=60` marks the counter for the FIELD application alone
(`pc/src/pc_tick.c`), so a battle, a summary screen, a box, an evolution and a
hatch all keep the console's thirty -- measured as a new 3D list on 150 of
every 300 frames from a fight's first frame to its last, with the overworld
behind it running at sixty. The plugin advanced one tick per drawn frame, so
every Gen 5 sprite played at half Black's rate, and half is not merely slow:
it is the rate the cartridge keeps for a battler whose HP bar has gone red, so
every sprite in the game wore the hurt one's pace. A step is the vblanks that
actually passed since that slot last advanced (`platrevamp_blackanim_step`),
clamped so a hitch or a load cannot teleport the loop, and the halving is back
where Black has it: on the battlers `SysTask_UpdateRedHPSound` finds in the
red, by the same `HealthBar_Color(cur, max, 8 * 6)` test that starts the
alarm, published to the compositor every frame and cleared when the fight
ends. The baked strip spends the same step, because a fill counted its holds
in the same ticks out of the same banks. Measured in a wild fight: 2.00 ticks
a drawn frame with nothing in the red, 1.00 with the mask on.

**A member number does not say which archive it came from, found 2026-09-12.**
Keeping Platinum's art for those thirteen is not enough on its own, because the
compositor is handed the sprite template's member number and nothing else, and
it reads every number `pl_pokegra`'s way -- six to the species, back female,
back male, front female, front male. `pl_otherpoke` has no stride at all, so
the same number names a different species there: a Plant Cloak Burmy facing the
player is member 73, which in `pl_pokegra`'s counting is species 12 slot 1, and
it drew Butterfree's BACK. 104 of the 158 (species, form, face) combinations
those fifteen slots have were some other Pokemon, eggs and Arceus among them;
the rest landed on a slot 4 or 5, which the compositor reads as a palette and
refuses, and drew correctly -- which is why Burmy's trash cloak looked right
beside a plant cloak that did not. The template's `narcID` rides along with the
member now and anything but `pl_pokegra` keeps the cartridge's own sheet. The
gate is measured rather than reasoned: the sprite lab draws every form and face
of all fifteen through the real manager with the fill mounted and without it,
and `tests/import_test.sh` holds the two digests to each other.

**A double-size OBJ is stored half a size out, seen 2026-08-31.** The first
look at a battle out of that fill had Chimchar's head a head's width up and
left of its body and Turtwig's shell in three pieces, and the bake reproduced
it, so the fault was in the reading, not the playback. Every OAM in Black's
cell banks has the affine bit set (attr0 bit 8), and the parts that drifted
were the ones with DOUBLE size beside it (bit 9): hardware draws such an OBJ
centred in a box twice its size, and the bank stores the box's corner, so the
picture sits (w/2, h/2) in from the stored position. NitroSystem says so in as
many words -- `NNSi_G2dRemovePositionAdjustmentFromDoubleAffineOBJ`
(`libraries/g2d/include/g2di_OamUtil.h`) adds half the OBJ size back before it
rotates one. Under the affine bit, attr1 bits 9..13 are the affine index, not
flips, and the reader used to take two of them as flips. A cell is internally
coherent either way, which is why the pieces looked whole and merely apart, and
why no count-based check caught it: only a picture does.

The same look found the draw order backwards: an OBJ with the lower index is
the one in front (the OAM table is walked front to back, and a multi-cell lays
node 0's OBJs first), and the bake let later OBJs and later nodes overwrite
earlier ones. Most sprites do not overlap themselves enough to show it; the
Solosis line does, a body behind a gel, and drew as the gel alone. Both lists
are now drawn back to front.

**Where a picture sits in its frame is this game's convention, not the
cartridge's (2026-08-31).** Measured over all 493 of Platinum's own fronts: the
blank rows above and below the picture agree to the row (14.1 and 14.1 on
average, medians 15 and 14), so its art is CENTRED in the 80x80, and the height
byte is simply the blank rows under it -- a battle lowers the quad by that
byte so the feet reach the platform, while the summary screen and the box read
the sheet as drawn, at a fixed centre. The bake had put every picture with its
feet on the bottom edge and a height byte of zero, which is the same thing in
a battle and fourteen rows too low on the summary. `fit()` now centres. And
the backs: Platinum's own back art is drawn about 1.4x its front art (70x61 on
average against 52x52, 70 of 493 cut off at the bottom row), where Black's
back is the same size as its front because Black draws it doubled on screen.
Three sizes were looked at for the backs on 2026-08-31. At the cartridge's
own size they drew very small beside the front. Enlarged to fill the frame in
the longer side (at most 2x) they drew huge -- because that makes every back
the same size, a Caterpie as big as an Onix. So a back is enlarged by ONE
factor for every species (`BACK_MAGNIFY`, 1.5, nearest neighbour), and what
then does not fit is cut at the feet and evenly at the sides, which is how
Platinum's own back art is drawn. The plugin's live compositor places a back
by the same rule.

**The loop is composed live now, not played from the bake (2026-08-31, late).**
Eight frames over a seven-second period is a slideshow however they are chosen:
Chimchar's front changes picture at 176 ticks of its 420, and Black's parts
move by three-tick keyframes. So the fill also writes the cartridge's own
banks, decompressed, into `poketool/pokegra/mmo_anim.narc` -- twelve members a
species by engine id: front charmap, front female charmap, cells, cell
animations, multi-cells, multi-cell animations, then the six for the back;
52 MB for the 636 species -- and `mods/platrevamp/src/platrevamp_blackanim.c`
composes the picture at the current tick straight into the page the sprite
manager is about to upload, on every tick the picture can change, placed by
the bake's own rule recomputed over the whole loop. The strip in pl_pokegra
stays: it is what the summary, the box and any reader of a plain sheet see,
and what plays when the archive has no cells for a member. The compositor is
held to the tool: `tests/blackanim_harness.c` includes the plugin's source
over a stub of modfs and prints the canvas, and the two agree pixel for pixel
over eight species and a dozen ticks each, rotating heads and squashing
bodies included. One defect the diff caught before a screen did: the affine
path placed its result cell-local, without the canvas origin, so every turned
or scaled part was clipped off -- Chimchar without a head from tick 3.

**Two more the first Gen 5 party found (2026-08-31, late).** (1) Every name
was wrong by two species: the bank keeps its egg names at 494 and 495 and a
ported name sits at species + 2, and the engine reaches the bank by two
functions -- `MessageLoader_GetSpeciesName` (message.c, hooked since the
species port) and `MessageUtil_SpeciesName` (message_util.c), which is the one
`MON_DATA_SPECIES_NAME` uses to stamp a new monster's default name. The second
is hooked the same way now. (2) The summary sprite scaled and vanished, and a
sent-out back paged through glitch: `pl_poke_data` member 0 is one 89-byte row
per species -- cry delay, the Gen 4 entry animation and its ten frames, the
front's extra y offset, the shadow -- with no ceiling on the six reads, so a
ported species read whatever lay past row 493. The plugin answers a neutral row
for a ported species (`platrevamp_species_sprite_data`): frames of -1, which the
ticker reads as "no animation, frame 0", no offsets, a medium shadow. Black has
no Gen 4 entry animation to port; the composed loop is the motion.

And a third door, found on the summary screen's species line: the string
template reads the bank through `MessageLoader_GetString`. Rather than a hook
per caller, the remap now sits in the loader itself -- the three getters in
src/message.c ask `platrevamp_message_entry(narcID, bankID, entryID)`, which
answers the fill's entry on the two species-name banks of pl_msg and the
caller's own everywhere else -- and the per-caller hooks are gone, so nothing
can map twice. The bank beside it (413, "a BULBASAUR" / "an EKANS": an article,
a formatting tag, the name, a closing tag, one entry a species, read by the
script commands that name a species by id) is grown by the fill from the grown
name bank, "an" before a vowel; its 496 rebuild byte for byte first.

The backs, once more: 1.5x cut two of a six-strong party at the feet and it read
as a defect, so a back is enlarged up to 1.5x and never past the frame -- a big
one is enlarged only as far as it fits, a small one gets the full factor.

**A Gen 5 move used in battle printed a blank box (2026-08-31).** "{nickname}
used MOVE!" is not the battle string with a name substituted: it is bank 0 of
pl_msg, `TEXT_BANK_MOVES_USED_IN_BATTLE`, three entries a move with the name
INLINE -- the player's, the wild one's, the foe's -- read at move * 3
(`BattleDisplay_PrintAttackMessage`), and the fill had grown the three name
banks and not this one, so a ported move read past 1404 entries. `portmoves.py`
grows it now from the grown name bank: each new triple is move 467's triple
with its name swapped in after the line break the three share.

**What the answer key was.** hg-engine -- BluRosie's HeartGold battle engine,
read through spearmintz1's HeartGold Generations fork of it -- already carries
every species as a Gen 4 sheet, and it was read this session as a picture to
compare against, never as a source. Its Snivy agrees with the cartridge's tiles
at 56 to 64 pixels of 64, a light retouch of the same art, which is enough to
call a composition right or wrong by eye and not enough for pixel identity.
Nothing of it is in the tree: it has no licence file, only a non-commercial
blessing in its README, and the Gen 5 pixels in it are Game Freak's either way,
which is exactly the kind of bytes this repository imports from a cartridge and
never commits. Two of its tables looked like oracles and were not: its icon
palette table disagrees with Black's ARM9 table on 21 of the 156 species, and
all 21 are different icon ART (redrawn, other silhouettes), so each table is
right about its own pictures and Black's stands for Black's; and its species and
move ids are shifted (Egg and the Deoxys forms sit before Victini, three
placeholders before Hone Claws), so nothing in it can be joined by number.

#### The moves' pictures are borrowed -- 2026-08-30

A Gen 5 move has no animation script in this game, and its own game's scripts
are cell animations in a VM this engine does not run (hg-engine keeps HeartGold
versions of all of them, under a licence this repository cannot take). So
`tools/portmoves.py` writes a Gen 4 move's script bytes under the Gen 5 id --
one cartridge's member under another id, the recipe porter's own act -- and
`mmo/MOVE_ANIMS` names the donor for each of the 92, by rule where type, class
and power decide it and by hand where they were blind. The two presentation
flag bits of a ported move (hides HP gauges, hides shadows) follow the donor,
because they describe the animation that plays: Sky Drop borrows Fly and hides
the shadow the way Fly does. The engine already clamped a move past 467 to
Pound's animation; that clamp is now the live bound, so an unserved Gen 5 move
still plays Pound and a served one plays its donor.

### The 80x80 "fit" is a window, not a resample — measured 2026-08-21

One question hanging over Gen 5 art was what to do when a 96x96 sheet meets
Platinum's 80x80 frame: crop, resample, or widen the engine. It is none of
those. `CharacterSprite_LoadTiledData(narc, idx, heap, x, y, width, height,
dest)` takes the stride from **the NCGR's own header** — `spriteWidth =
characterData->W * TILE_WIDTH_4BPP` — and asserts only `W >= x + width`. An
oversize sheet is legal, and what the engine pulls out of it is a `width x
height` tile rect at a caller-chosen origin.

What *is* fixed is the destination: `SUB_REGION_ORDER` carves the rect into six
OBJ-legal pieces (64x64, two 16x32, two 32x16, 16x16) that sum to exactly the
10x10 tiles of `MON_SPRITE_FRAME_WIDTH_TILES`, and `FRAME_0_REGION` /
`FRAME_1_REGION` are `{0,0,10,10}` and `{10,0,10,10}` — which is also the whole
reason a Gen 4 sheet is 20x10.

So no engine change is needed to accept a bigger sheet, and there is no
crop-versus-resample decision to make: there is an origin to choose. Whether a
composed Gen 5 frame's content fits inside 80x80 is a measurement that can only
be taken after the paragraph above is solved, because the pools are not the
picture. Taken 2026-08-30, above: 80 of 312 do not, and are scaled.

### The icons are a different archive, and they port whole -- measured 2026-08-30

Everything above is about `a/0/0/4`, the battle sprites. It was never about the
ICONS, and nobody had opened that archive. It ports with no conversion at all.

| | Platinum `pl_poke_icon.narc` | Black `a/0/0/7` |
|---|---|---|
| members | 547 | 1431 |
| member 0 | `RLCN`, the icon palettes | `RLCN`, the icon palettes |
| members 1-6 | three `RNAN`/`RECN` pairs | three `RNAN`/`RECN` pairs |
| an icon | 1,072 bytes, 4bpp, 32x64, stored bare | the same, stored bare |
| species N is at | `7 + N` | `7 + 2N`, with the member between them empty |

Three things hold, and each is a check `tools/porticons.py` runs rather than a
claim it makes:

* **The tiles are the same bytes.** Of the 494 icons both games carry, 493 are
  byte-identical once one header byte is rewritten. Gen 5 reused Gen 4's icon
  art; the one it redrew is Jirachi, eighteen pixel bytes.
* **The one header byte** is offset 34, the high half of the u16 at 32: Black
  writes `0x0020` where this game writes `0x0000`, on all 715 of its icons and
  all 540 of ours. Constant, so it is a rewrite and not a conversion -- the same
  shape as Diamond's scramble direction, and a much smaller one.
* **The palettes are already here.** Black's icon palette member holds three
  16-colour palettes and they are byte-identical to this game's first three.
  Nothing about colour crosses; only which of the three a species uses.

**Which of the three took the longest to answer and is the part worth reading.**
This game keeps it per species in `sPokemonIconPaletteIndex`. Black does not
carry that table in any form a search finds: not as a run of those 494 values at
any stride up to 32 anywhere in the image, not in the decompressed ARM9, not in
any overlay, not packed two bits per species at either bit order, and not inside
any of its 12,251 compressed archive members. It is there, one byte per species
in the ARM9, holding the index in BOTH nibbles -- `0x00`, `0x11`, `0x22` -- so
the low two bits are the answer and an equality search for a table of 0, 1 and 2
walks straight past it. `porticons.py` does not carry the offset that search
ended at: it finds the table by looking for the only place whose low two bits
reproduce all 494 indices this game already knows, and refuses if there is not
exactly one. The 156 Gen 5 indices come out of the same table.

**What this does not get you, and it is the important half.** An icon is not a
Pokemon sprite. The box screen draws both: the grid is icons, and the panel
beside it is `BoxPokemon_BuildSpriteTemplate`, which is the `pl_pokegra` path
the sections above are about. So a Gen 5 species in a box has a face in the grid
and the engine's placeholder in the panel, and it will until the sprite half is
solved.

**The icons were one of five archives, and the other four went with them --
2026-08-30.** Every one of them is indexed by the species id and every one is
read for a monster that merely sits in a box, so an id past what they hold was a
read off the end rather than a missing picture. `tools/portspecies.py` appends
to all five out of the same cartridge:

| archive | held | appended |
|---|---|---|
| `poketool/personal/pl_personal.narc` | 508 | 156 at 508, SYNTHESISED from Gen 5's own 60-byte entry |
| `poketool/personal/wotbl.narc` | 508 | 156 empty learnsets; the real ones are compiled in, see below |
| `poketool/personal/evo.narc` | 508 | 156 evolution tables, the cartridge's own |
| `poketool/icongra/pl_poke_icon.narc` | 547 | 156 icons at 547 |
| `msgdata/pl_msg.narc` member 412 | 496 entries | rewritten with 156 names at 496 |

and, through `tools/portdex.py`, the six a Pokedex ENTRY is drawn from:

| archive | held | appended |
|---|---|---|
| `application/zukanlist/.../zukan_data.narc` member 0 | 494 heights | grown to 652 |
| `application/zukanlist/.../zukan_data.narc` member 1 | 494 weights | grown to 652 |
| `msgdata/pl_msg.narc` bank 709 | 494 height strings | grown to 652 |
| `msgdata/pl_msg.narc` bank 707 | 494 weight strings | grown to 652 |
| `msgdata/pl_msg.narc` bank 711 | 494 categories | grown to 652 |
| `msgdata/pl_msg.narc` bank 706 | 494 dex entries | grown to 652 |
| `application/zukanlist/.../zukan_data.narc` member 11 | 493 national order | grown to 649 |
| `application/zukanlist/.../zukan_data.narc` members 13-57 | 45 sort and filter lists | rebuilt over 649 |

The numbers are Black's own personal entry at offset 36 and 38, in this game's
units. The strings are the cartridge's own with only their presentation changed,
because no single conversion constant reproduces all 493 of this game's. The
category crosses untouched. The paragraph is re-wrapped to 240 px, the width
`RenderDexEntry` centres to, measured in the engine's own `FONT_SYSTEM` glyph
widths: in characters 72 of the 156 appeared not to fit three lines, and in
pixels every one does. Four oracles hold the reading, and every one of them
disagrees on Giratina alone, whose Origin forme this game keeps in a second
archive that Gen 5 has no counterpart for.

Member 11 is the order the dex screen walks, and the ported species go on it in
NATIONAL order: Victini and Snivy are national 494 and 495 though they carry 650
and 651 in here, so they sort between Arceus and Tepig and print those numbers.
The 45 sort and filter lists behind it are rebuilt whole rather than appended to,
and each rule reproduces this game's own member from its own data. Two were not
what they looked like: the name sort is on the decoded text rather than on
charcodes (the hyphen in HO-OH sorts before a letter, which it does not in
charcode order), and the key is the name the BANK will hold rather than the one
the cartridge spells, because the fill uppercases. Body shape is the one default
in any of it: a ported species has none anywhere, so it takes the engine's
default of 0. The Sinnoh list is not grown, because a ported species has no
Sinnoh number.

Gen 5 has no footprints at all, so a ported species draws the blank one, and no
size comparison, so those arrays stay this game's own.

The personal entry is the only one that is built rather than copied, and its
oracle is the same shape as the icons': build all 493 species both games have
and compare them against this game's OWN archive, byte for byte. Every field
that means the same thing in both comes out identical, and the five that differ
are named in the tool. The name bank is rewritten, so the writer is checked by
rewriting it unchanged first and insisting on the same 12,180 bytes.

The learnset member is the one that stays empty, and it is the only fact about a
ported species that no appended member can carry: this game packs a learnset
entry as `u16 move : 9; u16 level : 7`, and nine bits stop at move 511 where
Black's table reaches 559. So the pairs are compiled in instead, unpacked, out
of `codegen/gen5/species.json`, which is the same file the server's
`LearnsetRegistry` is generated from; `tools/gen_learnset_port.py` writes
`mmo/src/learnset_port.gen.h` and `mmo/include/learnset_port.h` is the door. Both
ends reading one list is what makes the moveset this client rolls for a monster
and the moveset the server rolls for it the same list by construction. Three
engine walks read a learnset and all three ask that table first: the initial
moveset, the level up learn and the move relearner's offer. Until they did, a
wild Gen 5 came out of `CreateWildMon_Scripted` with four empty slots and could
only Struggle.

The evolution member was empty beside it until 2026-09-06 on the same stated
grounds, and those grounds were wrong: nothing on the server ever sends the
evolution prompt, because THIS side runs the game's own evolution screen off
`evo.narc`. It carries the cartridge's own rows now.

`mmo/POKE_ICONS` is the icon table and `mmo/src/species_port.gen.h` is where the
client looks. What the running fused binary says with a fill loaded
(`PC_MODS_DIR=$PWD/mmo/mods PC_MODS=imports`, `PLATREVAMP_SPRITE_DUMP=probe`) is
the whole chain answering at once, through the engine's own getters rather than
through any table of ours:

    platrevamp: species overlay pl_personal=664, species to 649
    probe  496 sprite pokegra 3 4 icon 549 1
    ported 496 type 12 12 stats 60 60 75 83 60 75 name SERVINE
    probe  500 sprite pokegra 3 4 icon 553 0
    ported 500 type 10 1 stats 110 123 65 65 100 65 name EMBOAR
    probe  649 sprite pokegra 3 4 icon 702 2
    ported 649 type 6 8 stats 71 120 95 99 120 95 name GENESECT
    probe 1000 sprite pokegra 3 4 icon 7 0

Servine is Grass, Emboar is Fire and Fighting with the stats it has, Genesect is
Bug and Steel, each with its own appended icon member and its own palette; every
one of their battle sprites is `pokegra 3 4`, which is the placeholder, and 1000
is still refused. Without a fill the same probes answer `icon 7 0` throughout
and the `ported` lines do not print at all, which is what
`tests/sprite_oracle_test.sh` measures.

`tests/import_test.sh` re-derives the count, the stride and the two member kinds
from the cartridge on every run, so a claim here that stops being true fails.
It SKIPs whole without a Gen 5 image (`PLATREVAMP_GEN5_ROM`).

**Those bytes stay on the machine that filled them.** The payload is made from
the cartridge the player owns and is not committed — `.gitignore` names the
two paths — and `PACKAGE.md` refuses it in a `make package` folder. A Gen-5
face is cartridge art; it does not ship.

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
