/* deflate.h — the game stream's persistent raw-DEFLATE codec (RFC 1951).
 *
 * The game protocol (7777) sets compressed=true, so after the handshake every
 * frame's plaintext is `[opcode][flag][segment]` (CompressionEncoder.kt): flag 0
 * carries the body raw when it is under the 256-byte threshold, flag 1 carries a
 * raw-DEFLATE Z_SYNC_FLUSH segment with its trailing `00 00 FF FF` marker
 * stripped. There is ONE deflate stream per connection in each direction, never
 * reset, so a compressed packet's back-references can reach into an earlier
 * packet's output — the sliding window carries across packets. That is why the
 * inflater is stateful here: mmo_inflate holds the 32 KiB window between calls.
 *
 * Inbound (S->C) we decode whatever the server sends (stored, fixed or dynamic
 * Huffman blocks). Outbound (C->S) we only ever need to emit segments for our
 * own packets, and the near-term client sends nothing over threshold; the
 * deflater emits stored blocks, which the server's Inflater(nowrap) accepts as a
 * valid raw stream. Both are pinned to independent zlib-generated vectors in
 * mmo/tests/deflate_test.c. */
#ifndef MMO_DEFLATE_H
#define MMO_DEFLATE_H

#include <stddef.h>

#include "mmo.h"

#define MMO_DEFLATE_WINDOW 32768

/* One direction's persistent inflate state: the sliding window plus its cursor.
 * Zero-initialise with mmo_inflate_init before the first segment. */
typedef struct {
    u8  window[MMO_DEFLATE_WINDOW];
    u32 wpos;   /* next write position into the ring, & (WINDOW-1) */
    int full;   /* the ring has wrapped at least once */
} mmo_inflate;

void mmo_inflate_init(mmo_inflate *s);

/* Inflate one compression segment — the flag=1 body exactly as it arrives on the
 * wire, WITHOUT the stripped `00 00 FF FF` sync marker (this re-appends it, as
 * CompressionDecoder.kt does). Appends the decoded bytes to out (capacity cap)
 * and returns the decoded length, advancing the persistent window. Returns
 * (size_t)-1 on a malformed stream, an unsupported feature, or an output that
 * would overflow cap. */
size_t mmo_inflate_segment(mmo_inflate *s, const u8 *seg, size_t seglen,
                           u8 *out, size_t cap);

/* One direction's persistent deflate state. Stored blocks reference no history,
 * so nothing is carried between calls today; the struct exists so the API is
 * per-connection and can gain real compression later without a signature change. */
typedef struct {
    int _reserved;
} mmo_deflate;

void mmo_deflate_init(mmo_deflate *s);

/* Deflate `in` (n bytes) into one raw-DEFLATE stored block followed by an empty
 * Z_SYNC_FLUSH block, with the trailing `00 00 FF FF` marker stripped, matching
 * what CompressionEncoder.kt puts on the wire for a flag=1 packet. Writes the
 * segment to out (capacity cap) and returns its length, or (size_t)-1 if it does
 * not fit or n exceeds one stored block (0xFFFF) — that ceiling traps loudly
 * rather than emitting a silently truncated block. */
size_t mmo_deflate_segment(mmo_deflate *s, const u8 *in, size_t n,
                           u8 *out, size_t cap);

/* Inflate one complete, self-contained zlib stream (RFC 1950: a 2-byte header,
 * a raw-DEFLATE payload ending in a BFINAL block, then a 4-byte big-endian
 * Adler-32 of the output). Unlike mmo_inflate_segment this keeps no persistent
 * window and re-appends no sync marker — it is for one-shot blobs like the game's
 * world-flag groups, not the game stream. Writes the decoded bytes to out
 * (capacity cap) and returns the decoded length, or (size_t)-1 on a bad header,
 * a malformed stream, an Adler-32 mismatch, or an output that would overflow
 * cap. */
size_t mmo_inflate_zlib(const u8 *in, size_t inlen, u8 *out, size_t cap);

/* Inflate one complete gzip member (RFC 1952: 10-byte header, a raw-DEFLATE
 * payload ending in a BFINAL block, then CRC-32 and ISIZE). Optional extra,
 * name, comment and header-CRC fields are skipped. Returns the decoded length,
 * or (size_t)-1 on a bad header, a malformed stream, a CRC/ISIZE mismatch, or
 * an output that would overflow cap. */
size_t mmo_inflate_gzip(const u8 *in, size_t inlen, u8 *out, size_t cap);

#endif /* MMO_DEFLATE_H */
