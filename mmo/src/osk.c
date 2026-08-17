/* osk.c — the on-screen keyboard state machine. See osk.h.
 *
 * The layout is a fixed grid: four character rows (digits, then a QWERTY-ish
 * three, alphabetical enough to find a key without hunting) and a bottom row of
 * four action keys. Geometry is in lower-screen pixels so a pen tap and the
 * drawn cell share one coordinate space, and so a caller draws the grid from
 * the same numbers the hit-test uses — one source of truth for where a key is.
 *
 * Shift is a sticky toggle rather than a one-shot, which is the simpler rule to
 * reason about and the one a key grid (no physical modifier to hold) wants.
 * Only Basic Multilingual Plane characters are on the layout, so every insert
 * is one UTF-16 code unit and backspace deletes one; a layout that ever grew an
 * astral key would need surrogate-aware deletion, and there is none to get
 * wrong today. */

#include "osk.h"

#include <string.h>

/* The four character rows. A key's inserted character is the row byte; letters
 * gain an upper-case form under shift, digits are unchanged by it. */
static const char *const CHARROW[4] = {
    "1234567890",
    "qwertyuiop",
    "asdfghjkl",
    "zxcvbnm",
};

/* Flat key table shape: rows 0..3 are the character rows above, row 4 is the
 * action row (SHIFT, SPACE, BACKSPACE, ENTER). */
#define OSK_ROWS 5
static const int ROW_LEN[OSK_ROWS]   = { 10, 10, 9, 7, 4 };
static const int ROW_START[OSK_ROWS] = { 0, 10, 20, 29, 36 };
#define OSK_KEYS 40  /* == ROW_START[4] + ROW_LEN[4] */

/* Cell geometry, lower screen is 256x192. Character cells tile a centred row;
 * the action row's cells are sized by hand because they carry words. */
#define CELL_W   23
#define CELL_H   24
#define KB_TOP   40
#define SCREEN_W 256
#define ACT_Y    (KB_TOP + 4 * CELL_H)  /* 136 */

/* Action-row rectangles and kinds, indexed by column. */
static const struct { int x, w; osk_keykind kind; const char *label; } ACT[4] = {
    {   8,  52, OSK_KEY_SHIFT,     "SHF" },
    {  64, 104, OSK_KEY_SPACE,     "SPC" },
    { 172,  36, OSK_KEY_BACKSPACE, "DEL" },
    { 212,  36, OSK_KEY_ENTER,     "OK"  },
};

/* Split a flat key index into its row and column. */
static int row_of(int idx, int *col)
{
    int r;
    for (r = OSK_ROWS - 1; r > 0; r--) {
        if (idx >= ROW_START[r])
            break;
    }
    *col = idx - ROW_START[r];
    return r;
}

/* The character a character-row key inserts, honouring the shift state. */
static uint16_t char_at(int row, int col, int shift)
{
    unsigned char c = (unsigned char)CHARROW[row][col];
    if (shift && c >= 'a' && c <= 'z')
        c = (unsigned char)(c - 'a' + 'A');
    return c;
}

/* The rectangle of key idx, in lower-screen pixels. */
static void key_rect(int idx, int *x, int *y, int *w, int *h)
{
    int col, row = row_of(idx, &col);

    if (row < 4) {
        int n = ROW_LEN[row];
        int x0 = (SCREEN_W - n * CELL_W) / 2;
        *x = x0 + col * CELL_W;
        *y = KB_TOP + row * CELL_H;
        *w = CELL_W - 1;
        *h = CELL_H - 1;
    } else {
        *x = ACT[col].x;
        *y = ACT_Y;
        *w = ACT[col].w;
        *h = CELL_H - 1;
    }
}

static osk_keykind key_kind(int idx)
{
    int col, row = row_of(idx, &col);
    return row < 4 ? OSK_KEY_CHAR : ACT[col].kind;
}

void osk_move(osk_state *k, osk_dir dir)
{
    int col, row = row_of(k->cursor, &col);
    int n;

    switch (dir) {
    case OSK_LEFT:
        n = ROW_LEN[row];
        col = (col - 1 + n) % n;
        break;
    case OSK_RIGHT:
        n = ROW_LEN[row];
        col = (col + 1) % n;
        break;
    case OSK_UP:
        row = (row - 1 + OSK_ROWS) % OSK_ROWS;
        if (col >= ROW_LEN[row])
            col = ROW_LEN[row] - 1;
        break;
    case OSK_DOWN:
        row = (row + 1) % OSK_ROWS;
        if (col >= ROW_LEN[row])
            col = ROW_LEN[row] - 1;
        break;
    }
    k->cursor = ROW_START[row] + col;
}

static size_t cap_of(const osk_state *k)
{
    if (k->max == 0 || k->max > OSK_MAX_TEXT)
        return OSK_MAX_TEXT;
    return k->max;
}

void osk_reset(osk_state *k)
{
    size_t max = k->max;

    memset(k, 0, sizeof *k);
    k->max = (max == 0 || max > OSK_MAX_TEXT) ? OSK_MAX_TEXT : max;
}

void osk_set_max(osk_state *k, size_t n)
{
    if (n == 0 || n > OSK_MAX_TEXT)
        n = OSK_MAX_TEXT;
    k->max = n;
    if (k->len > n)
        k->len = n;
    if (k->caret > k->len)
        k->caret = k->len;
}

static void insert_unit(osk_state *k, uint16_t u)
{
    size_t cap = cap_of(k);

    if (k->len >= cap)
        return;
    if (k->caret > k->len)
        k->caret = k->len;
    if (k->caret < k->len)
        memmove(k->text + k->caret + 1, k->text + k->caret,
                (k->len - k->caret) * sizeof k->text[0]);
    k->text[k->caret++] = u;
    k->len++;
}

void osk_insert(osk_state *k, uint16_t u)
{
    insert_unit(k, u);
}

void osk_backspace(osk_state *k)
{
    if (k->caret == 0)
        return;
    if (k->caret < k->len)
        memmove(k->text + k->caret - 1, k->text + k->caret,
                (k->len - k->caret) * sizeof k->text[0]);
    k->caret--;
    k->len--;
}

static void delete_at_caret(osk_state *k)
{
    if (k->caret >= k->len)
        return;
    if (k->caret + 1 < k->len)
        memmove(k->text + k->caret, k->text + k->caret + 1,
                (k->len - k->caret - 1) * sizeof k->text[0]);
    k->len--;
}

void osk_feed(osk_state *k, unsigned kind, unsigned unit)
{
    /* Kinds match text_channel.h so a host event is applied as written.
     * Numbers are repeated here so this unit stays free of that header. */
    switch (kind) {
    case 1u: /* UNIT */
        insert_unit(k, (uint16_t)unit);
        break;
    case 2u: /* BACKSPACE */
        osk_backspace(k);
        break;
    case 3u: /* DELETE */
        delete_at_caret(k);
        break;
    case 4u: /* LEFT */
        if (k->caret > 0)
            k->caret--;
        break;
    case 5u: /* RIGHT */
        if (k->caret < k->len)
            k->caret++;
        break;
    case 6u: /* HOME */
        k->caret = 0;
        break;
    case 7u: /* END */
        k->caret = k->len;
        break;
    case 8u: /* COMMIT */
        k->committed = 1;
        break;
    case 9u: /* CANCEL */
        k->cancelled = 1;
        break;
    default:
        break;
    }
}

void osk_activate(osk_state *k)
{
    int col, row = row_of(k->cursor, &col);

    if (row < 4) {
        insert_unit(k, char_at(row, col, k->shift));
        return;
    }
    switch (ACT[col].kind) {
    case OSK_KEY_SHIFT:
        k->shift = !k->shift;
        break;
    case OSK_KEY_BACKSPACE:
        osk_backspace(k);
        break;
    case OSK_KEY_SPACE:
        insert_unit(k, 0x0020);
        break;
    case OSK_KEY_ENTER:
        k->committed = 1;
        break;
    case OSK_KEY_CHAR:
        break;
    }
}

int osk_pen(osk_state *k, int px, int py)
{
    int i;
    for (i = 0; i < OSK_KEYS; i++) {
        int x, y, w, h;
        key_rect(i, &x, &y, &w, &h);
        if (px >= x && px < x + w && py >= y && py < y + h) {
            k->cursor = i;
            osk_activate(k);
            return 1;
        }
    }
    return 0;
}

int osk_committed(const osk_state *k)
{
    return k->committed;
}

int osk_cancelled(const osk_state *k)
{
    return k->cancelled;
}

size_t osk_caret(const osk_state *k)
{
    return k->caret;
}

size_t osk_text_len(const osk_state *k)
{
    return k->len;
}

size_t osk_text_utf16le(const osk_state *k, uint8_t *dst, size_t dst_cap)
{
    size_t i;
    for (i = 0; i < k->len; i++) {
        size_t b = i * 2;
        if (b + 1 < dst_cap) {
            dst[b]     = (uint8_t)(k->text[i] & 0xFF);
            dst[b + 1] = (uint8_t)(k->text[i] >> 8);
        }
    }
    return k->len * 2;
}

int osk_key_count(const osk_state *k)
{
    (void)k;
    return OSK_KEYS;
}

int osk_get_key(const osk_state *k, int i, osk_key_view *out)
{
    int col, row;

    if (i < 0 || i >= OSK_KEYS)
        return 0;

    key_rect(i, &out->x, &out->y, &out->w, &out->h);
    out->kind = key_kind(i);
    out->selected = (i == k->cursor);

    row = row_of(i, &col);
    if (row < 4) {
        uint16_t c = char_at(row, col, k->shift);
        out->label[0] = (char)(c & 0x7F);
        out->label[1] = '\0';
    } else {
        size_t n = strlen(ACT[col].label);
        if (n > sizeof out->label - 1)
            n = sizeof out->label - 1;
        memcpy(out->label, ACT[col].label, n);
        out->label[n] = '\0';
    }
    return 1;
}
