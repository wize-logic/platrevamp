#ifndef PLATREVAMP_FRIENDSWIN_H
#define PLATREVAMP_FRIENDSWIN_H
/* friendswin.h — eight rows of name and online state.
 *
 * The store is the client's (platrevamp_client_friends). This is the
 * ten-row layout the Poketch friends app paints: a title, eight body
 * rows, a footer. Add and remove are a widget-layer list, not this
 * screen. Portable and engine-free so the suite can hold the split
 * without a window. */

#include <stddef.h>

#define MMO_FRIENDSWIN_ROWS     8
#define MMO_FRIENDSWIN_APP_ROWS 10
#define MMO_FRIENDSWIN_APP_COLS 24
#if MMO_FRIENDSWIN_ROWS + 2 != MMO_FRIENDSWIN_APP_ROWS
#error friends app layout is title + eight rows + footer
#endif

typedef struct {
    const char *name;
    int         online;
} mmo_friendswin_line;

typedef struct {
    int scroll; /* 0 = first visible is entry 0 */
} mmo_friendswin;

typedef struct {
    char line[MMO_FRIENDSWIN_APP_ROWS][MMO_FRIENDSWIN_APP_COLS + 1];
} mmo_friendswin_app;

void mmo_friendswin_reset(mmo_friendswin *w);

/* Format one row into at most cap-1 characters. A name with the
 * online bit is left-aligned with "ON" at the right; offline is the
 * name alone. An empty name is "?". */
void mmo_friendswin_format(const mmo_friendswin_line *in, char *dst,
                           size_t cap);

/* Scroll toward the start of the list (negative) or the end
 * (positive). Clamped so the window never shows past either end. */
void mmo_friendswin_scroll(mmo_friendswin *w, int delta, int count);

/* Ten-row layout: title FRIENDS, eight body rows, footer NONE or the
 * count. Engine-free so the suite pins the split. */
void mmo_friendswin_render(const mmo_friendswin *w,
                           const mmo_friendswin_line *list, int count,
                           mmo_friendswin_app *out);

#endif /* PLATREVAMP_FRIENDSWIN_H */
