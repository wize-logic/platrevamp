/* view_geom.c — the geometry and the scalers. See view_geom.h for what each of
 * these owes; tests/view_geom_test.c is where they are held to it. */

#include <string.h>

#include "view_geom.h"

struct platrevamp_rect platrevamp_view_fit(int src_w, int src_h, int win_w, int win_h,
                                     int integer, int aspect)
{
    struct platrevamp_rect r;
    long sw = src_w, sh = src_h;
    int w, h;

    if (sw < 1) sw = 1;
    if (sh < 1) sh = 1;
    if (win_w < 1) win_w = 1;
    if (win_h < 1) win_h = 1;

    if (aspect == PLATREVAMP_ASPECT_STRETCH) {
        r.x = 0; r.y = 0; r.w = win_w; r.h = win_h;
        return r;
    }

    if ((long)win_w * sh <= (long)win_h * sw) {     /* width-limited  */
        w = win_w;
        h = (int)(((long)win_w * sh) / sw);
    } else {                                        /* height-limited */
        h = win_h;
        w = (int)(((long)win_h * sw) / sh);
    }
    if (w < 1) w = 1;
    if (h < 1) h = 1;

    if (integer && win_w >= sw && win_h >= sh) {
        int s = (int)(win_w / sw);
        int t = (int)(win_h / sh);

        if (t < s) s = t;
        w = (int)sw * s;
        h = (int)sh * s;
    }

    r.w = w;
    r.h = h;
    r.x = (win_w - w) / 2;
    r.y = (win_h - h) / 2;
    return r;
}

void platrevamp_view_composed_wh(int layout, int src_w, int src_h, int sec,
                              int *cw, int *ch)
{
    int hds;

    (void)src_w;
    if (src_h < PLATREVAMP_VIEW_H) src_h = PLATREVAMP_VIEW_H;
    hds = src_h / PLATREVAMP_VIEW_H;
    if (hds < 1) hds = 1;
    /* Extra published columns do not take layout space. The panel is 256
     * columns at native resolution, times the internal-resolution multiple
     * named by the published height. */
    src_w = PLATREVAMP_VIEW_W * hds;
    src_h = PLATREVAMP_VIEW_H * hds;
    if (layout == PLATREVAMP_LAYOUT_WIDE)       { *cw = src_w * 2; *ch = src_h; }
    else if (layout == PLATREVAMP_LAYOUT_SMART) { *cw = src_w + src_w * sec / 100;
                                               *ch = src_h; }
    else                                     { *cw = src_w; *ch = src_h * 2; }
}

void platrevamp_view_panel_src(int src_w, int src_h, int rs,
                            struct platrevamp_rect *src)
{
    int hds, panel_w, margin;

    if (src == NULL) return;
    if (src_h < PLATREVAMP_VIEW_H) src_h = PLATREVAMP_VIEW_H;
    if (src_w < PLATREVAMP_VIEW_W) src_w = PLATREVAMP_VIEW_W;
    if (rs < 1) rs = 1;
    hds = src_h / PLATREVAMP_VIEW_H;
    if (hds < 1) hds = 1;
    panel_w = PLATREVAMP_VIEW_W * hds;
    if (src_w < panel_w) src_w = panel_w;
    margin = (src_w - panel_w) / 2;
    src->x = margin * rs;
    src->y = 0;
    src->w = panel_w * rs;
    src->h = src_h * rs;
}

struct platrevamp_rect platrevamp_view_screen_rects(const struct platrevamp_view_geom *g,
                                              int src_w, int src_h, int sec,
                                              int win_w, int win_h,
                                              struct platrevamp_rect dst[2])
{
    struct platrevamp_rect r;
    int cw, ch;

    platrevamp_view_composed_wh(g->layout, src_w, src_h, sec, &cw, &ch);
    r = platrevamp_view_fit(cw, ch, win_w, win_h, g->integer, g->aspect);

    if (g->layout == PLATREVAMP_LAYOUT_SMART) {
        /* The main screen takes the height; the touch screen keeps the same
         * proportions at `sec` per cent of it and sits centred beside it, so
         * neither is ever stretched. */
        int w0 = (int)(((long)r.w * 100) / (100 + sec));
        int w1 = r.w - w0;
        /* The height comes from the width the touch screen actually got, not
         * from `sec` again: the two roundings disagree by a pixel, and the
         * visible cost of that is a touch screen slightly out of proportion
         * where the cost of taking the remainder is nothing. */
        int h1 = w0 > 0 ? (int)(((long)w1 * r.h) / w0) : 0;

        dst[0].x = r.x;      dst[0].y = r.y;                 dst[0].w = w0; dst[0].h = r.h;
        dst[1].x = r.x + w0; dst[1].y = r.y + (r.h - h1) / 2; dst[1].w = w1; dst[1].h = h1;
    } else if (g->layout == PLATREVAMP_LAYOUT_WIDE) {
        int w0 = r.w / 2;

        dst[0].x = r.x;      dst[0].y = r.y; dst[0].w = w0;       dst[0].h = r.h;
        dst[1].x = r.x + w0; dst[1].y = r.y; dst[1].w = r.w - w0; dst[1].h = r.h;
    } else {
        int h0 = r.h / 2;

        dst[0].x = r.x; dst[0].y = r.y;      dst[0].w = r.w; dst[0].h = h0;
        dst[1].x = r.x; dst[1].y = r.y + h0; dst[1].w = r.w; dst[1].h = r.h - h0;
    }
    return r;
}

int platrevamp_view_window_to_touch(const struct platrevamp_view_geom *g,
                                 int src_w, int src_h, int sec,
                                 int win_w, int win_h,
                                 int mx, int my, int *tx, int *ty)
{
    struct platrevamp_rect dst[2];
    int x, y, hds;

    if (src_h < PLATREVAMP_VIEW_H) src_h = PLATREVAMP_VIEW_H;
    /* Extra published columns are not on screen: the dest is the panel. */
    hds = src_h / PLATREVAMP_VIEW_H;
    if (hds < 1) hds = 1;
    (void)src_w;
    platrevamp_view_screen_rects(g, PLATREVAMP_VIEW_W * hds, src_h, sec,
                             win_w, win_h, dst);
    if (dst[1].w < 1 || dst[1].h < 1) return -1;
    if (mx < dst[1].x || mx >= dst[1].x + dst[1].w ||
        my < dst[1].y || my >= dst[1].y + dst[1].h)
        return -1;
    x = (int)(((long)(mx - dst[1].x) * PLATREVAMP_VIEW_W) / dst[1].w);
    y = (int)(((long)(my - dst[1].y) * PLATREVAMP_VIEW_H) / dst[1].h);
    if (x < 0) x = 0;
    if (x >= PLATREVAMP_VIEW_W) x = PLATREVAMP_VIEW_W - 1;
    if (y < 0) y = 0;
    if (y >= PLATREVAMP_VIEW_H) y = PLATREVAMP_VIEW_H - 1;
    *tx = x;
    *ty = y;
    return 0;
}

void platrevamp_view_replicate(const uint32_t *s, int w, int h, uint32_t *d, int f)
{
    int x, y, i, j;

    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            uint32_t p = s[(size_t)y * w + x];

            for (j = 0; j < f; j++) {
                uint32_t *row = d + ((size_t)y * f + j) * ((size_t)w * f);

                for (i = 0; i < f; i++) row[(size_t)x * f + i] = p;
            }
        }
    }
}

/* EPX / Scale2x: a corner leans toward a neighbour only where the two adjacent
 * neighbours agree and the two opposite ones do not. */
void platrevamp_view_scale2x(const uint32_t *s, int w, int h, uint32_t *d)
{
    int x, y;

    for (y = 0; y < h; y++) {
        const uint32_t *row = s + (size_t)y * w;
        const uint32_t *up  = y > 0     ? row - w : row;
        const uint32_t *dn  = y + 1 < h ? row + w : row;
        uint32_t *o0 = d + (size_t)(2 * y) * (2 * w);
        uint32_t *o1 = o0 + (size_t)(2 * w);

        for (x = 0; x < w; x++) {
            uint32_t P = row[x];
            uint32_t A = up[x];                      /* above */
            uint32_t B = x + 1 < w ? row[x + 1] : P; /* right */
            uint32_t C = x > 0     ? row[x - 1] : P; /* left  */
            uint32_t D = dn[x];                      /* below */

            o0[2 * x]     = (C == A && C != D && A != B) ? A : P;
            o0[2 * x + 1] = (A == B && A != C && B != D) ? B : P;
            o1[2 * x]     = (D == C && D != B && C != A) ? C : P;
            o1[2 * x + 1] = (B == D && B != A && D != C) ? D : P;
        }
    }
}

/* AdvMAME3x, the 3x member of the same family. */
void platrevamp_view_scale3x(const uint32_t *s, int w, int h, uint32_t *d)
{
    int x, y;

    for (y = 0; y < h; y++) {
        const uint32_t *row = s + (size_t)y * w;
        const uint32_t *up  = y > 0     ? row - w : row;
        const uint32_t *dn  = y + 1 < h ? row + w : row;
        uint32_t *o0 = d + (size_t)(3 * y) * (3 * w);
        uint32_t *o1 = o0 + (size_t)(3 * w);
        uint32_t *o2 = o1 + (size_t)(3 * w);

        for (x = 0; x < w; x++) {
            int xl = x > 0 ? x - 1 : x, xr = x + 1 < w ? x + 1 : x;
            uint32_t A = up[xl],  B = up[x],  C = up[xr];
            uint32_t D = row[xl], E = row[x], F = row[xr];
            uint32_t G = dn[xl],  H = dn[x],  I = dn[xr];

            o0[3 * x]     = (D == B && B != F && D != H) ? D : E;
            o0[3 * x + 1] = ((D == B && B != F && D != H && E != C) ||
                             (B == F && B != D && F != H && E != A)) ? B : E;
            o0[3 * x + 2] = (B == F && B != D && F != H) ? F : E;
            o1[3 * x]     = ((D == B && B != F && D != H && E != G) ||
                             (D == H && D != B && H != F && E != A)) ? D : E;
            o1[3 * x + 1] = E;
            o1[3 * x + 2] = ((B == F && B != D && F != H && E != I) ||
                             (H == F && D != H && B != F && E != C)) ? F : E;
            o2[3 * x]     = (D == H && D != B && H != F) ? D : E;
            o2[3 * x + 1] = ((D == H && D != B && H != F && E != I) ||
                             (H == F && D != H && B != F && E != G)) ? H : E;
            o2[3 * x + 2] = (H == F && D != H && B != F) ? F : E;
        }
    }
}

void platrevamp_view_upscale(const uint32_t *src, int w, int h,
                          uint32_t *dst, uint32_t *mid, int rs, int filter)
{
    if (rs <= 1) {
        memcpy(dst, src, (size_t)w * h * sizeof *src);
        return;
    }
    if (filter == PLATREVAMP_FILTER_SCALE2X) {
        if (rs == 2) { platrevamp_view_scale2x(src, w, h, dst); return; }
        if (rs == 3) { platrevamp_view_scale3x(src, w, h, dst); return; }
        if (rs == 4 && mid != NULL) {
            platrevamp_view_scale2x(src, w, h, mid);
            platrevamp_view_scale2x(mid, 2 * w, 2 * h, dst);
            return;
        }
    }
    platrevamp_view_replicate(src, w, h, dst, rs);
}
