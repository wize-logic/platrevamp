/* view_ui_draw.c — see view_ui_draw.h. The font cache and the primitives
 * are the host panel's, moved out when the panel stopped being the only
 * host UI. */

#include "view_ui_draw.h"

#include <ft2build.h>
#include FT_FREETYPE_H

#include <stdio.h>
#include <string.h>

#include "platform.h"

void view_ui_gpu_init(struct view_ui_gpu *g)
{
    memset(g, 0, sizeof *g);
}

static void glyph_free(struct view_ui_gpu *g)
{
    int i;

    for (i = 0; i < 96; i++) {
        if (g->glyph[i] != NULL)
            SDL_DestroyTexture(g->glyph[i]);
        g->glyph[i] = NULL;
    }
}

void view_ui_gpu_free(struct view_ui_gpu *g)
{
    if (g == NULL)
        return;
    glyph_free(g);
    if (g->ft_face != NULL)
        FT_Done_Face((FT_Face)g->ft_face);
    if (g->ft_lib != NULL)
        FT_Done_FreeType((FT_Library)g->ft_lib);
    memset(g, 0, sizeof *g);
}

int view_ui_font_ready(struct view_ui_gpu *g, SDL_Renderer *ren, int px)
{
    FT_Library lib;
    FT_Face face;
    int i;

    if (px < 8)
        px = 8;
    if (g->ready && g->px == px)
        return 1;
    glyph_free(g);
    if (g->ft_lib == NULL) {
        char path[512];

        if (mmo_plat_ui_font(0, path, sizeof path) != 0)
            return 0;
        if (FT_Init_FreeType(&lib) != 0)
            return 0;
        g->ft_lib = lib;
        if (FT_New_Face(lib, path, 0, &face) != 0)
            return 0;
        g->ft_face = face;
    }
    face = (FT_Face)g->ft_face;
    if (FT_Set_Pixel_Sizes(face, 0, (unsigned)px) != 0)
        return 0;
    g->ascent = (int)(face->size->metrics.ascender >> 6);
    for (i = 0; i < 96; i++) {
        FT_GlyphSlot slot;
        SDL_Surface *surf;
        unsigned char *src, *dst;
        int x, y, pitch;

        if (FT_Load_Char(face, (unsigned)(i + 32), FT_LOAD_RENDER) != 0)
            continue;
        slot = face->glyph;
        g->gleft[i] = (short)slot->bitmap_left;
        g->gtop[i] = (short)slot->bitmap_top;
        g->gadv[i] = (short)(slot->advance.x >> 6);
        g->gw[i] = (short)slot->bitmap.width;
        g->gh[i] = (short)slot->bitmap.rows;
        if (g->gw[i] < 1 || g->gh[i] < 1)
            continue;
        surf = SDL_CreateRGBSurfaceWithFormat(0, g->gw[i], g->gh[i], 32,
                                              SDL_PIXELFORMAT_ARGB8888);
        if (surf == NULL)
            continue;
        SDL_LockSurface(surf);
        src = slot->bitmap.buffer;
        dst = (unsigned char *)surf->pixels;
        pitch = surf->pitch;
        for (y = 0; y < g->gh[i]; y++) {
            for (x = 0; x < g->gw[i]; x++) {
                unsigned char a = src[y * (int)slot->bitmap.pitch + x];
                unsigned char *p = dst + y * pitch + x * 4;

                p[0] = 255;
                p[1] = 255;
                p[2] = 255;
                p[3] = a;
            }
        }
        SDL_UnlockSurface(surf);
        g->glyph[i] = SDL_CreateTextureFromSurface(ren, surf);
        SDL_FreeSurface(surf);
        if (g->glyph[i] != NULL)
            SDL_SetTextureBlendMode(g->glyph[i], SDL_BLENDMODE_BLEND);
    }
    g->px = px;
    g->ready = 1;
    return 1;
}

static unsigned fade_a = 255;

void view_ui_alpha(unsigned a)
{
    fade_a = a > 255u ? 255u : a;
}

static unsigned fade(unsigned a)
{
    return a * fade_a / 255u;
}

SDL_Color view_ui_rgb(unsigned r, unsigned g, unsigned b)
{
    SDL_Color c;

    c.r = (Uint8)r;
    c.g = (Uint8)g;
    c.b = (Uint8)b;
    c.a = 255;
    return c;
}

SDL_Color view_ui_col(uint32_t rgb)
{
    return view_ui_rgb((rgb >> 16) & 255u, (rgb >> 8) & 255u, rgb & 255u);
}

void view_ui_fill(SDL_Renderer *ren, int x, int y, int w, int h,
                  unsigned r, unsigned g, unsigned b, unsigned a)
{
    SDL_Rect rc;

    if (w < 1 || h < 1)
        return;
    rc.x = x;
    rc.y = y;
    rc.w = w;
    rc.h = h;
    SDL_SetRenderDrawColor(ren, (Uint8)r, (Uint8)g, (Uint8)b, (Uint8)fade(a));
    SDL_RenderFillRect(ren, &rc);
}

void view_ui_border(SDL_Renderer *ren, int x, int y, int w, int h,
                    unsigned r, unsigned g, unsigned b)
{
    SDL_Rect rc;

    rc.x = x;
    rc.y = y;
    rc.w = w;
    rc.h = h;
    SDL_SetRenderDrawColor(ren, (Uint8)r, (Uint8)g, (Uint8)b, (Uint8)fade(255));
    SDL_RenderDrawRect(ren, &rc);
}

int view_ui_text_width(const struct view_ui_gpu *g, const char *s)
{
    int w = 0;

    if (s == NULL)
        return 0;
    for (; *s != '\0'; s++) {
        unsigned char c = (unsigned char)*s;

        if (c < 32 || c > 127)
            c = '?';
        w += g->gadv[c - 32];
    }
    return w;
}

void view_ui_text(SDL_Renderer *ren, struct view_ui_gpu *g,
                  int x, int y, const char *s, SDL_Color col)
{
    if (s == NULL || !g->ready)
        return;
    for (; *s != '\0'; s++) {
        unsigned char c = (unsigned char)*s;
        int i;
        SDL_Rect dst;

        if (c < 32 || c > 127)
            c = '?';
        i = (int)c - 32;
        if (g->glyph[i] != NULL) {
            dst.x = x + g->gleft[i];
            dst.y = y + g->ascent - g->gtop[i];
            dst.w = g->gw[i];
            dst.h = g->gh[i];
            SDL_SetTextureColorMod(g->glyph[i], col.r, col.g, col.b);
            SDL_SetTextureAlphaMod(g->glyph[i],
                                   (Uint8)fade(col.a ? col.a : 255));
            SDL_RenderCopy(ren, g->glyph[i], NULL, &dst);
        }
        x += g->gadv[i];
    }
}

int view_ui_measure_gpu(void *ctx, const char *s, int len)
{
    const struct view_ui_gpu *g = ctx;
    int i, w = 0;

    if (g == NULL || s == NULL)
        return 0;
    for (i = 0; i < len && s[i] != '\0'; i++) {
        unsigned char c = (unsigned char)s[i];

        if (c < 32 || c > 127)
            c = '?';
        w += g->gadv[c - 32];
    }
    return w;
}

/* ------------------------------------------------------------------ */
/* The layer                                                           */
/* ------------------------------------------------------------------ */

void view_ui_layer_init(struct view_ui_layer *ui)
{
    memset(ui, 0, sizeof *ui);
}

int view_ui_layer_add(struct view_ui_layer *ui,
                      const struct view_ui_element *el)
{
    if (ui == NULL || el == NULL)
        return 0;
    if (ui->n >= VIEW_UI_ELEMENTS) {
        fprintf(stderr, "platrevamp-view: ui layer full; '%s' not added\n",
                el->name != NULL ? el->name : "?");
        return 0;
    }
    ui->el[ui->n++] = *el;
    return 1;
}

void view_ui_layer_draw(struct view_ui_layer *ui, SDL_Renderer *ren,
                        struct view_ui_gpu *g, const struct view_ui_frame *f)
{
    int i;

    if (ui == NULL || ren == NULL || f == NULL)
        return;
    for (i = 0; i < ui->n; i++) {
        if (ui->el[i].draw != NULL)
            ui->el[i].draw(ui->el[i].state, ren, g, f);
    }
    view_ui_alpha(255);
}

static const char *const canvas_name[VIEW_UI_CANVAS_MODES] = {
    "both screens", "the top screen", "the bottom screen"
};

int view_ui_layer_event(struct view_ui_layer *ui, const SDL_Event *ev,
                        const struct view_ui_frame *f)
{
    int i;

    if (ui == NULL || ev == NULL || f == NULL)
        return 0;
    /* F10 walks the layer across the screens: both, the top one, the
     * bottom one, and back. The layer's own chord, ahead of the elements,
     * so it works whichever element the pointer happens to be on. */
    if (ev->type == SDL_KEYDOWN && !ev->key.repeat &&
        ev->key.keysym.sym == SDLK_F10) {
        ui->canvas_mode = (ui->canvas_mode + 1) % VIEW_UI_CANVAS_MODES;
        fprintf(stderr, "platrevamp-view: ui layer on %s\n",
                canvas_name[ui->canvas_mode]);
        return 1;
    }
    for (i = ui->n - 1; i >= 0; i--) {
        if (ui->el[i].event != NULL && ui->el[i].event(ui->el[i].state, ev, f))
            return 1;
    }
    return 0;
}

int view_ui_layer_owns_pointer(struct view_ui_layer *ui,
                               const struct view_ui_frame *f, int mx, int my)
{
    int i;

    if (ui == NULL || f == NULL)
        return 0;
    for (i = ui->n - 1; i >= 0; i--) {
        if (ui->el[i].owns_pointer != NULL &&
            ui->el[i].owns_pointer(ui->el[i].state, f, mx, my))
            return 1;
    }
    return 0;
}
