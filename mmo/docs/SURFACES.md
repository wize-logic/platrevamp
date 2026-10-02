# The client's surfaces, and the packet group behind each

<!-- origin: retail | SURFACES.md — screen names from the retail client's own theme
     files, class ancestry from its jar, both opcode tables from its dispatch
     tables; see ORIGINS.md -->

Phases 10, 11 and 12 were written from the *packet* side only: a list of opcodes
grouped by a name someone gave them. Nothing said which **screen** each opcode
belongs to, so every one of those phases begins by re-deriving the same map from
the same two places. This is that map, derived once.

The subject is the frozen retail client (PokeMMO 31914), because retail is the
specification and this project's server is an incomplete implementation of it.
Where the two disagree the server is what gets corrected, and the last section
is the list of places they do.

## How this was measured

Three sources are joined, and none of them is a name anyone guessed:

* **The theme tree** (`data/themes/default/ui/*.xml`, 24 files) is the client's
  own, unobfuscated name for each screen — `guildwindow`, `pc-frame`,
  `battlegui`, `broker-table`. The class names are obfuscated; these are not.
* **The class tree** (6,196 classes in a flat `f/` package). A screen is a class
  whose ancestry reaches the frame base — 64 of them — plus the four GUI roots
  and 28 controllers that own a packet group without owning a frame. Its identity
  is the theme it installs on itself; its group is the ui file that declares the
  least-shared of the themes it names, so a class whose every theme is shared
  furniture lands in `dialog` rather than somewhere invented.
* **The two opcode tables** dumped from the client's own dispatch tables (146
  c2s, 239 s2c over 223 classes), joined against the opcode names in
  `protocols.game`'s `GameProtocol.kt` (148 c2s, 222 s2c).

A screen **sends** the c2s packet classes it constructs, and is **driven by** the
s2c packet classes whose handler names it in type position. Both readings include
the raw bytecode Vineflower dumps as comments when it cannot resugar a method:
190 classes have at least one such method, and c2s 90 and 91 — the two overworld
movement packets — are built nowhere else.

The derivation is scripted and re-runnable; the working notes beside the
decompiler output carry the per-class listing this table groups.

## The surfaces

Four classes are hubs — the session controller `ln1`, its GM subclass `HQ`, the
GUI root `ON0` and the HUD `NA0` — and nearly every s2c handler reaches one of
them. A packet counts against a hub only when it names no more specific surface,
so those rows are the packets that update state **without** a screen behind them.

| surface | classes | c2s | s2c |
|---|---|---|---|
| - | `D01` `DD1` `FT0` `Fw0` `JH0` `LPT1` `Q02` `Q4` `Ua` `cl1` `gK1` `hS1` `iJ` `jv1` `lh0` `vq0` `xs1` `zP1` | 2A 33 74 94 | 45 AD AE B6 |
| advanced-search | `Ti` | E0 E2 | -- |
| battle | `YE1` `ZJ1` `h60` `mB` | 0A 32 35 36 37 38 6A | 0C 16 31 36 3E CA D7 |
| boot | `xv` | 0B | 30 31 B6 CA |
| boot (client info) | `COm5` | 22 27 | CA |
| broker | `VF` `XU0` `ww1` `xX0` | 17 9B 9C 9D 9E 9F A3 A4 A5 E1 E4 | 27 5E 7C 7F 9B 9C FE |
| chat | `DN` `d6` `iC0` `jw` `lP1` `mt` | 2E A9 | FA |
| customization | `Te` | 03 29 30 | 03 |
| dialog | `Q01` `Tm1` `hw1` `i8` `k41` `uF` `vX1` | 3A 3C 98 E3 | -- |
| encounter-counter | `ec1` | 42 43 | -- |
| event-tracker | `FR0` | 7B | -- |
| field (planting) | `y5` | 3B | -- |
| guild | `Wj1` | 81 82 83 84 86 87 88 89 | 89 |
| incubator | `BS0` | 70 | 70 |
| instance | `Gx0` | -- | D3 D4 |
| inventory | `TT` | 0F 39 | -- |
| link | `Fx` `fW` | 2E D1 D3 D4 | D0 D2 DA DB |
| login | `hU` | 01 20 | 01 04 92 |
| login (character select) | `r00` | 64 | -- |
| main | `QB1` | 16 | -- |
| main (duel prompt) | `d2` | 25 | -- |
| main (gui root) | `ON0` | 0C 0F 11 22 25 34 51 60 62 63 90 91 D0 | 02 2F 59 62 F0 |
| main (hud) | `NA0` | 44 46 4C | 10 23 2A 46 58 59 5A 5B 5C 71 7E 80 8F 95 9D A5 B1 D5 D9 F3 F6 F9 |
| main (nameplates) | `A11` | -- | 21 |
| matchmaking | `H9` `ID0` `cv0` `ex1` `nZ` | 47 48 49 4A 4B 4C 6C 75 77 | 30 47 48 49 4C 4E 5F 60 75 78 D6 |
| matchmaking (tiering) | `c21` | 4F | -- |
| misc | `C01` `NI` `Q31` `o21` `pM1` `xr0` | 0F 10 40 73 | 21 73 A4 A8 |
| misc (town map) | `yC0` | 10 | -- |
| monster-dex | `C6` | -- | 4F |
| monster-frame | `a` | 0C 0D 18 19 1D 41 | -- |
| party | `Qc` | 0F 11 41 | -- |
| pc | `eI0` | 17 1B 1C 1D 70 | 70 87 |
| session | `La1` `ej` `ln1` | 06 07 08 09 0C 14 15 21 23 24 28 33 35 45 4B 4D 94 98 | 02 07 09 10 11 13 19 23 2F 40 41 42 43 46 50 51 53 54 57 58 59 5A 5B 5C 5D 61 62 6B 6C 6D 6E 6F 71 7E 80 81 84 85 86 88 8F 91 95 98 9D A5 A9 AA AB B1 B4 C0 C1 D1 D5 D9 F0 F6 F8 FF |
| session (gm commands) | `HQ` | 26 30 | 02 10 23 2F 46 50 51 58 59 5A 5B 5C 62 66 71 80 91 95 9D B1 D1 D8 D9 F0 F6 |
| settings | `BF1` `Zm` `n` | 13 | -- |
| shop | `VA1` `rP1` | -- | 70 7D F4 |
| shop (notification) | `eu1` | 6B | D6 |
| social | `OA0` `rQ0` | 17 8A 95 | 27 64 65 68 69 96 97 99 9A |
| social (mail) | `kW0` | 96 97 99 | 97 |
| staff | `EU1` `cV1` `gF` | 3F A2 | -- |
| trade | `Dt0` | 50 52 | 52 |
| tt | `Tw0` | C1 | AE |
| world (map load) | `Tp1` | 05 | -- |

## What the join contradicts

The server's packet names are not evidence, and this is the first thing that
compares them against the screens that actually send each opcode.

**s2c 06 and E0–EF are one class in retail, and the opcode is part of the
payload.** `pC`'s reader treats the opcode's low nibble as a field-presence mask
— bit 0 one byte, bit 1 two bytes, bit 2 the two coordinates as shorts rather
than bytes, bit 3 one more byte — and reads 06 as "every bit set". A field the
mask omits is filled from the entity's current state, so *absent* means
*unchanged*, not zero. The server hand-writes two members of that family as two
unrelated packet types: `EntityMovePacket` at E4 (mask 4: coordinates as shorts)
and `GbaEntityMovePacket` at EA (mask A: two bytes, coordinates as bytes, one
more byte). Both are byte-correct for their own mask and neither can express the
other fourteen, or the "unchanged" semantics. `GbaEntityMovePacket`'s `bankId`
and `mapId`, and `EntityMovePacket`'s `movementMode`, are names for fields whose
meaning nothing here establishes; retail carries them into a state record
positionally. The trailing byte both codecs decode as a whole `Direction` enum is
read by retail as `& 3` for the facing plus `& 8` as a flag, so any value with a
high bit set decodes to a different ordinal on the two sides.

**c2s 30 is not a battle action.** `BattleActionPacket`'s layout is right field
for field, but the packet is built from the GM tools, from character
customization and from four more sites, and its first field is a three-valued
enum. It is a generic entity-or-slot request keyed by that enum.

**c2s 17 is not a storage-box close.** `StorageBoxClosePacket` is constructed by
the PC frame, the mail window and the broker — three screens that share a
monster picker, not a storage box.

**s2c 75, 78 and 7B are the tournament window, not matchmaking.** What this
repository bound as `MatchmakingSideTeamPacket` and
`MatchmakingMemberProgressPacket` was byte-correct, and neither is about a side
or a member: `Oa1` reads a page of
whole `JT1` tournaments — id, name, capacity, format, start time — and `sp1`
reads one tournament id and how many have entered it. `jo1` at 7B is that
tournament's bracket, and it reads nothing at all when the session holds no
open tournament, so the body goes unread rather than refused. Only s2c 71
(`zS`, the rental offer) is a queue packet. On the c2s side 7B is built by the
event tracker and C1 by the tournament screen, neither of which is the
matchmaking window either.

**Five more of the matchmaking group were bound under battle names, and one is
a collision rather than a name.** The window at `nZ` owns 47, 48, 49, 4C and 4E
in the s2c direction and 48 and 4B in the c2s one, and every layout this
repository binds on them was byte-correct while every name but two came from
the battle screen. s2c 47 (`RE0`) opens the window and carries queue
availability with each queue's bans and suspect list; c2s 48 (`WR0`) is the
signup, either a tournament id or a list of (queue, party slot); s2c 48 (`w`)
is its answer, a refusal code and an optional clause; s2c 49 (`Se`) says the
signup was cleared; s2c 4C (`su0`) is one queue's ladder page and s2c 4E
(`Kv0`) is the live-battle list, two trainers a row. All eight of the group's
misnamings, these six and the two below, are corrected and moved into
`packets/matchmaking/`; [PVP.md](PVP.md) carries the table and the mapping from
the old names, which old captures and old notes still use.

Renaming s2c 75 and 78 was rejected once, on the grounds that the layouts were
right and the names were only labels. That held while nothing consumed the
group. It stopped holding when six more of the same kind turned up and the
group acquired a page of its own, so all eight moved together.

**c2s 4B is the one that cannot be fixed by renaming it.** Retail's `UW` there
is the live-battle list request, a category byte and a name filter. This server
puts in-battle chat on the same slot, and retail sends no such packet at all:
its battle screen speaks 0A, 32, 35, 36, 37, 38 and 6A, and a battle line
reaches its Battle tab as an ordinary chat message of the battle type. One slot,
two meanings, and the list cannot be built until the chat moves.

**s2c A1 and A2 are three bytes and a whole switch short.** `f/sy0.qP1` walks
its character rows as an id, an int and **two** strings; `GmCharacterListing`
reads one. Its session record (`f/tK0.kq`) has one more byte between the
post-constructor byte run and the first short pair, and one more short before
the status byte, than `GmCharacterSession` did — three bytes, and everything
after them landed in the wrong field. And `GmPanelVariantPacket` read the
discriminator byte and stopped: `f/G7.qP1` matches that byte against the `f/oO`
enum and dispatches into six distinct bodies, the largest of which is a menu of
labelled rows. The same enum is the action byte of c2s A2 (`f/QP.d02`), whose
two cases the server already had right. All three are corrected here.

**c2s 4C's action byte is 0, 1, 2 and not 1, 2, else.** `f/sz0.d02` writes the
`pm1` byte and then the tail that byte's own case takes — 0 an int, 1 a long
and a short, 2 nothing at all. Reading 1 as the tier and 2 as the target puts
every tail one case out.

**Two c2s opcodes are dead in 31914.** 3E and 7A have a class in the dispatch
table and no construction site anywhere, including the undecompiled bytecode. 7A
is the server's `PcBoxRenamePacket`: a packet the retail client cannot send.

## The declared gaps

`tests/surfaces_test.sh` reads these back out of `GameProtocol.kt` and fails when
one closes without this page being updated. It needs nothing but this repository.
A gap that has closed entirely is written `none` rather than left blank: a blank
line is one the test failed to read, and it fails on that rather than passing
with nothing to compare.

    c2s-server-missing 3E
    c2s-server-only B2 B4 B9 CA CB CC CD CE CF DC DD DE DF
    s2c-server-missing 06 E0 E1 E2 E3 E5 E6 E7 E8 E9 EB EC ED EE EF FD
    s2c-server-only CB CE DD

`c2s-server-only` are twelve opcodes `GameProtocol.kt` names that 31914's own
c2s table has no class for at all. Three — `NpcAnimationPacket`,
`RenderScreenPacket`, `MapTransitionAckPacket` — are either later-revision
packets or inventions; either way no client this project targets sends them.

The other ten, with `s2c-server-only`'s three rows, are **ours on purpose**:
`ScriptState` (CB, both ways), `ScriptWarpArrived` (CC),
`ClientScriptOwnership` (CD), `ScriptGrantPokemon` (CE),
`BattleOutcome` (CF), `BagDelta` (DD), `MoneyDelta` (DE),
`PokemonRelease` (DF — DD–DF are the
ids retail leaves free in both directions, now all spent) and
`RegisteredItem` (c2s DC for the report, with the seat coming back on s2c DD:
one id free both ways no longer exists, so the pair splits across the two
tables' remaining gaps) and `OfflineSaveReport` / `OfflineImportResult`
(c2s CA up and s2c CE down, split the same way over the same shortage; CA also
carries the chain of session records behind a save, which names itself in its
own first bytes rather than taking a third id) are the
local-play block, which exists because
31914 has no packet for a client that runs the cutscene itself — see
[DIVERGENCE.md](DIVERGENCE.md), "who runs a cutscene". CB–CF was picked out of
the ids neither table binds in either direction; the first choice, E5–E7, was
wrong, because the row above says retail reads s2c 06 and E0–EF as one
entity-update family and a seat sent up there would have landed on one.

## What this method cannot see

* **A screen with no packets of its own is invisible to the packet columns.**
  The town map, the settings panel and most modal dialogs are driven by local
  state and appear here with an empty column, which is the answer, not a gap.
* **31 of the 146 c2s opcodes are not placed on a surface.** Each is built by a
  class the grouping does not reach — a helper, a table cell renderer, a
  listener. The derivation names the builder of every one, so placing them is a
  lookup rather than a search.
* **A screen is attributed the packets its own class touches.** Work delegated
  to a manager it shares with another screen is attributed to neither.
* **This is 31914 and 31914 only.** The live servers are at 32824. The opcode
  numbering is frozen here on purpose (`FIXTURES.md`), and a surface retail added
  after 31914 is not in this table.
