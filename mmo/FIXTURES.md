# Fixture provenance

Every fixture in the client's test suite pins bytes. What that pin is *worth*
depends entirely on where the bytes came from, and until this file existed the
suite did not say. A vector built from this project's own server codec proves
the client and the server agree with each other; it proves nothing about the
protocol, because the server is an incomplete implementation of it. A vector
taken from the real 31914 client's own stream does prove something about the
protocol. Both look identical in a test that passes.

So each fixture declares its class, in place, next to itself:

    /* provenance: <class> | <anchor> — <evidence> */

and every declaration has a row in the table below. `tests/provenance_test.sh`
checks the two against each other and fails the build if a fixture is untagged,
a tag has no row, a row names an anchor that no longer exists, or a source file
carrying fixtures is neither listed nor exempt.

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
| tests/deflate_test.c | deflate_tests_run | standard | streams produced by zlib itself |
| tests/session_test.c | CLIENT_HELLO_FRAME | transport | 19 bytes, opcode 0x00, framed — the shape retail sends; the body is our own derivation |
| tests/session_test.c | test_client_ready | transport | opcode 0x02 and the length-prefixed P-256 point |
| tests/session_test.c | test_derive | provisional | the tripleHash KDF and its AES-CTR seeds, from the server's implementation |
| tests/session_test.c | SERVER_HELLO_BODY | provisional | a live ServerHello from our login server; the signature check under the pinned root is real, the field layout is the server's |
| tests/login_test.c | LOGIN_REQ_HEAD_HEX | retail | the head of login/c2s/11/login_request_31914.bin — the username, with manualLogin the client's own value |
| tests/login_test.c | LOGIN_REQ_TAIL_HEX | retail | the tail of the same capture from the method tag on, including both revisions and the os byte |
| tests/handoff_test.c | handoff_tests_run | provisional | built from the server's GameServerList/GameServerNodes codecs |
| tests/game_test.c | join_vec | provisional | derived from the server's JoinPacketCodec field order |
| tests/game_test.c | test_send_is_uncompressed | transport | opcode‖body with no compression flag c2s |
| tests/game_test.c | test_recv_decompresses | transport | the s2c opcode‖flag‖segment shape, flag 0 and 1 |
| tests/game_test.c | test_join_response | provisional | server-built; the same reader is pinned to retail bytes in retail_test.c |
| tests/game_test.c | test_select_character_encode | provisional | the client sends a zero characterIdHash where retail sends a real one (divergence pinned in retail_test.c) |
| tests/game_test.c | test_first_character_id | provisional | server-built list; the reader meets a real retail list in retail_test.c |
| tests/game_test.c | test_movement_encode | retail | byte-identical to the retail MovementPacket body, re-pinned against the committed capture in retail_test.c |
| tests/game_test.c | test_presence_decode | spec | the LoadEntity bodies are laid out to the 31914 client's own reader, including the gender byte, the packed heading, the skin-override flag and the string-only 0x10 tail that no live session produces |
| tests/game_test.c | test_world_state_decode | spec | the variable list follows the 31914 client's own reader — a short key over a byte value, not the reverse; the rest is the server's field order |
| tests/game_test.c | test_load_map_decode | spec | both branches follow the 31914 client's own LoadMap reader, including the NDS branch's halfword-pair list that no capture holds; the GBA branch also meets retail bytes in retail_test.c |
| tests/game_test.c | test_weather_decode | spec | both weather packets follow the 31914 client's own readers, variant by variant; no retail weather packet is in the capture set |
| tests/game_test.c | test_battle_field_state_decode | spec | the walk to the side byte — descriptor list, monster-block list, presence word — follows the 31914 client's own reader; the bodies also meet retail bytes in retail_test.c |
| tests/game_test.c | test_pokemon_container_decode | spec | the container header follows the 31914 client's own reader — the three flag bits, the halfword the third one gates, its unsigned record count and the signed length of the list inside a record; the two records inside are the server's, one of them the committed 0x13 capture |
| tests/game_test.c | test_monster_detail_fields | spec | the derived and previously unnamed fields of that same record, named from the 31914 client's own reader and accessors — the nature it reduces from the seed, the IV word's bit positions, the PP-Up pairs, and the ability slot with its hidden-slot fix-up |
| tests/game_test.c | test_pokemon_move_encode | retail | the pair layout of the move packet, byte-identical to the writer in the 31914 client, together with the batches its caller refuses to send (empty, past the count byte's limit, a pair that does not move, a negative slot) |
| tests/game_test.c | test_move_learn_codec | spec | the move-learn pair follows the 31914 client's own reader and writer — one monster id, one signed slot byte, one move id, in both directions — including the -1 slot its cancel button sends and the slots past the moveset its chooser never offers |
| tests/game_test.c | test_evolution_codecs | spec | the evolution pair follows the 31914 client's own reader and writer — a monster id at full width, the species halfword its animation swaps to, and a byte compared against 1 that gates its cancel button, answered with the id and one byte back |
| tests/game_test.c | test_incubator_decode | spec | the incubator list follows the 31914 client's own reader — a byte count, then per slot an id it reads at full width and discards before the halfword of wear its widget draws against 500 |
| tests/game_test.c | test_breeding_codecs | spec | the whole breeding group follows the 31914 client's own reader and writers: the forecast field by field (including the flag byte a pairing it will not breed stops at), the two-parent request with the signed gender byte its buttons send, and the submit whose parent array carries no count; the field meanings are that client's own screen and text ids |
| tests/client_test.c | SERVER_HELLO_BODY | provisional | the same live ServerHello as session_test.c |
| tests/story_test.c | block0 | provisional | flag-table blocks built to the server's WorldFlagTableReset shape; a retail table is decoded in retail_test.c |
| tests/story_test.c | short_block | spec | a flag block whose bit-array length runs one byte past the block, to prove the reader refuses what the 31914 client's own reader could not cross |
| tests/game_test.c | snap | spec | an NpcUpdate body built to the 31914 client's own 0x11 reader; no capture in the set holds one |
| tests/idmap_test.c | idmap_tests_run | provisional | the id tables are generated from the server's own item names |
| tests/mockserver_test.c | mockserver_tests_run | provisional | the double's scripted replies are our server's shapes; the ECDSA and ECDH checks inside it are real |
| tests/trace_test.c | trace_tests_run | provisional | replays the committed login trace; byte-exact against our server, not against retail |
| traces/login-admin.trace | login-admin.trace | provisional | a real session recorded from our login server: the envelope is transport-confirmed, the bodies are the server's |

## Not fixtures

These carry no wire claim, so they have no class. `provenance_test.sh` requires
each of them to be listed here explicitly rather than silently unclassified.

- exempt: tests/main.c — the suite driver
- exempt: tests/entity_test.c — the remote-entity model, integer tiles, no wire bytes
- exempt: tests/osk_test.c — the on-screen keyboard widget
- exempt: tests/charcode_test.c — the engine charmap bridge, pinned to the engine's own table
- exempt: tests/script_test.c — the action-script parser
- exempt: tests/save_policy_test.c — the save-block policy table
- exempt: tests/selftest_test.c — drives the in-binary KATs already classified above
- exempt: tests/view_channel_test.c — the local frame-channel page, no wire bytes; its oracle is a native compile of the game's own header (`make viewcheck`)
- exempt: tests/view_geom_test.c — the window's own geometry, no wire bytes; its oracle is the base engine viewer's selftest of the same properties
- exempt: tests/text_channel_test.c — the local typing page, no wire bytes; its oracle is the Unicode standard's own UTF-8 boundary and malformed-sequence values
- exempt: tests/status_channel_test.c — the local session-state page, no wire bytes; its oracle is `client.h`'s own status enum, which the page repeats and this compiles beside it
- exempt: tests/launcher_test.c — the front door's settings and launch plan, no wire bytes; its oracle is the two programs' own argument parsers (`viewer.c`'s options and the port's PLATREVAMP_* environment)
- exempt: tests/realbin_test.sh — drives the shipped binary over the trace asset
- exempt: tests/ci_test.sh — checks the CI gate's own consistency
- exempt: tests/provenance_test.sh — this checker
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
- exempt: tests/limits_test.sh — compares ENGINE_LIMITS.md with the mod sources it describes; no wire bytes, and the oracle is the code's own #defines read back out of the tree
- exempt: tests/world_test.sh — surveys the platinum field data and the pret map data and compares WORLD.md with both; no wire bytes, and its oracles are the engine's own terrain-plane constants read out of include/constants/field/map.h and the two decomps' own data, cross-checked against itself (every chunk header accounting for its file, every warp resolving to a slot that exists, every event inside its matrix)
- exempt: src/mock_keys.gen.h — a generated test keypair, not a protocol claim
- exempt: src/idmap_items.gen.h — the generated table classified at tests/idmap_test.c
- exempt: src/charcode_glyphs.gen.h — generated from the engine's own tools/msgenc/charmap.txt and re-derived by tests/charmap_test.sh; the character map is the oracle, not a capture
