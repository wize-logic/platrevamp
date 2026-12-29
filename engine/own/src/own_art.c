#include "own_art.h"

#include <math.h>

#define ONE 4096

/* ---- spots --------------------------------------------------------------- */

static int32_t times(int32_t a, int32_t b)
{
    return (int32_t)(((int64_t)a * b) >> 12);
}

static int32_t sum_of(int32_t a, int32_t b, int32_t c, int32_t d)
{
    return (int32_t)(((int64_t)a * b + (int64_t)c * d) >> 12);
}

struct own_spot own_spot_at(int32_t x, int32_t y)
{
    return (struct own_spot) { .x = x, .y = y, .xx = ONE, .yy = ONE, .back_xx = ONE, .back_yy = ONE, .plain = true };
}

void own_spot_move(struct own_spot *s, int32_t x, int32_t y)
{
    s->x += sum_of(s->xx, x, s->xy, y);
    s->y += sum_of(s->yx, x, s->yy, y);
}

static int32_t one_over(int32_t value)
{
    return value == 0 ? 0 : (int32_t)((((int64_t)ONE << 32) / value * ONE + ((int64_t)1 << 31)) >> 32);
}

void own_spot_scale(struct own_spot *s, int32_t x, int32_t y)
{
    s->plain = false;
    s->xx = times(s->xx, x);
    s->yx = times(s->yx, x);
    s->xy = times(s->xy, y);
    s->yy = times(s->yy, y);
    x = one_over(x);
    y = one_over(y);
    s->back_xx = times(s->back_xx, x);
    s->back_xy = times(s->back_xy, x);
    s->back_yx = times(s->back_yx, y);
    s->back_yy = times(s->back_yy, y);
}

void own_spot_turn(struct own_spot *s, uint16_t turn)
{
    /* In 4096 steps to the circle, as the art was drawn for. */
    const double angle = (turn >> 4) * (3.14159265358979323846 / 2048);
    const int32_t sine = (int32_t)lround(sin(angle) * ONE), cosine = (int32_t)lround(cos(angle) * ONE);
    const struct own_spot was = *s;

    s->plain = false;
    s->xx = sum_of(was.xx, cosine, was.xy, sine);
    s->yx = sum_of(was.yx, cosine, was.yy, sine);
    s->xy = sum_of(was.xx, -sine, was.xy, cosine);
    s->yy = sum_of(was.yx, -sine, was.yy, cosine);
    s->back_xx = sum_of(cosine, was.back_xx, sine, was.back_yx);
    s->back_xy = sum_of(cosine, was.back_xy, sine, was.back_yy);
    s->back_yx = sum_of(-sine, was.back_xx, cosine, was.back_yx);
    s->back_yy = sum_of(-sine, was.back_xy, cosine, was.back_yy);
}

void own_spot_pose(struct own_spot *s, const struct own_pose *pose, bool flip_x, bool flip_y)
{
    own_spot_move(s, (flip_x ? -pose->x : pose->x) * ONE, (flip_y ? -pose->y : pose->y) * ONE);
    if (pose->turns && !flip_x && !flip_y) {
        own_spot_turn(s, pose->turn);
        own_spot_scale(s, pose->scale_x, pose->scale_y);
    }
}

/* ---- parts --------------------------------------------------------------- */

struct own_sprite own_place_part(const struct own_part *part, const struct own_spot *spot, enum own_turning turning,
    bool flip_x, bool flip_y)
{
    const int width = part->cols * OWN_TILE_SIZE, height = part->rows * OWN_TILE_SIZE;
    const bool turned = turning != OWN_TURN_AS_DRAWN || (part->turns && !spot->plain);
    const bool roomy = turning == OWN_TURN_AS_DRAWN ? part->roomy : turning == OWN_TURN_ALL_ROOMY;
    struct own_sprite s = {
        .mode = part->mode, .priority = part->priority, .tile = part->tile, .cols = part->cols, .rows = part->rows,
        .first_color = part->palette * (part->deep ? 256 : 16), .blocky = part->blocky
    };
    int32_t xx = spot->back_xx, xy = spot->back_xy, yx = spot->back_yx, yy = spot->back_yy;
    int x = part->x, y = part->y, left, top;

    if (turning != OWN_TURN_AS_DRAWN) {
        flip_x = flip_y = false;
    }
    if (flip_x) {
        x = -x - width;
    }
    if (flip_y) {
        y = -y - height;
    }
    if (!turned && spot->plain) {
        s.flip_x = part->flip_x != flip_x;
        s.flip_y = part->flip_y != flip_y;
        s.x = (sum_of(spot->xx, x * ONE, spot->xy, y * ONE) + spot->x) >> 12;
        s.y = (sum_of(spot->yx, x * ONE, spot->yy, y * ONE) + spot->y) >> 12;
        return s;
    }

    /* It turns about its middle, and only that moves with the frame, whether
     * it does turn or not. A 4096th short of a whole pixel is that pixel here,
     * and not above. */
    left = width << part->roomy >> 1;
    top = height << part->roomy >> 1;
    x += left;
    y += top;
    if (!turned) {
        s.flip_x = part->flip_x != flip_x;
        s.flip_y = part->flip_y != flip_y;
        s.x = ((sum_of(spot->xx, x * ONE, spot->xy, y * ONE) + spot->x + 1) >> 12) - left;
        s.y = ((sum_of(spot->yx, x * ONE, spot->yy, y * ONE) + spot->y + 1) >> 12) - top;
        return s;
    }
    s.turned = true;
    s.box_width = width << roomy;
    s.box_height = height << roomy;
    s.x = ((sum_of(spot->xx, x * ONE, spot->xy, y * ONE) + spot->x + 1) >> 12) - s.box_width / 2;
    s.y = ((sum_of(spot->yx, x * ONE, spot->yy, y * ONE) + spot->y + 1) >> 12) - s.box_height / 2;
    if (part->flip_x != flip_x) {
        xx = -xx;
        xy = -xy;
    }
    if (part->flip_y != flip_y) {
        yx = -yx;
        yy = -yy;
    }
    s.xx = (int16_t)(xx >> 4);
    s.xy = (int16_t)(xy >> 4);
    s.yx = (int16_t)(yx >> 4);
    s.yy = (int16_t)(yy >> 4);
    return s;
}
