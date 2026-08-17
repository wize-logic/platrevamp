# Move animations: what this engine can play, and what authoring one would cost

A server-authoritative client draws the move the server named. When that id has
no script in the ROM, there are three things it can do: play a different move
and say nothing, invent a new animation, or play a visible placeholder and say
so. The engine does the first — `BattleAnimSystem_StartMove` rewrites move 0 and
anything past `NUM_VALID_MOVES` to Pound. This client does the third: the same
Pound, with `fallback` set and the idmap reason kept.

This page is the price of doing something else. It is [DISPLAY.md](DISPLAY.md)'s
shape one layer down (that page is the name and the type; this one is the
picture the scene plays) and [ASSETS.md](ASSETS.md)'s shape for a different
archive. Nothing below is inferred from a name.

Measured 2026-08-16 against the pinned engine checkout, the built
`anim_scripts.narc` in that checkout's ROM, and the 31914 overlay this tree
already holds.

## What the engine actually plays

A move's animation is authored data: `res/moves/<name>/anim.s` beside
`data.json` and `script.s`. The build compiles every `anim.s` into
`res/moves/anim_scripts.narc`, indexed by move id, and StartMove reads member
`moveID` out of it (`NARC_AllocAndReadWholeMemberByIndexPair`). Particle emitters
come from a second archive, `res/graphics/battle/particles/battle_particles.narc`,
named in the script by `LoadParticleResource`.

| what | count | where |
|---|---|---|
| move directories / `anim.s` / `data.json` / `script.s` | **468** | `res/moves/<name>/`, one per `generated/moves.txt` id including `none` |
| unique `anim.s` (sha256) | **467** | `mirror_move` and `nature_power` are the same empty `End` |
| `anim.s` that load no particle | **43** | the rest of the empty / function-only scripts |
| distinct `*_spa` names those scripts load | **419** | almost one particle archive per move that has one |
| `anim_scripts.narc` members | **501** | ids 0..500, read out of the built NARC's FAT |
| of those, real move scripts | **468** | members 0..467, last is Shadow Force (576 bytes) |
| leftover members | **33** | 468..474 are seven copies of a 72-byte stub; 475..500 are twenty-six copies of a 68-byte stub |
| `battle_particles.narc` members | **485** | 2.4 MB; average member ~5 KiB |
| last id StartMove will play as itself | **467** | `NUM_VALID_MOVES` is `MAX_MOVES - 1`; `MAX_MOVES` is 468 |
| fallback it rewrites anything else to | **1** | Pound (`MOVE_POUND`) |

The 33 leftover members are a binary-match leftover, not expansion slots.
`tools/dataproc/src/moveproc.c` says so (`MATCH DETAIL: The retail game contains
additional entries in the animation scripts archive`) and both stubs call
`Func_Nop` / `Func_AnimExample` / `Func_SoundExample` / `Func_GenericExample`
then wait a second. StartMove never reaches them: anything past 467 becomes
Pound before the NARC read.

A typical authored script is a dozen lines (Pound, Tackle, Earthquake). The
largest is Blast Burn at 14,001 bytes. They do not share: 467 of 468 hashes
are unique, so "copy an existing one and rename it" is not how this archive
was built.

## The modern list, as this tree actually holds it

Two different "moves the engine never drew" live here, and they are not the
same gap.

**Official post-DS moves** (Moonblast and everything else the DS never
numbered) have **no source**. They are not in the engine table, not in the
31914 overlay, and not in the server's `MoveRegistry` (467 entries, last id
Shadow Force — `codegen`'s own test). `mmo_display_move_name(468)` traps.
`decomp/pokeblack` is still an item list. There is no count to price against,
because there is no list.

**Custom overlay moves** are PokeMMO's own catalogue, not a Gen-5+ table.
`src/display_overlay.gen.h` holds **91** names at 1000..1096 (six holes:
1026, 1038, 1039, 1045, 1047, 1053). Trick-Or-Treat is 1000. Ten of those
strings are debug or placeholder (`DEBUG_MAXPOW_*`, `FORM_CHANGE_TO_1`,
`{STRING_N}`). None of them has a type (`mmo_display_move_type(1000)` is
`MMO_TYPE_INVALID`). The mapper already prints the overlay name and plays
Pound.

The server cannot send either kind today. A live fight's move ids are 1..467
by construction of both halves.

The 31914 client is not an animation oracle. Its battle scene is a 1.25 s
lunge (`wR`); it does not play these `anim.s` scripts at all. Retail is the
spec for the wire, not for the platform.

## What authoring one would cost

Adding a member StartMove will play is not a patch. It is a ROM rebuild:

1. A new `res/moves/<name>/{anim.s,data.json,script.s}` in the engine tree
   (or a stack of those files as a patch — the same bytes).
2. A `MOVE_*` row in `generated/moves.txt`, which raises `MAX_MOVES` and
   therefore `NUM_VALID_MOVES`.
3. A particle member in `battle_particles.narc` unless the script is one of
   the 43 that load none. Those members are binary SPA, average 5 KiB, 485
   already in the archive.
4. A sound the script can name, from the engine's own sseq set.
5. A rebuild of `anim_scripts.narc` and the move table, then of the ROM.

The 33 leftover members do not skip any of that. Playing one as-is is a
debug example, not a move. Replacing one still needs a real script, still
needs StartMove's clamp raised, and still has no picture to author from.

Reuse of an existing member — "Play Rough plays as Double-Edge" — is a
mapping table with no oracle. No capture assigns a post-DS or overlay id to
a Gen-4 member. A type-based alias is the same guess, and the overlay ids
have no type to key on.

## What this client does

The visible fallback already shipped stays. `mmo_battle_map_move` asks
`mmo_id_move_from_server`; an id it refuses becomes SET_MOVE_ANIMATION of
Pound with `fallback` set. Overlay-only 1000 is the same path as 468. The
host can print the reason. Nothing here invents a script, a particle, or an
alias.

Authoring remains **not planned**. The engine being ours made it possible
and priceable; the measurement is that the price is original content with
no source and no oracle, paid as a ROM rebuild this repository is not
allowed to write. That is a different sentence from "the engine is
read-only so we cannot", and it is the one that holds.

`tests/anim_test.sh` keeps the numbers on this page equal to the overlay,
the fallback define, and — when the checkout and its ROM are present —
the `anim.s` count and the NARC member count.
