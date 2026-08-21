# Map formats: Platinum against HeartGold, and against Black

How far a HeartGold map is from a map this client can load. The question is
conversion cost, not "can a NARC be dumped" — dumping was already settled by
the engine port's own `--file` / `--narc`.

Measured 2026-08-18 against the three retail NDS images, read with the engine
port's own ROM reader (`pc/modport.py`, class `NitroRom`) — no reader was
written here, and none should be. Struct and table facts come from the two Gen 4
decomp checkouts pinned under `decomp/`; the Gen 5 half has no such checkout at
all, which is the first thing it costs. Where the two disagree the ROM wins,
and every number below that says "of N members" was counted over every member,
not sampled.

Reproduce a figure by importing that reader:

```python
import sys; sys.path.insert(0, "$ENGINE_DIR/pc")
from modport import NitroRom
hg = NitroRom(Path("heartgold.nds"))
hg.narc_members("a/0/6/5")        # 676 land-data members
```

## Where the data is

HeartGold's field archives have no names. Its filesystem carries them as
numbered files, and its decomp's NARC ids are those numbers: id *N* is
`a/N÷100/(N÷10)%10/N%10`, so `NARC_fielddata_landdata_land_data = 65` is
`a/0/6/5`.

| what | Platinum | members | HeartGold | members |
|---|---|---|---|---|
| land data | `fielddata/land_data/land_data.narc` | 666 | `a/0/6/5` | 676 |
| matrices | `fielddata/mapmatrix/map_matrix.narc` | 289 | `a/0/4/1` | 288 |
| area records | `fielddata/areadata/area_data.narc` | 75 | `a/0/4/2` | 106 |
| map textures | `…/area_map_tex/map_tex_set.narc` | 74 | `a/0/4/4` | 106 |
| building models | `fielddata/build_model/build_model.narc` | 590 | `bm_field.narc` + `bm_room.narc` | 340 + 222 |
| scripts | `fielddata/script/scr_seq.narc` | 1124 | `a/0/1/2` | 965 |
| events | `fielddata/eventdata/zone_event.narc` | 534 | `a/0/3/2` | 491 |
| text | `msgdata/pl_msg.narc` | 724 | `a/0/2/7` | 829 |
| map headers | `include/data/map_headers.h` | 593 | `src/data/map_headers.h` | 540 |

The port's `--map` refuse says "HeartGold has no `land_data.narc`". That is
true of the **name** and false of the **data**: the archive is `a/0/6/5`, it
holds 676 members, and every one of them parses. Correct the reason, not the
refuse — the refuse is still right, for the reasons below.

## Map header — same width, one field in the same place

Both are 24 bytes: two `u8`, nine `u16`, then four bytes of packed flags.
Eleven slots, and exactly one holds the same thing.

| offset | Platinum | HeartGold | |
|---|---|---|---|
| 0x00 | areaDataArchiveID | wildEncounterBank | |
| 0x01 | preloadedMapObjectsArchiveID | areaDataBank | |
| 0x02 | mapMatrixID | moveModelBank:4, worldMapX:6, worldMapY:6 | |
| 0x04 | scriptsArchiveID | matrixId | |
| 0x06 | initScriptsArchiveID | scriptsBank | |
| 0x08 | msgArchiveID | scriptHeaderBank | |
| 0x0A | dayMusicID | msgBank | |
| 0x0C | nightMusicID | dayMusicId | |
| 0x0E | wildEncountersArchiveID | nightMusicId | |
| 0x10 | eventsArchiveID | eventsBank | **same** |
| 0x12 | mapLabelTextID:8, mapLabelWindowID:8 | mapsec:8, areaIcon:4, momCallIntroParam:4 | low byte is the location name in both |
| 0x14 | weather:8, cameraType:8, then mapType:7, battleBG:5, four permission bits | one `u32`: regionNo, weather, mapType, cameraType, followMode, battleBg, and seven flags | |

HeartGold spends 0x02 on a world-map position and a move-model bank, which
shifts everything after it by one slot; it also splits the script bank into a
sequence and a header bank where Platinum has scripts and init-scripts. So the
record is not readable across, and it is not a table remap either — the
*fields* differ, not only their order.

## Matrix — no distance at all

The two loaders are the same code. Width, height, a "has headers" byte, a "has
altitudes" byte, a name length, the name, then the optional header and altitude
sections and the land-data ids. All 288 HeartGold members parse under
Platinum's reader with the section sizes summing exactly to the member length,
288 times out of 288.

One ceiling, and it is in the engine rather than the data. Platinum's
`MAP_MATRIX_MAX_WIDTH` is 30 and its `MainMapMatrixData_Load` copies a fixed
`MAP_MATRIX_MAX_SIZE` (900) `u16` out of member 0. HeartGold's member 0 is
47 × 17 = 799 cells, so that one path would read 202 entries past the section.
Every other matrix path takes width and height from the data and is fine. That
is a bounds fix, not a conversion.

## Land data — four bytes and a tail

Platinum's member is four `u32` sizes then four sections. The engine reads the
header and then keeps reading sequentially, so the section order is the header
order, and `LandDataHeader_Load` assigns it explicitly:

```
0x00  u32 terrainAttributesSize   always 2048
0x04  u32 mapPropsSize            multiples of 48; 0 on 279 of 666
0x08  u32 mapModelSize            NSBMD, magic 'BMD0'
0x0C  u32 bdhcSize                magic 'BDHC'
0x10  sections, in that order
```

`sizes + 0x10 == member length` holds for all 666.

HeartGold is the same four sizes, in the same order, with **one extra `u32` at
0x10** — which is why its decomp reads terrain attributes from 0x14. Measured
over all 676 members, that word is a packed pair:

* low 16 bits: `0x1234` on 676 of 676. A tag.
* high 16 bits: the byte length of a **fifth section**, appended after the
  BDHC. Zero on 446 members; 8 to 88 bytes, always a multiple of eight, on the
  other 230.

`sizes + 0x14 + (word >> 16) == member length` holds for all 676. The tail
reads as runs of small `u16` ids in groups of four; its meaning is **not
established** — HeartGold's land-data manager is not decompiled, so nothing
names it, and it is carried verbatim or dropped, not interpreted.

Converting the container is therefore a byte-shuffle: drop the tag word, drop
the tail, keep the four sizes and four sections. Twenty lines, and the
676-member equation above is its own regression. Note that it is *mandatory*
rather than cosmetic — Platinum's loader reads the header and continues from
0x10, so leaving the tag in place shifts every section by four bytes.

## Terrain attributes — the layout is free, the vocabulary is the wall

Same block in both: 0x800 bytes, 32 × 32 `u16`, one per tile. Platinum splits
each value into a collision bit at 15 (`0x8000`) and a behaviour byte
(`attributes & 0xFF`), and ignores bits 8–14 entirely.

Counted over every tile — 681,984 in Platinum's 666 members, 692,224 in
HeartGold's 676:

| | Platinum | HeartGold |
|---|---|---|
| distinct `u16` values | 120 | 1095 |
| collision bit 15 set | 335,165 (49.1%) | 264,244 (38.2%) |
| distinct behaviour bytes | 94 | 85 |
| distinct values in bits 8–14 | 1 (always zero) | 32 |
| tiles with bits 8–14 set | 0 | 94,670 (13.7%) |

So the walkability layer is free: bit 15 means the same thing and needs no
conversion at all. The two costs are underneath it.

* **26 behaviour bytes** appear in HeartGold and never in Platinum — 1, 4–7,
  9, 10, 13–15, 17, 18, 20, 24–28, 30, 31, 34, 36, 46, 50, 51, 77 — on 71,698
  tiles, **10.4%**. Platinum's behaviour switch has no case for them and will
  do whatever its default does.
* **Bits 8–14** carry 32 distinct values on 13.7% of HeartGold's tiles and
  Platinum's reader masks them off. That loss is *silent*.

**That was true of the pinned submodules and is no longer true of the trees this
repo reads.** Re-measured 2026-08-21 against the maintained checkouts, which
carry the enums on both sides:

* `pokeplatinum/include/constants/field/map_tile_behaviors.h` — `enum
  TileBehavior`, 256 values, 108 meaningfully named.
* `pokeheartgold/include/constants/metatile_behavior.h` — `enum TILE_BEHAVIOR`,
  238 values, 57 meaningfully named, with `metatile_behavior.c` binding each
  predicate to a named constant.

Counted again over all 692,224 HeartGold tiles, this time against both enums:

| byte | tiles | share | cumulative | Platinum's name |
|---|---|---|---|---|
| 0x00 | 519,432 | 75.0% | 75.0% | `NONE` |
| 0x06 | 68,477 | 9.9% | 84.9% | `UNUSED_x06` — HeartGold: `HEADBUTT` |
| 0x15 | 43,097 | 6.2% | 91.2% | `WATER_SEA`, same name |
| 0x08 | 28,229 | 4.1% | **95.2%** | `CAVE_FLOOR`, same name |
| 0x02 | 9,263 | 1.3% | 96.6% | `TALL_GRASS`, same name |
| 0x10 | 5,153 | 0.7% | 97.3% | `WATER_RIVER`, same name |

**Every value HeartGold uses is inside both enums** — 100% of tiles; there is no
behaviour neither tree has a slot for. Of the 85 distinct bytes in use, 48 are
named in both, and only three are named by HeartGold alone: `HEADBUTT` (9.9%),
`WHIRLPOOL` (0.03%) and `STOP_SLIDING` (10 tiles). Thirteen share a value with a
different name; eleven of those are spelling (`SLIDE_WEST` against
`SLIDE_WESTWARD`, `ROCK_CLIMB_NORTH_SOUTH` against `ROCK_CLIMB_N_S`) or
HeartGold naming what Platinum left `UNKNOWN_x3C`, and two are real —
**0x2C** is `MAGMA` there and `REFLECTIVE` here on 1,058 tiles, **0x2D** is
`REFLECTIVE` there and `FORBIDS_EXPLORATION_KIT` here on 333.

So the remap is **85 rows with names at both ends and about six decisions that
matter**, not 26 guesses. The `map` refuse stands on the rest of this page —
the header record, the script vocabulary, the models — and no longer on this
paragraph.

The paragraph this replaced, kept because the shape of the mistake is the
lesson: *"Neither decomp names a single terrain-attribute value. There is no
enum on either side, so a remap table has no oracle at either end: it would be
26 guesses about what a tile does."* It was measured on 2026-08-18 against
`decomp/`, the frozen submodules, 345 and 211 commits behind the trees the same
repo now reads. A measurement carries the date and the tree it was taken from,
and this one was right about the first and silent about the second.

## Tilesets and models — an id space, not a format

Both games pick a texture set through an 8-byte area record, and both carry map
geometry as NSBMD inside the land-data member and textures as NSBTX in a
separate archive. The arrangement is the same; the numbering is not: 75 area
records against 106, 74 texture sets against 106 (HeartGold's are `BTX0`, as
Platinum's are). Platinum's area record is `mapPropArchivesID`,
`mapTextureArchiveID`, an unused `u16`, `areaLightArchiveID`; HeartGold's
record is the same 8 bytes and its fields are **not** established, because that
side is not decompiled either.

Building models diverge structurally: Platinum has one archive of 590,
HeartGold has two of 340 and 222 with separate `matshp.dat` files. A map prop
in a HeartGold map indexes into one of those two, so a prop id means nothing
until it is remapped — or until the whole archive rides along with the map.

## Script commands — no conversion exists

Platinum's field script table has 840 entries, HeartGold's 853. Comparing them
by handler name, position for position:

* **26 of 840** opcodes hold the same handler name in both. Not a prefix — the
  tables diverge at opcode 0 (`Noop` against `Nop`, then `Dummy`, `End` agree,
  then Platinum's `WaitTime` against HeartGold's `Wait`, `LoadByte`, …).
* Of the 71 handler names the two decomps happen to spell identically, **46
  sit at a different opcode**.
* Platinum keeps 42 unused/dummy slots; HeartGold keeps 3.

The name comparison is soft — two independent decomp projects name things
differently, so "shared names" undercounts shared behaviour. It does not matter
which way that error runs: nothing renumbers the opcode space, and no table
that would exists in either tree. A compiled HeartGold script run against
Platinum's dispatch is not a mistranslation, it is noise.

## Black — the same measurement, one generation on

Everything above compares two Gen 4 games. The converter question is about
source *generations* and not one cartridge, so Black was read the same way, with
the same reader, on the same day. Every layer HeartGold gave away free, Black
charges for.

**There is no Gen 5 source here at all.** `codegen/items` is two JSON files —
`items.json` and `item_names.json` — lifted out of a private tree so the server's
item table can speak the ids the live client speaks
(`codegen/build.gradle.kts`). No C, no struct, no header, and nothing about a
map. Where HeartGold at least named its own fields, and so let the comparison
above be written down at all, Black names nothing, and nothing in this
repository can be pointed at to check a guess about it.

**No archive in the image holds Platinum's land-data container.** Sweeping all
237 NARCs and testing every member of each against `sizes + 0x10 == length`:
Platinum has exactly one archive where that holds for a majority of its members
(`land_data.narc`, 666 of 666), HeartGold exactly one (`a/0/6/5`, 676 of 676,
once its tag word is allowed for), and **Black has none**.

What it has instead is `a/0/0/8`, 649 members:

```
0x00  char[2]  tag        WB 572, GC 47, NG 22, RD 8
0x02  u16      version    3 on 580, 4 on 47, 2 on 22
0x04  u32      section 1  0x14 (WB, RD), 0x18 (GC), 0x10 (NG)
0x08  u32      section 2
0x0C  u32      section 3
0x10  u32      end        == member length on 580 of 649
```

Four **offsets** where Platinum has four **sizes**, and the first section is the
map model — `BMD0` on 649 of 649 — where Platinum's first section is the terrain
block. That is not the same container with a word in front of it, the way
HeartGold's was; it is a different container that happens to hold some of the
same things.

**The per-tile record is twice as wide.** Section 2 opens `u16 width, u16
height` — 32 × 32, as in both Gen 4 games — and then carries **one `u32` per
tile**: 8192 bytes where Platinum and HeartGold both carry 2048. On 384 of the
649 members that section is exactly 8196 bytes and the grid reads cleanly; the
eight `RD`-tagged members carry 24580, three grids in one member. Over those 384
maps — 786,432 tiles — the values take 160 distinct `u32`, against Platinum's
120 distinct `u16` over all 666 of its maps.

**And walkability, the one layer that was free across Gen 4, is not free here.**
Collision is bit 15 in Platinum and bit 15 in HeartGold, set on 49.1% and 38.2%
of tiles. In Black, bit 15 is set on **0.0%** of them. Three bits sit at a
Gen-4-like density, and nothing distinguishes them:

| bit | tiles set |
|---|---|
| 0 | 41.3% |
| 16 | 47.2% |
| 23 | 52.4% |

Choosing one is a guess with two chances in three of being wrong, and being
wrong is a wall the player walks through or a floor they cannot stand on. No
source in this tree names any of the three. That is HeartGold's wall one layer
lower: there the solid/walkable split was free and only the *meaning* of a tile
was unnamed; here the split itself is unnamed.

Script commands cannot even be compared. The count above could be written
because both Gen 4 trees ship a dispatch table to count; Black ships none to
this repository. The answer is not "26 of 840 agree" — it is that one side of
the comparison does not exist.


## The verdict

There is no conversion. There is a *carry*, and it stops short of a region.

| layer | cost |
|---|---|
| matrix | free — parses as-is; one 202-entry over-read on the main-matrix path to fix |
| land-data container | ~20 lines: drop the `0x1234` tag word and the trailing section. Self-checking |
| walkability | free — collision bit 15 is identical |
| tile behaviour | 26 unnamed bytes over 10.4% of tiles, **no oracle**; plus 13.7% of tiles silently lose bits 8–14 |
| geometry and textures | carried, not converted — the map's own area record, texture set and models must ride with it |
| map props | ids need remapping across HeartGold's split building-model archives |
| map header | one field of eleven at the same offset; a new record, not a remap |
| scripts | **none.** 26 of 840 opcodes agree; the map arrives silent |
| text | 724 banks against 829, as the port already refuses |

A HeartGold map can be stood on and drawn without anyone writing a converter,
provided its own archives come with it. It cannot be scripted, its doors and
signs and warps do nothing, and a quarter of its per-tile meaning is either
unnamed or dropped on the floor. That is a diorama, not a region.

The real price of a region is the two tables nobody has: 26 terrain behaviour
bytes and 853 script opcodes, neither of which any decompiled source names.
Until one of those has an oracle, refusing the map is the honest answer, and
sprites — which have one, and are already proven through the port — are the
part of another game worth taking.

Black, layer for layer against that table: the container is a different shape
rather than four bytes off, the per-tile record is twice as wide, *walkability*
is one of three unnamed candidate bits rather than free, and there is no source
to check any of it against.

## The converter question

Answered 2026-08-18, and the answer is **no converter**. This client hosts what
its engine natively draws — Sinnoh — and everything past that is authored here.
Foreign cartridge content enters through one door, the engine port's own
`make port`, and only where it has an oracle. Sprites have one: the engine's own
loader reads the ported member back, which is why that import is built and
checked. Maps and text have none, so `mmo/tools/modport.sh` refuses those two
kinds **by name**, with the reason, rather than by not recognising them.

The option set was three and is two — host what is native, or author. Converting
was priced twice and neither price was payable:

* HeartGold: the container is twenty lines, the matrix and the collision bit are
  free, and then 26 terrain behaviour bytes over 10.4% of tiles and 853
  renumbered script opcodes have no oracle at either end. The map arrives
  standable and silent.
* Black: no Gen 5 source to read, a container that is not a shuffle away, a tile
  record of the wrong width, and walkability itself a guess between three bits.

A converter written against either is a table of guesses that compiles, and it
would fail *silently* — a wrong tile behaviour is not a crash, it is a map that
looks right and is not. It would also have to live in the engine port's own
`make port`, which this repository does not write, so its first cost is not even
ours to pay.

What that leaves is what already works: the engine's region, drawn by the
engine; a hub and bodies authored here as content packages; and foreign
*sprites*, which have an oracle and are already served over the player's image.

This reopens the day a source names what these bytes mean — a terrain-behaviour
enum in either Gen 4 tree, a Gen 5 decomp with a map struct in it, or a `--map`
recipe grown by the engine port. `tests/mapformat_test.sh` watches the first of
those on every run.
