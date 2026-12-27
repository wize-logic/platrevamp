/*
 * own_wipe.h -- the shapes a screen closes and opens with.
 *
 * A wipe goes from step 0, before it starts, to step `steps`, where it is over.
 * At each step every row of the screen is partly the picture and partly the fade's colour. The shapes are the
 * game's own 40, in its order (its two plain fades have no shape), for the
 * screen it was drawn for.
 */
#ifndef OWN_WIPE_H
#define OWN_WIPE_H

#include <stdbool.h>

/* `CLOSE` ends covered and `OPEN` ends clear. */
enum own_wipe {
    OWN_WIPE_DOWN_CLOSE, /* one edge, from the top */
    OWN_WIPE_DOWN_OPEN,
    OWN_WIPE_UP_CLOSE,
    OWN_WIPE_UP_OPEN,
    OWN_WIPE_LEFT_CLOSE, /* the colour comes from the right */
    OWN_WIPE_RIGHT_OPEN,
    OWN_WIPE_ROWS_IN_CLOSE, /* from top and bottom to the middle */
    OWN_WIPE_ROWS_OUT_OPEN,
    OWN_WIPE_ROWS_OUT_CLOSE, /* from the middle to top and bottom */
    OWN_WIPE_ROWS_IN_OPEN,
    OWN_WIPE_COLUMNS_IN_CLOSE,
    OWN_WIPE_COLUMNS_OUT_OPEN,
    OWN_WIPE_COLUMNS_OUT_CLOSE,
    OWN_WIPE_COLUMNS_IN_OPEN,
    OWN_WIPE_CIRCLE_CLOSE,
    OWN_WIPE_CIRCLE_OPEN,
    OWN_WIPE_LOW_CIRCLE_CLOSE, /* about a point below the screen */
    OWN_WIPE_LOW_CIRCLE_OPEN,
    OWN_WIPE_CONE_CLOSE, /* its point at the top */
    OWN_WIPE_CONE_OPEN,
    OWN_WIPE_BOX_IN_CLOSE,
    OWN_WIPE_BOX_OUT_OPEN,
    OWN_WIPE_BOX_OUT_CLOSE,
    OWN_WIPE_BOX_IN_OPEN,
    OWN_WIPE_DOORS_CLOSE, /* two doors swinging */
    OWN_WIPE_DOORS_OPEN,
    OWN_WIPE_BLOCKS_CLOSE, /* four bands, turn about from each side */
    OWN_WIPE_BLOCKS_OPEN,
    OWN_WIPE_STRIPES_CLOSE, /* three bands, each from its top */
    OWN_WIPE_STRIPES_OPEN,
    OWN_WIPE_PROPELLER_CLOSE, /* two halves turning about the middle */
    OWN_WIPE_PROPELLER_OPEN,
    OWN_WIPE_SPOKES_CLOSE, /* four wedges widening */
    OWN_WIPE_SPOKES_OPEN,
    OWN_WIPE_HIGH_CIRCLE_CLOSE, /* about a point above the screen */
    OWN_WIPE_HIGH_CIRCLE_OPEN,
    OWN_WIPE_RIGHT_CLOSE,
    OWN_WIPE_LEFT_OPEN,
    OWN_WIPE_TUBE_CLOSE, /* an old television going off */
    OWN_WIPE_TUBE_OPEN,
    OWN_WIPES,
};

/* One row: inside its spans it is one thing and outside them the other. An
 * empty span has right <= left. */
struct own_wipe_row {
    bool spans_show; /* the spans are the picture, not the colour */
    struct own_wipe_span {
        int left, right; /* right not included */
    } span[2];
};

#define OWN_WIPE_WIDTH 256
#define OWN_WIPE_HEIGHT 192

/* Whether a wipe is one rectangle of rows that are all alike, with every row
 * above and below it wholly the other thing. */
bool own_wipe_is_box(enum own_wipe wipe);

struct own_wipe_row own_wipe_at(enum own_wipe wipe, int step, int steps, int y);

/* The same row, asked pixel by pixel. */
bool own_wipe_shows(const struct own_wipe_row *row, int x);

#endif /* OWN_WIPE_H */
