# Fixture provenance

<!-- origin: retail | FIXTURES.md — the retail and spec rows quote field meanings
     read out of 31914's own readers; see ORIGINS.md, which asks whose content a
     region is where this file asks what a fixture is worth as evidence -->

Every fixture in the client's test suite pins bytes. What that pin is *worth*
depends entirely on where the bytes came from, and until this file existed the
suite did not say. A vector built from this project's own server codec proves
the client and the server agree with each other; it proves nothing about the
protocol, because the server is an incomplete implementation of it. A vector
taken from the real 31914 client's own stream does prove something about the
protocol. Both look identical in a test that passes.

So each fixture declares its class, in place, next to itself:

    /* provenance: <class> | <anchor> — <evidence> */

and every declaration has a row in the table below.

**This page is not machine-checked any more.** `tests/provenance_test.sh` used
to compare the tags against the table; it was removed on 2026-08-20 with the
rest of the doc-consistency suite. What the classes mean, and the rule that a
`retail` fixture is bytes somebody captured rather than bytes we invented, are
unchanged.

## The classes

| class | means | worth |
|---|---|---|
| `retail` | the bytes are the real 31914 client's, or are byte-identical to bytes it sent | evidence about the protocol |
| `spec` | built by hand to the layout the decompiled 31914 client's own reader accepts, read out of its bytecode rather than its decompiled source | evidence about the protocol, one step weaker than `retail`: it says what the client would accept, not what was seen on a wire. Use it for the branches no live session reaches |
| `transport` | the frame envelope and opcode layer, confirmed byte-for-byte against a retail capture | evidence about the envelope, not about any body |
| `standard` | a published standard's own test vectors (FIPS 180-4, RFC 4231, RFC 6979, NIST SP 800-38A, CRC-16/ARC, zlib) | evidence, independent of this project entirely |
| `provisional` | derived from this project's server codecs, or a round-trip through the client's own encoder | **not evidence about the protocol.** It still runs, and it still catches regressions in our own behaviour — but a task correcting that codec toward retail may retire it rather than be blocked by it |

A `provisional` row is not a defect to be fixed on sight. It is a statement
that the fixture defends our behaviour, so if retail disagrees, retail wins and
the fixture goes.

**`retail` means something different in each direction, and the difference
matters.** The captures were taken with the real client pointed at *our* server,
so a **c2s** payload is bytes retail composed — evidence about the protocol, full
stop. An **s2c** payload is bytes our server composed and retail merely accepted:
it pins the envelope, the opcode and the total length, and it says the client did
not choke — but it cannot say what a field *means*, because our encoder is what
chose the bytes and a wrong field split reads the same three bytes as a right one.
For meaning in the s2c direction the oracle is the client's own reader in
bytecode, which is what `spec` records. A story-variable entry survived a whole
task as "retail-confirmed" on exactly this confusion: seven three-byte entries
decoded and consumed the block to the last byte, and the key and the value were
still the wrong way round.

## Where retail bytes live

Captured payloads are committed under the repository's existing capture-fixture
tree — `protocols.game/src/test/resources/fixtures/` and the login server's
equivalent — one file per packet, named `<name>_<client version>.bin`. The
client reads them from there rather than keeping a second copy; `retail_test.c`
is the suite that does it, and `MMO_REPO_ROOT` (set by the Makefile) is how it
finds them.

## The table

| file | anchor | class | evidence |
|---|---|---|---|
| tests/retail_test.c | retail_tests_run | retail | every payload is a packet lifted verbatim from a 31914 client session; the c2s ones are bytes retail composed, the s2c ones bytes it accepted (see the note above) |
| tests/codec_test.c | LOGIN_REQ_HEX | provisional | the server's LoginRequest body; retail's is 32 bytes longer, pinned as a divergence in retail_test.c |
| tests/codec_test.c | test_framing | transport | the u16-LE self-including length frame, confirmed on every retail packet |
| tests/codec_test.c | test_primitive_roundtrip | provisional | the client's own encoders read back by its own decoders |
| tests/net_test.c | net_tests_run | transport | frame reads over the confirmed envelope; the bodies are arbitrary |
| tests/crypto_test.c | crypto_tests_run | standard | FIPS 180-4 (SHA-1/SHA-256), RFC 4231 (HMAC), NIST SP 800-38A (AES-CTR) |
| tests/checksum_test.c | test_crc16 | standard | the CRC-16/ARC check value for "123456789" (0xBB3D), plus the server's own vector |
| tests/checksum_test.c | test_hmac_profile | standard | HMAC-SHA256 over payload‖be32(round), computed independently |
| tests/p256_test.c | p256_tests_run | standard | RFC 6979 A.2.5 and OpenSSL-minted key vectors |
| tests/deflate_test.c | deflate_tests_run | standard | streams produced by zlib itself; the gzip member is python `gzip.compress(b'sync-ok', mtime=0)` |
| tests/session_test.c | CLIENT_HELLO_FRAME | transport | 19 bytes, opcode 0x00, framed — the shape retail sends; the body is our own derivation |
| tests/session_test.c | test_client_ready | transport | opcode 0x02 and the length-prefixed P-256 point |
| tests/session_test.c | test_derive | provisional | the tripleHash KDF and its AES-CTR seeds, from the server's implementation |
| tests/session_test.c | SERVER_HELLO_BODY | provisional | a live ServerHello from our login server, back when the signature covered the point alone; it is now the vector for the refusal. The field layout is still the server's |
| tests/session_test.c | SERVER_HELLO_BOUND16, SERVER_HELLO_BOUND2 | transport | the same captured point, signed by `openssl dgst -sha256 -sign` over (point ‖ checksum size ‖ big-endian hello timestamp) under the key the client pins. The pin is the build's `SERVER_ROOT_KEY`, so a suite built for another server's key fails these rows by design — build the tests with the default |
| tests/login_test.c | LOGIN_REQ_HEAD_HEX | retail | the head of login/c2s/11/login_request_31914.bin — the username, with manualLogin the client's own value |
| tests/login_test.c | LOGIN_REQ_TAIL_HEX | retail | the tail of the same capture from the method tag on, including both revisions and the os byte |
| tests/handoff_test.c | handoff_tests_run | provisional | built from the server's GameServerList/GameServerNodes codecs |
| tests/game_test.c | join_vec | provisional | derived from the server's JoinPacketCodec field order |
| tests/game_test.c | test_send_is_uncompressed | transport | opcode‖body with no compression flag c2s |
| tests/game_test.c | test_recv_decompresses | transport | the s2c opcode‖flag‖segment shape, flag 0 and 1 |
| tests/game_test.c | test_join_response | provisional | server-built; the same reader is pinned to retail bytes in retail_test.c |
| tests/game_test.c | test_select_character_encode | provisional | the client sends a zero characterIdHash where retail sends a real one (divergence pinned in retail_test.c) |
| tests/game_test.c | test_first_character_id | provisional | server-built list; the reader meets a real retail list in retail_test.c |
| tests/game_test.c | test_create_character_encode | provisional | empty SkinSet and the writer's own validation; the captured bodies live in retail_test.c |
| tests/game_test.c | test_pick_character | provisional | selection over a constructed list; the walk that feeds it meets a real capture in retail_test.c |
| tests/game_test.c | test_selected_character | provisional | the optional Bool in front of CharacterInfoCodecShort; the CharacterInfo walk is the same one retail_test.c pins to a real list |
| tests/game_test.c | test_movement_encode | retail | byte-identical to the retail MovementPacket body, re-pinned against the committed capture in retail_test.c |
| tests/game_test.c | test_face_encode | spec | the one-byte FaceDirection body is 31914's own writer (`f/GT.d02`) and the server's `enumByOrdinalByte` |
| tests/game_test.c | test_presence_decode | spec | the LoadEntity bodies are laid out to the 31914 client's own reader, including the gender byte, the packed heading, the skin-override flag and the string-only 0x10 tail that no live session produces |
| tests/game_test.c | test_world_state_decode | spec | the variable list follows the 31914 client's own reader — a short key over a byte value, not the reverse; the rest is the server's field order |
| tests/game_test.c | test_item_stack_update_decode | provisional | 0x42 laid out from BattleAddPokemonCodec; the 0x5000 tag that distinguishes a bag stack from a battle-side add is the server's item object-id convention |
| tests/game_test.c | test_local_character_delta_decode | spec | 0x0C walked from 31914's `f/cd1.qP1`; the money-only body is the committed capture, the other mask bits are laid out to that reader |
| tests/game_test.c | test_shop_catalog_decode | spec | 0x23 walked from 31914's `f/s21.qP1`; close, a one-line mart, the clerk-entity flag, and kind 3's extra pairs |
| tests/game_test.c | test_dialog_action_decode | spec | 0x21 walked from 31914's `f/iq1.qP1`; close, npc, creature-arg and species-arg bodies are the committed captures, the Twinleaf sign is the documented (bank 554, entry 12) pair, type 5 is qM1.Bs0, type 0x23 is qM1.mJ's U8-then-S16LE tail, type 0x31 is qM1.b's unused-unused-bank-count-entries tail |
| tests/game_test.c | test_dialog_reply_encode | spec | c2s 0x21 walked from 31914's `f/vG1.d02`; flags 0x0c / response 0 is the committed capture, response 1 is JP1's yes on qM1.Bs0 |
| tests/game_test.c | test_entity_interact_encode | spec | c2s 0x22 walked from 31914's `f/com7.d02`; S64LE entity id then S64LE token |
| tests/game_test.c | test_dialog_state_decode | spec | s2c 0x0E walked from 31914's `f/j1.qP1`; 1 locks, 0 releases, anything else is refused |
| tests/game_test.c | test_script_move_decode | spec | s2c 0x0D walked from 31914's `f/Qr0.qP1`; the walk and face bodies are the server's documented sequences, entity -1 is retail's local-avatar id |
| tests/game_test.c | test_objective_decode | spec | s2c 0xD4 walked from 31914's `f/Q60.qP1` and 0xD3 from `f/uV1.qP1`; empty bulk, one-entry bulk, and the /quest triple (id 1, value 3, count 5) |
| tests/game_test.c | test_ui_decode | spec | s2c 0x58/0x59/0x5A/0x5B/0x5C/0xD6/0xD8/0xD9/0xF1 walked from 31914's `f/AB1.qP1`, `f/mA0.qP1`, `f/lk1.qP1`, `f/Nt0.qP1`, `f/B5.qP1`, `f/UU.qP1`, `f/CoM8.qP1`, `f/a61.qP1` and `f/SI0.qP1`; the join's empty pages and scale 5, plus one named row and one option |
| tests/game_test.c | test_sync_decode | spec | s2c 0xA6/0xA7/0xAB/0xAC/0x77/0xF6 walked from 31914's `f/pg.qP1`, `f/el1.qP1`, `f/gX0.qP1`, `f/vG.qP1`, `f/cM1.qP1` and `f/nU0.qP1`; the open is XOR then gzip, pinned to python `gzip.compress(b'sync-ok', mtime=0)` |
| tests/game_test.c | test_compete_decode | spec | s2c 0x71/0x75/0x78/0x7B/0xA4 walked from 31914's `f/zS.qP1`, `f/Oa1.qP1`, `f/sp1.qP1`, `f/jo1.qP1` and `f/ZT1.qP1`; the modes that carry no list, the two bytes the tournament record drops, and the 1023 / 63 absent |
| tests/game_test.c | test_gm_decode | spec | s2c 0xA1 walked from 31914's `f/sy0.qP1` through `f/tK0.kq`, 0xA2 from `f/G7.qP1` and its `f/oO` enum, 0xF7 from `f/op.qP1`; c2s 0xA2 follows `f/QP.d02` and 0xA9 `f/TO1.d02`; every panel case including the three the enum names with no body and one byte it does not name |
| tests/game_test.c | test_friend_decode | spec | s2c 0x63 walked from 31914's `f/OE0.qP1`, 0x64 from `f/hk.qP1`, 0x65 from `f/oo1.qP1`, 0x66 from `f/As.qP1`; add/remove follow `f/Wp0.d02` / `f/yR.d02`; block is `f/Um1.d02`; trade request is `f/Lpt8.d02` |
| tests/game_test.c | test_guild_decode | spec | s2c 0x80 walked from 31914's `f/dn0.qP1`, 0x81 from `f/Vb.qP1`, 0x83 from `f/Od0.qP1`, 0x84 from `f/Mw.qP1`, 0x85 from `f/ok.qP1`, 0x86 from `f/Qs0.qP1`, 0x88 from `f/uI0.qP1`, 0x89 from `f/EB1.qP1`; create/disband follow `f/hp1.d02` / `f/pg0.d02` |
| tests/game_test.c | test_mail_decode | spec | s2c 0x97 walked from 31914's `f/ih.qP1`, 0x98 from `f/ia0.qP1`, 0x96 from `f/oP1.qP1`, 0x99 from `f/Ts0.qP1`; compose/page follow `f/Ap1.d02` / `f/iR.d02` |
| tests/game_test.c | test_link_decode | spec | s2c 0xD0 walked from 31914's `f/r9.qP1`, 0xD1 from `f/dx1.qP1`, 0xD2 from `f/LX0.qP1`, 0xDA from `f/xG.qP1`; invite/id follow `f/cOm8.d02` / `f/TP.d02` |
| tests/game_test.c | test_shop_trade_encode | spec | buy follows 31914's `f/Z02.d02` (and the committed buy_poke_balls body); sell follows `f/ok0.d02`. No sell capture is in the set |
| tests/game_test.c | test_item_use_encode | spec | c2s 0x26 laid out to the captured Potion-on-starter body already pinned by DialogOptionPacketTest |
| tests/game_test.c | test_load_map_decode | spec | both branches follow the 31914 client's own LoadMap reader, including the NDS branch's halfword-pair list that no capture holds; the GBA branch also meets retail bytes in retail_test.c |
| tests/game_test.c | test_weather_decode | spec | both weather packets follow the 31914 client's own readers, variant by variant; no retail weather packet is in the capture set |
| tests/game_test.c | test_battle_field_state_decode | spec | the walk to the side byte — descriptor list, monster-block list, presence word — follows the 31914 client's own reader; the bodies also meet retail bytes in retail_test.c |
| tests/game_test.c | test_battle_event_decode | provisional | 0x35 follows the later-client capture the server already pins; 0x31 fled is the server's own terminal marker. The 31914 fight is pinned in retail_test.c |
| tests/battle_anim_test.c | test_map_retail_move | retail | the 0x33 bodies are the 31914 fight already pinned in retail_test.c; this suite maps them onto the engine's own commands |
| tests/game_test.c | test_battle_select_encode | spec | SWITCH follows 31914's own writer (`f/z30.d02`); no switch body is in the 31914 capture set. Unknown kinds are refused |
| tests/game_test.c | test_battle_outcome_decode | spec | 0x36 and 0x37 laid out to 31914's `f/kc1.qP1` and `f/ZR1.qP1`; no 31914 body is in the playthrough |
| tests/game_test.c | test_pokemon_container_decode | spec | the container header follows the 31914 client's own reader — the three flag bits, the halfword the third one gates, its unsigned record count and the signed length of the list inside a record; the two records inside are the server's, one of them the committed 0x13 capture |
| tests/game_test.c | test_monster_detail_fields | spec | the derived and previously unnamed fields of that same record, named from the 31914 client's own reader and accessors — the nature it reduces from the seed, the IV word's bit positions, the PP-Up pairs, and the ability slot with its hidden-slot fix-up |
| tests/game_test.c | test_pokemon_move_encode | retail | the pair layout of the move packet, byte-identical to the writer in the 31914 client, together with the batches its caller refuses to send (empty, past the count byte's limit, a pair that does not move, a negative slot) |
| tests/game_test.c | test_move_learn_codec | spec | the move-learn pair follows the 31914 client's own reader and writer — one monster id, one signed slot byte, one move id, in both directions — including the -1 slot its cancel button sends and the slots past the moveset its chooser never offers |
| tests/game_test.c | test_evolution_codecs | spec | the evolution pair follows the 31914 client's own reader and writer — a monster id at full width, the species halfword its animation swaps to, and a byte compared against 1 that gates its cancel button, answered with the id and one byte back |
| tests/game_test.c | test_chat_decode | spec | ChatMessage (s2c 0x09) follows the 31914 client's own reader (`f/lU1.qP1`): type byte, then either just the message (system, wire 16) or sender id, sender name, language, one unknown byte, message; whisper send is mode 4, target, then message |
| tests/game_test.c | test_incubator_decode | spec | the incubator list follows the 31914 client's own reader — a byte count, then per slot an id it reads at full width and discards before the halfword of wear its widget draws against 500 |
| tests/game_test.c | test_breeding_codecs | spec | the whole breeding group follows the 31914 client's own reader and writers: the forecast field by field (including the flag byte a pairing it will not breed stops at), the two-parent request with the signed gender byte its buttons send, and the submit whose parent array carries no count; the field meanings are that client's own screen and text ids |
| tests/client_test.c | SERVER_HELLO_BODY | transport | the same signed ServerHello as session_test.c's SERVER_HELLO_BOUND16 |
| tests/story_test.c | block0 | provisional | flag-table blocks built to the server's WorldFlagTableReset shape; a retail table is decoded in retail_test.c |
| tests/story_test.c | short_block | spec | a flag block whose bit-array length runs one byte past the block, to prove the reader refuses what the 31914 client's own reader could not cross |
| tests/game_test.c | snap | spec | an NpcUpdate body built to the 31914 client's own 0x11 reader; no capture in the set holds one |
| tests/feed_test.c | feed_tests_run | retail | the two update feeds and their detached signatures are the live PokeMMO ones at revision 32763, read out of `mmo/tests/fixtures/feeds/`; nothing here is ours, down to the signature, and the same four files verify under `openssl dgst -sha256 -verify` |
| tests/feed_test.c | test_refusals | spec | the feeds built inline are laid out to the retail updater's own `FeedManager.parseUpdateFiles`, one per branch it drops an entry on — an optional component, an unsafe name, a missing hash, an unusable size — none of which any live feed in hand exercises |
| tests/idmap_test.c | idmap_tests_run | provisional | the ids are the engine's own item, move and species tables against the server's own item names, and the item ids in it are the ones a running server answers with |
| tests/mockserver_test.c | mockserver_tests_run | provisional | the double's scripted replies are our server's shapes; the ECDSA and ECDH checks inside it are real |
| tests/trace_test.c | trace_tests_run | provisional | replays the committed login trace; byte-exact against our server, not against retail |
| traces/login-admin.trace | login-admin.trace | provisional | a real session recorded from our login server: the envelope is transport-confirmed, the bodies are the server's |

## Not fixtures

These carry no wire claim, so they have no class.

- exempt: tests/main.c — the suite driver
- exempt: tests/entity_test.c — the remote-entity model, integer tiles, no wire bytes
- exempt: tests/osk_test.c — the on-screen keyboard widget
- exempt: tests/entry_test.c — the per-surface text-entry table, no wire bytes; its oracle is CreateCharacter's VARCHAR(32) and the naming screen's 20-slot buffer
- exempt: tests/charcode_test.c — the engine charmap bridge, pinned to the engine's own table
- exempt: tests/script_test.c — the action-script parser
- exempt: tests/save_policy_test.c — the save-block policy table
- exempt: tests/region_test.c — the region roster, no wire bytes; its oracle is the retail client's own two id sequences, which are quoted rather than captured
- exempt: tests/appearance_test.c — the drawable-body catalog, no wire bytes; its oracle is the engine's object-event table and the two trainer-model ids measured from Player_GetSpriteFromStateAndGender
- exempt: tests/creator_test.c — the character-select and creator screens, no wire bytes; its oracles are the region roster, the offered appearance catalog and the per-surface entry table
- exempt: tests/chatwin_test.c — the chat window, no wire bytes; its oracles are the per-surface entry table and the ChatType bytes already pinned in game.h
- exempt: tests/friendswin_test.c — eight rows of name and online state, no wire bytes; its oracle is the friends store already pinned in game_test.c
- exempt: tests/guildwin_test.c — MOTD and who is on, no wire bytes; its oracle is the guild store already pinned in game_test.c
- exempt: tests/mapwin_test.c — who is on this map as names, no wire bytes; its oracle is the live crowd already pinned in entity_test.c
- exempt: tests/netwin_test.c — the connection as ten rows, no wire bytes; its oracle is the status captions already pinned in status_channel_test.c
- exempt: tests/partywin_test.c — six rows of name, level and current HP, no wire bytes; its oracle is the party store already pinned in game_test.c
- exempt: tests/widget_test.c — the screen description a UI packet compiles to, no wire bytes; its oracles are the engine's own window placements (field_message.c, scrcmd.c) and the readers already pinned in game_test.c
- exempt: tests/selftest_test.c — drives the in-binary KATs already classified above
- exempt: tests/view_channel_test.c — the local frame-channel page, no wire bytes; its oracle is a native compile of the game's own header (`make viewcheck`)
- exempt: tests/view_geom_test.c — the window's own geometry and clock-pace arithmetic, no wire bytes; its oracle is the base engine viewer's selftest of the layout properties, plus 60 presents = 1000 ms
- exempt: tests/text_channel_test.c — the local typing page, no wire bytes; its oracle is the Unicode standard's own UTF-8 boundary and malformed-sequence values
- exempt: tests/status_channel_test.c — the local session-state page, no wire bytes; its oracle is `client.h`'s own status enum, which the page repeats and this compiles beside it
- exempt: tests/launcher_test.c — the front door's settings and launch plan, no wire bytes; its oracle is the two programs' own argument parsers (`viewer.c`'s options and the port's PLATREVAMP_* environment)
- exempt: tests/realbin_test.sh — drives the shipped binary over the trace asset
- exempt: tests/ci_test.sh — checks the CI gate's own consistency, and the decisions start-server.sh makes out of .env; no wire bytes, and its oracles are the two scripts' own dry runs
- exempt: tests/package_test.sh — what a release contains, over stub binaries; no wire bytes, and its oracle is the game's and the launcher's own path lookups
- exempt: tests/view_drive.c — the other end of the window: a synthetic frame page and a headless player, no wire bytes; its oracle is the picture the real window composes and the page the game's own publisher writes
- exempt: tests/crowd_test.sh — drives the fused engine+client build over the port's own save lab; no wire bytes, and its oracles are the engine's own pool capacities and the exit status of a run that overruns one
- exempt: tests/heap_test.sh — drives the fused engine+client build over the port's own save lab; no wire bytes, and its oracle is the engine's own free-space accounting read back across three map changes
- exempt: tests/name_test.sh — drives the fused engine+client build over the port's own save lab; no wire bytes, and its oracles are the engine's own two name accessors read back after a name is seated, and the glyph count the port's own font manager reports
- exempt: tests/label_test.sh — drives the fused engine+client build over the port's own save lab; no wire bytes, and its oracle is the port's per-frame polygon dump, i.e. the screen-space vertices the rasterizer drew the avatar's billboard with
- exempt: tests/ceiling_test.sh — drives the fused engine+client build over the port's own save lab; no wire bytes, and its oracles are the size each field heap was created at as reported from inside the engine's own Heap_Create site, the engine's own MapObjectMan_GetMaxObjects read back over the table it built, and the exit status of a run whose field heap cannot pay for a map load
- exempt: tests/charmap_test.sh — re-derives the generated charcode table from the engine's own tools/msgenc/charmap.txt; no wire bytes, and the character map IS the oracle
- exempt: tests/viewer_test.sh — drives the built window and launcher with no display; no wire bytes, and its oracles are the two programs' own exit statuses and the pixels they produced
- exempt: tests/pincheck_test.sh — mints an engine-surface manifest from the engine checkout into a temp file and breaks it seven ways; no wire bytes, and its oracle is the engine's own file contents, hashed a second way (raw sha256) to prove the manifest hashes the post-pipeline bytes rather than the raw ones
- exempt: tests/world_test.sh — surveys the platinum field data and the pret map data and compares WORLD.md with both; no wire bytes, and its oracles are the engine's own terrain-plane constants read out of include/constants/field/map.h and the two decomps' own data, cross-checked against itself (every chunk header accounting for its file, every warp resolving to a slot that exists, every event inside its matrix)
- exempt: src/mock_keys.gen.h — a generated test keypair, not a protocol claim
- exempt: tests/idmap_gen_test.sh — re-derives the committed shared-item table from the engine's own item list and the server's own item names; no wire bytes, and the two item tables ARE the oracle
- exempt: src/idmap_items.gen.h — the generated table classified at tests/idmap_test.c
- exempt: tests/text_gen_test.sh — re-derives the committed text-bank table from the engine's own text archive and walks every id the server's catalogue can emit against it; no wire bytes, and the two archives ARE the oracle
- exempt: src/idmap_text.gen.h — the generated table classified at tests/idmap_test.c
- exempt: src/charcode_glyphs.gen.h — generated from the engine's own tools/msgenc/charmap.txt and re-derived by tests/charmap_test.sh; the character map is the oracle, not a capture
- exempt: tests/datacheck_test.sh — compares the data trees the engine checkout and the decomp submodule both hold, then breaks the comparison seven ways over synthetic checkouts; no wire bytes, and each checkout is the other's oracle
- exempt: tests/tablediff_test.sh — walks the id classes the engine's constant lists and the server's codegen renders both hold, then breaks the walk eight ways over synthetic tables; no wire bytes, and each half's own table is the other's oracle
- exempt: tests/battle_anim_test.c — the fallback, faint, catch, switch and reward cases are constructed events, no wire bytes; the 31914 0x33 bodies are classified at test_map_retail_move
- exempt: tests/display_test.c — the type tables and the catalogue overlay, no wire bytes: nothing on the wire carries a Pokemon type id today. Its oracles are the 31914 client's own effectiveness chart and three strings read out of that client's strings_en.xml (Sturdy's description, Hail as Snowscape, Protean)
- exempt: src/display_types.gen.h — the generated type table, no wire bytes; re-derived from the engine by tests/display_gen_test.sh and compared cell for cell with the 31914 client's own chart by tests/display_test.c
- exempt: src/osk_layout.gen.h — the generated naming-screen grid, no wire bytes; re-derived from the engine by tests/osk_gen_test.sh
- exempt: tests/osk_gen_test.sh — re-derives the committed keyboard layout from naming_screen.c and the engine charmap; no wire bytes, and the engine IS the oracle
- exempt: tools/gen_osk_layout.py — writes the engine keyboard tables; the cells land in src/osk_layout.gen.h, which is declared above
- exempt: src/display_data.gen.h — the generated ability, move and species tables, no wire bytes; re-derived from the engine by tests/display_gen_test.sh
- exempt: src/display_overlay.gen.h — the generated 31914 string overlay, no wire bytes; re-derived from strings_en.xml by tests/display_gen_test.sh when that file is present, and pinned in-process by tests/display_test.c
- exempt: tests/display_gen_test.sh — re-derives the committed type, data and overlay tables, then breaks the type chart five ways and refuses a hollow engine checkout; no wire bytes, and the engine (and the 31914 catalogue, when present) IS the oracle
- exempt: tests/sprite_test.c — the sprite-archive index, no wire bytes: nothing on the wire carries an archive member. Its oracle is the engine's own BuildPokemonSpriteTemplate, asked in the fused build by tests/sprite_oracle_test.sh; the rows pinned here are that program's answers, kept so a drift shows up on a machine with no ROM
- exempt: src/sprite_index.gen.h — the generated sprite index, no wire bytes; re-derived from the engine's own sprite code by tests/sprite_gen_test.sh and bounded by the member counts of the archives its ROM build produced
- exempt: tests/sprite_gen_test.sh — re-derives the committed sprite index from src/pokemon.c and the two archives, then breaks that function six ways; no wire bytes, and the engine's own code IS the oracle
- exempt: tests/sprite_oracle_test.sh — diffs the client's whole sprite table against the engine's own answers in the fused build, and re-measures what the engine does past the end of its data; no wire bytes, and the running engine IS the oracle
- exempt: tests/settings_test.sh — reads SETTINGS.md's launcher keys and default key map back out of the code, and measures the button mode in the fused build; no wire bytes, and its oracles are the config parser's own key list, the window's own default table and the frames the running engine drew with one key held
- exempt: tests/battle_seam_test.sh — records the messages between the battle's computing half and its presenting half in the fused build, then plays them back as the scene's supply, including with the arithmetic stopped; no wire bytes, and the oracle is the same fight run twice, once computed locally and once driven from the recording, compared record for record
- exempt: tests/boot_test.sh — drives the fused engine+client build through the title and the field-skip; no wire bytes, and its oracles are the boot-kind lines the mod prints, that a planted .sav is neither loaded nor written on a session boot, and the frame-200 digest of a vanilla opening still sitting on the copyright card
- exempt: tests/play_test.sh — drives two headless clients against a live game server (create, join, walk, sight, chat); no committed wire bytes, and it SKIPs when that server is not listening. The oracle is the live pair, not a fixture
- exempt: tests/duel_leave_test.sh — opens a duel between two copies of the fused build against a live game server and kills one of them, once in each of four moments; no committed wire bytes, and it SKIPs when that server is not listening. The oracle is the surviving copy reaching the end of the battle and staying up
- exempt: tests/playthrough_test.sh — retired 2026-08-20. It drove one headless client through the Sinnoh mainline gates against the server's Kotlin corpus; that corpus is gone and the test SKIPs, naming the fused-client walk that has to replace it. No committed wire bytes either way
- exempt: tests/surfaces_test.sh — reads SURFACES.md's declared one-sided opcodes back out of GameProtocol.kt; no wire bytes, and the oracle is the server's own protocol table, which is the half of that page that can move
- exempt: tests/battle_cmd_test.sh — reads BATTLE.md's 67 names and three s2c lists back out of the engine enum and GameProtocol.kt; no wire bytes, and the oracles are the engine header and the server's own protocol table
- exempt: tests/anim_test.sh — compares ANIM.md with the overlay, the fallback define and (when present) the engine archive; no wire bytes, and the oracles are this tree's own tables plus the checkout's anim.s count and NARC FAT
- exempt: tests/battle_lab_test.sh — starts each of the six battle-lab kinds, plus --use-item, on the fused build; no wire bytes, and the oracle is the port's own "starting battle" / "item N on slot" lines
- exempt: tests/widgets_test.sh — reads WIDGETS.md's seated constructors back out of platrevamp_dialog.c and the engine headers; no wire bytes, and the oracles are those trees
- exempt: tests/poketch_test.sh — reads the poketch arrangement back out of the mod, patch and viewer sources (the story switches the device on, nothing is seated on it, the window hides the second screen); no wire bytes, and the oracles are those files
- exempt: tests/wide_margin_test.sh — reads the wide-frame column cap, the 2D scanline bound and the 3D-or-black decision back out of ENGINE_LIMITS.md and the engine headers, then boots the fused build at 16:9; no wire bytes, and the oracles are those trees plus the published view page
- exempt: tests/font_test.sh — reads the ROM-font 16px cell and the "not a second 5x7" decision back out of ENGINE_LIMITS.md and platrevamp_font.c, then boots a session title and counts the ROM glyph's shadow on the HUD; no wire bytes, and the oracles are those trees plus the dumped frame
- exempt: tests/camera_test.sh — reads the cartridge field-camera decision back out of ENGINE_LIMITS.md and the engine sources, then lab-warps Twinleaf Town at 16:9; no wire bytes, and the oracles are those trees plus the published view page
- exempt: tests/pace_test.sh — reads the VBlank/decoupled-present decision back out of ENGINE_LIMITS.md, the engine pacer and the window's clock helper, then times a paced fused boot and a dummy-driver window; no wire bytes, and the oracles are those trees plus the wall clocks of those two runs
- exempt: tests/sound_test.sh — reads the sequence-mixer decision back out of ENGINE_LIMITS.md, the SPU/player/volume/pan bounds, and the mixer; then runs the port's audio lab on the fused build at default, music=0 and sfx=0; no wire bytes, and the oracles are those trees plus the lab's title/silence pin
- exempt: tests/viewpage_test.sh — compiles include/view_channel.h and the publisher's pc/include/pc_view.h each alone and compares sizeof, in_keys and audio_head, then mutates HD_MAX and insists the sizes differ; no wire bytes, and the oracles are those two headers plus the window's own fstat size-guard
- exempt: tests/crowd_perf_test.sh — reads the crowd-on-screen frame-cost decision back out of ENGINE_LIMITS.md and the engine bench, then times twelve remotes on Twinleaf Town at native; no wire bytes, and the oracles are those trees plus the unpaced pc-bench line of that run
- exempt: tests/screenshot_test.sh — pins composed frames (native session-title dump-frames digest, 16:9 attract / session / bedroom view-channel P6s, stacked --scale 1 and --scale 2 window shots); no wire bytes, and the oracles are those hashes against the running fused build and `platrevamp-view --shot`
- exempt: tests/mapformat_test.sh — reads MAPFORMATS.md's decomp-derived half back out of the pokeplatinum and pokeheartgold trees (terrain-attribute offsets, land-data header order, matrix caps, both script command tables, both map header counts); no wire bytes, and the oracles are those two checkouts. The ROM-derived half of the page is not re-derivable without the images and is not checked
- exempt: tests/overlay_test.sh — holds every runtime directory under mods/ to a mod.toml and no C, cooks every authored package (bodies, hub, sprigatito) from a copy of their tracked sources, freezes every record id, boots the fused build over them, and runs the hub field load through the port's pc_scrcov.py; no wire bytes, and its oracles are the engine cook's own "no rebuild" report, the size and mtime of the built image and its ninja log, the game's own map getters and NARC readers asked through the port's probes (header 593, land_data, mmodel 470 / gfx 276, build_model 590, pl_pokegra 2976 / species 496), a dumped field frame on the cooked header whose top screen has the magenta person and the cyan prop, the port's script-coverage names (SCRCMD_SETTRAINERFLAG), and the client's sprite index locating 496 only against the grown count
- exempt: tests/windows_test.sh — reads the PE ABI pair back out of `engine/pc/Makefile.win`, holds the host-decision seam to `src/platform.c` and `src/sockets.c` over every source, and cross-links `platrevamp-client.exe`; no wire bytes, and its oracles are the engine's own Windows flags and the mingw toolchain's link
- exempt: tests/import_test.sh — fills mods/imports from a player's own second cartridge through the engine port's own porter and boots the fused build over it; no wire bytes, and its oracles are the client's own species table (computed with no engine present), the game's NARC readers asked through the port's probes, and the cartridge member the ported one covers, taken back out of the image with the same tool
