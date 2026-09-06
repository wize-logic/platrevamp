#ifndef PLATREVAMP_CHARCODE_H
#define PLATREVAMP_CHARCODE_H
/* charcode.h — the name/text bridge between the server's UTF-16 and the
 * engine's private glyph encoding.
 *
 * The engine renders text as charcode_t (a u16): engine-private glyph indices,
 * neither Unicode nor ASCII, terminated by CHAR_EOS = 0xFFFF. Names are fixed
 * charcode_t buffers — a trainer name is 7 glyphs, a Pokemon nickname 10 — each
 * declared charcode_t[LEN + 1], the +1 being the EOS slot.
 *
 * The PlatRevamp server speaks UTF-16LE names of its own length: character names
 * and Pokemon nicknames are VARCHAR(32) and account usernames up to 32
 * characters, so up to 32 code points. None of that fits a 7-glyph field, and
 * the engine's TrainerInfo.name buffer still holds only the first seven — but
 * the whole name is kept beside it and comes back out of the engine's own
 * String type (mods/platrevamp/src/platrevamp_name.c), so a caller that wants a full
 * name asks for the String and not the field.
 *
 * Conversion is never silent. A code point the engine has no glyph for becomes
 * a visible '?' (CHAR_QUESTION) and is counted in result.unmapped; a source
 * longer than the destination is truncated and flagged in result.truncated. The
 * engine's own glyph loader maps an unknown charcode to '?' with no signal at
 * all; this bridge refuses to lose the information the way the engine does, so a
 * caller can choose to refuse or annotate a degraded name rather than ship it.
 *
 * "No glyph" is rarer than it looks. The ROM font carries 509 glyphs (measured)
 * and the half-width band ends at charcode 0x01EA, so every row in the generated
 * table is drawable — including the whole accented Latin set. What used to
 * render as '?' was a missing table row, not a missing glyph. */

#include <stddef.h>
#include <stdint.h>

/* Mirrors the engine's charcode_t (u16). A caller in the fused binary that
 * bridges to a real charcode_t buffer should assert, with the engine header in
 * scope, that sizeof(charcode_t) == sizeof(mmo_charcode). */
typedef uint16_t mmo_charcode;

#define MMO_CHAR_EOS      0xFFFFu /* engine CHAR_EOS: the string terminator */
#define MMO_CHAR_QUESTION 0x01ACu /* engine CHAR_QUESTION: the visible fallback glyph */
#define MMO_CHAR_SPACE    0x01DEu /* engine CHAR_SPACE: the half-width ASCII space */

#define MMO_TRAINER_NAME_LEN 7  /* engine TRAINER_NAME_LEN */
#define MMO_MON_NAME_LEN     10 /* engine MON_NAME_LEN */

typedef struct {
    size_t written;   /* glyphs (or code points) written, not counting any terminator */
    size_t unmapped;  /* source units with no glyph, rendered as the fallback */
    int    truncated; /* nonzero if the source did not fit and was cut short */
} mmo_charcode_result;

/* Decode a server UTF-16LE name (src_bytes bytes; a U+0000 code unit or the end
 * of the buffer ends it) into an EOS-terminated engine charcode string. dst_cap
 * counts charcode slots including the EOS slot, so at most dst_cap-1 glyphs are
 * written. A surrogate pair decodes to one code point; a lone or malformed
 * surrogate is one unmapped code point. dst is EOS-terminated whenever
 * dst_cap > 0. */
mmo_charcode_result mmo_utf16le_to_charcode(const uint8_t *src, size_t src_bytes,
                                            mmo_charcode *dst, size_t dst_cap);

/* Encode an EOS-terminated engine charcode string back to UTF-16LE bytes (no
 * terminator written). dst_cap_bytes bounds the output. A charcode with no known
 * reverse mapping becomes U+FFFD and bumps result.unmapped. */
mmo_charcode_result mmo_charcode_to_utf16le(const mmo_charcode *src,
                                            uint8_t *dst, size_t dst_cap_bytes);

/* Encode an EOS-terminated engine charcode string as NUL-terminated UTF-8.
 * dst_cap counts bytes, the terminator included; dst is terminated whenever
 * dst_cap > 0. `written` counts code points, not bytes. This is the direction a
 * host string takes -- a location name out of the engine's own message bank on
 * its way to something outside the game (mmo/src/presence.c) -- and it is the
 * pair of mmo_utf8_to_charcode below. */
mmo_charcode_result mmo_charcode_to_utf8(const mmo_charcode *src, char *dst,
                                         size_t dst_cap);

/* As above, from a NUL-terminated UTF-8 string. This is the entry point for
 * text that reaches the client as host bytes rather than off the wire — a
 * configured player name, a command line. A malformed sequence is one unmapped
 * code point and never runs off the end of the string. */
mmo_charcode_result mmo_utf8_to_charcode(const char *src, mmo_charcode *dst,
                                         size_t dst_cap);

/* True if a name of `glyphs` glyphs fits an engine trainer-name field. */
int mmo_name_fits_trainer(size_t glyphs);

#endif /* PLATREVAMP_CHARCODE_H */
