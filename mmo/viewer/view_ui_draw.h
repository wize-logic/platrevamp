/*
 * view_ui_draw.h — the SDL half of the UI layer: the type, the primitives
 * and the element registry.
 *
 * The font cache and the fill/border/text calls started life inside the host
 * panel (view_hud_draw.c); they moved here when the panel stopped being the
 * only host UI, so every element draws with the same face and the same fade.
 * Layout stays SDL-free in view_ui.c; this file only puts pixels behind it.
 * mmo/UI.md is the guide to adding an element.
 */

#ifndef PLATREVAMP_VIEW_UI_DRAW_H
#define PLATREVAMP_VIEW_UI_DRAW_H

#include <SDL.h>

#include "view_ui.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The window's one glyph cache: DejaVu through FreeType at one pixel size,
 * ASCII 32..127, each glyph an SDL texture tinted at draw time. */
struct view_ui_gpu {
    void        *ft_lib;
    void        *ft_face;
    SDL_Texture *glyph[96];
    short        gw[96], gh[96], gleft[96], gtop[96], gadv[96];
    int          px;
    int          ascent;
    int          ready;
};

void view_ui_gpu_init(struct view_ui_gpu *g);
void view_ui_gpu_free(struct view_ui_gpu *g);

/* Load (or re-load, when px moved) the cache. Nonzero when it can draw. */
int view_ui_font_ready(struct view_ui_gpu *g, SDL_Renderer *ren, int px);

/* The layer-wide alpha multiplier: every primitive below scales its alpha by
 * this. Set it around an element's paint, put it back to 255 after. */
void view_ui_alpha(unsigned a);

SDL_Color view_ui_rgb(unsigned r, unsigned g, unsigned b);

/* An SDL_Color from a palette word (VIEW_UI_COL_*, view_ui_chat_colour). */
SDL_Color view_ui_col(uint32_t rgb);

void view_ui_fill(SDL_Renderer *ren, int x, int y, int w, int h,
                  unsigned r, unsigned g, unsigned b, unsigned a);
void view_ui_border(SDL_Renderer *ren, int x, int y, int w, int h,
                    unsigned r, unsigned g, unsigned b);
int view_ui_text_width(const struct view_ui_gpu *g, const char *s);
void view_ui_text(SDL_Renderer *ren, struct view_ui_gpu *g,
                  int x, int y, const char *s, SDL_Color col);

/* view_ui_wrap's measure over this cache: pass the gpu as ctx. */
int view_ui_measure_gpu(void *ctx, const char *s, int len);

/* ------------------------------------------------------------------ */
/* The layer                                                           */
/* ------------------------------------------------------------------ */

/* One element: state plus the three verbs. Draw runs back to front in the
 * order elements were added; events and the pointer walk front to back, and
 * the first element to answer keeps the event — a click an element claims is
 * never also a pen tap. */
struct view_ui_element {
    const char *name;
    void *state;
    void (*draw)(void *state, SDL_Renderer *ren, struct view_ui_gpu *g,
                 const struct view_ui_frame *f);
    /* Nonzero: consumed. */
    int (*event)(void *state, const SDL_Event *ev,
                 const struct view_ui_frame *f);
    /* Nonzero: the pointer is on this element; no pen under it. */
    int (*owns_pointer)(void *state, const struct view_ui_frame *f,
                        int mx, int my);
};

#define VIEW_UI_ELEMENTS 8

struct view_ui_layer {
    struct view_ui_element el[VIEW_UI_ELEMENTS];
    int n;
    int canvas_mode; /* VIEW_UI_CANVAS_*; F10 cycles it at runtime */
};

void view_ui_layer_init(struct view_ui_layer *ui);

/* Returns 0 when the layer is full (and drops the element, loudly). */
int view_ui_layer_add(struct view_ui_layer *ui,
                      const struct view_ui_element *el);

void view_ui_layer_draw(struct view_ui_layer *ui, SDL_Renderer *ren,
                        struct view_ui_gpu *g, const struct view_ui_frame *f);
int view_ui_layer_event(struct view_ui_layer *ui, const SDL_Event *ev,
                        const struct view_ui_frame *f);
int view_ui_layer_owns_pointer(struct view_ui_layer *ui,
                               const struct view_ui_frame *f, int mx, int my);

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_VIEW_UI_DRAW_H */
