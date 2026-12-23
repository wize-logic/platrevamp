# The world the server hosts and the world the client draws

They are not the same world, and until this page nothing said so out loud.

The server generates its maps, trainers and story flags from the pret GBA
decomps — Hoenn from `pokeemerald`, Kanto from `pokefirered`. The client's
engine draws Sinnoh out of the pokeplatinum decomp and has a reader for nothing
else. So today a player walks a region the server does not host, on a server
hosting two regions the engine cannot draw.

Closing that can be paid for in either direction. The two prices are not close.
Every number below is read back out of the two trees by
`tools/world_survey.py`; `tests/world_test.sh` runs it and requires this page to
publish what it measured, so a stale page is a failing check rather than a
sentence somebody believes.

This page is about the two GBA regions. The other direction — a DS region,
HeartGold, into this engine — is measured in [MAPFORMATS.md](MAPFORMATS.md),
and since 2026-08-30 the answer there is a whole region: `portmap.py --region
johto` converts all 339 of its maps out of the player's own cartridge, and the
server generates the same maps and the same walkable surface from the same
decomp. So Johto is not one of the two prices below; it is paid.

## Sinnoh into the server

Everything the server's map model needs is already structured data in the
platinum decomp. Nothing has to be reversed and nothing has to be drawn.

| | |
|---|---|
| Map headers | **593** rows, one a folder: `res/field/maps/<map>/`, each with a `header.json` naming its map group, text bank, music, weather and map type beside its own events, scripts and encounters; a map without a file of its own takes `everywhere`'s. (The enum has 596 entries; three are the `COUNT`, `INVALID` and `DYNAMIC` sentinels, not maps.) |
| Geometry | **666** land-data chunks of **32x32** tiles, `res/field/mapmodels/data/map_data_*.bin` |
| Collision | **2048** bytes per chunk at offset **16**, one `u16` a tile: collision at **bit 15**, tile behaviour in the low **0xFF**. **346819** walkable tiles, **335165** blocked, **94** distinct behaviours |
| Events | **1213** warps, **3555** object events, **682** background events, **186** coordinate triggers, across 534 JSON files |
| Encounters | **160** tables; **1124** script files |

The layout of a land-data chunk is not guessed at. `TERRAIN_ATTRIBUTES_OFFSET`,
`TERRAIN_ATTRIBUTES_SIZE`, `TERRAIN_ATTRIBUTES_COLLISION_SHIFT` and
`TERRAIN_ATTRIBUTES_TILE_BEHAVIOR_MASK` are read out of the engine's own
`include/constants/field/map.h` every time the survey runs, and the survey stops
with a message rather than decode a plane whose constants it cannot find. The
four-int header those constants sit behind accounts for every byte of all 666
files.

Two things the survey establishes that a reader must not get wrong:

**Warps resolve exactly the way the GBA reader already resolves them** — by
destination header plus an index into that header's own warp list. All **1213**
resolve: **1207** statically and **6** to `MAP_HEADER_DYNAMIC`, the
script-chosen destination the server's model already carries as a flag. There
are no unresolved warps and no second mechanism to support.

**Sinnoh's overworld is one continuous matrix, not a set of maps with
connections.** `map_matrix_000` carries **84** map headers over **960x960**
tiles, and event coordinates are global to the matrix rather than local to a
map: all **5636** events sit inside their own matrix's bounds and none inside a
per-map grid. This is the one real modelling difference, and it is a
*simplification* — no connection table, no edge stitching, no per-map origin.

The engine's own `LandDataHeader` names its four fields
terrainAttributes/mapModel/bdhc/mapProps. Those names do not describe the file:
it is the **third** field that holds the `BMD0` model, in all 666 chunks. Read
the bytes, not the labels.

## Kanto and Hoenn into the engine

The other direction converts GBA maps into what this engine draws.

| | |
|---|---|
| Hoenn | 518 maps, 441 layouts, **324579** metatiles |
| Kanto | 425 maps, 365 layouts, **242469** metatiles |
| Cost | **554** new 32x32 chunks, plus ~943 map headers, texture sets and prop sets |

**88.6%** of what a land-data chunk *is* is a `BMD0` model — the 3D mesh the
field renderer draws. The terrain plane is 8.5% of it. A GBA map is a 2D
metatile grid with an elevation number and carries no geometry at all, so those
554 meshes have no source: they would have to be authored, with no oracle to
check them against, and then built into a cartridge in a checkout this project
does not write to.

## The decision

**Sinnoh is the world this project builds first, and the server is the side that
moves.** The client's regions do not change; the server gains the region the
client can already draw. Kanto and Hoenn stay as server data — nothing generated
from them is deleted — but they are not client content until something answers
the geometry question, which is Phase 13's to answer and not this one's.

The measurement is what decided it. Direction one is a reader over structured
data whose every field is already named. Direction two is an art pipeline
wearing a converter's clothes.
