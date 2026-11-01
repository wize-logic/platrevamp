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
import sys; sys.path.insert(0, "engine/pc")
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

**A REGION FITS INSIDE IT, AND BOTH OF THEM DO SEPARATELY.** That 30 is the
reason a port cuts rather than carries member 0 whole — and it is not the
reason a port cuts *per map*, which is what the first one did. HeartGold's
overworld holds both regions side by side, and each of them alone is well
inside the bound: measured over the cells whose owning header carries that
region's `regionNo`, and leaving out `MAP_HEADER_EVERYWHERE` — the sea, which
owns 291 of the 492 filled cells and spans the whole width of both —

| region | cells | rectangle |
|---|---|---|
| Johto | 99 owned, 224 in the rectangle | x 2..25, y 1..14 → **24 × 14** |
| Kanto | 102 owned | x 22..44, y 1..15 → **23 × 15** |
| both together | 201 | x 1..45 → 45 wide, past the bound |

So `portmap.py --region johto,kanto` cuts **one matrix per region** — Johto
24 × 14, Kanto 23 × 15 — and every outdoor map of each sits on its own, exactly
as every outdoor map in Sinnoh sits on Platinum's own member 0. They are one
PACKAGE and two matrices: one package because a package's appended members must
start at the built image's counts and run without a gap, and because the doors
between the two only work when both ends are in it; two matrices because
together they span 45 columns against the engine's 30. Crossing between them is
a matrix change, which is what a door has always been — of 1,317 carried doors
only **9** now lead outside the package. That is what makes a road out of a town a road: `FieldMap_ChangeZone`
reads the header under the player out of the matrix's own header grid as they
walk, so the grid carries the ids THIS PORT handed out. Cut each map into a
matrix of its own instead — which is what a single-map port has to do — and
every one of those roads is a wall.

Four of Route 27's cells fall inside Johto's rectangle and are left empty,
because HeartGold's own header calls that road Kanto. An empty cell has no land
data behind it, so there is nothing there to stand on; the server was told the
same thing on 2026-08-30 (`MovementService.isWalkable` had been treating a tile
with no record as one to allow, which is right for a GBA map carrying its own
block data and wrong for a plane with edges).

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
* high 16 bits: the byte length of a **fifth section**. Zero on 446 members; 8
  to 392 bytes, always a multiple of eight, on the other 230.

**That fifth section sits FIRST, before the terrain attributes**, which took
three corrections and is worth all of them. The third is the only one a player
could see.

The page first said it was appended after the BDHC. Locating `BMD0` and `BDHC`
by magic refuted that — `BMD0` lands where the old reading puts it on only 446
of 676 members, and where "somewhere before the model" puts it on **676 of
676**, with the BDHC ending exactly at the member length on all 676. The two
agree on precisely the 446 members whose fifth section is *empty*, which is how
the first reading survived: `sizes + 0x14 + (word >> 16) == member length`
holds either way, because a sum does not say where its terms sit.

But locating `BMD0` **pins the sum, not the order.** `terrain + props + fifth`
and `terrain + fifth + props` put the model at the same offset, so the magic
cannot separate them either — and the page's second claim, "between the props
and the model", was that mistake one layer down. What separates them is a field
*inside* one of the two sections. A map prop is 48 bytes beginning with a `u32`
model id into a 340-member archive:

| where the fifth section is assumed to be | members whose every prop id is in range |
|---|---|
| between the props and the model | 322 of 463 |
| **between the terrain and the props** | **463 of 463** |

So the order is terrain, fifth, props, model, BDHC. **An equation over sizes
cannot locate a section, and a section's magic cannot order the ones before
it** — only a field read out of a section can say where that section starts.

The section reads as runs of small `u16` ids in groups of four; its meaning is
**not established** — HeartGold's land-data manager is not decompiled, so
nothing names it, and it is dropped rather than interpreted.

Converting the container is therefore a byte-shuffle: drop the tag word, drop
the fifth section from the middle, keep the four sizes and four sections. Note
that it is *mandatory* rather than cosmetic — Platinum's loader reads the
header and continues from 0x10, so leaving the tag in place shifts every
section by four bytes.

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

So the remap is a table, not 26 guesses, and on 2026-08-21 it was written:
**`mmo/data/TERRAIN_MAP`**, generated by `tools/gen_terrain_map.py` from the two
enums and committed the way `ITEM_ICONS` and `TRAINER_GFX` are. It carries a
row for all 238 HeartGold values with the byte to WRITE in the Platinum map, so
a converter is a lookup with no rule of its own: 40 `same`, 2 `move`, 8
`alias-same` (spellings, each justified by both trees naming the same number),
6 `hgonly-inert`, 1 `hgonly-unsafe`, and the rest named by one end or neither.

Measured back over all 692,224 Johto tiles, **every byte Johto uses has a row**
and exactly one value is unsafe to carry: **0x2C**, `MAGMA` there and
`REFLECTIVE` here, 1,058 tiles — **0.15%** — which the table clears to `NONE`
rather than let it invent a behaviour. The six inert rows are led by `HEADBUTT`
at 9.89% of tiles, and 99.8% of those already carry collision, so the tree stays
solid and only the headbutt is lost.

The `map` refuse stands on the rest of this page — the header record, the
script vocabulary, the models — and no longer on this paragraph.

The paragraph this replaced, kept because the shape of the mistake is the
lesson: *"Neither decomp names a single terrain-attribute value. There is no
enum on either side, so a remap table has no oracle at either end: it would be
26 guesses about what a tile does."* It was measured on 2026-08-18 against
`decomp/`, the frozen submodules, 345 and 211 commits behind the trees the same
repo now reads. A measurement carries the date and the tree it was taken from,
and this one was right about the first and silent about the second.

### The two fields either side of the behaviour, measured 2026-08-22

The behaviour byte took a table. The other two fields of the `u16` took a
measurement each, and both came out in the port's favour.

**Bit 15 needs no conversion and no thought, and the reason is not that both
games set it — it is that both games mean the same by NOT setting it.** Deep
water is the case that would catch a wrong assumption, because a walker must
not stand on it and a surfer must:

| behaviour | Platinum passable / impassable | HeartGold |
|---|---|---|
| `WATER_SEA` (0x15) | 40,261 / 124 | 42,949 / 148 |
| `DOOR` (0x69) | 0 / 192 | 6 / 210 |
| `TALL_GRASS` (0x02) | 10,141 / 0 | 9,263 / 0 |
| `NONE` (0x00) | 251,625 / 330,825 | 328,005 / 191,427 |

Both games leave the sea *passable* and stop the walker on the BEHAVIOUR. So
the bit crosses untouched and a ported shore behaves like a Sinnoh one.

**Bits 8–14 are dropped, and that is a decision.** They are not collision — over
all 692,224 HeartGold tiles they are set on 94,434 PASSABLE tiles against 236
impassable ones — and they are not the BDHC plate index, whose count they exceed
on 166 of the first 300 members. Whatever they are, this game has exactly two
readers of a terrain word (`TerrainCollisionManager_CheckCollision`, bit 15, and
`_GetTileBehavior`, `TERRAIN_ATTRIBUTES_TILE_BEHAVIOR_MASK` = 0xFF) and neither
looks there. Carrying them would put a foreign number in a field the destination
declares unused, which is the same mine the lighting byte pair would be; the
converter masks the word to `0x80FF` and the ported member then has the same
shape as one of this game's own.

### What makes a tile water is a table, not a list of names (2026-08-22)

Bit 15 is not the only thing that stops a walker: a water tile has the bit
CLEAR in both games, and what keeps a walking player off it is
`MapObject_IsOnWater`, which asks two questions —
`sTileBehaviorFlags[behavior] & TILE_BEHAVIOR_FLAG_SURFABLE`, and whether the
behaviour is one of the three bridges OVER water, which are water only for
somebody underneath them and are walked across by everyone else.

The server was answering that from a hand-written list of four names, and a list
is not a table. Measured against the flag table over all 681,984 Sinnoh tiles it
was wrong in both directions:

* `SHALLOW_WATER` was in the list and the game does **not** flag it surfable, so
  the server refused **378 Sinnoh tiles** the client walks straight across.
* Ten behaviours the game DOES flag surfable were missing — `0x11`, `0x12`,
  `0x14`, `0x19`, `0x22`, `0x2A`, `0x50`–`0x53`. No Sinnoh tile uses one, which
  is why nothing had noticed; Goldenrod's six whirlpool tiles do, and three of
  them are reachable on foot.

`PlatinumNdsParser` reads the flag table now, minus the three bridges. The named
rows that remain say MORE than water — a waterfall is ridden down and climbed
up, which one name cannot express — and everything else is derived, so the two
halves agree by construction rather than by a list somebody keeps up.

## Tilesets and models — an id space, not a format

Both games pick a texture set through an 8-byte area record, and both carry map
geometry as NSBMD inside the land-data member and textures as NSBTX in a
separate archive. The arrangement is the same; the numbering is not: 75 area
records against 106, 74 texture sets against 106 (HeartGold's are `BTX0`, as
Platinum's are). Platinum's area record is `mapPropArchivesID`,
`mapTextureArchiveID`, an unused `u16`, `areaLightArchiveID`; HeartGold's
record is the same 8 bytes, and its fourth u16 was established from the
overlay asm on 2026-08-31: the LOW byte is the indoor flag
(`AreaDataManager_Alloc` branches its build-model pair on it) and the HIGH
byte picks the light schedule (`AreaDataManager_GetAreaLightArchiveID`:
0 to `area01light`, 1 to `area00light`, 2 to `dun20_01light`, anything
else to `area00light`, through the filename table at `sAreaLightFilePaths`).

### Lighting crosses as the source's own files (2026-08-31)

Both games drive day and night from the same ASCII template text (time
windows, four lights, diffuse/ambient/specular/emission), HeartGold from
five loose `data/*light.txt` files and Platinum from members of
`data/arealight.narc`. The bytes parse identically, so the porter appends
the source's files as new members (base 4) and writes each ported area's
`areaLightArchiveID` from the source record's own pick. The earlier
substitution of Platinum's outdoor file was measured wrong: after dark
its template painted HeartGold's land materials pastel teal while the
props kept their colors.

Building models diverge structurally: Platinum has one archive of 590,
HeartGold has two of 340 and 222 with separate `matshp.dat` files. A map prop
in a HeartGold map indexes into one of those two, so a prop id means nothing
until it is remapped — or until the whole archive rides along with the map.

### There are TWO prop archives, and the texture set says which (2026-08-22)

HeartGold keeps the buildings a map is seen from OUTSIDE in `a/0/4/0` (340
models) and the furniture a room is seen from INSIDE in `a/1/4/8` (222). The same
small number means a different model in each, and the porter read every map out
of the first one -- so Goldenrod's Pokemon Center was furnished with gym walls
and gate posts, which is what its ids mean over there.

**No field of the 8-byte area record says which.** Counted over the 454 maps that
one archive covers, the record's third `u16` predicts it on 414 and the map type
on 388. Neither is a rule.

The area's own PROP TEXTURE SET is. A prop's materials are bound from it and a
name that is not there draws with whatever is at texture address 0, so the
archive a map's ids belong to is the one whose models that set can dress. Read
the Pokemon Center's ids out of the buildings archive and 21 of the 22 names come
out missing; read them out of the furniture archive and all 18 are there --
`counter_pc04`, `pc_door01`, `pc_esca`, `pc_moni`, `d_mat01`. Over every map with
props: **153 are covered by the buildings archive alone, 301 by the furniture
archive alone, 1 by both and 2 by neither.**

So `portmap.py` tries both and takes the one that resolves, and refuses when
neither does -- because neither resolving is precisely the state that furnished a
Pokemon Center with a gym. A model id is meaningless without its archive, so the
renumbering table is keyed by the pair.

### The prop texture set is BUILT, not copied (2026-08-22)

568 of Platinum's 590 prop models carry a `TEX0` of their own, and so do all 339
of HeartGold's -- every one of them covers its own materials. But this game
binds the AREA's set over each of them and a material whose name is not in it
draws with whatever is at texture address 0, so the shared set is what a prop is
actually drawn with. HeartGold does not work that way; its shared sets are an
override over models that are already complete.

Goldenrod got away with it. `a/0/7/0[4]` holds all 42 names its buildings ask
for, so copying it worked. Its Pokemon Center did not: `a/0/7/0[24]` holds ONE
of the 22 names its furniture asks for, **no member of that archive holds more
than 16 of them**, and the room came out as white boxes. There is nothing to
copy, so `tools/nsbtx.py` builds the set: the union of the source area's own and
every carried model's `TEX0`, with the image and palette data copied byte for
byte and only the offsets rewritten -- which is what lets it carry the A3I5 and
A5I3 textures the engine's own `nitrobtx pack` cannot re-encode.

The one part that is not a copy is the name dictionary, because a dictionary of
16 or more entries is looked up through a patricia tree
(`NNS_G3dGetResDictIdxByName` scans linearly below that). The builder is the
engine's own `tools/nitrobtx/src/ns/resource_tree.c` translated, and it is held
to the cartridges: rebuilt for all 259 texture sets in the two games' prop
archives, every name in every one of them looks up to its own index. Each set
the porter writes is then looked up the same way before it is written.

**A carried building must still be in the area's preload list** (2026-08-22).
`AreaDataManager_Load` walks the preload list in `area_build.narc`, reads each
model, and calls `Easy3D_BindTextureToResource(model, mapPropTexture)`. A model
that arrives some other way is never bound and draws with whatever is at texture
address 0.

The second list is `.cooked/generated/extra_props.txt`, and what it buys is not
loading — it is the MATERIAL-SHAPE lookup. `build_model_matshp.dat` holds 590
locator rows, one per model this game shipped, and `MapProp_GetMaterialShapeIDsCount`
indexes it by model id; an appended id reads off the end and the field hangs on
the first draw. `MapProp_IsCookedExtra` returns count 0 for a listed id, which
sends the prop down `Easy3D_DrawRenderObj` — the whole-model path — instead.

So an appended prop belongs in the preload list, which textures it, and the
material-shape lookup has to stop reading past its own table. Goldenrod's 31
models want 87 texture names and every one of them is in the texture set carried
beside them.

**`extra_props.txt` is the wrong list for a port, and a second map is what
showed it** (2026-08-22). It is a guard AND a load: `MapProp_IsCookedExtra`
returns count 0 for a listed id, and `AreaDataManager_Load` walks the same list
on EVERY map load and reads each id into the field heap. That is right for an
authored prop, which is in no area's preload list and would otherwise never
arrive, and wrong for a ported one, which is in one. With a city and one room in
a package it loaded both maps' props on either map — 49 models where 31 fit —
and the field heap ran out under the first field effect
(`FieldEffectManager_LoadModel`).

The table grows instead. `build_model_matshp.dat` is `u16 locatorCount, u16
idsCount` then a `{count, index}` locator per model and the ids behind them; it
is opened with `FS_OpenFile`, which is the call that asks `pc_modfs`, so a
package can replace it. The appended rows are `{0, 0xFFFF}` — not an invention,
but the row this game already writes for a model with no material shapes.

## Events — the same container, and three fields that are not

A zone_event member is four counts and four arrays, interleaved, and it holds
everything on a map that is not scenery: the people, the signs, the doors and
the coordinate triggers. Measured 2026-08-22, and it is the one layer of this
that costs nothing at all.

**The two loaders are the same walk.** HeartGold's `MapEvents_ComputeRamHeader`
reads a count, points at that many records, reads the next count; Platinum's
`MapHeaderData_ParseEvents` is the same thing written as a macro four times.

**And the four structs agree field for field.** Not "the same size" — the same
fields in the same order:

| | HeartGold | Platinum | bytes |
|---|---|---|---|
| sign | `scriptId, type, x, z, y, dir` | `script, type, x, z, y, playerFacingDir` | 20 |
| person | `id, spriteId, movement, type, eventFlag, scriptId, facingDirection, param[3], xRange, yRange, x, z, y` | `localID, graphicsID, movementType, trainerType, hiddenFlag, script, dir, data[3], movementRangeX, movementRangeZ, x, z, y` | 32 |
| warp | `x, z, header, anchor, y` | `x, z, destHeaderID, destWarpID, unused` | 12 |
| trigger | `scriptId, x, z, w, h, y, val, var` | `script, x, z, width, length, y, value, var` | 16 |

So the container needs no conversion. Three FIELDS do, and each is a number in a
table the two games do not share:

* **The sprite.** HeartGold's `spriteId` indexes its own overworld cast, and a
  carried number draws whichever Sinnoh person holds it. See below.
* **The hide flag.** Both games create an object only when its flag is CLEAR
  (`MapObject_CreateFromObjectEventWithId` there, `MapHeaderData`'s creator
  here), and the flag numbers are the source's. Carried, they would hide and
  show people at random. See "The scene a port carries" below. The one flag
  that crosses is a CLOCK flag: one the map's own arrival script sets or
  clears by the hour, which the fold lowers onto this game's map-local flags
  (1..64, memset on every map change before the arrival script runs -- see
  `Fold._clock_flags` in `tools/portscript.py`). The person wears the same
  local number, and the map's arrival table carries the one entry that runs
  the folded script. Routes 34 and 35 put an officer out after dark and Route
  39 takes its Miltank in; those were the day cast all day until 2026-09-02.
* **The script.** Nothing runs, so a person gets script 0 — the one do-nothing
  script the porter writes beside the map. NOT 0xFFFF, which both games read as
  "no script": in Platinum an object with no script is created *without asking
  about its hide flag at all*, which is a different object.

A TRAINER is the exception to the script rule, because a trainer's script id is
not a map-local one. Both games turn `3000 + trainer - 1` — or 5000, for the
second half of a double battle — into a trainer number and run a common script
of their own off it, and both games' own constants say those two numbers
(`_std_npc_trainer` and `_std_npc_trainer_2` there,
`SCRIPT_ID_OFFSET_SINGLE_BATTLES` and `_DOUBLE_BATTLES` here). So a person whose
trainer `tools/porttrainers.py` carried keeps their trainer type — their sight
range — and gets the id their NEW trainer number names. One this run did not
carry has their trainer type zeroed like everybody else and stands there.

The coordinate triggers are still dropped whole.

### Items on the ground -- this game's routine, the cartridge's item (2026-09-02)

An item ball is the third object both games inherited from Diamond unchanged:
sprite 87 in both, and a script that is 7000 plus an entry of one bank
(`scr_seq_0141` there, `scripts_visible_items` here) where every entry is the
same stub -- the item into VAR_0x8008, the count into VAR_0x8009, a jump to one
shared tail that asks the bag, hands the item over, prints the line and deletes
the ball, setting the ball's own hide flag on the way out (`RemoveObject` is
`MapObject_SetFlagAndDeleteObject`). A hidden item is a bg event of type 2 whose
script is 8000 plus an index into a table the GAME compiles in (`GetHiddenItem
Params` there, `ScriptManager_SetHiddenItem` here) and whose flag is that index
off a base. HeartGold places 264 balls and 241 hidden items on the maps this
port carries; until 2026-09-02 the balls stayed home and a hidden item's tile
was a type-2 event with script 0, which the engine asks a flag about that its
arithmetic cannot name (`Script_GetHiddenItemFlag(0)` is a flag past the array,
an assertion on the A press).

They cross as DATA, and the routine is this game's own. `tools/portmap.py`
(`item_banks`) copies the two banks' bodies out of the destination image
verbatim -- every jump in a script is relative to itself, so a body can sit
anywhere -- and writes one stub per HeartGold entry in front of each: 255 ball
stubs read off `scr_seq_0141` (each is checked to be the stub shape jumping to
the one tail), 231 hidden-item stubs from `mmo/data/HIDDEN_ITEMS`, the generated
copy of that game's compiled table (`tools/gen_hidden_items.py`, two oracles:
the C table and the script's own name, which ends in the item). The package
registers both as script banks the way it registers the common bank
(`.cooked/generated/std_banks.txt`, three rows now), printing from this game's
own item text banks, so "found a Potion!" is the line this game already has for
it. A ball's object row keeps sprite 87 (native, like the boulder and the rock)
and has its script rebased onto the ball bank; a hidden item's bg row keeps
type 2 and has its script rebased onto the hidden bank.

THE FLAG had nowhere to live, and that is the one real change. This game's
2,912 flags are all spoken for and a HeartGold ball's number would land on a
Sinnoh trainer's or hidden item's, so the client grows `VarsFlags` by a third
band above the ported trainers' -- HeartGold's whole item band, 0x320
(HIDDEN_ITEMS_FLAG_BASE) to 0x520 (past FLAG_HIDE_ITEMBALL_T26_TM57), 512
flags carried at the same offsets (`mods/platrevamp/patches/include/
vars_flags.h.patch`, PLATREVAMP_PORTED_ITEM_FLAGS_START = 3840; `MMO_SCRIPT_FLAG_
MAX` in game.h moves with it and `tests/mapformat_test.sh` holds the porter's
number, the patch and the two HeartGold ends together). A taken ball is then a
flag like any other: the shadow diff reports it with the story (op 0xCB), the
server records it, the next join seats it, and the object creator finds it set
and does not build the ball. The hidden bank's base is derived rather than
chosen: the engine turns a hidden item's script id into its flag by arithmetic
(script - 8000 + HIDDEN_ITEM_FLAGS_START, in the two places that ask whether it
is still there), so the ported ids sit where that sum lands on the band --
11110 up, for a HIDDEN_ITEM_FLAGS_START of 730. The bag write itself is what it
already was for a Sinnoh ball: the engine's `AddItem` lands on the display bag,
`platrevamp_bag.c` reports the delta, the server grants it or refuses it
(`onBagDelta`, the items allowance, the key-item rule).

Left behind on purpose: the seven ball-shaped objects whose script is a map's
own (Oak's three starter balls, the Cherrygrove trio's, one in the Ruins),
which stay ordinary people; and the apricorn trees, whose routine wants the
Apricorn Box and five commands this game has no body for.

### A gift is this game's own routine too (2026-09-02)

A person who hands the player an item calls one of two routines of HeartGold's
common bank -- `std_give_item_verbose` (2033, 51 sites) or
`std_obtain_item_verbose` (2008, 12) -- after `GoToIfNoItemSpace`, which is
`HasSpaceForItem` into VAR_RESULT and a jump on zero. Both routines read the
item from VAR_0x8004 and the count from VAR_0x8005, give, play the pocket's
fanfare and print the two lines, and every branch inside them is a runtime one
(which pocket, one or many). A fold cannot keep those, and a folded question
answers zero, so every gift used to fold into its own "the bag is full" line.
This game has the same routine with the same two variables
(`CommonScript_AddItemQuantity` 2044, and 2016 for the variant that waits on the
button as 2008 does), so the call is rebased onto THIS game's id and the
engine's own common bank answers it at runtime -- real pocket, real plural,
this game's own text -- while the caller's two SetVars cross as they always did
(a special var is written at runtime). HasSpaceForItem is the one question
answered yes: the bag is the server's and its answer comes back with the delta
(`portscript.STD_TO_PL_COMMON`, `ANSWER_YES`). Filmed in the Route 32 Pokemon
Center: the fisherman's "did you feel like you wanted to try", yes, "SEAM
obtained the Old Rod!", "put the Old Rod in the KEY ITEMS Pocket", and his
three lines about the "!" after. 31 calls cross on 28 maps. Two more things
rode along: `GiveItem`/`TakeItem` pair with this game's `AddItem`/`RemoveItem`
and `ItemIsTMOrHM` with `IsItemTMHM` (the same three operands, read in both
bodies), and a walk now remembers the flags it set itself, because three
Kanto leaders set the "handed over the TM" flag and test it a few lines later
to pick the goodbye, and a fold that answered "still clear" looped.

### An Apricorn tree asks the server, and a fill brings its items (2026-09-02)

HeartGold's Apricorn tree is one script for all 31 objects
(`std_apricorn_tree`): the object's first data word indexes a table compiled
into the game (`sTreeApricorns`, `src/apricorn_tree_sys.c`) that says which
fruit grows there, and the routine asks whether the Apricorn Box is in the bag,
whether the tree has fruit today, and gives it with the lines of `msg_0023`.
Neither question folds and the fruit did not exist here, so two things cross.
First the items: this game's item table stops at 467 and HeartGold's runs to
536, and `tools/portitems.py` appends the 69 rows past 467 out of HeartGold's
item archive and their icons out of its icon archive to the package's copies
of this game's, and grows the four item text banks (391..394) from HeartGold's
own 221..224 -- every pairing under two oracles first (the shared 1..467 range
agrees row for row bar 8 known Gen 4 edits and icon for icon bar 7; a text bank
pairs only where 300 of the shared names agree with a margin of 200 over the
next). The package's `items_fill.txt` and the generated `mmo/data/ITEM_FILL` list
them; `mods/platrevamp/src/platrevamp_items.c` in front of `Item_FileID`/`Item_Load`
reads an id past 467 from the package, and `gen_idmap_items.py` puts all 69 on
the client's shared-id map. Then the tree: the porter writes a bank in this
game's opcodes against HeartGold's own text member (`portmap.apricorn_bank`,
a `std_banks.txt` row at 23000: entry 0 the press line, 1 "There are no
Apricorns.", 2 the no-box line, 3..9 the seven fruit with fanfare and the box
line) and routes every tree to entry 0; the client sends the tree's index up
on the underground-talk opcode (kind 9) when that entry starts and plays the
entry the verdict (kind 10) names once the field is free; the server keeps a
tree as an npc row marked `apricorn:<index>:<kind>` (`PortedTerrainParser`,
off the same table and `constants/apricorns.h`), takes the one the player
faces, checks the box and the day's record per character, gives the fruit
and answers (`ApricornService`). Proven on the live server on Route 29: the
four lines and the fanfare, a Grn Apricorn in the bag, "There are no
Apricorns." on the next press.

### What a field move meets: the rubble, and the tree a Headbutt shakes (2026-09-02)

A breakable rock on a ported map runs THIS game's own smash routine (the
field-move ids cross as they are), but HeartGold's rock asks
`RockSmashItemCheck` afterwards -- the map's rock-smash encounter, else an item
out of the rubble -- and its trees answer a Headbutt this game has no routine
for. Both rolls are the server's, because the encounter is and so is the
record of which rock or tree the player faces. The rock: the generator keeps
a `std_field_rock_smash` object as an npc marked `rock` (its `FLAG_MAPTEMP_*`
flag is the visit's own smashed record, not a story hiding it), reads the
map's odds and item table out of HeartGold's `a/2/5/3` archive (one four-byte
record per header: the chance in a hundred, then which of three tables) and
the tables themselves out of `src/field/rock_smash_item.c`, taking the
`#ifdef HEARTGOLD` branch, into `MapDef.rubble`; the rock-smash table's two
slots roll 80/20 as the source does (they rolled a rod's weights before). The
tree: `files/arc/headbutt.json` is one entry per header, three six-slot tables
and the trees as groups of tiles, and it crosses as three encounter methods
(`HEADBUTT_COMMON`, `_RARE`, `_SECRET`, weights 50/15/15/10/5/5, a listed tree
always answering) plus `MapDef.headbuttTrees`; which table a tree rolls is
the source's own rule (`Headbutt_GetTreeType_Regular`: the count of regular
trees picks one of five lookup tables read out of `src/field/headbutt.c` into
the generated `HeadbuttLuts`, the trainer id's last digit a row, the tree's
index a column), with the character id's last digit standing in for a
trainer id this server does not keep. On the wire the smash and the headbutt
are two more kinds of the underground-talk opcode (11 and 13, no payload:
the rock or tree is the one faced) and their verdicts two more (12 and 14:
nothing, a battle on its way, or an item with its id), routed to
`FieldEncounterService`. On the client the lines are another generated bank
in this game's opcodes against HeartGold's own field-move text
(`portmap.fieldmove_bank`, a `std_banks.txt` row at 24000, msg_0211: entry 0
the press on a tree -- the question, "used Headbutt.", the cut-in, the shake
-- and entry 1 "was in the rubble!" handed to this game's own obtain routine
with the item in VAR_0x8004); the A press on a tile of HeartGold's HEADBUTT
behaviour (0x06, carried as it is) or of its all-trees land member starts
entry 0 (`platrevamp_fieldmove.c`, beside the honey tree in `field_control.c`);
the shake is HeartGold's own effect derived onto this engine's obstacle
animation as its fourth kind (`platrevamp_headbutt_effect.c`: its model and two
animations appended to `graphic/hiden_effect.narc` and named in
`field_effects.txt`, the camera jolted half a tile toward the tree, this
game's wall-bump sound for a thud it does not have); the report goes up the
moment the obstacle animation starts (`scrcmd.c`); a battle that arrives while
the routine still plays is held until the field is free
(`platrevamp_encounter.c`), and the badges the server states are seated into
TrainerInfo at the join, which this engine's own routines ask before every
rock. Proven on the live server: a Headbutt on Route 29 answered by a
Hoothoot out of the common table, and a Rock Smash in the Dark Cave.

### The story's end is the world's default (2026-09-02)

The owner's word: a visitor's Johto and Kanto exist as if the story had been
cleared -- no grunt on a gym's doorstep, no guard on a door, nobody waiting for
a scene that will never come. Until then the fold and the arrival scenes ran
on a save never played, and `mmo/data/MAPWALLS` was the hand that moved the story's
walls, twelve rows of it.

Nobody has a cleared save to read, so `tools/gen_storyend.py` derives the end
state from the scripts and writes `mmo/data/STORYEND` (115 variable rows, 387 flag
rows), under rules chosen so that a doubtful case rests where the old premise
left it. HeartGold tells its story in variables (`Compare VAR_x, n` at 4,907
sites; no talk script reads a flag) and a scene's variable climbs, so a
variable that only climbs rests at the highest value any `SetVar` gives it,
and one the scripts ever reset to zero rests at zero (61 of them, a scene's own
switch). Flags only hide people. A flag a story scene sets and never clears
rests set; cleared and never set, clear; written both ways, set if it hides a
person (an actor who appears for a scene and leaves) and clear otherwise (a
scene's own marker). The arrival scripts come second: they re-decide their
own map's flags on entry and disagree with each other on purpose (Goldenrod's
clears a takeover flag its Radio Tower's sets, each for its own grunts), so a
flag a scene writes is the scenes' alone and a flag no scene writes is the
arrivals' under the same rules; a fixed point over all of them never settles,
which was measured before the rule was chosen. Per-character records keep the
new-game value by name -- gifts taken, dailies, the items on the ground,
trainers beaten, map-temporaries; a Pokemon the story stages a fight with is
NOT exempt, because a cleared story has fought it (the register's front 10
stands each one again under a gate of the server's own). `std_init`'s 143
new-game hides are the baseline a row is measured against. `CheckBadge` and
`CheckGameClearFlag` answer yes.

Three readers, one premise: `tools/gen_mapscenes.py` runs every map's arrival
script from `std_init` plus this (and writes each `mmo/data/MAPSCENES` row as only
the flags the map's own people carry, since the cleared story sets some four
hundred), `tools/portscript.py` folds every talk script against it
(`Fold(story=...)`, threaded through `convert`), and the server's
`PortedTerrainParser` keeps a trainer unless `MAPSCENES` or `MAPWALLS` hides
them, where it used to drop every flagged trainer outright. `MAPWALLS` is two
rows now: the Route 36 Sudowoodo, which the credits script stands back in the
road, and Mahogany's east-edge man, whose flag no script sets.
`tests/mapformat_test.sh` regenerates `STORYEND` beside `MAPSCENES`.

Two of those rules were wrong on the owner's first play of it (2026-09-02).
Badges are the CHARACTER's, not the story's: `CheckBadge` is a runtime read
now (below), and only the arrival scenes still read every badge as held. And
the daily flags are a range, not a name: `DAILY_FLAG_BASE` and
`NUM_DAILY_FLAGS` in flags.h, memset by `ClearDailyFlags` at the turn of the
day -- the lottery's two are `FLAG_UNK_AA5/AA6` and rested set, telling every
visitor they had drawn already. The range is per character.

### A ported script keeps a runtime branch (2026-09-02)

The fold was a straight line: every question answered at cook time, one arm
walked, the other gone. That is right for the story and wrong for the
character -- a badge held, an item in the bag, money enough, a Pokemon picked
from the party are the player's, and a script that asks them has two honest
arms. So `portscript.py` keeps those. A runtime read in `LIVE_DEST` (each
paired by body with this game's command: `CheckBadge`/`CheckBadgeAcquired`,
`HasItem`/`CheckItem`, `HasEnoughMoneyImmediate`/`CheckMoney`,
`GetItemQuantity`, `GetPartyMonSpecies`, `PartyMonIsMine`/
`CheckIsPartyMonOutsider`, `GetPartySelection`/`GetSelectedPartySlot`) is
emitted as itself and its answer marked live; the `CompareVarToValue` on a
live var crosses as the compare, the `GoToIf` behind it becomes a mark, and
the taken arm is folded as a tail past the entry's End with the walk's state
copied, each arm getting the box repair and the yes/no and fight lowerings of
its own. Four forks an entry. Two premises beside it: a `HasItem` about a KEY
item folds to yes (the story's end holds every one -- the Pass, the
SquirtBottle), and the thirty-two map-local temps at 0x4000 are scratch the
fold tracks the way it tracks the specials (both games memset them per map
change; HeartGold's `VAR_TEMP_x4000` is this game's). A list menu
(`MenuInitStdGmm` with `MenuItemAdd` rows) answers the row whose Case opens a
mart -- the mart's own buy/sell/cancel menu, where BUY is the shop screen
that carries all three -- and any other list its LAST row's value, the way
out, where it answered the first and sold the first thing on the counter
unasked (the last-row rule alone sent every mart down its cancel arm, which
refuses on a helper line: measured the same day). On a ported map the engine's badge command answers from the server's
world state (`platrevamp_ported_badge`, the region's sixteen after Sinnoh's
eight), because TrainerInfo's bits are Sinnoh's.

A warp crosses too: both games' `Warp` carries a source header and a tile of
that map's matrix, and the fold rewrites the header to the package's and the
tile into the region's cut-out (`maps=`, what `convert_events` does to every
door), refusing one that lands outside. `MovePersonFacing` -- this game's
`SetPosition` -- has its tile rewritten the same way. The magnet train's ride
(`MagnetTrainRide`: the far platform's header and tile; its picture is an overlay
in asm this port does not carry) lowers to a fade, the warp and a fade back,
which is the shape both games' station scripts put around their own warps.
The S.S. Aqua's boarding at Olivine (`ShipVoyage` with port 0: the deck's
header and tile, five operands as wide as this game's `PlayBoatCutscene`)
lowers to the ship home to Canalave, exactly Platinum's `TakeShipToCanalave`:
the deck is a cabin whose exit is `MoveWarp`, which nothing pairs, and
Olivine's harbour is where Johto meets the sea to Sinnoh. Vermilion's boarding
still refuses. The trip the other way is Eldritch's (`platrevamp_ferry.c`), and
the server takes both landings (`SeaLanes.kt`).

The train needs one more thing: its two platforms are run by FRAME TABLES over
story vars (`VAR_UNK_411E`, `411F` -- set at the gate, cleared by the ride),
and a visitor's world keeps no story var. The cook carries those four tables
(`portmap.TRIP_VARS`) with the condition rewritten to one that always holds,
`VAR_TEMP_1` against itself: a var against itself because the engine reads
both halves of a row through `FieldSystem_TryGetVar`, and `VAR_TEMP_1` rather
than `VAR_TEMP_0` because the parser reads a row's first BYTE before its first
word and calls a zero the end of the table (0x4000's low byte is zero; the
platform stood silent on it). The boarding platform is only reached by the
stairs and the arrival platform only by the train, so always is what the
source's state machine said on every entry that matters. The concourse stairs
are `TILE_BEHAVIOR_WARP_STAIRS_WEST` in both games' tables (0x5F; behaviours
are not renumbered between them) and are taken by pressing west on them.

The animation rows carry the source's own deferred bit now: this client has
64 animation slots (`map_prop_animation.h` patch) and skips a row past them,
so a HeartGold area's 31 ambient rows load and the mart sign turns.

### The card shows HeartGold's LEAGUE BADGES page (2026-09-02)

This game's badge case draws eight badges as sprites over a lid that opens:
one sheet (`graphic/trainer_case.narc` member 33, 1D-mapped in 128-byte char
units), a cell bank, and one palette member a badge holding four blocks of
dirt. HeartGold's card has no case: its bottom screen is the LEAGUE BADGES
page (`a/0/4/9` tiles 43, screen 52 with both regions' bands or 51 with
Johto's alone, palette 28 -- `TrainerCardMain_LoadBgGraphics` loads them on layer 2), the
sixteen gym leaders' faces always in colour, and a badge sprite stood on each
face whose badge is held (`TrainerCardMain_CreateBadgeSprites`: char 46, palette 30 with a block a
badge, cell bank 58 with fourteen spinning frames a badge, animations 59 with
a sequence a badge, and a table of sixteen sprite centres at 0x021E801C).
A ported region's card shows that page: `tools/portmap.py` (`card_page`)
appends the seven members as they are (66 up) and names them in the
package's `card_badges.txt` (`<key> <member>`: `page_tiles`, `page_screen`,
`page_palette`, `badge_char`, `badge_pal`, `badge_cell`, `badge_anim`),
which `mods/platrevamp/src/platrevamp_card.c` reads. The case's loader then draws
the page on its own bottom layer, hides the lid and its button, and takes no
touch (`patches/src/applications/trainer_case/main.c`); its sprite loader
takes HeartGold's four badge members in place of its own and stands sixteen
sprites, each on its own sequence's front frame, shown where the world state
holds the badge (`patches/src/applications/trainer_case/sprites.c`); this
game's eight badge records are left empty so no dirt is drawn over
HeartGold's palettes (`patches/src/trainer_case.c`). The same formats read
in the same char units on both sides, which is why nothing is converted. The
badges are the server's: `Badge` is three regions of eight (Sinnoh, then
HeartGold's `badge.h` order), a ported leader awards theirs on a win
(`TrainerDef.badge`, read out of the gym scripts' `GiveBadge` by map area),
and the wire lists every region's.

### Movement types — a shared table, and the evidence is 2,667 objects

An object's movement type is the standing order the engine gives it, and only
one of the two trees names them: Platinum has 69 in `generated/movement_types.txt`
and HeartGold's decomp leaves them as integers. That is the shape of the script
problem, so it was measured rather than assumed.

The test is that a movement type PREDICTS a facing. Counting every object event
in both games — 3,555 in Sinnoh's `res/field/events/*.json`, 2,667 in Johto's
`files/fielddata/eventdata/zone_event/*.json`:

| value | Platinum's name for it | Johto's facings |
|---|---|---|
| 14 | `LOOK_NORTH` | dir 0 on 133 of 134 |
| 15 | `LOOK_SOUTH` | dir 1 on 440 of 449 |
| 16 | `LOOK_WEST` | dir 2 on 122 of 125 |
| 17 | `LOOK_EAST` | dir 3 on 156 of 159 |
| 6 | `LOOK_NORTH_AND_WEST` | dirs 0 and 2, nothing else |
| 7 | `LOOK_NORTH_AND_EAST` | dirs 0 and 2 and 3 |
| 8 | `LOOK_SOUTH_AND_WEST` | dirs 1 and 2, nothing else |
| 9 | `LOOK_SOUTH_AND_EAST` | dirs 1, 2 and 3 |
| 4 | `WANDER_NORTH_AND_SOUTH` | dirs 1 and 0 lead |
| 5 | `WANDER_WEST_AND_EAST` | dirs 2 and 3 lead |

Four names each predict a different one of four facings, on 851 objects, and the
pairs and the wanders fall out the same way. **No Johto value is past Platinum's
table** either. So the movement type crosses unchanged, and unlike a shared
macro name this rests on a number one end names and the other end's data
confirms.

### Movement actions: 113 against 154, and the eight past the shared set

An `ApplyMovement` block is a list of `(action, count)` halfword pairs closed
by 254, in both games, and the actions inside it are their own table: the
source dispatches 113 (`gMovementCmdTable`, asm/map_object_movement_tables.s) and this
game 154 (`gMovementActionFuncs`, src/unk_020EDBAC.c). Both trees name them
in a `movement.inc`, and `tools/gen_scripts.py` pairs them by macro name into
`mmo/data/MOVEACT`: **105 pair, 0 through 104, and every pair is the same number
on both sides.** Two of those are paired by hand with their bodies read
(`NurseJoyBow` is `PokecenterNurseBow`: anim group 9, eight frames, turn
south; the emote at 103 is one routine with each game's own picture at index
1), and a counting name (`MoveAction_105`) is vetoed the way `LinkSyncClearPackets` is
for commands, because that is exactly where the numbering stops agreeing:
**the source's 105..112 are the legendary beasts' leaps** out of Burned
Tower, Route 42, Cianwood and Vermilion, two arcing hops each, up to five
tiles in fifteen frames, with the jump sound, and this game's 105..116 are
one-tile stair slides. `tools/portscript.py` lowers each leap to the jumps
this game has, tile for tile and facing the way the source faces at the end
of the hop (`JumpFar` is two tiles in sixteen frames, `JumpNearFast` one in
eight), so the beat runs long and the landing is exact; an action off the
source's own table refuses the whole entry. Measured over both regions after
the fold: the 745 blocks that reach the package use 0..104 only, so nothing
shipped moved: the scenes with the leaps all sit behind story flags
`mmo/data/STORYEND` says are set. `tests/fold_probe.py` folds one block of each
kind and holds the table to every row under the source's count.

### People — the art rides along, and two things have to agree first

The two games number their overworld cast differently, so a `spriteId` cannot
cross. What CAN cross is what it points at: overworld art is
`data/mmodel/mmodel.narc` in both, a person is an NSBTX of sixteen 32x32 frames
and one palette in both, and Platinum's port already knows how to be handed one
— `pc_modfs_billboard_nsbtx` answers a gfx id the four overlay005 tables do not
have by cloning the youngster's renderer and reading the NSBTX named in
`.cooked/generated/billboard_gfx.txt`. That is the path an authored person
already takes; a ported one takes it too.

**Since 2026-08-26 a row may also name its own renderer**, because a person is
not the only thing that can be appended. A `billboard_gfx.txt` row is
`<gfx> <nsbtx> [model] [seq]`, and a row that names the last two gets a
billboard model and a frame sequence of its own instead of the youngster's — a
follower Pokemon is 8 frames and two palettes where a person is 16 and one, and
31 of them are 64x64. A two-column row still means exactly what it meant, which
is what keeps every package written before those columns drawing unchanged, and
`tests/billboard_test.sh` measures both against the rasterizer's own polygon
list rather than against a log line.

**`mmo/data/SPRITES` is the lookup and the cartridge is the check.** HeartGold's own
headers name the sprite ids (`constants/sprites.h`, 917) and the archive members
(`constants/mmodel.h`, 847), and 832 names appear in both. That is one oracle. The
second is inside the member: an mmodel NSBTX's TEX0 names its palette after the
sprite, so member 124 calls its palette `gswoman2` exactly as `MMODEL_GSWOMAN2`
says it should. The porter reads the member out of the player's image and
refuses a sprite whose two answers disagree.

Worth knowing, and it is why a carried member is not a duplicate: 106 internal
names appear in BOTH games' archives and **97 of those members are byte-identical**.
The cast the two games share is literally the same art. Goldenrod's six —
`gswoman2`, `gsoldman1`, `gsboy1`, `gsmiddleman1`, `gsgirl1`, `rocketm` — are
not among them, which is why they are carried.

One thing an appended person needs that is not art: a place in
`fielddata/mm_list/move_model_list.narc`. That member is the list of gfx ids the
map preloads and it SIZES the billboard resource heap — `ov5_021ECE40` takes
`count + 3` — so a ported map writes its own rather than borrowing a Sinnoh
member sized for a different cast.

### The scene a port carries

Every one of Goldenrod's 21 people carries a hide flag, so "drop the flag and
spawn everybody" puts twelve Team Rocket grunts in a peaceful city. The map's
own arrival script is what decides, and `mmo/data/MAPSCENES` is that script read:

```
scr_seq_T25_018:
    SetFlag FLAG_HIDE_ROCKET_TAKEOVER_1 .. _5
    Compare VAR_SCENE_ROCKET_TAKEOVER, 0
    GoToIfNe ...
    ClearFlag FLAG_HIDE_ROCKET_TAKEOVER_2
    ClearFlag FLAG_HIDE_ROCKET_TAKEOVER_3
```

Run with every variable at zero — a save that has not played the story — flags
1, 4 and 5 stay SET, and those are the twelve grunts. Seven townspeople and one
woman remain. The script pairs that woman with a second one **on the same tile**
under a different flag, so the evaluation putting exactly one of them there is
its own confirmation.

`tools/gen_mapscenes.py` is an interpreter for the arrival-script vocabulary
and **not** a script translator. The save it runs on is the one a new game
starts from — `std_init` (script 9600) sets 140-odd hide flags before the
player takes a step, and every arrival script runs after it — with every
variable zero and every question the script asks the save answered the way an
unplayed save answers it: no badge, no phone book, no party, no clock (the
generator lists each read it answers, and why). It follows `Call`, tracks the
variables a script sets, resolves a shared `std_*` entry through
`sScriptBankMapping` the way `script_manager.c` does, and carries `HidePerson`
as a person deleted by number. A map whose arrival script does anything else —
plays a scene on the doorstep, warps the player on — is written down as `?`
and its port carries only the people no flag hides. 535 of HeartGold's 540 maps
evaluate; the five that do not are two arrival warps, the Trainer House and the
two Wi-Fi battle rooms.

That scene is honest and it is also a world in which the story has left people
standing in a visitor's way — a Sudowoodo across Route 36, a grunt on the
Azalea gym's doorstep, both of Blackthorn's guards on their doors — and kept
two gym leaders off stage. A player who walks into Johto from Sinnoh has no
story to move them, so **`mmo/data/MAPWALLS`** does: a hand-written row per flag
per map, `set` to leave the people under it behind or `clear` to carry them,
each checked against the person's tile in the map's own `zone_event` record
and the script that would have moved them in the real game. Either wins over
the scene. It is nineteen rows, and `tests/mapformat_test.sh` checks every
number in it against the tree.

### Warps — a door that works, without a line of script

A warp is engine-driven in both games: step on a tile whose behaviour warps,
`MapHeaderData_GetIndexOfWarpEventAtPos` finds the record, and the player is put
on the destination's warp of the named index. **No script is involved**, which
is why a door between two maps in the same port works while everything else on
the map stays silent.

A warp out of the port has no destination, and removing it would renumber every
warp after it — and a warp index is what another map's arrival ANCHOR names. So
it keeps its place and is parked on a coordinate no player stands on, where the
position test never matches it. Goldenrod keeps all 17 of its warps and one of
them, the Pokemon Center's door, resolves.

### An interior is the same port with the matrix carried instead of cut

An overworld map is the cells of the shared 47x17 matrix that name its header,
and the port cuts the bounding rectangle of them out. A map with a matrix to
itself needs no cut: Goldenrod's Pokemon Center is `map_matrix_0073`, one cell,
32x32, and its header grid is absent because every cell of it is that map's.
`mmo/data/MAPS` carries the matrix number, so the porter and the server split on the
same column and agree about where a tile is.

Its props come out of the same archives the city's do — HeartGold does not keep
interiors in a second model set the way Platinum's file names suggest — so the
whole difference between porting a city and porting a room is the matrix column
and which presentation fields the header gets.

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

### Translating the source instead — priced 2026-08-21, and it does not work

The obvious answer to a renumbered opcode space is to ignore it: both games'
field scripts are **named assembly** in the decomps, not bytecode. HeartGold has
965 `.s` files under `files/fielddata/script/scr_seq/` and Platinum 1,124 under
`res/field/scripts/`, and each command is a macro with a name and an argument
list. So translate source to source and let Platinum's own assembler number it.

That is exactly the move that broke the terrain wall, and it fails here. The
difference is worth stating, because it is what makes one a table and the other
a guess:

* **Terrain had two independent oracles that agreed.** Both trees named a
  behaviour *and* put it at the same number, so a shared name was confirmed by
  a shared value. Every alias in `TERRAIN_MAP` rests on that agreement.
* **Scripts have only names, and the names do not hold.** Of Platinum's 1,281
  script/movement macros and HeartGold's 900, **106 share a name — and only 92
  of those also agree on argument count.** `GoToIfGe` takes six arguments in
  HeartGold and three in Platinum. A shared name is not even a safe match.

Matching the remaining 638 blocking commands on same-arity plus a name-token
overlap gives one candidate for 91 of them, several for 333, and none for 214 —
and the one-candidate class is where it is most dangerous, because it looks
decisive: `CloseMsg` → `CloseMessage` is right, and `GetWeekday` → `GetHour` is
same-arity, token-overlapping, and **wrong**. Argument names do not rescue it —
`CallStd id` against `Call offset` are different operations that match on every
mechanical test.

Over Johto's 63,189 issued commands, 58.4% have a same-named Platinum macro and
**518 of 965 files translate whole** — but those 518 have a median length of
**three commands** and a maximum of eleven. They are the sign-and-signpost
scripts. Not one substantial Johto script crosses.

So the verdict stands and now has a reason rather than a count: a Johto map can
arrive **correct underfoot and silent**, and closing the second half needs an
oracle nobody has yet — handler *bodies* compared across the two trees, not
handler names.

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
repository can be pointed at to check a guess about it. What exists since
2026-09-01 is decompiled C for every module of the cartridge, made with Ghidra
out of the pokeblack tree's assembly and kept in that tree's build directory
rather than here. It names nothing either, but the routine that consumes a
table can now be read instead of inferred, and the two paragraphs below were
corrected by doing exactly that.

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

**The per-tile record is four times as wide: eight bytes, two words.** Section 2
opens `u16 width, u16 height`, 32 x 32 as in both Gen 4 games, and then carries
**two `u32` per tile**: 8192 bytes where Platinum and HeartGold both carry 2048.
On 384 of the 649 members that section is exactly 8196 bytes; 235 more carry
the same grid and a trailer of 8-byte entries after it; the eight `RD`-tagged
members carry 24580, which is 4 + 1024 x 24: a cell mesh of two triangle planes
per tile that the field overlay reads for the bridges and ramps. The first
reading of this section (2026-08-18) took the grid as one `u32` per tile and
counted 786,432 of them; every number it drew from that was a reading of
interleaved halves, and this section replaces them. Over the 384 clean maps,
393,216 tiles, the first word takes 92 distinct values and the second 69.

**Walkability is in the second word, and it was measured rather than named.**
Collision is bit 15 in Platinum and bit 15 in HeartGold, set on 49.1% and 38.2%
of tiles; in Black's second word bit 15 is set on **0.0%** of them, and the
first reading of this section stopped there, with three candidate bits and no
way to choose. The oracle that chooses is the people: the events archive
(`a/1/2/5`, one member per zone, 36-byte people records with the tile at +28)
places 1,016 of them on zones whose matrix is a single map, and a person stands
on floor by definition. Under them the second word is `0x00800000` on 83% of
tiles and `0x00810001` on 4%; over the whole cartridge `0x00810001` is the most
common value by far (79.7% of the 384 clean maps, the void around every
interior) and `0x00800000` the next (10.6%). So the low byte is the tile's
kind, 0 floor and 1 blocked, with 10, 22, 35 and 212 walked on and 31, 63, 156
and 14 never walked on (the grass, water and ledge family); byte 2 is a flag
byte with 0x80 as its base and bit 23 set on nearly every real tile. The first
word is a height: zero on 81.9% of the clean maps' tiles, else a value in its
high half with a slope code in the low byte, whose unit still has to be read
off the loader. That is HeartGold's wall one layer *up*: the split is free
after all, and only the meaning of each kind is unnamed, which is the table
`mmo/data/TERRAIN_MAP` answered for Johto with a second decomp and Black will have
to answer with its own reader in the decompiled C.

Script commands still cannot be compared by name. The count above could be
written because both Gen 4 trees ship a dispatch table with names; Black's
dispatch table is in the image, and since 2026-09-01 every handler behind it is
readable C, so the widths fall out of the bytecode and the meaning out of the
handler, one read per command. The answer is not "26 of 840 agree"; it is that
the second column of the comparison has to be written by hand.


## The verdict

There is no conversion. There is a *carry*, and it stops short of a region.

| layer | cost |
|---|---|
| matrix | free — parses as-is; one 202-entry over-read on the main-matrix path to fix |
| land-data container | ~20 lines: drop the `0x1234` tag word and the trailing section. Self-checking |
| walkability | free — collision bit 15 is identical |
| tile behaviour | **a table** — `mmo/data/TERRAIN_MAP`, a row per value, one unsafe byte over 0.15% of tiles; plus 13.7% of tiles silently lose bits 8–14 |
| geometry and textures | carried, not converted — the map's own area record, texture set and models must ride with it |
| map props | ids need remapping across HeartGold's split building-model archives |
| map header | one field of eleven at the same offset; a new record, not a remap |
| scripts | **none.** 26 of 840 opcodes agree; the map arrives silent |
| text | 724 banks against 829, as the port already refuses |

A HeartGold map can be stood on and drawn without anyone writing a converter,
provided its own archives come with it. It cannot be scripted, its signs do not
read and nobody talks. That was written when it also had no people and no doors,
and both of those turned out to be free: the events container is the same
container, so the people spawn where they stand in the source and the doors
between two ported maps work, because a warp is engine-driven rather than
scripted. What is left is the talking.

The real price of a region was the two tables nobody had: the terrain behaviour
bytes and 853 script opcodes. **One of them now exists.** Both maintained trees
name their behaviours, so `mmo/data/TERRAIN_MAP` is a translation with an oracle at
each end rather than a guess, and a Johto map can arrive with its per-tile
meaning intact. The scripts do not: 106 macro names are shared and 14 of those
disagree on arity, so the map still arrives *silent* — and that, not the tiles,
is what now stands between a diorama and a region.

Black, layer for layer against that table: the container is a different shape
rather than four bytes off, the per-tile record is two words rather than one,
*walkability* is the low byte of the second word (measured against 1,016
placed people, not named), heights are the first word plus a mesh on eight
maps, and the source to check the rest against is decompiled C rather than a
decomp. That moves Black from a refusal to a gap in the sense this page uses
below: the tables it still needs (the kind byte, the height unit, the script
widths and meanings) are written by reading, not found in a tree nobody has.

## The converter question

Answered 2026-08-18 with **no converter**, and answered again on 2026-08-21 with
one. Both answers are here because the second is only trustworthy if the first
is legible: what changed was not the appetite, it was that the missing oracle
arrived.

**The original answer, and why it was right at the time.** This client hosts
what its engine natively draws — Sinnoh — and everything past that is authored
here. Foreign cartridge content enters where it has an ORACLE: the engine's own
loader reading the ported member back. Sprites had one. Maps did not, because
neither decomp named a single terrain-attribute value, so a remap table would
have been twenty-six guesses that compile — and a wrong tile behaviour is not a
crash, it is a map that looks right and is not.

**What changed.** Both Gen 4 trees named their behaviours upstream, HeartGold's
deliberately reformatted to match Platinum's, and `mmo/data/TERRAIN_MAP` is generated
from the two enums with a row for every value Johto uses. That was the oracle.
`mmo/tools/portmap.py` is the converter: it converts the land-data container,
cuts the map's cells out of the overworld into a matrix of their own (or carries
that matrix whole, for a map that has one to itself), carries the map textures
and the buildings with every model id renumbered, carries the events with the
people's art beside them, appends the place name to this game's own
location-name bank, and writes a map header row so the result is addressable.
**Goldenrod City is in the game** — drawn, textured, walkable, peopled, playing
its own music, and you can walk into the Pokemon Center.

**Scripts were the last thing shut, and half of that closed on 2026-08-30.**
The refusal was exact and it was right at the time: 853 renumbered opcodes with
no oracle at either end, and a script that guessed at one would run and do the
wrong thing. Two oracles answered it.

*The first is the shape of the table.* Both games assemble their scripts from a
macro file that states the exact width of every operand. Line the two sequences
of widths up and they are the same table with a handful of insertions:
HeartGold's 0..32 are this game's 0..32, its 36..63 are this game's 35..62, its
64..109 are this game's 64..109. A run thirty commands long in which every
operand width matches is not a coincidence to be believed — one wrong pairing
inside it would break the widths somewhere.

*The second falsifies the first.* 73 macro names are spelt identically in both
trees, two decompilation teams arriving at the same word apart, and each one is
an assertion about where a command landed. A run is kept only when at least two
fall inside it and **not one contradicts it**. That is what separates the three
runs above — 13, 7 and 14 confirmations — from the ones higher up the table
that are thirty commands of matching widths with nothing confirming them. Those
are refused, and the 12 name matches that contradict their own block are what
says they had to be. `mmo/data/SCRCMD` is the result and `tools/gen_scripts.py`
generates it from both trees on every check.

**And a ported script is folded, not remapped**, which is the decision that
made the rest of it possible. Nearly every person in Johto is behind a branch on
a flag or a variable of a story a ported region does not carry:

    LockAll / FacePlayer
    CompareVarToValue VAR_x, 1
    GoToIf ne, +13
    NPCMsg 9 / WaitButton / CloseMsg / ReleaseAll / End

A remap would have to carry `VAR_x`, whose number means something else in this
game's own save. A port does not have to: it **knows** what `VAR_x` reads,
because the story is over and `mmo/data/STORYEND` says where it left every variable
(the section "The story's end" below; until 2026-09-02 the premise was a save
never played, and every read answered its initial value). So
`tools/portscript.py` answers every story read with the value the story left
it at, drops every story write, decides every branch that follows, and emits
the straight line the game would have run on a cleared save — the line that
person says once everything has happened, which is the only line a world whose
story is done has any business showing. The comparison that decides it is
`sConditionTable[6][3]`, decompiled twice, apart, identically.

**What that comes to, over Johto and Kanto:** 1,148 of 2,476 script entries
fold whole (46%), and **964 of their people and signs keep a script**. An entry
that will not fold is emitted as a bare `End`, so its object still points at its
own entry and simply does nothing — which is what every person on a ported map
did before this. What refuses one is counted rather than guessed past: a command
`mmo/data/SCRCMD` does not pair, a command with an operand this port cannot name, a
story command that is neither a read it can fold nor a write it may drop, a loop
(a pc reached twice does not terminate under folding), or a trace past the step
cap. The largest single blocker is HeartGold's `FollowMonResetMovement`.

**And what a step meets crosses too, on the server side only.** A ported map's
own header keeps `wildEncountersArchiveID = 0xFFFF`, so the engine never rolls
an encounter of its own — two opinions about what a step met is worse than
either — and the tables go to the server, where `EncounterService.onStep`
already rolls Sinnoh's. They come out of
`files/fielddata/encountdata/gs_enc_data.json`, which that decompilation
commits as TEXT rather than as an archive, so this needs no cartridge at all: a
map joins its entry by the code its own header names
(`.wildEncounterBank = ENCDATA_R29` → `"map": "R29"`), which `mmo/data/MAPS` carries
in a column of its own. **135 entries, 406 tables, on 259 of the 538 maps**;
the other 405 headers say `ENCDATA_NA` and meet nothing.

Grass carries its morning table as authored and its day and night species as
the same swaps this model already holds for Sinnoh's; surfing, Rock Smash and
the three rods carry their own slot weights, which are the same fixed Gen 4
numbers in both games. Two things are left out and named rather than guessed:
the **swarm** and the **second-cartridge pairs**, because this file says which
species they are and nothing here says which SLOTS the source game writes them
over — Platinum's are read out of its own `WildEncounters_TryWildEncounter` and
the equivalent has not been read here — and because both are variants the
server applies to nobody, needing per-day and per-player state that lives
nowhere yet. One thing is a substitution: a slot that differs between the two
cartridges (`{"HEARTGOLD": …, "SOULSILVER": …}`, for a species or a level)
takes **HeartGold's**, because a server holds one table for everyone and the
package it describes may have been filled from either image.

The species names are read against the SOURCE game's own numbers, which is
right by construction for reading its data; that the destination agrees about
them is a separate claim, and `tests/mapformat_test.sh` checks it over both
trees' headers, every name they share.

**Trainers cross, and they need no ported script at all.** This page said the
opposite until 2026-08-30, on the strength of a doc comment that had outlived
its function: `platrevamp_local_trainer_battles_enabled()` returns 1 and has since
the party seat became faithful, and `TrainerSightService` stands down for a
`CLIENT_RUNS_SCRIPTS` session on purpose. The engine fights the fight and
reports the outcome and the prize over the local-play block, which is a path
with no trainer id in it at all.

What that leaves is data and an address. This game's own `Battles_Trainer`
(`res/field/scripts/scripts_battles.s`) does the whole encounter off the script
id — the approach, the intro line, the battle, the defeated flag, the line
afterwards, the rematch — so `TrainerBattle` never needs a pairing in
`mmo/data/SCRCMD` for an ordinary route trainer. `tools/porttrainers.py` appends the
data and the fill rewrites the id:

| | | |
|---|---|---|
| `trdata` | the header | **20 bytes in both games, field for field.** Both trees' accessors walk the same ten fields in the same order (`TrainerAttr` there, `TrainerDataParam` here), and this game's own build file says its `trainerType` is "internally called trainerType for compatibility reasons" where it means the class. Over all 1,666 members: byte 0 is 0..3 on both sides, byte 2 is 0 in every one, and the battle type is 0 or 2 on both. |
| `trpoke` | the party | **carried verbatim.** For all 22 combinations of party shape and party size either game uses, the member is the same number of bytes in both. |
| `trmsg` | what they say | `trtblofs` is a u16 per trainer into `trtbl`, whose 4-byte records are (trainer, message type) and whose ordinal IS the string's index. Both games read it with the same six lines, and the message types are the same numbers with the same meanings. |
| names | one per trainer | msg_0729 there, bank 618 here. |

390 of HeartGold's 738 trainers stand on the ground in Johto and Kanto and only
those cross, appended at 928.

**A ported trainer keeps its class, appended whole (2026-09-01).** The class
byte indexes three 105-entry tables of this game's — the gender its party
generator reads, the prize multiplier, and the name a battle prints — plus the
picture archive at `class * 5`. `mmo/data/TRAINER_CLASS` pairs the two lists where
two oracles agree (the trees' own constants, normalised, AND the name each game
prints): 74 classes. The 55 classes this game has no drawing of — Sage,
Firebreather, Team Rocket, every gym leader, the Elite Four — are `appended`
at 105 and up in HeartGold's own order: `porttrainers.carry_classes` copies the
five picture members from `a/0/5/8` (the same five files, member for member
the same sizes as `trfgra`) to `class * 5` of this game's archive, the printed
name from msg_0730 onto the end of bank 619, and writes the gender, the prize
rate (the battle overlay's `sPrizeMoneyTbl`) and the fight's theme
(`unk_020517A4.s`: gym leaders take the header's gym theme, the Rockets, the
rival and the champion their own ported sequence) to
`.cooked/generated/trainer_classes.txt`. The archive and the bank grow on their
own; `mods/platrevamp/src/platrevamp_trainerclass.c` is the three tables' overflow,
asked by patched `TrainerClass_Gender`, `BattleScript_CalcPrizeMoney` and the
battle-theme override for any class past 105. Every appended class crosses
whether or not a trainer wears it, because the archive takes no holes. Eight
classes stay `fallback` (103/104): phone-book ids past the 129 the cartridge
draws, which no trainer wears.

**A ported trainer stays beaten**, which is the one thing that needed the
engine. `Script_SetTrainerDefeated` is `TRAINER_DEFEATED_FLAGS_START + trainer`
and that block is exactly 928 flags for exactly 928 trainers, with
`FLAG_BAG_ACQUIRED` at 2400 behind it: the arithmetic walks straight out of the
block, and the 130th ported trainer beaten would have handed the player their
bag. `mods/platrevamp/patches/include/vars_flags.h.patch` grows the flag array at
its **top**, where it renumbers nothing, and
`patches/src/script_manager.c.patch` sends a ported number there instead. It
costs 116 bytes of `VarsFlags` and nothing on the wire — both directions of
0xCB carry flags as a sparse list of ids.

The block does *not* start at 2912, and the reason is worth the sentence: this
client already hands out ids past the engine's last flag for state kept outside
`VarsFlags`, and `MMO_SCRIPT_FLAG_RUNNING_SHOES` is 3000. The first version of
this laid the ported block straight over it, so beating one particular ported
trainer would have granted the running shoes rather than being remembered —
and a synthetic id is diverted **by id** on the way in, so nothing would have
said so. There are two declared bands now, 160 synthetic then 768 ported, and
`platrevamp_script.c` will not compile if a synthetic id leaves its own.

**The text crosses for nothing.** The two games' message banks are the same
container and their charmaps are **identical** — 2,871 characters, every one at
the same code — so a bank is carried whole and a re-encode of one comes back
byte for byte. That is checked rather than assumed.

**What is still shut.** A ported map's ARRIVAL scripts, which every one of
Johto's branches on the story this port does not carry — folding one would put
a cutscene on a doorstep in a world where its reason never happened. A SCRIPTED
battle — a gym leader or a rival — for a reason worth stating precisely,
because the obvious answer is wrong. Sound effects inside a script,
whose ids number a different archive: a command whose operands are all sound
are dropped, so a ported line of dialogue opens without its beep. And the
story itself: 367 flags and 174 variables of Johto's, against 103 unused flags
and 20 unused variables here, so carrying rather than folding them needs a
store of the port's own rather than a relocation.

### A scripted battle, and why pairing its command buys nothing (2026-08-30)

30 of the two regions' script entries stop at `TrainerBattle`, HeartGold's
command 213. It has two operands more than this game's `StartTrainerBattle`, so
the width alignment refuses it, and the obvious plan is to hand-add the row.

**Measured: pairing it unlocks exactly zero entries.** All 30 then stop at the
very next command, `CheckBattleWon` — and that one cannot simply be paired
either, because of what the fold IS. The fold's whole claim is that every read
has a known answer in a world where the story is over. A battle's
outcome is not that kind of read: it is decided by the fight, at run time, and
folding the branch after it would emit the losing side of every gym in Johto.

So the piece that is actually missing is a fold that keeps a branch. The shape
is narrow enough to be safe — retail writes it one way every time:

    TrainerBattle T, 0, 0, 0
    CheckBattleWon VAR_SPECIAL_RESULT
    Compare VAR_SPECIAL_RESULT, 0
    GoToIfEq _lost

so a fold could require exactly that idiom, emit the compare and the branch,
fold both continuations, and lay them out one after the other — each already
ends in `End`, so the branch is a single forward jump over the fall-through and
nothing else has to move. Anything not of that shape refuses, as today.

With that, and with the two commands paired, **5 of the 30 fold whole**. 18
more stop at `FadeScreen`, which the alignment already pairs by name and by
width and classes `foreign` only because this game's macro spells its operands
`transition, frames, type, color` against HeartGold's `arg0, speed, direction,
color` — four immediates either way, and a candidate for an evidenced override
rather than a refusal. The last 7 are a `CallStd` into a common-script id space
that is not shared, and two more run-time reads (`GetPlayerFacing`,
`GetPartyCount`) of the same kind as `CheckBattleWon`.

Two more things a translation would need, and neither is in the fold:

* the operand is a **trainer id in the source's space**, so it has to be
  renumbered through the same map the object events go through — and those
  trainers are named in a script body rather than in an object event, so the
  porter's "which trainers does this run place" pass has to read the scripts
  too, before it carries any;
* a gym leader awards a **badge** with a `SetFlag` the fold drops, and their
  "already beaten" gate is a story flag rather than the trainer-defeated one,
  so even folded they would fight again every time. That is the story store,
  and it is the same wall as everything else on this list.

Its DOORS do open — a warp is a record the engine acts on rather than a script,
so 2026-08-22 took that off this list along with "nobody is home".

**Black is no longer shut, it is unwritten.** As of 2026-09-01 its container is
decoded, its tile record is two words with the kind and the collision in the
second, its zone table, matrices, events, camera presets (`a/0/6/0`, 38 rows
of 44 bytes) and music layer sets (`a/1/3/6`) are read, and the cartridge's
own code is decompiled C. What it lacks is the converter and its tables, which
is the same shape of work Johto took, without the second decomp to copy names
from.

**And the recipe grammar caught up for a REGION, on 2026-08-30.** `map` and
`music` are still turned down in `tools/modport.sh`, for the reason they always
were: a recipe line is four columns — code, kind, source, destination — and one
map needs a header id, a label and a BGM besides. A whole region needs none of
them, because every one is a function of the region rather than of the line:

* the **address** is `594 + the map's own source header`, a rule both halves of
  this repository compute rather than a table either writes down. Not an index
  over the run: an index would have moved every Johto map the day Kanto was
  ported beside it, and a saved position would have named somewhere else. A
  source header does not move, and the source numbers both its regions out of
  one table, so the two never collide. (594 is the first free header id:
  Platinum's own table is 593 entries and 593 is the authored hub's.)
* the **place name** is the header's own `mapsec`, which indexes HeartGold's
  location-name bank one for one — 235 sections, 235 rows in `msg_0279.gmm` —
  and is appended to this game's bank by the porter;
* the **music** is whatever each map already asked for: `--music` drives
  `tools/portmusic.py`'s writer once per distinct track and threads the appended
  sequence ids into the headers, 54 tracks for a whole Johto. It is not an
  optional nicety — sequence 0 is a sound effect here and not a track, so a map
  left on it makes `Sound_PlayBGM` assert twice on every load.

So `IPKE region johto -` is the whole line, one per region, and
`make -C mmo import IMPORT_PKG=mods/hgss IMPORT_ROM=<your heartgold.nds>`
fills `mmo/mods/hgss` from the player's own cartridge with **both regions**:
**538 maps, 283 matrices, 649 land members, 98 area records, 529 prop models,
125 people, 1,891 of them placed, 1,034 signs, 1,317 doors of which 9 lead out
of the package, 82 tracks** — and the text and folded scripts below.

Two engine numbers had to move for that, both by a patch this repository owns
and both because a region is two orders of magnitude more of the world than a
city (`mmo/docs/ENGINE_LIMITS.md` carries them): `PC_MODFS_MAX_MAPS` 16 → 512, and
`MAX_MAP_PROP_MODEL_FILES` 768 → 1152, since the two regions append 529 prop
models on top of the 590 this game ships and the engine indexes that table by
the absolute model id. `PC_MODFS_MAX_MAPS` went 512 → 1024 when Kanto joined
Johto: 538 cooked rows.

One map at a time is therefore still a gap and not a refusal, and the two are
different: a refusal has a measurement behind it and closing it needs a source
nobody has, while a gap closes by writing three more columns. **That is a gap
and it is named as one**, which is the distinction this page has always
insisted on: a turn-down says which of the two it is.

Three things a region port leaves behind, each counted rather than silent:
372 people whose map has no row in `mmo/data/MAPSCENES` and who carry a hide flag
nothing here can evaluate; 100 more wearing one of 39 sprites HeartGold has no
art of its own for (the `VAR_n` slots a script fills in, the gate shutters, the
static follower Pokemon); and 162 coordinate triggers, which are scripts with no
person attached.

`tests/mapformat_test.sh` holds the table to the trees on every run.

### The terrain's own animation, and the sign a town is announced on (2026-09-03)

Water, the shoreline's waves and the flowers in the grass are not props and
not an animation on the land data. The engine keeps one table, member 0 of
`data/fldtanime.narc`: a 16-byte texture name and eighteen `(frame, hold)`
byte pairs a row, 0xFF-terminated, with the row's frames in member `row + 1`
as an NSBTX of one texture per frame. On every map load the field texture
manager (`overlay005/texture_resource_manager.c`) walks the whole table
against the area's map texture set BY NAME and, for each name it finds,
copies the current frame's texels over that texture's VRAM every `hold`
frames. Sinnoh's water is `sea`; HeartGold's is `sea_on`, in an archive of
the same name and shape, nine rows to this game's fifty-two. A ported texture
set still carries HeartGold's names, so the porter merges the two tables --
this game's rows first, HeartGold's frame members appended after member 52 --
and Johto's sea, its beaches and its flowers move (`portmap.py`,
`port_texture_animation`; 38 of the 98 ported texture sets carry one of the
nine names). Measured on Cherrygrove's shore: idle frames sixty apart differ
across the whole sea and along the beach, and nowhere on land.

The banner that names a map is the same board in both games -- 17 tiles wide,
slid down from the top of the main screen, nine boards each, a tile sheet
(96 tiles) and a palette per board -- and both headers name their board:
HeartGold's `areaIcon` (four bits, 0 for none; `mmo/data/MAPS` now carries it as
its ICON column), this game's `mapLabelWindowID` (one-based, 0 for none).
HeartGold's nine (`data/gs_areawindow.narc` in its decompilation; the
cartridge leaves the archive unnamed, `a/1/6/3`, and the porter recognises it
by its shape) are appended after this game's nine in `arc/area_win_gra.narc`,
and a ported header names `9 + areaIcon + 1`. The board is drawn the way its
own game draws it: HeartGold blits 17x4 tiles from the sheet's second tile,
centres the name on a 132-pixel field one text row up, and its palette keeps
the text colour at index 1 (`draw_map_name.c`); this game blits 17x5 from the
first tile, two rows down, colour 3. `map_name_popup.c.patch` takes the
HeartGold branch for any window past this game's nine. So Goldenrod City is
announced on Goldenrod's orange board, and Sinnoh keeps its own.

### A ported map is looked at through its own camera (2026-09-03)

HeartGold's `FieldCamera_Create` is this engine's, and its table of camera
templates has the same first twenty-four bytes as `CameraSettings` -- the
room camera it names 4 is INTERIOR_ORTHOGRAPHIC to the bit, its 16 is
DEFAULT -- plus a twelve-byte look-at offset that it adds to the camera and
its target once, and that this engine's delta-following keeps. Its gyms are
the reason it matters: nine of them use the overworld camera and five use
one of their own, where a "kind" port had given every interior the room
camera. `tools/gen_cameras.py` reads the table out of the decompilation's
overlay 1 (`sFieldCameraPresets`) into `mmo/data/CAMERAS` and prints the C block that
`field_camera.c.patch` carries after this game's seventeen entries;
`mmo/data/MAPS` carries each header's `cameraType` as CAM and the porter names
`17 + CAM`. HeartGold also re-targets a template at runtime with
interpolation (`FieldCameraShift_Start`, scripts set the global it reads); that half
is not carried, and a map keeps its header's camera.

A carried track also plays on the channels its own game allotted: this
game's BGM player has eleven (0x7FF), HeartGold's twelve (0xA7FE, channels
1..10, 13 and 15), and its gym theme allocates fourteen tracks; the fused
client widens a carried sequence's player to 0xA7FF after every start and
after the field scene's reset (`platrevamp_bgm_channels_widen`), which is what
put the gym theme's quiet parts back.
