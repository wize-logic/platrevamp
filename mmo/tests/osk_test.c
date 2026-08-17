/* osk_test.c — the on-screen keyboard state machine.
 *
 * The keyboard is pure and deterministic: a sequence of navigation events and
 * pen taps yields exactly one text string, so the sequence is the oracle. These
 * checks pin the grid geometry, cursor movement and wrap, character/shift/space/
 * backspace/commit behaviour, the buffer cap, and the UTF-16LE output — which is
 * cross-checked through the 2.6.4 charcode bridge to prove the two agree on the
 * byte format they share. */
#include <stdio.h>
#include <string.h>

#include "osk.h"
#include "text_channel.h"
#include "charcode.h"

static int failures;

#define CHECK(cond, msg)                                                        \
    do {                                                                        \
        if (cond) {                                                             \
            printf("  ok   %s\n", msg);                                         \
        } else {                                                                \
            printf("  FAIL %s\n", msg);                                         \
            failures++;                                                         \
        }                                                                       \
    } while (0)

static int lc(int c) { return (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c; }

/* Tap the key whose (case-folded) label is `ch`, by its centre pixel — the path
 * a pen takes. Returns 0 if no such key is on the layout. */
static int tap(osk_state *k, char ch)
{
    int i, n = osk_key_count(k);
    for (i = 0; i < n; i++) {
        osk_key_view v;
        osk_get_key(k, i, &v);
        if (v.kind == OSK_KEY_CHAR && lc((unsigned char)v.label[0]) == lc((unsigned char)ch))
            return osk_pen(k, v.x + v.w / 2, v.y + v.h / 2);
    }
    return 0;
}

/* Tap an action key by kind. */
static int tap_action(osk_state *k, osk_keykind kind)
{
    int i, n = osk_key_count(k);
    for (i = 0; i < n; i++) {
        osk_key_view v;
        osk_get_key(k, i, &v);
        if (v.kind == kind)
            return osk_pen(k, v.x + v.w / 2, v.y + v.h / 2);
    }
    return 0;
}

/* The text as a NUL-terminated ASCII string, for readable comparisons (the
 * layout only produces ASCII). */
static void text_ascii(const osk_state *k, char *out, size_t cap)
{
    size_t i, n = osk_text_len(k);
    if (n > cap - 1)
        n = cap - 1;
    for (i = 0; i < n; i++)
        out[i] = (char)(k->text[i] & 0xFF);
    out[n] = '\0';
}

static void test_layout(void)
{
    osk_state k;
    osk_key_view v;

    printf("the layout is a fixed 40-key grid in lower-screen space:\n");
    osk_reset(&k);
    CHECK(osk_key_count(&k) == 40, "40 keys");
    CHECK(osk_get_key(&k, 0, &v) && v.kind == OSK_KEY_CHAR && v.label[0] == '1',
          "key 0 is the digit 1");
    CHECK(!osk_get_key(&k, 40, &v), "an out-of-range index is refused");
    CHECK(osk_get_key(&k, 0, &v) && v.selected, "the cursor starts on key 0");

    /* Every key sits inside the 256x192 lower screen. */
    {
        int i, all_in = 1;
        for (i = 0; i < osk_key_count(&k); i++) {
            osk_get_key(&k, i, &v);
            if (v.x < 0 || v.y < 0 || v.x + v.w > 256 || v.y + v.h > 192)
                all_in = 0;
        }
        CHECK(all_in, "every key rectangle is on-screen");
    }
}

static void test_movement(void)
{
    osk_state k;
    osk_key_view v;

    printf("cursor movement wraps within a row and clamps between rows:\n");
    osk_reset(&k);
    osk_move(&k, OSK_LEFT);           /* wrap to the end of the digit row */
    osk_get_key(&k, k.cursor, &v);
    CHECK(v.label[0] == '0', "LEFT from key 0 wraps to 0 (row end)");

    osk_reset(&k);
    osk_move(&k, OSK_DOWN);           /* row 1, col 0 = 'q' */
    osk_get_key(&k, k.cursor, &v);
    CHECK(lc((unsigned char)v.label[0]) == 'q', "DOWN from key 0 lands on q");

    /* Column clamp: the digit row has 10 keys, the action row has 4. Sit on the
     * last digit and travel down to the action row; the column must clamp. */
    osk_reset(&k);
    {
        int i;
        for (i = 0; i < 9; i++)
            osk_move(&k, OSK_RIGHT);  /* col 9 on the digit row */
    }
    osk_move(&k, OSK_DOWN);           /* row 1 col 9 */
    osk_move(&k, OSK_DOWN);           /* row 2 has 9 keys -> clamp to col 8 */
    osk_get_key(&k, k.cursor, &v);
    CHECK(lc((unsigned char)v.label[0]) == 'l', "DOWN clamps col 9 to a 9-key row (l)");
    osk_move(&k, OSK_DOWN);           /* row 3 (7 keys) clamp to 6 */
    osk_move(&k, OSK_DOWN);           /* row 4 (4 keys) clamp to 3 = ENTER */
    osk_get_key(&k, k.cursor, &v);
    CHECK(v.kind == OSK_KEY_ENTER, "DOWN into the 4-key action row clamps to OK");
    osk_move(&k, OSK_DOWN);           /* wrap back to row 0 */
    osk_get_key(&k, k.cursor, &v);
    CHECK(v.kind == OSK_KEY_CHAR, "DOWN from the last row wraps to the top");
}

static void test_typing(void)
{
    osk_state k;
    char s[OSK_MAX_TEXT + 1];

    printf("typing by pen tap assembles the line, shift chooses case:\n");
    osk_reset(&k);
    CHECK(tap(&k, 'h') && tap(&k, 'i'), "tapped h then i");
    text_ascii(&k, s, sizeof s);
    CHECK(strcmp(s, "hi") == 0, "lower case by default -> \"hi\"");

    tap_action(&k, OSK_KEY_SHIFT);
    CHECK(tap(&k, 'a') && tap(&k, 'b'), "tapped a then b with shift engaged");
    text_ascii(&k, s, sizeof s);
    CHECK(strcmp(s, "hiAB") == 0, "shift makes letters upper case -> \"hiAB\"");

    tap_action(&k, OSK_KEY_SPACE);
    tap(&k, '5');
    text_ascii(&k, s, sizeof s);
    CHECK(strcmp(s, "hiAB 5") == 0, "space and a digit append literally");
}

static void test_editing_and_commit(void)
{
    osk_state k;
    char s[OSK_MAX_TEXT + 1];

    printf("backspace deletes and OK commits:\n");
    osk_reset(&k);
    tap(&k, 'a');
    tap(&k, 'b');
    tap(&k, 'c');
    osk_backspace(&k);                /* the B-button path */
    text_ascii(&k, s, sizeof s);
    CHECK(strcmp(s, "ab") == 0, "B-button backspace drops the last unit");

    tap_action(&k, OSK_KEY_BACKSPACE); /* the on-grid DEL key */
    text_ascii(&k, s, sizeof s);
    CHECK(strcmp(s, "a") == 0, "the DEL key deletes too");

    CHECK(!osk_committed(&k), "not committed before OK");
    tap_action(&k, OSK_KEY_ENTER);
    CHECK(osk_committed(&k), "OK commits the line");
    osk_reset(&k);
    CHECK(!osk_committed(&k) && osk_text_len(&k) == 0, "reset clears commit and text");
}

static void test_pen_miss_and_cap(void)
{
    osk_state k;
    int i;

    printf("a pen miss is a no-op and the buffer will not overflow:\n");
    osk_reset(&k);
    CHECK(osk_pen(&k, 2, 2) == 0, "a tap above the grid hits nothing");
    CHECK(osk_text_len(&k) == 0, "and inserts nothing");

    /* Insert past capacity by activating a char key repeatedly. */
    osk_reset(&k);
    for (i = 0; i < OSK_MAX_TEXT + 8; i++) {
        k.cursor = 0;                 /* the digit '1' */
        osk_activate(&k);
    }
    CHECK(osk_text_len(&k) == OSK_MAX_TEXT, "the buffer caps at OSK_MAX_TEXT");
}

static void test_utf16le_and_bridge(void)
{
    osk_state k;
    uint8_t bytes[2 * OSK_MAX_TEXT];
    size_t need;

    printf("the output is UTF-16LE and the charcode bridge round-trips it:\n");
    osk_reset(&k);
    tap(&k, 'a');
    tap(&k, 'b');
    need = osk_text_utf16le(&k, bytes, sizeof bytes);
    CHECK(need == 4, "two units -> four bytes");
    CHECK(bytes[0] == 'a' && bytes[1] == 0x00 && bytes[2] == 'b' && bytes[3] == 0x00,
          "little-endian, low byte first");

    /* Truncation is reported, not hidden: ask for the size into a short buffer. */
    {
        uint8_t small[2];
        size_t n = osk_text_utf16le(&k, small, sizeof small);
        CHECK(n == 4 && n > sizeof small, "the full size is returned so truncation is visible");
        CHECK(small[0] == 'a' && small[1] == 0x00, "what fits is still written");
    }

    /* Cross-check with the 2.6.4 bridge: the typed UTF-16LE must survive a trip
     * into engine charcode and back to the same bytes. 'a' and 'b' are mapped
     * glyphs, so the round-trip is lossless. */
    {
        mmo_charcode cc[OSK_MAX_TEXT + 1];
        uint8_t back[2 * OSK_MAX_TEXT];
        mmo_charcode_result r1, r2;

        r1 = mmo_utf16le_to_charcode(bytes, need, cc, sizeof cc / sizeof cc[0]);
        CHECK(r1.unmapped == 0 && r1.written == 2, "both glyphs map into charcode");
        r2 = mmo_charcode_to_utf16le(cc, back, sizeof back);
        CHECK(r2.written == 2 && memcmp(back, bytes, 4) == 0,
              "charcode -> UTF-16LE reproduces the typed bytes");
    }
}

static void test_caret_and_host(void)
{
    osk_state k;
    char s[OSK_MAX_TEXT + 1];

    printf("the host keyboard writes the same buffer, including a mid-line edit:\n");
    osk_reset(&k);
    osk_feed(&k, PLATREVAMP_TEXT_UNIT, 'h');
    osk_feed(&k, PLATREVAMP_TEXT_UNIT, 'i');
    CHECK(osk_caret(&k) == 2 && osk_text_len(&k) == 2, "typed units land at the caret");

    osk_feed(&k, PLATREVAMP_TEXT_LEFT, 0);
    osk_feed(&k, PLATREVAMP_TEXT_UNIT, 'a');
    text_ascii(&k, s, sizeof s);
    CHECK(strcmp(s, "hai") == 0 && osk_caret(&k) == 2, "LEFT then a unit inserts in the middle");

    osk_feed(&k, PLATREVAMP_TEXT_HOME, 0);
    osk_feed(&k, PLATREVAMP_TEXT_DELETE, 0);
    text_ascii(&k, s, sizeof s);
    CHECK(strcmp(s, "ai") == 0 && osk_caret(&k) == 0, "HOME+DELETE drops the first unit");

    osk_feed(&k, PLATREVAMP_TEXT_END, 0);
    osk_feed(&k, PLATREVAMP_TEXT_BACKSPACE, 0);
    text_ascii(&k, s, sizeof s);
    CHECK(strcmp(s, "a") == 0, "END+BACKSPACE drops the last unit");

    CHECK(!osk_committed(&k) && !osk_cancelled(&k), "edits do not commit or cancel");
    osk_feed(&k, PLATREVAMP_TEXT_COMMIT, 0);
    CHECK(osk_committed(&k), "COMMIT commits");
    osk_reset(&k);
    osk_feed(&k, PLATREVAMP_TEXT_CANCEL, 0);
    CHECK(osk_cancelled(&k) && osk_text_len(&k) == 0, "CANCEL flags an empty abandon");

    /* A short cap is the same for the grid and the host. */
    osk_reset(&k);
    osk_set_max(&k, 3);
    osk_feed(&k, PLATREVAMP_TEXT_UNIT, 'a');
    osk_feed(&k, PLATREVAMP_TEXT_UNIT, 'b');
    osk_feed(&k, PLATREVAMP_TEXT_UNIT, 'c');
    osk_feed(&k, PLATREVAMP_TEXT_UNIT, 'd');
    CHECK(osk_text_len(&k) == 3, "a host unit past the cap is ignored");
    osk_reset(&k);
    CHECK(k.max == 3, "reset keeps the cap");
}

int osk_tests_run(void)
{
    failures = 0;
    test_layout();
    test_movement();
    test_typing();
    test_editing_and_commit();
    test_pen_miss_and_cap();
    test_utf16le_and_bridge();
    test_caret_and_host();

    if (failures)
        printf("osk: %d check(s) FAILED\n", failures);
    else
        printf("osk: all checks passed\n");
    return failures;
}
