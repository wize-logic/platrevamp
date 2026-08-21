/*
 * view_hud_draw.h — present the host panel through SDL.
 *
 * Layout and the page stay SDL-free (view_hud.c). This draws the panel in
 * window pixels with the launcher's type and palette, and it is where Tab /
 * F9 / the pointer become commands on the page.
 */

#ifndef PLATREVAMP_VIEW_HUD_DRAW_H
#define PLATREVAMP_VIEW_HUD_DRAW_H

#include <SDL.h>

#include "view_geom.h"
#include "view_hud.h"

#ifdef __cplusplus
extern "C" {
#endif

struct view_hud_gpu {
    void        *ft_lib;
    void        *ft_face;
    SDL_Texture *glyph[96];
    short        gw[96], gh[96], gleft[96], gtop[96], gadv[96];
    int          px;
    int          ascent;
    int          ready;
    int          alpha;
    int          fade_on;
};

void view_hud_gpu_init(struct view_hud_gpu *g);
void view_hud_gpu_free(struct view_hud_gpu *g);

/* Paint the panel into the renderer. Returns 1 if the guest picture should
 * be skipped (the host UI owns the rect). */
int view_hud_present(SDL_Renderer *ren, struct view_hud *h,
                     struct view_hud_gpu *g,
                     const struct platrevamp_rect *panel);

/* Nonzero if the event was for the panel (so the window should not also
 * treat Tab as fast-forward or the click as a pen). */
int view_hud_event(struct view_hud *h, const SDL_Event *ev,
                   const struct platrevamp_rect *panel);

/* The panel owns the pointer: no pen for the guest. */
int view_hud_owns_pointer(const struct view_hud *h,
                          const struct platrevamp_rect *panel, int mx, int my);

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_VIEW_HUD_DRAW_H */
