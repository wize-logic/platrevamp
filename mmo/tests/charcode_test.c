/* charcode_test.c — the UTF-16LE <-> engine charcode name bridge.
 *
 * The expected charcodes are read independently from the engine's build-time
 * charmap (tools/msgenc/charmap.txt): 'A'=0x012B, 'a'=0x0145, '0'=0x0121,
 * space=0x01DE, '?'=0x01AC (CHAR_QUESTION), EOS=0xFFFF. These are the oracle;
 * the converter under test must reproduce them, round-trip ASCII names, and
 * flag — never swallow — a name that does not fit or has no glyph. */
#include <stdio.h>
#include <string.h>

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

/* Build a UTF-16LE byte buffer (no terminator) from a code-point array. */
static size_t utf16le(const uint32_t *cps, size_t n, uint8_t *out)
{
    size_t off = 0;
    for (size_t i = 0; i < n; i++) {
        uint32_t cp = cps[i];
        if (cp <= 0xFFFF) {
            out[off++] = (uint8_t)(cp & 0xFF);
            out[off++] = (uint8_t)(cp >> 8);
        } else {
            cp -= 0x10000u;
            uint32_t hi = 0xD800u + (cp >> 10), lo = 0xDC00u + (cp & 0x3FFu);
            out[off++] = (uint8_t)(hi & 0xFF);
            out[off++] = (uint8_t)(hi >> 8);
            out[off++] = (uint8_t)(lo & 0xFF);
            out[off++] = (uint8_t)(lo >> 8);
        }
    }
    return off;
}

static void test_pinned_glyphs(void)
{
    printf("pinned charcodes match the engine charmap:\n");
    struct {
        uint32_t cp;
        mmo_charcode cc;
        const char *what;
    } cases[] = {
        { 'A', 0x012B, "'A' -> 0x012B" },  { 'Z', 0x0144, "'Z' -> 0x0144" },
        { 'a', 0x0145, "'a' -> 0x0145" },  { 'z', 0x015E, "'z' -> 0x015E" },
        { '0', 0x0121, "'0' -> 0x0121" },  { '9', 0x012A, "'9' -> 0x012A" },
        { ' ', 0x01DE, "space -> 0x01DE" }, { '?', 0x01AC, "'?' -> 0x01AC" },
        { '!', 0x01AB, "'!' -> 0x01AB" },  { '_', 0x01E9, "'_' -> 0x01E9" },
        { '@', 0x01D0, "'@' -> 0x01D0" },
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        uint8_t in[4];
        size_t nb = utf16le(&cases[i].cp, 1, in);
        mmo_charcode out[4];
        mmo_charcode_result r = mmo_utf16le_to_charcode(in, nb, out, 4);
        CHECK(r.written == 1 && !r.truncated && r.unmapped == 0 &&
                  out[0] == cases[i].cc && out[1] == MMO_CHAR_EOS,
              cases[i].what);
    }
}

static void test_roundtrip(void)
{
    printf("ASCII names round-trip through charcode and back:\n");
    const char *names[] = { "Red", "player_1", "AshK", "Gold99", "a b c" };
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        const char *s = names[i];
        size_t n = strlen(s);
        uint32_t cps[32];
        for (size_t k = 0; k < n; k++)
            cps[k] = (uint8_t)s[k];

        uint8_t in[64];
        size_t nb = utf16le(cps, n, in);
        mmo_charcode cc[40];
        mmo_charcode_result r = mmo_utf16le_to_charcode(in, nb, cc, 40);
        CHECK(r.written == n && !r.truncated && r.unmapped == 0,
              "decoded every glyph with no loss");

        uint8_t back[64];
        mmo_charcode_result r2 = mmo_charcode_to_utf16le(cc, back, sizeof(back));
        CHECK(r2.written == n && !r2.truncated && r2.unmapped == 0 &&
                  memcmp(back, in, nb) == 0,
              "re-encoded UTF-16LE is byte-identical to the source");
    }
}

static void test_eos_and_terminator(void)
{
    printf("output is always EOS-terminated:\n");
    uint32_t cps[3] = { 'H', 'i', '!' };
    uint8_t in[8];
    size_t nb = utf16le(cps, 3, in);
    mmo_charcode out[8];
    mmo_charcode_result r = mmo_utf16le_to_charcode(in, nb, out, 8);
    CHECK(r.written == 3 && out[3] == MMO_CHAR_EOS, "EOS follows the last glyph");

    /* An empty name is just the terminator. */
    mmo_charcode e[4];
    mmo_charcode_result re = mmo_utf16le_to_charcode(in, 0, e, 4);
    CHECK(re.written == 0 && e[0] == MMO_CHAR_EOS, "empty name is a bare EOS");
}

static void test_truncation(void)
{
    printf("a name too long for the field is truncated and flagged:\n");
    /* An 11-glyph name into a trainer-sized 7+1 buffer. */
    const char *s = "Bulbasaurus"; /* 11 chars */
    size_t n = strlen(s);
    uint32_t cps[16];
    for (size_t k = 0; k < n; k++)
        cps[k] = (uint8_t)s[k];
    uint8_t in[32];
    size_t nb = utf16le(cps, n, in);

    mmo_charcode out[MMO_TRAINER_NAME_LEN + 1];
    mmo_charcode_result r =
        mmo_utf16le_to_charcode(in, nb, out, MMO_TRAINER_NAME_LEN + 1);
    CHECK(r.truncated && r.written == MMO_TRAINER_NAME_LEN,
          "kept 7 glyphs and set the truncated flag");
    CHECK(out[MMO_TRAINER_NAME_LEN] == MMO_CHAR_EOS,
          "the truncated result is still EOS-terminated");
    CHECK(out[0] == 0x012C /* 'B' */ && out[6] == 0x0145 /* 'a' */,
          "the kept glyphs are the leading ones");
    CHECK(mmo_name_fits_trainer(7) && !mmo_name_fits_trainer(8),
          "the fit test agrees with TRAINER_NAME_LEN");
}

static void test_unmapped(void)
{
    printf("a code point with no engine glyph becomes a visible '?':\n");
    /* '[' (0x5B) has no charmap glyph; U+4E00 (CJK) has none either. */
    uint32_t cps[3] = { 'A', 0x5B, 0x4E00 };
    uint8_t in[8];
    size_t nb = utf16le(cps, 3, in);
    mmo_charcode out[8];
    mmo_charcode_result r = mmo_utf16le_to_charcode(in, nb, out, 8);
    CHECK(r.written == 3 && r.unmapped == 2 && !r.truncated,
          "two unmapped code points are counted, not dropped");
    CHECK(out[0] == 0x012B && out[1] == MMO_CHAR_QUESTION &&
              out[2] == MMO_CHAR_QUESTION,
          "each unmapped glyph is CHAR_QUESTION");
}

static void test_surrogates(void)
{
    printf("astral and malformed surrogates are one unmapped glyph each:\n");
    /* U+1F600 (emoji): a valid surrogate pair, but no engine glyph. */
    uint32_t emoji = 0x1F600;
    uint8_t in[8];
    size_t nb = utf16le(&emoji, 1, in);
    mmo_charcode out[8];
    mmo_charcode_result r = mmo_utf16le_to_charcode(in, nb, out, 8);
    CHECK(r.written == 1 && r.unmapped == 1 && out[0] == MMO_CHAR_QUESTION,
          "a valid astral pair is one unmapped glyph");

    /* A lone high surrogate with no low surrogate following. */
    uint8_t lone[2] = { 0x3D, 0xD8 }; /* 0xD83D */
    mmo_charcode_result r2 = mmo_utf16le_to_charcode(lone, 2, out, 8);
    CHECK(r2.written == 1 && r2.unmapped == 1 && out[0] == MMO_CHAR_QUESTION,
          "a lone surrogate is one unmapped glyph, not a crash");
}

static void test_reverse_unmapped(void)
{
    printf("a charcode with no reverse mapping encodes as U+FFFD:\n");
    /* 0x0200 is a control/format code, not a name glyph. */
    mmo_charcode src[3] = { 0x012B /* A */, 0x0200, MMO_CHAR_EOS };
    uint8_t out[16];
    mmo_charcode_result r = mmo_charcode_to_utf16le(src, out, sizeof(out));
    CHECK(r.written == 2 && r.unmapped == 1,
          "the unmapped charcode is counted");
    CHECK(out[2] == 0xFD && out[3] == 0xFF,
          "it is emitted as U+FFFD, not silently skipped");
}

static void test_zero_cap(void)
{
    printf("a zero-capacity destination is safe:\n");
    uint32_t cp = 'A';
    uint8_t in[4];
    size_t nb = utf16le(&cp, 1, in);
    mmo_charcode_result r = mmo_utf16le_to_charcode(in, nb, NULL, 0);
    CHECK(r.written == 0 && r.truncated, "no room reported as truncation");
}

int charcode_tests_run(void)
{
    failures = 0;
    test_pinned_glyphs();
    test_roundtrip();
    test_eos_and_terminator();
    test_truncation();
    test_unmapped();
    test_surrogates();
    test_reverse_unmapped();
    test_zero_cap();

    if (failures)
        printf("charcode: %d check(s) FAILED\n", failures);
    else
        printf("charcode: all checks passed\n");
    return failures;
}
