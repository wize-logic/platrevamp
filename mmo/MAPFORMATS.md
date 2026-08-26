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
**`mmo/TERRAIN_MAP`**, generated by `tools/gen_terrain_map.py` from the two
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
record is the same 8 bytes and its fields are **not** established, because that
side is not decompiled either.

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
  show people at random. See "The scene a port carries" below.
* **The script.** Nothing runs, so a person gets script 0 — the one do-nothing
  script the porter writes beside the map. NOT 0xFFFF, which both games read as
  "no script": in Platinum an object with no script is created *without asking
  about its hide flag at all*, which is a different object.

The trainer type goes with the script (a trainer who sees you starts a battle
out of a script that did not cross) and the coordinate triggers are dropped
whole, for the same reason.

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

**`mmo/SPRITES` is the lookup and the cartridge is the check.** HeartGold's own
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
own arrival script is what decides, and `mmo/MAPSCENES` is that script read:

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

`tools/gen_mapscenes.py` is an interpreter for eight commands with every
variable zero, and **not** a script translator: a map whose arrival script
reaches outside that set is written down as `?` and its port carries only the
people no flag hides. 344 of HeartGold's 540 maps evaluate; the 196 that do not
are almost all a shared `std_*` entry this cannot follow into.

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
`mmo/MAPS` carries the matrix number, so the porter and the server split on the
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
| tile behaviour | **a table** — `mmo/TERRAIN_MAP`, a row per value, one unsafe byte over 0.15% of tiles; plus 13.7% of tiles silently lose bits 8–14 |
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
name their behaviours, so `mmo/TERRAIN_MAP` is a translation with an oracle at
each end rather than a guess, and a Johto map can arrive with its per-tile
meaning intact. The scripts do not: 106 macro names are shared and 14 of those
disagree on arity, so the map still arrives *silent* — and that, not the tiles,
is what now stands between a diorama and a region.

Black, layer for layer against that table: the container is a different shape
rather than four bytes off, the per-tile record is twice as wide, *walkability*
is one of three unnamed candidate bits rather than free, and there is no source
to check any of it against.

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
deliberately reformatted to match Platinum's, and `mmo/TERRAIN_MAP` is generated
from the two enums with a row for every value Johto uses. That was the oracle.
`mmo/tools/portmap.py` is the converter: it converts the land-data container,
cuts the map's cells out of the overworld into a matrix of their own (or carries
that matrix whole, for a map that has one to itself), carries the map textures
and the buildings with every model id renumbered, carries the events with the
people's art beside them, appends the place name to this game's own
location-name bank, and writes a map header row so the result is addressable.
**Goldenrod City is in the game** — drawn, textured, walkable, peopled, playing
its own music, and you can walk into the Pokemon Center.

**What is still shut, and it is one thing.** Scripts. 106 shared macro names, 14
of them disagreeing on arity, and no second oracle to confirm a rename; a ported
map is standable, correct underfoot, peopled, and silent. Its signs do not read
and nobody talks. Its DOORS do open — a warp is a record the engine acts on
rather than a script, so 2026-08-22 took that off this list along with "nobody
is home". `tools/modport.sh` turns a `text` line down by name for
exactly that reason.

**Black is still shut for the older reason.** No Gen 5 source to read, a
container that is not a shuffle away, a tile record of the wrong width, and
walkability itself a guess between three bits. Nothing above applies to it.

**And the recipe grammar has not caught up.** `map` and `music` are turned down
in `tools/modport.sh` not because they cannot be ported but because a recipe
line is four columns — code, kind, source, destination — and a map needs a
header id, a label and a BGM besides. Running the two tools directly is what a
port does today. That is a gap and it is named as one, which is the distinction
this page has always insisted on: a refusal says which of the two it is.

`tests/mapformat_test.sh` holds the table to the trees on every run.
