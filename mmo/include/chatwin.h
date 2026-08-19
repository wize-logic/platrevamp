#ifndef PLATREVAMP_CHATWIN_H
#define PLATREVAMP_CHATWIN_H
/* chatwin.h — the chat window the engine never had.
 *
 * The wire and the 16-line ring are the client's. This is the screen in
 * front of them: a log that is visible while in the world, a compose
 * step that opens through entry.h — which sends it to the engine's own
 * keyboard, capped at 19 glyphs — and a colour per wire type so a shout
 * is not a whisper. Portable and engine-free so the suite can hold the
 * steps without a window.
 *
 * Where it is drawn is a two-screen decision the fused client owns.
 * This header does not know about pixels. */

#include "entry.h"
#include "game.h"

#include <stddef.h>
#include <stdint.h>

#define MMO_CHATWIN_LINE     80
#define MMO_CHATWIN_LOG_ROWS 8
#define MMO_CHATWIN_COMPOSE_ROWS 3

typedef enum {
    MMO_CHATWIN_HIDDEN = 0,
    MMO_CHATWIN_LOG,
    MMO_CHATWIN_COMPOSE
} mmo_chatwin_mode;

typedef struct {
    char     text[MMO_CHATWIN_LINE];
    int      type; /* MMO_CHAT_* */
} mmo_chatwin_row;

typedef struct {
    int      type;
    const char *sender;
    const char *text;
} mmo_chatwin_line;

typedef struct {
    mmo_chatwin_mode mode;
    int              scroll; /* 0 = newest at the bottom */
} mmo_chatwin;

void mmo_chatwin_reset(mmo_chatwin *w);

/* Open the log. Hidden stays hidden until this is called — the window
 * is a joined-session surface, not a title one. */
void mmo_chatwin_show(mmo_chatwin *w);
void mmo_chatwin_hide(mmo_chatwin *w);

int mmo_chatwin_visible(const mmo_chatwin *w);
int mmo_chatwin_composing(const mmo_chatwin *w);

/* The compose step is the one that types. mmo_entry_path_for(MMO_ENTRY_CHAT)
 * says how: it is the naming screen, so the caller launches that overlay
 * rather than driving a field. */
int mmo_chatwin_needs_entry(const mmo_chatwin *w);

/* START (and a tap on the input strip) flip LOG <-> COMPOSE. Hidden
 * is left alone. Returns 1 when the mode changed. */
int mmo_chatwin_toggle_compose(mmo_chatwin *w);

/* How many rows the current mode shows. */
int mmo_chatwin_row_budget(const mmo_chatwin *w);

/* Format one delivered line. A system / notice / empty sender is just
 * the text; everything else is "sender: text". */
void mmo_chatwin_format(const mmo_chatwin_line *in, char *dst, size_t cap);

/* A colour per wire type, 0x00RRGGBB. Unknown types share one grey. */
uint32_t mmo_chatwin_color(int type);

/* Visible rows, oldest at index 0, newest at the bottom. `log` is
 * oldest-first, the same order platrevamp_client_chat writes. */
int mmo_chatwin_visible_count(const mmo_chatwin *w, int log_count);
int mmo_chatwin_get_row(const mmo_chatwin *w, const mmo_chatwin_line *log,
                        int log_count, int i, mmo_chatwin_row *out);

/* Scroll older (positive) or newer (negative). Clamped so the window
 * never shows past either end of the log. */
void mmo_chatwin_scroll(mmo_chatwin *w, int delta, int log_count);

#endif /* PLATREVAMP_CHATWIN_H */
