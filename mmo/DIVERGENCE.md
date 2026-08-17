# Where the retail client's answer does not transfer

<!-- origin: retail | DIVERGENCE.md — the region-to-ROM-to-provider mapping, the
     ROM config keys and labels, and every literal a row is evidenced with are
     read out of the 31914 client's own classes and shipped data; see ORIGINS.md -->

This project treats the decompiled PokeMMO 31914 client as the specification for
what a client **sends and expects**, and that is right: the wire is retail's, and
where our server disagrees the server is what gets corrected.

It does not follow that retail's answer to any *other* question is ours. Retail
is a rewritten engine with no decompilation of the games behind it, so it finds
every table, sprite, tileset and song at an offset inside a cartridge image the
player supplies. This client is the game's own code, built from a decompilation,
drawing out of a ROM it builds itself. Most of what retail does about assets,
maps, rendering, text and sound follows from the first sentence and answers a
question we do not have.

So this page exists to stop "the retail client does X" from being an argument on
its own. It is the sibling of [SURFACES.md](SURFACES.md) — that page is where
retail *is* the specification, this one is where it is not — and it is the place
the earlier registers point when they refuse to copy something.

**The test, applied to every row below.** Two questions, and either one is enough
to disqualify the argument:

1. **Does X follow from retail having no decompilation?** Its offset tables, its
   five ROM slots, its ROM-corruption dialogs and its per-ROM-build fallbacks are
   all the same answer to a problem we solved differently at build time.
2. **Is X dated?** 31914 is frozen here on purpose ([FIXTURES.md](FIXTURES.md))
   and is a pre-Fairy build against a protocol the live servers moved past. An
   absence in it can be an absence in 2023 rather than a decision.

What is left after both — the wire, the screens, the key defaults, the feed
format — is retail as specification, and the last two sections say so.

## How this was measured

The frozen 31914 jar, extracted and decompiled, in the lab tree that is not part
of this repository — third-party bytes, gitignored, and nothing in the build
reads from them. Every retail claim below names the class and the literal it was
read from, so re-checking one is a grep in that tree. Our side is read out of
this repository, and that half is what `tests/divergence_test.sh` re-checks on
every `make test`.

Nothing here is inferred from a name. Where a reading is incomplete it says so.

## Retail reads five commercial ROMs; that is the root of nearly all of it

`f/eR0.java` is the client's config class, and it declares **five** ROM path keys
— `client.roms.fr`, `client.roms.em`, `client.roms.nds`, `client.roms.nds2`,
`client.roms.nds3`. Its own UI text names them (`data/strings/strings_en.xml`,
string ids 90–94): **Fire Red, Emerald, Black/White, Platinum, Heart
Gold/SoulSilver**. `f/Zm.java`'s import switch assigns slots 0–4 in that order,
and labels slot `i` with string `90 + i`. `f/l21.java`'s `bP0`/`fG` dispatch then
reads back which provider serves each **region id on the wire** — the same id
space `common/enums/Region.kt` already carries on our side, and the same one
`src/game.c`'s `load_map_is_nds_region` splits:

| region id | region | ROM slot | provider class |
|---|---|---|---|
| 0 | Kanto | Fire Red | `Ve0` (GBA, offset-driven) |
| 1 | Hoenn | Emerald | `Ve0` (GBA, offset-driven) |
| 2 | Unova | Black/White | `f/ZH.java` (NARC) |
| 3 | Sinnoh | Platinum | `f/CoM2.java` (NARC, named paths) |
| 4 | Johto | Heart Gold/SoulSilver | `f/kl.java` (NARC) |
| 10 | "PokeMMO" (string 250010) | **none** | its own `.pm3d` map files |

Region 10 is the one row with no cartridge behind it, and `f/l21.java`'s `fG`
answers `true` for it before it looks at anything.

The two GBA providers are driven by `data/offsets/` — nine `.dat` tables loaded
in `f/bc0.java`, one per ROM build, whose ids are all `BPRE`/`BPRS`/`BPRI`/`BPRF`/
`BPRD` and `BPEE`/`BPES`/`BPEI`/`BPEF`/`BPED`, registered address by address in
`f/DK.java` — 993 lines of hardcoded file offsets, which is what a program does
when it has no source for the thing it is reading. The three DS providers open
NARC paths directly: `f/ZH.java` and `f/kl.java` are lists of `/a/0/0/4`-style
archive names, and `f/CoM2.java` reads Platinum's by name
(`/poketool/trainer/trdata.narc`).

**We have the sources those offsets are guesses about.** The engine's `res/` is
the data, `mmo/DATA_SOURCES` pins the decomp checkouts the server reads the same
tables out of, and the ROM this client draws from is one this project builds. No
row below is about retail being sloppy; each is about it paying a cost we do not
have to pay, and arriving somewhere we should not follow by default.

## The rows

| question | retail's answer | why it does not transfer | ours |
|---|---|---|---|
| where game data comes from | five player-supplied retail cartridges, read at runtime by offset or by NARC path | it has no decompilation; we do, and `res/` plus the decomp submodules are the same data with names on it | the engine's own build output, and `mmo/TABLES` / `mmo/DATA_SOURCES` on the server side |
| what bounds drawable content | whichever ROMs the player imported — up to Gen 5, from the Black/White reader | the ceiling is a property of the player's disk, not of the program; ours is a property of the archive we built | the built ROM's archive member counts, refused past their end (`src/sprite.c`) |
| map geography | three generations of map format at once, because three generations of ROM are open | the wire keeps the region/bank/map triple that comes from, and we carry it verbatim — but drawing a GBA map body is a second interpreter, not a consequence | one region drawn, the triple carried as sent (`include/game.h`, `include/client.h`) |
| the renderer | libGDX over LWJGL — GLFW, OpenGL, OpenAL, twelve GLSL shaders in `data/shaders`, `client.graphics.width` defaulting to 1024x768 | it wrote a renderer, so resolution and field of view are its own free parameters; ours are the DS hardware's, emulated | a 256x192 dual-screen frame page the window scales (`include/view_channel.h`) |
| text drawing | FreeType over `NotoSans-Medium.ttf` / `NotoSans-Bold.ttf` (`f/Kd.java`) | there is no DS glyph bank in that program to be bound by; there is in this one, and the seven-character name field is a real constraint here | the engine's font banks and charmap; Phase 16.3 owns the question |
| UI text | its own string catalogue, `data/strings/strings_*.xml`, ten languages beside English | a rewritten client has to carry its own UI text; ours resolves a server text id into the engine's own banks | `src/idmap.c`'s bank/entry mapping — **and see below: this is one retail may be right about** |
| music | two ROM-native players it ships as native libraries: `Agbplayj` for GBA sequences and `Sseqj.loadSDAT` for the DS ones (`f/ze.java`) | it needs a player because the music is inside somebody else's binary; the port already plays the DS sequence data | the base port's own sound path; Phase 16.6 owns it |
| the front door | a signed update feed and an in-place patcher over its own installed files | it distributes binaries and must update them; we verify an install and deliberately do not fetch (SETTLED §46) | `launcher/feed.c` verify-and-refuse, `mmo/FEED.md` |
| a region the player cannot enter | dropped from the list: `C6.java` walks `xq1.CH0` and only adds a region its ROM dispatch answers for, so an unimported region is simply not there | it is choosing between worlds a player already owns; we are choosing between worlds that exist and worlds that are not built, and a list of one says the wrong thing about what this is | every region is listed and greyed with the reason it cannot be picked (`src/region.c`), and a join into an undrawable one ends in that sentence rather than an empty map |
| what a character looks like | twelve cosmetic slots composited over a custom mesh (hair, hat, top, …) | it wrote those garments; this engine draws one object-event sprite per body, with a palette baked into the texture, so a slot's type and colour have no picture here | gender picks a trainer model; a type at or above 512 is our catalog index into the sprites the engine already ships (`src/appearance.c`); types below that are kept and not drawn |
| content of its own | a second, non-cartridge pipeline: `data/maps/*.pm3d` (`f/pD1.java`) | this one is a precedent to follow, not to reject — see below | Phase 15 has not built it yet |

## What retail is right about, including one we have not taken

Naming the divergences is only half the point; the other half is that the list is
short, and everything off it is still retail's call.

* **The wire.** Every opcode, layout and field meaning. That is `SURFACES.md`,
  `FIXTURES.md`'s `retail` and `spec` classes, and the standing rule that our
  server gets corrected when it disagrees.
* **The screens.** What an MMO client has that a single-player game does not — a
  broker, a guild window, a chat surface, a nameplate layer.
* **Its input defaults**, already taken: retail confirms with Z and cancels with
  X, the opposite way round from the base port, and `SETTINGS.md` says so.
* **The feed format**, transcribed rather than invented, in `launcher/feed.c`.
* **A content pipeline outside the cartridge, with a region id of its own.**
  `data/maps/1.pm3d` is 1.1 MB of map in retail's own format, loaded by name in
  `f/pD1.java` and `f/Fk1.java`, next to a client that otherwise reads maps out
  of ROMs. It is region **10**, named "PokeMMO" in its own strings, and it is the
  one region its ROM-provider dispatch answers for without a ROM. That is exactly
  the shape Phase 15 wants — loose authored content, no cartridge, addressed on
  the same wire as everything else — arrived at independently, and our own
  `load_map_is_nds_region` already lets region 10 through. 15.1/15.2 should treat
  it as evidence the shape works and as the id to build on.
* **A server-driven string catalogue.** Retail carries its own UI text in ten
  languages and does not ask the ROM for it. Move and ability text is the
  same shape: ROM banks at four fixed bases, then `strings_en.xml` on top.
  This client now does that lookup (`mmo_display_string`). The rest of the
  UI catalogue is still the engine's banks.

## Where retail is simply wrong, and we did not copy it

Distinct from the rows above: these are defects, not consequences. 6.9.5 found
both while transcribing the feed and left them here to be listed.

* **`needsRepair` is inverted at the source.** The retail updater decides a file
  needs repairing when its size is at or *above* the expected floor, so an
  intact file repairs and a truncated one does not. `launcher/feed.c` implements
  the intended test, and `mmo/FEED.md` records the divergence at the function.
* **It accepts any non-empty string as a sha256.** Ours requires 64 hex digits,
  because a feed entry whose hash is the word `unknown` must not verify.

Neither is dated and neither follows from any architecture. They are bugs, and
"retail does it" is at its weakest here.

## Dated rather than architectural

* **31914 has no eighteenth type.** Fairy is Gen 6; this build predates it
  everywhere in the tree ([DISPLAY.md](DISPLAY.md), SETTLED §45). "Retail does not
  have Fairy" says nothing about what a client should do with one.
* **The live servers are past this revision.** `MMO_CLIENT_REVISION` is 31914
  because that is the build our captures came from; a surface retail added later
  is invisible here and its absence is not evidence.

## The correction this page makes

`ASSETS.md` said the 31914 client "can draw at most Gen 3's 386 species — fewer
than this engine's 493, not more", reasoning from the nine GBA offset tables. The
offset tables bound the **GBA** path only. The same client opens three DS ROMs,
and `f/ZH.java` — the provider `l21.bP0` returns for region 2, Unova, whose ROM
slot is Black/White — walks `/a/0/0/4` as **712 slots at a stride of 20**, which
is that ROM's own Pokemon graphics archive. Retail draws Gen 5 species; it reads
them out of the player's cartridge.

What survives, and is the part that mattered: **retail ships no Pokemon art at
all**, so it is not a source this project can take art from, and `ASSETS.md`'s
refusals stand unchanged. What changes is the shape of the option in front of
15.6 — drawing a Gen 5 species has a known method (read the player's Black/White
ROM the way retail reads it, against a decompilation of that ROM the server
already has as a submodule), and it costs a fifth commercial cartridge. That is a
content and licence decision, still not a code one.

## The anchors

`tests/divergence_test.sh` re-reads the `ours` half against this repository, and
it never SKIPs. The `retail` half is a citation and not a check: that tree is not
part of this repository and nothing in the build may read from it, so a check
over it would gate nothing on a clean checkout. The check does require both
columns to still parse and to still be there, so the evidence cannot quietly go
missing from the page.

    ours   src/sprite.c              mmo_sprite_locate
    ours   include/game.h            MMO_GAME_OP_GBA_MOVE
    ours   include/client.h          is_nds
    ours   include/view_channel.h    PLATREVAMP_VIEW_W
    ours   src/game.c                load_map_is_nds_region
    ours   src/region.c              mmo_region_undrawable_reason
    ours   src/appearance.c          MMO_APPEAR_BODY_TYPE_BASE
    ours   src/idmap.c               mmo_id_text_from_server
    ours   src/display.c             mmo_display_type_from_wire
    ours   src/display.c             mmo_display_string
    ours   include/login.h           MMO_CLIENT_REVISION
    ours   launcher/feed.c           mmo_feed_should_download
    ours   launcher/launch_plan.c    mmo_launch_check
    retail f/eR0.java                client.roms.nds2
    retail f/eR0.java                client.graphics.width
    retail f/bc0.java                data/offsets/
    retail f/DK.java                 BPRE
    retail f/ZH.java                 /a/0/0/4
    retail f/l21.java                bP0
    retail f/xq1.java                CH0
    retail f/ze.java                 Sseqj.loadSDAT
    retail f/ze.java                 com.pokeemu.agbplayj.Agbplayj
    retail f/Kd.java                 NotoSans-Medium.ttf
    retail f/pD1.java                .pm3d

## What this page cannot see

* **It is a reading of one build.** Every retail row is 31914's. A row can rot by
  retail changing, and nothing here would notice; the check only catches our half
  moving.
* **Which provider serves which asset is only partly read.** The generation-id
  dispatch is measured and so is the Black/White sprite archive; the full
  per-asset routing across the five ROMs is not, and no row above depends on it.
* **Nothing here was run.** The lab client is driven headfully elsewhere; these
  are readings of its code and its shipped data, not observations of a session.
