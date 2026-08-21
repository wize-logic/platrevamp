/* view_hud_draw.c — present the host panel through SDL, in window pixels.
 *
 * The launcher is raylib + raygui (DejaVu 16px, the logingui palette). This
 * window is SDL, so the same widgets are drawn here rather than stretching
 * the DS Poketch. The panel is a translucent overlay that ramps up when the
 * pointer is in it or a line is being typed.
 */

#include "view_hud_draw.h"

#include <ft2build.h>
#include FT_FREETYPE_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "platform.h"
#include "status_channel.h"

static const char *const app_name[PLATREVAMP_HUD_APP_N] = {
    "CHAT", "FRIENDS", "GUILD", "MAP", "PARTY", "NET"
};

void view_hud_gpu_init(struct view_hud_gpu *g)
{
    memset(g, 0, sizeof *g);
}

static void glyph_free(struct view_hud_gpu *g)
{
    int i;

    for (i = 0; i < 96; i++) {
        if (g->glyph[i] != NULL)
            SDL_DestroyTexture(g->glyph[i]);
        g->glyph[i] = NULL;
    }
}

void view_hud_gpu_free(struct view_hud_gpu *g)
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

static int font_ready(struct view_hud_gpu *g, SDL_Renderer *ren, int px)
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

static SDL_Color rgb(unsigned r, unsigned g, unsigned b)
{
    SDL_Color c;

    c.r = (Uint8)r;
    c.g = (Uint8)g;
    c.b = (Uint8)b;
    c.a = 255;
    return c;
}

static unsigned fade(unsigned a)
{
    return (unsigned)a * fade_a / 255u;
}

static void fill(SDL_Renderer *ren, int x, int y, int w, int h,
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

static void border(SDL_Renderer *ren, int x, int y, int w, int h,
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

static int text_width(const struct view_hud_gpu *g, const char *s)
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

static void draw_text(SDL_Renderer *ren, struct view_hud_gpu *g,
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
            SDL_SetTextureAlphaMod(g->glyph[i], (Uint8)fade(col.a ? col.a : 255));
            SDL_RenderCopy(ren, g->glyph[i], NULL, &dst);
        }
        x += g->gadv[i];
    }
}

static SDL_Color chat_col(uint32_t type)
{
    switch (type) {
    case PLATREVAMP_HUD_CHAT_SHOUT:   return rgb(255, 128, 64);
    case PLATREVAMP_HUD_CHAT_WHISPER: return rgb(240, 128, 240);
    case PLATREVAMP_HUD_CHAT_TRADE:   return rgb(64, 224, 240);
    case PLATREVAMP_HUD_CHAT_GLOBAL:  return rgb(240, 224, 64);
    case PLATREVAMP_HUD_CHAT_CHANNEL: return rgb(64, 224, 128);
    case PLATREVAMP_HUD_CHAT_TEAM:    return rgb(64, 128, 240);
    case PLATREVAMP_HUD_CHAT_LINK:    return rgb(64, 192, 192);
    case PLATREVAMP_HUD_CHAT_SYSTEM:  return rgb(160, 160, 168);
    case PLATREVAMP_HUD_CHAT_NOTICE:  return rgb(255, 208, 64);
    case PLATREVAMP_HUD_CHAT_BATTLE:  return rgb(255, 96, 96);
    default:                       return rgb(242, 242, 242);
    }
}

static int hud_live(const struct view_hud *h)
{
    return h != NULL && h->any &&
           h->snap.lower == PLATREVAMP_HUD_LOWER_POKETCH && !h->folded;
}

static void draw_chat(SDL_Renderer *ren, struct view_hud_gpu *g,
                      const struct view_hud_layout *L,
                      const struct platrevamp_hud_snap *s, int scroll)
{
    int line_h = L->text_px + 6;
    int row = L->body_y;
    int start, i, n;
    char line[128];
    SDL_Color fg;

    n = (int)s->chat_n;
    start = n - (L->body_h / line_h) - scroll;
    if (start < 0)
        start = 0;
    for (i = start; i < n && row + line_h <= L->body_y + L->body_h; i++) {
        view_hud_format_chat(&s->chat[i], line, sizeof line);
        fg = chat_col(s->chat[i].type);
        draw_text(ren, g, L->pad, row, line, fg);
        row += line_h;
    }
}

static void draw_people(SDL_Renderer *ren, struct view_hud_gpu *g,
                        const struct view_hud_layout *L,
                        const struct platrevamp_hud_person *list, unsigned n)
{
    int line_h = L->text_px + 6;
    int row = L->body_y;
    unsigned i, pass;

    for (pass = 0; pass < 2; pass++) {
        for (i = 0; i < n; i++) {
            int on = list[i].online != 0;

            if ((pass == 0 && !on) || (pass == 1 && on))
                continue;
            if (row + line_h > L->body_y + L->body_h)
                return;
            fill(ren, L->pad, row + line_h / 3, 8, 8,
                 on ? 64 : 80, on ? 255 : 80, on ? 96 : 88, 255);
            draw_text(ren, g, L->pad + 14, row,
                      list[i].name[0] ? list[i].name : "?",
                      on ? rgb(242, 242, 242) : rgb(160, 160, 168));
            row += line_h;
        }
    }
}

static void draw_guild(SDL_Renderer *ren, struct view_hud_gpu *g,
                       const struct view_hud_layout *L,
                       const struct platrevamp_hud_snap *s)
{
    const struct platrevamp_hud_guild *gu = &s->guild;
    int line_h = L->text_px + 6;
    int row = L->body_y;
    char title[48];
    struct view_hud_layout body;

    if (gu->name[0] == '\0') {
        draw_text(ren, g, L->pad, row, "not in a guild", rgb(160, 160, 168));
        return;
    }
    snprintf(title, sizeof title, "%s  %s", gu->name, gu->tag);
    draw_text(ren, g, L->pad, row, title, rgb(64, 208, 255));
    row += line_h;
    if (gu->motd[0]) {
        draw_text(ren, g, L->pad, row, gu->motd, rgb(242, 242, 242));
        row += line_h;
    }
    body = *L;
    body.body_y = row;
    body.body_h = L->body_y + L->body_h - row;
    draw_people(ren, g, &body, gu->member, gu->member_n);
}

static void draw_map(SDL_Renderer *ren, struct view_hud_gpu *g,
                     const struct view_hud_layout *L,
                     const struct platrevamp_hud_snap *s)
{
    const struct platrevamp_hud_map *m = &s->map;
    int line_h = L->text_px + 6;
    int row = L->body_y;
    char tile[48];
    unsigned i;

    draw_text(ren, g, L->pad, row,
              m->region[0] ? m->region : "Sinnoh", rgb(64, 208, 255));
    row += line_h;
    draw_text(ren, g, L->pad, row, m->name[0] ? m->name : "?", rgb(242, 242, 242));
    row += line_h;
    snprintf(tile, sizeof tile, "tile %u, %u", m->x, m->y);
    draw_text(ren, g, L->pad, row, tile, rgb(160, 160, 168));
    row += line_h;
    for (i = 0; i < m->peer_n && i < PLATREVAMP_HUD_PEER_N; i++) {
        if (row + line_h > L->body_y + L->body_h)
            break;
        draw_text(ren, g, L->pad, row,
                  m->peer[i][0] ? m->peer[i] : "?", rgb(242, 242, 242));
        row += line_h;
    }
}

static void draw_party(SDL_Renderer *ren, struct view_hud_gpu *g,
                       const struct view_hud_layout *L,
                       const struct platrevamp_hud_snap *s)
{
    int card = L->body_h / 6;
    int row = L->body_y;
    unsigned i;
    char line[64];

    if (card < L->text_px + 10)
        card = L->text_px + 10;
    for (i = 0; i < s->party_n && i < PLATREVAMP_HUD_PARTY_N; i++) {
        const struct platrevamp_hud_party *p = &s->party[i];
        int bw = L->tab_w * (int)PLATREVAMP_HUD_APP_N;
        int filled;
        unsigned frac;
        unsigned br, bg, bb;

        if (p->egg)
            snprintf(line, sizeof line, "%s  EGG", p->name[0] ? p->name : "Egg");
        else
            snprintf(line, sizeof line, "%s  Lv%u  HP %u",
                     p->name[0] ? p->name : "Pokemon", p->level, p->hp);
        draw_text(ren, g, L->pad, row, line, rgb(242, 242, 242));
        if (p->max_hp > 0 && !p->egg) {
            filled = (int)(((long)bw * p->hp) / p->max_hp);
            frac = (p->hp * 100u) / p->max_hp;
            if (frac > 50) {
                br = 64; bg = 255; bb = 96;
            } else if (frac > 20) {
                br = 255; bg = 208; bb = 64;
            } else {
                br = 255; bg = 80; bb = 80;
            }
            fill(ren, L->pad, row + card - 8, bw, 6, 32, 40, 48, 255);
            if (filled > 0)
                fill(ren, L->pad, row + card - 8, filled, 6, br, bg, bb, 255);
        }
        row += card;
    }
}

static void draw_net(SDL_Renderer *ren, struct view_hud_gpu *g,
                     const struct view_hud_layout *L,
                     const struct platrevamp_hud_snap *s)
{
    const struct platrevamp_hud_net *n = &s->net;
    int line_h = L->text_px + 6;
    int row = L->body_y;
    uint32_t col = platrevamp_status_colour(n->state);
    const char *cap = platrevamp_status_caption(n->state, PLATREVAMP_STATUS_F_SESSION);
    char lat[32];
    SDL_Color fg;

    fg.r = (Uint8)((col >> 16) & 255);
    fg.g = (Uint8)((col >> 8) & 255);
    fg.b = (Uint8)(col & 255);
    fg.a = 255;
    fill(ren, L->pad, row + 2, 10, line_h - 6, fg.r, fg.g, fg.b, 255);
    draw_text(ren, g, L->pad + 16, row, cap, fg);
    row += line_h;
    if (n->latency_ms >= 0)
        snprintf(lat, sizeof lat, "%d ms", n->latency_ms);
    else
        snprintf(lat, sizeof lat, "latency none");
    draw_text(ren, g, L->pad, row, lat, rgb(160, 160, 168));
    row += line_h;
    if (n->reason[0]) {
        draw_text(ren, g, L->pad, row, n->reason, rgb(255, 208, 64));
        row += line_h;
    }
    if (n->battle[0])
        draw_text(ren, g, L->pad, row, n->battle, rgb(255, 80, 80));
}

int view_hud_present(SDL_Renderer *ren, struct view_hud *h,
                     struct view_hud_gpu *g,
                     const struct platrevamp_rect *panel)
{
    struct view_hud_layout L;
    const struct platrevamp_hud_snap *s;
    SDL_Rect clip, prev;
    int i, w, ht;
    SDL_BlendMode old;

    if (ren == NULL || h == NULL || g == NULL || panel == NULL)
        return 0;
    if (!hud_live(h))
        return 0;
    w = panel->w;
    ht = panel->h;
    if (w < 8 || ht < 8)
        return 0;
    view_hud_layout(w, ht, &L);
    font_ready(g, ren, L.text_px);

    {
        int mx = 0, my = 0, want, step;

        SDL_GetMouseState(&mx, &my);
        want = 88;
        if (view_hud_owns_pointer(h, panel, mx, my) ||
            h->snap.composing || h->compose)
            want = 208;
        if (!g->fade_on) {
            g->alpha = want;
            g->fade_on = 1;
        } else {
            step = 12;
            if (g->alpha < want) {
                g->alpha += step;
                if (g->alpha > want)
                    g->alpha = want;
            } else if (g->alpha > want) {
                g->alpha -= step;
                if (g->alpha < want)
                    g->alpha = want;
            }
        }
        fade_a = (unsigned)g->alpha;
    }

    SDL_GetRenderDrawBlendMode(ren, &old);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_RenderGetClipRect(ren, &prev);
    clip.x = panel->x;
    clip.y = panel->y;
    clip.w = w;
    clip.h = ht;
    SDL_RenderSetClipRect(ren, &clip);

    fill(ren, panel->x, panel->y, w, ht, 18, 22, 28, 255);
    border(ren, panel->x, panel->y, w, ht, 74, 85, 96);

    s = &h->snap;
    for (i = 0; i < (int)PLATREVAMP_HUD_APP_N; i++) {
        int tx = panel->x + L.pad + i * L.tab_w;
        int ty = panel->y + L.pad;
        int active = (unsigned)i == s->app;
        SDL_Color col = active ? rgb(129, 221, 241) : rgb(242, 242, 242);
        int tw, txo;

        fill(ren, tx, ty, L.tab_w - 1, L.tab_h,
             active ? 58 : 42, active ? 72 : 51, active ? 82 : 60, 255);
        border(ren, tx, ty, L.tab_w - 1, L.tab_h,
               active ? 129 : 90, active ? 221 : 102, active ? 241 : 112);
        tw = text_width(g, app_name[i]);
        txo = tx + (L.tab_w - 1 - tw) / 2;
        if (txo < tx + 4)
            txo = tx + 4;
        draw_text(ren, g, txo, ty + (L.tab_h - L.text_px) / 2, app_name[i], col);
    }

    {
        struct view_hud_layout loc = L;

        /* Content is drawn in panel-local coordinates translated. */
        loc.pad += panel->x;
        loc.body_y += panel->y;
        switch (s->app) {
        case PLATREVAMP_HUD_APP_CHAT:
            draw_chat(ren, g, &loc, s, h->scroll);
            break;
        case PLATREVAMP_HUD_APP_FRIENDS:
            draw_people(ren, g, &loc, s->friends, s->friends_n);
            break;
        case PLATREVAMP_HUD_APP_GUILD:
            draw_guild(ren, g, &loc, s);
            break;
        case PLATREVAMP_HUD_APP_MAP:
            draw_map(ren, g, &loc, s);
            break;
        case PLATREVAMP_HUD_APP_PARTY:
            draw_party(ren, g, &loc, s);
            break;
        default:
            draw_net(ren, g, &loc, s);
            break;
        }
    }

    if (s->composing || s->app == PLATREVAMP_HUD_APP_CHAT) {
        int fy = panel->y + ht - L.footer_h - L.pad;
        int fx = panel->x + L.pad;
        int fw = w - 2 * L.pad;
        char hint[96];
        SDL_Color col;

        if (s->composing) {
            if (s->compose[0] != '\0')
                snprintf(hint, sizeof hint, "%s_", s->compose);
            else
                snprintf(hint, sizeof hint, "_");
            col = rgb(242, 242, 242);
        } else {
            snprintf(hint, sizeof hint, "Enter to chat");
            col = rgb(160, 160, 168);
        }
        fill(ren, fx, fy, fw, L.footer_h, 22, 26, 32, 255);
        border(ren, fx, fy, fw, L.footer_h,
               s->composing ? 106 : 74, s->composing ? 136 : 85,
               s->composing ? 155 : 96);
        draw_text(ren, g, fx + 8, fy + (L.footer_h - L.text_px) / 2, hint, col);
    }

    if (prev.w > 0 && prev.h > 0)
        SDL_RenderSetClipRect(ren, &prev);
    else
        SDL_RenderSetClipRect(ren, NULL);
    SDL_SetRenderDrawBlendMode(ren, old);
    fade_a = 255;
    return 1;
}

int view_hud_owns_pointer(const struct view_hud *h,
                          const struct platrevamp_rect *panel, int mx, int my)
{
    if (!hud_live(h) || panel == NULL)
        return 0;
    return mx >= panel->x && my >= panel->y &&
           mx < panel->x + panel->w && my < panel->y + panel->h;
}

int view_hud_event(struct view_hud *h, const SDL_Event *ev,
                   const struct platrevamp_rect *panel)
{
    if (h == NULL || ev == NULL || !h->any ||
        h->snap.lower != PLATREVAMP_HUD_LOWER_POKETCH)
        return 0;

    if (ev->type == SDL_KEYDOWN && !ev->key.repeat) {
        if (ev->key.keysym.sym == SDLK_F9) {
            h->folded = !h->folded;
            view_hud_push(h, PLATREVAMP_HUD_CMD_PANEL, h->folded ? 0 : 1);
            return 1;
        }
        if (h->folded)
            return 0;
        if (ev->key.keysym.sym == SDLK_TAB) {
            uint32_t next = (h->snap.app + 1u) % PLATREVAMP_HUD_APP_N;

            h->snap.app = next;
            h->scroll = 0;
            view_hud_push(h, PLATREVAMP_HUD_CMD_APP, (int32_t)next);
            return 1;
        }
        if (ev->key.keysym.sym == SDLK_RETURN &&
            h->snap.app == PLATREVAMP_HUD_APP_CHAT && !h->compose) {
            view_hud_push(h, PLATREVAMP_HUD_CMD_COMPOSE, 1);
            return 1;
        }
        return 0;
    }

    if (h->folded || panel == NULL)
        return 0;

    if (ev->type == SDL_MOUSEWHEEL) {
        int mx = 0, my = 0;

        SDL_GetMouseState(&mx, &my);
        if (!view_hud_owns_pointer(h, panel, mx, my))
            return 0;
        h->scroll += ev->wheel.y > 0 ? 1 : -1;
        if (h->scroll < 0)
            h->scroll = 0;
        view_hud_push(h, PLATREVAMP_HUD_CMD_SCROLL, ev->wheel.y > 0 ? 1 : -1);
        return 1;
    }

    if (ev->type == SDL_MOUSEBUTTONDOWN &&
        ev->button.button == SDL_BUTTON_LEFT) {
        struct view_hud_layout L;
        int x = ev->button.x - panel->x;
        int y = ev->button.y - panel->y;
        int tab;

        if (x < 0 || y < 0 || x >= panel->w || y >= panel->h)
            return 0;
        view_hud_layout(panel->w, panel->h, &L);
        tab = view_hud_hit_tab(&L, panel->w, x, y);
        if (tab >= 0) {
            h->snap.app = (uint32_t)tab;
            h->scroll = 0;
            view_hud_push(h, PLATREVAMP_HUD_CMD_APP, tab);
            return 1;
        }
        return 1;
    }
    return 0;
}
