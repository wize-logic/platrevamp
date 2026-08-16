# Display data: what this client can draw, and what nothing here defines

A server-authoritative client draws things it did not decide, and drawing needs
data the packets do not carry — what a type is called, how hard it hits, what a
move does, what an ability is for. The server owns the rules. This page is the
register of the **data behind the pictures**, and specifically of where that data
runs out, because the interesting half of the answer is the missing half.

It exists because the plan assumed the decompiled PokeMMO 31914 client was the
source for modern display data — "retail draws all of it today" — and that is
**not true of 31914**. Measuring it is what this page records, so the next run
does not spend the same afternoon.

## The type table — landed, from two sources that agree

`src/display_types.gen.h`, generated from the engine by
`tools/gen_display_types.py`, read through `include/display.h`.

**Eighteen slots: seventeen types plus `???`.** The engine numbers them in
`generated/pokemon_types.txt` — `TYPE_NORMAL` 0 … `TYPE_STEEL` 8,
`TYPE_MYSTERY` 9, `TYPE_FIRE` 10 … `TYPE_DARK` 17 — spells them in
`res/text/pokemon_type_names.json` in that same order, and relates them in
`sTypeMatchupMultipliers` in `src/battle/battle_lib.c`. That chart is sparse: it
omits every neutral pair, ends at a `0xFF` row, and splits at a `0xFE` row so
Foresight can drop the two immunities after it. The generator flattens all of it
into an 18×18 grid in tenths and emits the Foresight pair separately, because a
dense grid cannot say which cells are removable.

**The 31914 client holds the same chart, and agrees on all 324 cells.** Its type
enum fills in an eighteen-wide row of doubles per type at class-initialisation
time; loading the class and printing the field it filled gives that program's
own table, derived from retail ROMs rather than from a decompilation. Cell for
cell it is the engine's. `tests/display_test.c` pins that as a committed fixture,
so the agreement is a regression rather than an afternoon's finding.

**That client numbers types twice**, and the second numbering is the one its
packets carry: `???` pulled out to −1, the seventeen real types packed into
0…16, and 17 spent on `NONE`, "this field holds no type". `mmo_display_type_from_wire`
is the conversion, and it is required before any table here is indexed.

## The eighteenth type is not here, and there is no source for it

Not an oversight, and not deferred pending effort. Every candidate source in this
repository was checked:

| source | what it has | what it does not |
|---|---|---|
| the pokeplatinum engine | 17 types + `???` | Fairy — it is a Gen 4 game |
| the 31914 client | the same 17 + `???` + `NONE` | Fairy — it is a pre-Fairy build, and slot 17, where Gen 6 puts Fairy, is already `NONE` |
| the server's codegen | tables read from pokeplatinum, pokeemerald, pokefirered and pokeblack's item list | Fairy — every one of those trees is pre-Gen-6 |
| the wire | no packet carries a Pokemon type id at all | everything |

So `mmo_display_type_name(18)` **traps**, with a reason that says which four
places were looked at. Shipping a guessed matchup row would be cheap to write and
expensive to find later: Fairy's chart is not derivable from anything here, and a
wrong one would be indistinguishable from a right one in every test this project
can run. Where the sources are silent, the client refuses to draw.

**The collision to watch.** If the server is ever taught a modern type space, its
compact id 17 will mean Fairy where 31914's means "no type", and
`mmo_display_type_from_wire(17)` will answer `MMO_TYPE_NO_TYPE` for a Fairy
without complaining — the one place in this module a wrong answer is quiet rather
than loud. It is quiet because `NONE` at 17 is what 31914 *measurably* means
today and a client that trapped on it would be wrong now to be right later. A run
that adds a modern type space renumbers here first.

## Retyped species: nothing to carry

There are none between what the engine draws and what any source here has. The
retypings that exist are Gen 6's, and they came with the type that is missing
above.

## Post-Gen-4 moves, abilities and species: no source either

The task this page came from expected these from retail. Retail does not ship
them as data — the 31914 client reads names and descriptions out of the ROMs it
is pointed at, and nothing in its jar carries a move or ability table. What the
tree holds instead:

- **The server is Gen 4.** Its own tables are 493 species and 467 moves
  (`mmo/TABLES`), read from the DS decomp. It has never sent an id past either.
- **`decomp/pokeblack` is an item list only** — `items.json` and
  `item_names.json`, nothing else. There is no Gen 5 move or ability data in
  this repository.
- **`idmap.c` already traps** on a species past 493 or a move past 467, with the
  reason attached, so the day a server sends one the client says so rather than
  drawing an unrelated Pokemon.

So there is nothing to land, and the thing worth landing — the refusal — is
already there. Sourcing modern move and ability text means a Gen 5 data tree the
server reads too, which is a `DATA_SOURCES` row and a codegen reader before it is
anything client-side.

## What is deliberately not here

Rules. The chart is what a screen tints a move with before the player picks it;
what the move then *did* is the server's answer, and this client does not
recompute it. Abilities, items, weather, Foresight and every other modifier are
absent from these tables on purpose — `MMO_TYPE_FORESIGHT_IMMUNITY` names the
two cells Foresight may clear and stops there.
