/*
 * text_channel.h — typed characters, on a page of our own beside the frame one.
 *
 * WHY THIS IS NOT THE FRAME CHANNEL. view_channel.h carries the twelve buttons
 * and the pen and nothing else, because that is every input a DS has; an MMO
 * needs a name field and a chat line, which are characters. The frame page is
 * the base engine's own contract — `make viewcheck` asserts our copy of it
 * against the publisher's, field for field — so adding a word to it means
 * changing a program in a checkout this project never writes into, and a page
 * whose two sides disagree is the one failure that protocol names by name.
 *
 * So characters ride HERE: a second, smaller page this repo owns end to end,
 * named "<frame channel>.text", created by the window that types into it and
 * read by the client. The frame channel stays byte-identical to the engine's,
 * the version below is ours to bump, and a build with no window simply has no
 * page — which is exactly what a scripted, keyboardless run should have.
 *
 * WHO WRITES WHAT. The window writes the ring and its own pid; the client
 * writes `want`, which says a text field is open. One word, one writer each. It
 * is the client that knows whether the player is standing in a field or typing
 * in a chat box, so it is the client that decides — and while `want` is set the
 * window sends characters INSTEAD of button presses, so typing "start" does not
 * also walk the player north.
 *
 * THE RING IS THE AUDIO RING'S DISCIPLINE. The writer owns `head` and the
 * reader owns its tail in its own memory, so a client stopped in a debugger
 * costs the window nothing and one that falls a whole ring behind skips itself
 * forward and says how much it lost. No lock: one writer, one word.
 *
 * UTF-16 CODE UNITS, NOT BYTES, because that is what the server's strings are
 * and what osk.h already accumulates, so a typed line reaches either without a
 * conversion in between. A code point outside the BMP arrives as its two
 * surrogates, in order, exactly as it would in a UTF-16 string.
 *
 * ALL FIELDS ARE uint32_t, for the same reason the frame page's are: the window
 * is a 64-bit program and the client is -m32, so nothing here may become a
 * pointer, a long, or anything whose width or alignment moves.
 */

#ifndef PLATREVAMP_TEXT_CHANNEL_H
#define PLATREVAMP_TEXT_CHANNEL_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PLATREVAMP_TEXT_MAGIC   0x4F4D5458u /* 'OMTX' */

/*
 * Ours to bump, unlike the frame channel's. A reader that finds another number
 * refuses the page rather than reading the ring at the wrong offset — the same
 * rule, for the same reason, on a page with no second implementation to check
 * against.
 */
#define PLATREVAMP_TEXT_VERSION 1u

/* The page's name, given the frame channel's. One window, one game, one pair. */
#define PLATREVAMP_TEXT_SUFFIX ".text"

/*
 * Ring capacity, in events. A power of two so the modulo is a mask, and far
 * more than a person can type between two frames of a client that drains it
 * every frame: 256 events is over four seconds of a fast typist's hands.
 */
#define PLATREVAMP_TEXT_SLOTS 256u

/*
 * What an event is. The kind is the high byte and the payload the low half, so
 * one word is one event and the ring needs no second array.
 *
 * Everything but UNIT is an edit the character stream cannot express: a
 * backspace is not a character, and neither is the caret moving. They are here
 * rather than left to the client because the window is where the key was
 * pressed and the client has no keyboard to ask.
 */
#define PLATREVAMP_TEXT_UNIT      1u /* insert one UTF-16 code unit (low half) */
#define PLATREVAMP_TEXT_BACKSPACE 2u /* delete before the caret */
#define PLATREVAMP_TEXT_DELETE    3u /* delete after it */
#define PLATREVAMP_TEXT_LEFT      4u
#define PLATREVAMP_TEXT_RIGHT     5u
#define PLATREVAMP_TEXT_HOME      6u
#define PLATREVAMP_TEXT_END       7u
#define PLATREVAMP_TEXT_COMMIT    8u /* Enter: the line is finished */
#define PLATREVAMP_TEXT_CANCEL    9u /* Escape: the field is abandoned */

struct platrevamp_text_shm {
    uint32_t magic;
    uint32_t version;
    /* The window holding this page, so a client can tell a live typist from a
     * page left behind by one that crashed. */
    volatile uint32_t writer;
    /* The CLIENT's word: nonzero while a text field is open. Zero — including
     * the whole of a session with no chat box on screen — means the window
     * sends buttons and nothing arrives here at all. */
    volatile uint32_t want;
    /* Events written since the page was created, ever; a reader's tail is its
     * own. Unsigned, so the arithmetic stays right across the 2^32 wrap. */
    volatile uint32_t head;
    uint32_t reserved;
    uint32_t ev[PLATREVAMP_TEXT_SLOTS];
};

static inline uint32_t platrevamp_text_kind(uint32_t e) { return e >> 24; }
static inline uint32_t platrevamp_text_unit(uint32_t e) { return e & 0xFFFFu; }
static inline uint32_t platrevamp_text_ev(uint32_t kind, uint32_t unit)
{
    return (kind << 24) | (unit & 0xFFFFu);
}

/*
 * Append one event. The slot is written BEFORE the head that publishes it, so a
 * reader can never be handed an index whose contents have not landed yet; the
 * fence is what makes that ordering true on a machine that reorders stores.
 */
static inline void platrevamp_text_push(struct platrevamp_text_shm *t, uint32_t kind,
                                     uint32_t unit)
{
    uint32_t head;

    if (t == 0 || t->magic != PLATREVAMP_TEXT_MAGIC ||
        t->version != PLATREVAMP_TEXT_VERSION) return;
    head = t->head;
    t->ev[head % PLATREVAMP_TEXT_SLOTS] = platrevamp_text_ev(kind, unit);
    __atomic_store_n(&t->head, head + 1u, __ATOMIC_RELEASE);
}

/*
 * Take up to `max` events out of the ring, returning how many were read.
 * `*dropped` counts events lost to falling a full ring behind — a client that
 * stopped draining for four seconds, which is worth saying out loud rather than
 * silently swallowing half a chat line.
 */
static inline unsigned platrevamp_text_read(const struct platrevamp_text_shm *t,
                                         uint32_t *tailp, uint32_t *dst,
                                         unsigned max, uint32_t *dropped)
{
    uint32_t head, tail, avail;
    unsigned n = 0;

    if (dropped) *dropped = 0;
    if (t == 0 || dst == 0 || tailp == 0) return 0;
    if (t->magic != PLATREVAMP_TEXT_MAGIC || t->version != PLATREVAMP_TEXT_VERSION)
        return 0;

    head = __atomic_load_n(&t->head, __ATOMIC_ACQUIRE);
    tail = *tailp;
    avail = head - tail;
    if (avail > PLATREVAMP_TEXT_SLOTS) {
        uint32_t lost = avail - PLATREVAMP_TEXT_SLOTS;

        if (dropped) *dropped = lost;
        tail += lost;
        avail = PLATREVAMP_TEXT_SLOTS;
    }
    while (n < max && avail > 0) {
        dst[n++] = t->ev[tail++ % PLATREVAMP_TEXT_SLOTS];
        avail--;
    }
    *tailp = tail;
    return n;
}

/*
 * One UTF-8 sequence to UTF-16, which is the conversion between what a
 * windowing system hands over and what this page carries. Writes one unit for
 * the BMP and a surrogate pair above it, returns how many units it wrote, and
 * returns 0 having consumed one byte on anything malformed — a truncated
 * sequence, a stray continuation byte, an overlong form or a code point in the
 * surrogate range, all of which a wire can carry and none of which is text.
 * `*used` is always how far to advance, so a caller cannot loop forever.
 *
 * Here rather than in the window because both sides of the page may need it and
 * because it is the one part of this file with an oracle: the standard's own
 * boundary values, asserted in tests/text_channel_test.c.
 */
static inline unsigned platrevamp_text_utf8_to_utf16(const unsigned char *s,
                                                  unsigned len, uint16_t out[2],
                                                  unsigned *used)
{
    uint32_t cp;
    unsigned need, i;

    if (used) *used = 1;
    if (s == 0 || len == 0 || out == 0) return 0;

    if (s[0] < 0x80u)              { cp = s[0];          need = 0; }
    else if ((s[0] & 0xE0u) == 0xC0u) { cp = s[0] & 0x1Fu;  need = 1; }
    else if ((s[0] & 0xF0u) == 0xE0u) { cp = s[0] & 0x0Fu;  need = 2; }
    else if ((s[0] & 0xF8u) == 0xF0u) { cp = s[0] & 0x07u;  need = 3; }
    else return 0;                 /* a continuation byte, or 5-byte nonsense */

    if (need + 1u > len) return 0;
    for (i = 1; i <= need; i++) {
        if ((s[i] & 0xC0u) != 0x80u) return 0;
        cp = (cp << 6) | (s[i] & 0x3Fu);
    }
    if (used) *used = need + 1u;

    /* Overlong forms encode a short code point in a long sequence; they are how
     * a filter that checks the bytes gets past a check the decoder then undoes,
     * so they are refused rather than normalized. */
    if ((need == 1 && cp < 0x80u) || (need == 2 && cp < 0x800u) ||
        (need == 3 && cp < 0x10000u)) return 0;
    if (cp > 0x10FFFFu) return 0;
    if (cp >= 0xD800u && cp <= 0xDFFFu) return 0;

    if (cp < 0x10000u) { out[0] = (uint16_t)cp; return 1; }
    cp -= 0x10000u;
    out[0] = (uint16_t)(0xD800u + (cp >> 10));
    out[1] = (uint16_t)(0xDC00u + (cp & 0x3FFu));
    return 2;
}

/*
 * One code point to UTF-8, the client's own string encoding: what the viewer
 * measures and draws, what the charcode bridge takes, and what the wire codec
 * transcodes to and from. Writes 1..4 bytes, no terminator, and returns how
 * many. A code point outside Unicode or in the surrogate range is not text and
 * becomes U+FFFD rather than four bytes nothing can read back.
 *
 * Here beside its opposite, and for the same reason: one encoder in the client,
 * checked against the standard's own boundary values in
 * tests/text_channel_test.c.
 */
static inline unsigned platrevamp_text_cp_to_utf8(uint32_t cp, char out[4])
{
    if (cp > 0x10FFFFu || (cp >= 0xD800u && cp <= 0xDFFFu)) cp = 0xFFFDu;

    if (cp < 0x80u) {
        out[0] = (char)cp;
        return 1;
    }
    if (cp < 0x800u) {
        out[0] = (char)(0xC0u | (cp >> 6));
        out[1] = (char)(0x80u | (cp & 0x3Fu));
        return 2;
    }
    if (cp < 0x10000u) {
        out[0] = (char)(0xE0u | (cp >> 12));
        out[1] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
        out[2] = (char)(0x80u | (cp & 0x3Fu));
        return 3;
    }
    out[0] = (char)(0xF0u | (cp >> 18));
    out[1] = (char)(0x80u | ((cp >> 12) & 0x3Fu));
    out[2] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
    out[3] = (char)(0x80u | (cp & 0x3Fu));
    return 4;
}

/*
 * One UTF-16 sequence to UTF-8, which is the conversion between what this page
 * carries and what the rest of the client holds. Takes a surrogate pair as the
 * two units it is, writes 1..4 bytes and returns how many; `*used` is how many
 * units to advance, always at least one, so a caller cannot loop forever. Half
 * a pair -- a high unit with nothing after it, or either half on its own -- is
 * one U+FFFD, which is what the far end's own decoder makes of one.
 */
static inline unsigned platrevamp_text_utf16_to_utf8(const uint16_t *u, unsigned len,
                                                  char out[4], unsigned *used)
{
    uint32_t cp;

    if (used) *used = 1;
    if (u == 0 || len == 0 || out == 0) return 0;

    cp = u[0];
    if (cp >= 0xD800u && cp <= 0xDBFFu) {
        if (len >= 2 && u[1] >= 0xDC00u && u[1] <= 0xDFFFu) {
            cp = 0x10000u + ((cp - 0xD800u) << 10) + (u[1] - 0xDC00u);
            if (used) *used = 2;
        } else {
            cp = 0xFFFDu;
        }
    } else if (cp >= 0xDC00u && cp <= 0xDFFFu) {
        cp = 0xFFFDu;
    }
    return platrevamp_text_cp_to_utf8(cp, out);
}

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_TEXT_CHANNEL_H */
