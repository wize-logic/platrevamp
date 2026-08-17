# Where the code came from

This client is a hybrid of two programs that are not ours. The pokeplatinum PC
port supplies the implementation and the decompiled PokeMMO 31914 client
supplies what an MMO client is, and code has been carried across from both. That
is deliberate and it is allowed — but only for as long as anyone can still point
at the regions and say which is which. Once a carried region is indistinguishable
from a written one, the licence position stops being recoverable and a
clean-room rewrite stops being scopeable, because nobody can say what would have
to be rewritten.

So each carried region declares itself, in place, next to itself:

    origin: <class> | <anchor> — <what was taken, and from where>

inside whatever comment the file's language uses, and every declaration has a
row in the table below. `tests/origin_test.sh` checks the two against each other
and fails the build if a region is undeclared, a marker has no row, a row names
an anchor that no longer exists, or a file that mentions the retail client is
neither declared nor exempt.

## The classes

| class | means | what it costs |
|---|---|---|
| `retail` | the content is the decompiled PokeMMO 31914 client's — its logic transcribed, its layouts read out of its own readers, its constants lifted, or its bytes | not ours to relicense. Every row here is a line item in a clean-room rewrite, and the reason this file exists |
| `engine` | the content is derived from the pokeplatinum PC port at `$ENGINE_DIR` (GPLv3) | compatible with our AGPLv3 and settled since 6.5.2, but it is still someone else's code and the release has to say so |

Anything not in this file is either written here or generated at build time from
a source with its own declared pin — the decomp submodules, which are tracked by
`DATA_SOURCES` and `tools/data_surface.sh` rather than here, because a rendered
table is reproducible from a pin and a carried region is not.

**This is not `FIXTURES.md`, and the two axes cross.** That file asks how much a
fixture is worth *as evidence*: a `spec` vector is one read out of retail's
bytecode, a `provisional` one is a round-trip through our own encoder. This file
asks *whose content it is*. A `spec` fixture is retail-origin; a `provisional`
one is not; a `standard` one is neither. Folding the two would make one column
mean two things, so a file can and does carry both markers.

## What is not a carried region

- **The mod sources** (`mods/platrevamp/src/*.c`) call into the engine and describe
  its behaviour at length, but no engine function body was copied into them.
  Naming a symbol you link against is not carrying it.
- **A path or a version string.** Most of the tree mentions `pc/...` or
  `pokeplatinum` because a build rule or a test boots the port. That is a
  reference, which is why the automatic sweep below runs on the retail token set
  only: an engine path token hits thirty-eight files and four of them are real,
  and a check that cries wolf thirty-four times is a check nobody reads.
- **This file and `tests/origin_test.sh`**, which name the retail client because
  they are the ledger and the checker. Declaring the ledger inside itself is
  circular; they are exempt below instead.

## The regions

| file | anchor | origin | what was taken, and from where |
|---|---|---|---|
| SURFACES.md | SURFACES.md | retail | the whole page: the screen names are the retail client's own theme files, the class ancestry is its jar's, and both opcode tables are dumped from its dispatch tables |
| BATTLE.md | BATTLE.md | engine | the 67 command names and numbers from `enum BattleCommand` (`include/constants/battle/battle_controller.h`) |
| tests/battle_cmd_test.sh | battle_cmd_test.sh | engine | re-reads those names out of the engine header and the three s2c lists out of GameProtocol.kt |
| FIXTURES.md | FIXTURES.md | retail | the `retail` and `spec` rows quote field meanings read out of 31914's own readers; the classification scheme around them is ours |
| include/login.h | MMO_CLIENT_REVISION | retail | 31914 is the retail client's own build revision, which our login request has to put on the wire for the server to accept it |
| include/game.h | mmo_load_entity | retail | the LoadEntity (0x05) layout, transcribed from 31914's own reader rather than from our encoder — the gender byte, the two-bit heading with its 0x08 flag, the SkinSet mask's top-bit override and the bare-string 0x10 tail |
| include/game.h | mmo_chat | retail | the ChatMessage (0x09) layout and the type bytes, transcribed from 31914's `f/lU1.qP1` / `f/XR0` — system (wire 16) is the short form; TEAM (wire 8) is not |
| include/game.h | mmo_battle_entity_delta | retail | the event-stream layouts, walked from 31914's own readers (`f/Y9` 0x16, `f/L80` 0x33, `f/qx0` 0x79, `f/Ln1` 0x31, `f/CO1` 0x32). Switch-in (0x35) has no 31914 body in the playthrough |
| include/game.h | mmo_battle_slot_flag | retail | 0x36 / 0x37 / 0x14: `f/kc1.qP1` (slot then two bytes compared to 1), `f/ZR1.qP1` (kind, short, sub-kind; sub-kind 4 grows a detail), and a bare monster record (`read_monster`) |
| include/battle_anim.h | MMO_BTLCMD_SET_MOVE_ANIMATION | engine | command numbers and sizes from `include/constants/battle/battle_controller.h`, confirmed on a lab fight; the Pound fallback is `BattleAnimSystem_StartMove`'s own |
| src/battle_anim.c | mmo_battle_map_move | engine | a move the engine has plays as itself, one it does not plays as Pound; a STAT sub-event plays the WE_SUB stat_boost / stat_drop pair from `generated/battle_sub_animations.txt` |
| src/battle_anim.c | mmo_battle_map_switch | engine | a 0x35 is RETURN then SHOW, a 0x37 catch is OPEN_CAPTURE_BALL, a 0x36 prompt is SHOW_PARTY_MENU, a 0x79 is UPDATE_EXP_GAUGE plus PLAY_LEVEL_UP when the fight also sent stats |
| tests/battle_anim_test.c | battle_anim_tests_run | retail | the 0x33 bodies are the same 31914 fight `retail_test.c` pins |
| tests/battle_anim_test.c | MMO_BTLCMD_SET_MOVE_ANIMATION | engine | command numbers, the 88-byte SET_MOVE_ANIMATION layout and the Pound fallback, measured from a lab fight |
| include/game.h | mmo_battle_select | retail | the 0x32 tails, walked from 31914's own writer (`f/z30.d02`): MOVE short+byte, ITEM short+s64+byte, SWITCH short, RUN nothing |
| src/game.c | mmo_game_write_battle_select | retail | the same tails, written the way that writer writes them |
| src/game.c | mmo_game_read_chat | retail | the same walk: type, then either just the message or sender id, sender name, language, one unknown byte, message |
| src/game.c | mmo_game_read_battle_entity_delta | retail | the same walks: mask-then-groups, source-then-targets, packed prompt, counters, and the three serialized-entry lists |
| include/game.h | mmo_incubators | retail | the breeding and incubator field meanings, and the two constants (8 slots, 500 uses) that come from the retail client's own item and screen text |
| include/game.h | mmo_local_character_delta | retail | the 0x0C walk, transcribed from 31914's `f/cd1.qP1` — S16LE mask, bit 0x1 the cash S32LE written to HT, bit 0x40's kind the PU0.kP byte |
| include/game.h | mmo_shop_catalog | retail | the 0x23 walk, transcribed from 31914's `f/s21.qP1` — S8 kind (-1 closes), flags, currency kind, the groups those flags name, then item/stock/price |
| src/game.c | mmo_game_read_local_character_delta | retail | the same walk, including the signed-byte status-list length that `new QB[get()]` throws on when negative |
| src/game.c | mmo_game_read_shop_catalog | retail | the same 0x23 walk, including kind 3's extra pair lists |
| src/game.c | mmo_game_write_shop_buy | retail | c2s 0x23, written the way 31914's `f/Z02.d02` writes it |
| src/game.c | mmo_game_write_shop_sell | retail | c2s 0x24, written the way 31914's `f/ok0.d02` writes it |
| src/game.c | read_skin_set | retail | the SkinSet walk — slot mask, compressed word, and the extra byte the top-bit flag adds per slot — transcribed from 31914's reader |
| src/game.c | read_monster | retail | the monster-record walk, field for field at each field's own width, transcribed from 31914's reader so the walk ends exactly where the client's ends |
| tests/game_test.c | game_tests_run | retail | the `spec` fixture bodies are laid out to 31914's own readers, and the comments name its classes and methods directly (`f/QX.qP1` and four more) |
| tests/login_test.c | login_tests_run | retail | the pinned head is bytes the real 31914 client composed |
| tests/retail_test.c | retail_tests_run | retail | every payload is lifted verbatim from a 31914 client session |
| include/region.h | mmo_region_at | retail | the region roster's membership and the order it is drawn in — Kanto, Johto, Hoenn, Sinnoh, Unova, then the cartridge-free region 10 — from 31914's `f/xq1.java` |
| src/region.c | roster | retail | the same two id sequences as the table itself (`CH0` and `kR`); which rows are selectable and every reason string are ours |
| tests/region_test.c | region_tests_run | retail | the two id sequences it pins are `CH0` and `kR` read straight out of that class |
| include/appearance.h | mmo_appearance_at | engine | graphics ids and the walk-controller set they come from (`generated/object_events_gfx.txt`, `Unk_ov5_021FB97C`); which rows are offered is ours |
| src/appearance.c | catalog | engine | the same graphics ids and walk-controller membership as the table; offered flags and reason strings are ours |
| tests/appearance_test.c | appearance_tests_run | engine | the two default graphics ids (0 and 97) and the walk-controller membership the catalog is built from |
| src/display.c | mmo_display_type_from_wire | retail | the compact type numbering: 31914's own second id per type, `???` at -1 and the seventeen real types packed into 0..16, read out of its type enum |
| src/display.c | mmo_display_string | retail | 31914's catalogue overlay: XML at 110000 / 120000 / 210000 / 220000 wins over the ROM banks those bases fill; the bases were read out of `f/nV0.java` |
| src/display_overlay.gen.h | MMO_DISPLAY_OVERLAY | retail | the 31914 `strings_en.xml` entries at those four bases: Hail as Snowscape, Sturdy's short description, Protean and the rest of the custom 500-block |
| tests/display_test.c | RETAIL_MATCHUP | retail | the 31914 client's own dense type-effectiveness rows and its per-type compact id, read out of the type enum it fills in at class-initialisation time |
| tests/display_test.c | OVERLAY_STURDY_DESC | retail | string 220005, Hail as Snowscape (110258) and Protean (210547), read out of that same catalogue |
| launcher/feed.c | mmo_feed_parse_update | retail | the update feed's document shape and every rule that accepts or drops an entry, transcribed from the retail updater's `FeedManager.parseUpdateFiles` and `Util.sanitize` |
| launcher/feed.c | mmo_feed_should_download | retail | the order a file is decided to be in scope in — the `only_if_not_exists` short circuit, the present-file case that ignores platform, and the absent-file filter — from that updater's `UpdateFile.shouldDownload` |
| launcher/feed.h | mmo_feed_file | retail | the feed's own attribute set and the four document names, which are the retail updater's |
| tests/feed_test.c | feed_tests_run | retail | the two feeds and both detached signatures are the operator's own bytes; see FIXTURES.md |
| tests/surfaces_test.sh | surfaces_test.sh | retail | the four one-sided opcode lists it re-reads out of `SURFACES.md` are the retail client's dispatch tables |
| DIVERGENCE.md | DIVERGENCE.md | retail | the region-to-ROM-to-provider mapping, the five ROM config keys, the ROM labels out of its own string table and every literal the rows are evidenced with, read out of the 31914 client's own classes |
| tests/divergence_test.sh | divergence_test.sh | retail | the retail half of the anchor block it re-reads is those same literals; re-reading them is what it is for |
| SETTINGS.md | SETTINGS.md | retail | the 31914 client's config-key namespace by group and its thirty bindable actions with the default key each carries, read out of its own action table and its own keycode names |
| viewer/view_input.c | VIEW_DEFAULT_MAP | retail | the confirm and cancel keys — 31914's KEY_A and KEY_B defaults, which are the opposite way round from the port's |
| src/sprite.c | mmo_sprite_locate | engine | the sprite-archive arithmetic: BuildPokemonSpriteTemplate's default arm transcribed line for line, and the fourteen pl_otherpoke bases read out of that same function into src/sprite_index.gen.h |
| include/view_channel.h | PLATREVAMP_VIEW_VERSION | engine | the frame-page layout, mirrored from the publisher's `pc/include/pc_view.h`; `make viewcheck` compiles the two side by side |
| viewer/view_geom.h | platrevamp_view_upscale | engine | the layout rules, the pen inversion and the EPX/AdvMAME scalers, from `pc/sdl/pcview.c` |
| viewer/view_input.h | view_input_bind | engine | the scancode map's shape, the positional gamepad map and the level-not-event reading, from `pc/sdl/pcview.c`; the confirm and cancel defaults are retail's and declared above |
| viewer/viewer.c | viewer_size_to_frame | engine | the seqlock read, the audio cushion, the layouts and the scalers, from `pc/sdl/pcview.c` |

## Declared without an in-place marker

Some carried content cannot hold a comment. It is declared by path prefix
instead, and everything under the prefix is covered.

| path | origin | why no marker |
|---|---|---|
| mods/platrevamp/patches/ | engine | a unified diff is engine source by construction — its context and removed lines are the port's own code, and a leading comment line is not something `patch` is guaranteed to skip |

## Exempt

- exempt: ORIGINS.md — the ledger; declaring it in itself is circular
- exempt: tests/origin_test.sh — the checker; it names the retail client because the token sweep is what it is for
- exempt: DISPLAY.md — the register of what display data has a source and what has none; naming which of the four candidate sources holds a type table is the page's whole content, and it carries none of them
- exempt: include/display.h — describes what the retail client's type space does and does not contain, so a reader knows why the eighteenth type traps; the numbering it describes is carried in src/display.c, which is declared above
- exempt: ASSETS.md — the register of what this client has art for and what nothing here has any; it names the retail client to record what that program ships and where it reads the rest from, and carries none of it
- exempt: ANIM.md — the register of what this engine can play as a move animation and what authoring one would cost; it names the retail client to record that that program does not play these scripts, and carries none of them
- exempt: include/sprite.h — describes what the retail client's asset sources are and are not, so a reader knows why a species past the engine's last is refused; the arithmetic it fronts is carried in src/sprite.c, which is declared above
- exempt: Makefile — its comment on `display_gen_test.sh` says which of the two type-table checks the retail client is the oracle for; a build rule reaching for no retail content
- exempt: tests/display_gen_test.sh — re-derives the type and data tables from the engine, and the overlay from the 31914 catalogue when that file is present; it names the retail client to say which half it is checking
- exempt: tools/gen_display_data.py — writes the engine fill and, when pointed at it, the 31914 overlay; the carried strings land in src/display_overlay.gen.h, which is declared above
- exempt: launcher/feed_verify.c — RSASSA-PKCS1-v1_5 over SHA-256 is RFC 8017's, and the DigestInfo prefix in it is that document's own; it names the retail client only to say whose feeds the result is tested against
- exempt: FEED.md — the register of what the front door checks before it forks and what it deliberately does not do; it names the retail updater to record where the format came from and which two of its answers are not copied
