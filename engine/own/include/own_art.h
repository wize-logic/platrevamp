/*
 * own_art.h -- what sprites are drawn from: frames built of blocks of tiles,
 * and the animations that show them one after another.
 */
#ifndef OWN_ART_H
#define OWN_ART_H

#include "own_player.h"
#include "own_scene.h"

/* One block of tiles in a frame. */
struct own_part {
    int x, y; /* its top left, or its box's, from the frame's own point */
    int tile, cols, rows;
    int palette;  /* which run of 16 colours, or of 256 for deep tiles */
    bool deep;
    bool flip_x, flip_y;
    bool turns, roomy; /* it can be turned, and in a box of twice its size */
    int priority;
    enum own_sprite_mode mode;
    bool blocky;
};

/* The first part is the nearest. */
struct own_frame {
    int parts;
    const struct own_part *part;
};

/* How a step shows its frame: moved, turned and resized. */
struct own_pose {
    int x, y;
    bool turns; /* the rest counts, even where it says to leave things be */
    uint16_t turn;            /* 65536 is all the way round */
    int32_t scale_x, scale_y; /* 4096 is its own size */
};

struct own_step {
    int frame, ticks;
    struct own_pose pose;
    uint32_t mark; /* a number the artist left for the game, or 0 */
};

struct own_anim {
    enum own_play_mode mode;
    int steps, again;
    const struct own_step *step;
};

struct own_timeline own_anim_timeline(const struct own_anim *anim);

/* Everything a set of files held. One loader's part each (own_ds_art.h). */
struct own_frames {
    int count;
    struct own_frame *frame;
};

struct own_anims {
    int count;
    struct own_anim *anim;
};

/* Where things land: a point's 4096ths across and down, moved by `x`, `y`. The
 * other half answers the renderer's question, which point is shown here. */
struct own_spot {
    int32_t x, y;
    int32_t xx, xy, yx, yy;      /* the frame's across and down on the screen */
    int32_t back_xx, back_xy, back_yx, back_yy; /* and the screen's in the frame */
    bool plain;                  /* only ever moved */
};

struct own_spot own_spot_at(int32_t x, int32_t y);
/* Each is done to what is drawn before what the spot already does. */
void own_spot_move(struct own_spot *s, int32_t x, int32_t y);
void own_spot_scale(struct own_spot *s, int32_t x, int32_t y);
void own_spot_turn(struct own_spot *s, uint16_t turn);
/* A mirrored frame is moved the other way, and neither turned nor resized. */
void own_spot_pose(struct own_spot *s, const struct own_pose *pose, bool flip_x, bool flip_y);

enum own_turning {
    OWN_TURN_AS_DRAWN, /* only the parts that say so */
    OWN_TURN_ALL,      /* cut off at their own size */
    OWN_TURN_ALL_ROOMY,
};

/*
 * One part of a frame as a sprite on the screen, all but its sheet and colours.
 * `flip_x`, `flip_y` mirror the frame about its own point, unless `turning`
 * turns all of it: that comes first, and one of the two is all it gets.
 */
struct own_sprite own_place_part(const struct own_part *part, const struct own_spot *spot, enum own_turning turning,
    bool flip_x, bool flip_y);

#endif /* OWN_ART_H */
