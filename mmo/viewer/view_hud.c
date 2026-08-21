/* view_hud.c — attaching to the hud page, the panel's layout, and the raster
 * the window presents. view_hud.h says why it is separate from the drawing. */

#include "view_hud.h"

#include <stdio.h>
#include <string.h>

#include "charcode.h"
#include "status_channel.h"
#include "view_font.h"

static const char *const app_name[PLATREVAMP_HUD_APP_N] = {
    "CHAT", "FRIENDS", "GUILD", "MAP", "PARTY", "NET"
};

void view_hud_init(struct view_hud *h)
{
    memset(h, 0, sizeof *h);
    h->page_mem.fd = -1;
}

void view_hud_attach(struct view_hud *h, const char *channel)
{
    char name[192];
    struct platrevamp_hud_shm *p = NULL;

    if (h == NULL || h->page != NULL || channel == NULL)
        return;
    snprintf(name, sizeof name, "%s%s", channel, PLATREVAMP_HUD_SUFFIX);

    if (mmo_shm_attach(&h->page_mem, name, sizeof *p, 1) != 0)
        return;
    p = (struct platrevamp_hud_shm *)h->page_mem.addr;

    if (p->magic != PLATREVAMP_HUD_MAGIC) {
        view_hud_close(h);
        return;
    }
    if (p->version != PLATREVAMP_HUD_VERSION) {
        fprintf(stderr,
                "platrevamp-view: hud page '%s' is version %u, this window "
                "reads %u; the panel stays guest pixels\n",
                name, (unsigned)p->version, (unsigned)PLATREVAMP_HUD_VERSION);
        view_hud_close(h);
        return;
    }
    h->page = p;
}

void view_hud_close(struct view_hud *h)
{
    if (h == NULL)
        return;
    mmo_shm_close(&h->page_mem);
    h->page = NULL;
}

int view_hud_poll(struct view_hud *h)
{
    struct platrevamp_hud_snap s;

    if (h == NULL || h->page == NULL)
        return 0;
    if (!platrevamp_hud_read(h->page, &s))
        return 0;
    if (s.font_ready && !h->have_font) {
        memcpy(&h->font, (const void *)&h->page->font, sizeof h->font);
        h->have_font = 1;
    }
    if (h->any && memcmp(&h->snap, &s, sizeof s) == 0)
        return 0;
    h->any = 1;
    h->snap = s;
    if (h->dump)
        view_hud_dump(h, stderr);
    return 1;
}

void view_hud_push(struct view_hud *h, uint32_t kind, int32_t arg)
{
    if (h == NULL || h->page == NULL)
        return;
    platrevamp_hud_push(h->page, kind, arg);
}

void view_hud_dump(const struct view_hud *h, FILE *out)
{
    const struct platrevamp_hud_snap *s;
    unsigned app;

    if (h == NULL || !h->any || out == NULL)
        return;
    s = &h->snap;
    app = s->app < PLATREVAMP_HUD_APP_N ? s->app : 0;
    fprintf(out, "hud lower=%s app=%s chat=%u party=%u friends=%u font=%u",
            s->lower == PLATREVAMP_HUD_LOWER_POKETCH ? "poketch" : "guest",
            app_name[app], s->chat_n, s->party_n, s->friends_n,
            s->font_ready);
    if (s->composing)
        fprintf(out, " compose=\"%s\"", s->compose);
    fputc('\n', out);
    if (s->chat_n > 0) {
        unsigned i = s->chat_n - 1u;

        fprintf(out, "hud chat %s: %s\n", s->chat[i].sender, s->chat[i].text);
    }
}

void view_hud_layout(int w, int h, struct view_hud_layout *out)
{
    int inner;

    if (out == NULL)
        return;
    memset(out, 0, sizeof *out);
    if (h < 1 || w < 1)
        return;
    out->pad = VIEW_HUD_PAD;
    if (out->pad * 4 > h)
        out->pad = h / 8;
    if (out->pad < 4)
        out->pad = 4;
    /* 12px type at the default overlay (240px tall), not the launcher's
     * 16px form rows and not a DS glyph. */
    out->text_px = h * 12 / 240;
    if (out->text_px < 11)
        out->text_px = 11;
    if (out->text_px > 16)
        out->text_px = 16;
    out->tab_h = out->text_px + 6;
    out->footer_h = out->text_px + 8;
    out->body_y = out->pad + out->tab_h + out->pad;
    out->body_h = h - out->body_y - out->footer_h - out->pad;
    if (out->body_h < 1)
        out->body_h = 1;
    inner = w - 2 * out->pad;
    if (inner < (int)PLATREVAMP_HUD_APP_N)
        inner = (int)PLATREVAMP_HUD_APP_N;
    out->tab_w = inner / (int)PLATREVAMP_HUD_APP_N;
    if (out->tab_w < 1)
        out->tab_w = 1;
}

int view_hud_hit_tab(const struct view_hud_layout *L, int w, int x, int y)
{
    int i, x0, x1, y0, y1;

    (void)w;
    if (L == NULL)
        return -1;
    x0 = L->pad;
    x1 = L->pad + L->tab_w * (int)PLATREVAMP_HUD_APP_N;
    y0 = L->pad;
    y1 = L->pad + L->tab_h;
    if (x < x0 || x >= x1 || y < y0 || y >= y1)
        return -1;
    i = L->tab_w > 0 ? (x - x0) / L->tab_w : 0;
    if (i < 0)
        return -1;
    if (i >= (int)PLATREVAMP_HUD_APP_N)
        i = (int)PLATREVAMP_HUD_APP_N - 1;
    return i;
}

/* ------------------------------------------------------------------ */
/* Raster                                                              */
/* ------------------------------------------------------------------ */

static uint32_t argb(unsigned a, unsigned r, unsigned g, unsigned b)
{
    return (a << 24) | (r << 16) | (g << 8) | b;
}

static void plot(uint32_t *px, int w, int h, int x, int y, uint32_t c)
{
    if (px == NULL || x < 0 || y < 0 || x >= w || y >= h)
        return;
    px[y * w + x] = c;
}

static void fill_rect(uint32_t *px, int w, int h, int x, int y, int rw, int rh,
                      uint32_t c)
{
    int ix, iy;

    for (iy = 0; iy < rh; iy++)
        for (ix = 0; ix < rw; ix++)
            plot(px, w, h, x + ix, y + iy, c);
}

static unsigned glyph_px(const uint8_t *gfx, int x, int y)
{
    const uint8_t *tile;
    uint32_t row;

    if (gfx == NULL || x < 0 || y < 0 || x >= (int)PLATREVAMP_HUD_CELL ||
        y >= (int)PLATREVAMP_HUD_CELL)
        return 0;
    tile = gfx + (y / 8) * 0x40 + (x / 8) * 0x20;
    memcpy(&row, tile + (y % 8) * 4, 4);
    return (row >> ((x % 8) * 4)) & 0xFu;
}

static int text_scale(int h)
{
    int s = h / 13 / 12;

    if (s < 1)
        s = 1;
    if (s > 4)
        s = 4;
    return s;
}

static uint32_t rgb(uint32_t c)
{
    return c & 0x00FFFFFFu;
}

static void blit_glyph(uint32_t *px, int w, int h, const uint8_t *gfx,
                       int x, int y, int scale, uint32_t fg)
{
    int gx, gy, sx, sy;
    unsigned v, r, g, b;
    uint32_t sh;

    r = (fg >> 16) & 255u;
    g = (fg >> 8) & 255u;
    b = fg & 255u;
    sh = argb(255, r / 3, g / 3, b / 3);
    for (gy = 0; gy < (int)PLATREVAMP_HUD_CELL; gy++) {
        for (gx = 0; gx < (int)PLATREVAMP_HUD_CELL; gx++) {
            v = glyph_px(gfx, gx, gy);
            if (v == 0)
                continue;
            for (sy = 0; sy < scale; sy++)
                for (sx = 0; sx < scale; sx++)
                    plot(px, w, h, x + gx * scale + sx, y + gy * scale + sy,
                         v == 1 ? argb(255, r, g, b) : sh);
        }
    }
}

static int rom_draw(uint32_t *px, int w, int h, const struct platrevamp_hud_font *font,
                    int x, int y, const char *s, int scale, uint32_t fg)
{
    mmo_charcode text[96];
    mmo_charcode_result r;
    int i, cx = x;
    unsigned cc, gi;

    if (font == NULL || s == NULL || font->glyph_n == 0) {
        int tw = platrevamp_font_width(s, scale);
        int th = PLATREVAMP_FONT_H * scale;
        int ix, iy;

        platrevamp_font_draw(px, w, h, x, y, s, scale, rgb(fg));
        for (iy = 0; iy < th; iy++) {
            for (ix = 0; ix < tw; ix++) {
                int p = (y + iy) * w + (x + ix);

                if (x + ix < 0 || y + iy < 0 || x + ix >= w || y + iy >= h)
                    continue;
                if (px[p] & 0x00FFFFFFu)
                    px[p] |= 0xFF000000u;
            }
        }
        return x + tw;
    }
    r = mmo_utf8_to_charcode(s, text, 96);
    for (i = 0; i < (int)r.written; i++) {
        cc = text[i];
        if (cc == 0 || cc > font->glyph_n)
            cc = 1;
        gi = cc - 1u;
        if (gi >= font->glyph_n)
            continue;
        blit_glyph(px, w, h, font->gfx[gi], cx, y, scale, fg);
        cx += (int)font->advance[gi] * scale;
    }
    return cx;
}

/* The width one string draws to, in the same steps rom_draw takes. */
static int rom_width(const struct platrevamp_hud_font *font, const char *s,
                     int scale)
{
    mmo_charcode text[96];
    mmo_charcode_result r;
    int i, w = 0;
    unsigned cc, gi;

    if (s == NULL)
        return 0;
    if (font == NULL || font->glyph_n == 0)
        return platrevamp_font_width(s, scale);
    r = mmo_utf8_to_charcode(s, text, 96);
    for (i = 0; i < (int)r.written; i++) {
        cc = text[i];
        if (cc == 0 || cc > font->glyph_n)
            cc = 1;
        gi = cc - 1u;
        if (gi < font->glyph_n)
            w += (int)font->advance[gi] * scale;
    }
    return w;
}

int view_hud_plate_size(const struct platrevamp_hud_font *font, const char *name,
                        int scale, int *w, int *h)
{
    int tw;

    if (name == NULL || name[0] == '\0' || scale < 1)
        return 0;
    tw = rom_width(font, name, scale);
    if (tw <= 0)
        return 0;
    if (w != NULL)
        *w = tw + 4 * scale;
    if (h != NULL)
        *h = VIEW_HUD_PLATE_H * scale;
    return 1;
}

/* One nameplate, rastered the way the game used to paint it onto the guest
 * surface: a dark box with the ROM font's letters in white. Opaque ARGB, so a
 * window can copy it straight over the world. */
int view_hud_plate_raster(uint32_t *px, int cap_w, int cap_h,
                          const struct platrevamp_hud_font *font,
                          const char *name, int scale, int *out_w, int *out_h)
{
    int bw = 0, bh = 0, x, y;

    if (px == NULL || !view_hud_plate_size(font, name, scale, &bw, &bh))
        return 0;
    if (bw > cap_w || bh > cap_h)
        return 0;
    for (y = 0; y < bh; y++) {
        for (x = 0; x < bw; x++)
            px[y * cap_w + x] = argb(255, 0x10, 0x10, 0x18);
    }
    rom_draw(px, cap_w, cap_h, (font != NULL && font->glyph_n != 0) ? font : NULL,
             2 * scale, scale, name, scale, 0x00F8F8F8u);
    if (out_w != NULL)
        *out_w = bw;
    if (out_h != NULL)
        *out_h = bh;
    return 1;
}

static int hud_text(uint32_t *px, int w, int h, const struct view_hud_draw *d,
                    int x, int y, const char *s, uint32_t fg)
{
    int scale = text_scale(h);

    if (s == NULL)
        return x;
    return rom_draw(px, w, h, d && d->font ? d->font : NULL, x, y, s, scale, fg);
}

static const char *chat_tag(uint32_t type)
{
    switch (type) {
    case PLATREVAMP_HUD_CHAT_SHOUT:   return "SHOUT";
    case PLATREVAMP_HUD_CHAT_WHISPER: return "WHISPER";
    case PLATREVAMP_HUD_CHAT_TRADE:   return "TRADE";
    case PLATREVAMP_HUD_CHAT_GLOBAL:  return "GLOBAL";
    case PLATREVAMP_HUD_CHAT_CHANNEL: return "CHANNEL";
    case PLATREVAMP_HUD_CHAT_TEAM:    return "TEAM";
    case PLATREVAMP_HUD_CHAT_LINK:    return "LINK";
    case PLATREVAMP_HUD_CHAT_SYSTEM:  return "SYSTEM";
    case PLATREVAMP_HUD_CHAT_NOTICE:  return "NOTICE";
    case PLATREVAMP_HUD_CHAT_BATTLE:  return "BATTLE";
    default:                       return "WORLD";
    }
}

static uint32_t chat_colour(uint32_t type)
{
    switch (type) {
    case PLATREVAMP_HUD_CHAT_NORMAL:  return 0xF0F0F0u;
    case PLATREVAMP_HUD_CHAT_SHOUT:   return 0xFF8040u;
    case PLATREVAMP_HUD_CHAT_WHISPER: return 0xF080F0u;
    case PLATREVAMP_HUD_CHAT_TRADE:   return 0x40E0F0u;
    case PLATREVAMP_HUD_CHAT_GLOBAL:  return 0xF0E040u;
    case PLATREVAMP_HUD_CHAT_CHANNEL: return 0x40E080u;
    case PLATREVAMP_HUD_CHAT_TEAM:    return 0x4080F0u;
    case PLATREVAMP_HUD_CHAT_LINK:    return 0x40C0C0u;
    case PLATREVAMP_HUD_CHAT_SYSTEM:  return 0xA0A0A8u;
    case PLATREVAMP_HUD_CHAT_NOTICE:  return 0xFFD040u;
    case PLATREVAMP_HUD_CHAT_BATTLE:  return 0xFF6060u;
    default:                       return 0xC0C0C8u;
    }
}

void view_hud_format_chat(const struct platrevamp_hud_chat *c, char *dst, size_t cap)
{
    const char *tag;
    const char *who;
    const char *text;

    if (dst == NULL || cap == 0)
        return;
    dst[0] = '\0';
    if (c == NULL)
        return;
    tag = (c->type == PLATREVAMP_HUD_CHAT_NORMAL) ? NULL : chat_tag(c->type);
    who = c->sender;
    text = c->text;
    if (who[0] == '\0' || (who[0] == '-' && who[1] == '\0'))
        who = NULL;
    if (tag != NULL && who != NULL)
        snprintf(dst, cap, "%s  %s: %s", tag, who, text);
    else if (tag != NULL)
        snprintf(dst, cap, "%s  %s", tag, text);
    else if (who != NULL)
        snprintf(dst, cap, "%s: %s", who, text);
    else
        snprintf(dst, cap, "%s", text);
}

static void draw_chat(uint32_t *px, int w, int h, const struct view_hud_layout *L,
                      const struct view_hud_draw *d)
{
    const struct platrevamp_hud_snap *s = d->snap;
    int row = L->body_y;
    int line_h = h / 13;
    int start, i, n;
    char line[128];

    if (line_h < 14)
        line_h = 14;
    n = (int)s->chat_n;
    start = n - (L->body_h / line_h) - d->scroll;
    if (start < 0)
        start = 0;
    for (i = start; i < n && row + line_h <= L->body_y + L->body_h; i++) {
        view_hud_format_chat(&s->chat[i], line, sizeof line);
        hud_text(px, w, h, d, L->pad, row, line, chat_colour(s->chat[i].type));
        row += line_h;
    }
}

static void draw_party(uint32_t *px, int w, int h, const struct view_hud_layout *L,
                       const struct view_hud_draw *d)
{
    const struct platrevamp_hud_snap *s = d->snap;
    int row = L->body_y;
    int card = L->body_h / 6;
    unsigned i;
    char line[64];

    if (card < 16)
        card = 16;
    for (i = 0; i < s->party_n && i < PLATREVAMP_HUD_PARTY_N; i++) {
        const struct platrevamp_hud_party *p = &s->party[i];
        uint32_t bar;

        if (p->egg)
            snprintf(line, sizeof line, "%s  EGG", p->name[0] ? p->name : "Egg");
        else
            snprintf(line, sizeof line, "%s  Lv%u  HP %u",
                     p->name[0] ? p->name : "Pokemon", p->level, p->hp);
        hud_text(px, w, h, d, L->pad, row, line, 0xF0F0F0u);
        if (p->max_hp > 0 && !p->egg) {
            int bw = w - 2 * L->pad;
            int filled = (int)(((long)bw * p->hp) / p->max_hp);
            unsigned frac = (p->hp * 100u) / p->max_hp;

            if (frac > 50)
                bar = 0x40FF60u;
            else if (frac > 20)
                bar = 0xFFD040u;
            else
                bar = 0xFF5050u;
            fill_rect(px, w, h, L->pad, row + card - 6, bw, 3, argb(255, 32, 40, 48));
            if (filled > 0)
                fill_rect(px, w, h, L->pad, row + card - 6, filled, 3,
                          argb(255, (bar >> 16) & 255, (bar >> 8) & 255,
                               bar & 255));
        }
        row += card;
    }
}

static void draw_people(uint32_t *px, int w, int h, const struct view_hud_layout *L,
                        const struct view_hud_draw *d,
                        const struct platrevamp_hud_person *list, unsigned n)
{
    int row = L->body_y;
    int line_h = h / 13;
    unsigned i, shown = 0;
    int x = L->pad;

    if (line_h < 12)
        line_h = 12;
    for (i = 0; i < n; i++) {
        if (!list[i].online)
            continue;
        if (row + line_h > L->body_y + L->body_h)
            break;
        fill_rect(px, w, h, x, row + line_h / 3, 6, 6, argb(255, 64, 255, 96));
        hud_text(px, w, h, d, x + 10, row,
                 list[i].name[0] ? list[i].name : "?", 0xF0F0F0u);
        row += line_h;
        shown++;
    }
    for (i = 0; i < n; i++) {
        if (list[i].online)
            continue;
        if (row + line_h > L->body_y + L->body_h)
            break;
        fill_rect(px, w, h, x, row + line_h / 3, 6, 6, argb(255, 80, 80, 88));
        hud_text(px, w, h, d, x + 10, row,
                 list[i].name[0] ? list[i].name : "?", 0xA0A0A8u);
        row += line_h;
    }
    (void)shown;
}

static void draw_guild(uint32_t *px, int w, int h, const struct view_hud_layout *L,
                       const struct view_hud_draw *d)
{
    const struct platrevamp_hud_guild *g = &d->snap->guild;
    int row = L->body_y;
    int line_h = h / 13;
    char title[48];

    if (line_h < 12)
        line_h = 12;
    if (g->name[0] == '\0') {
        hud_text(px, w, h, d, L->pad, row, "not in a guild", 0xA0A0A8u);
        return;
    }
    snprintf(title, sizeof title, "%s  %s", g->name, g->tag);
    hud_text(px, w, h, d, L->pad, row, title, 0x40D0FFu);
    row += line_h;
    if (g->motd[0]) {
        hud_text(px, w, h, d, L->pad, row, g->motd, 0xF0F0F0u);
        row += line_h;
    }
    {
        struct view_hud_layout body = *L;

        body.body_y = row;
        body.body_h = L->body_y + L->body_h - row;
        draw_people(px, w, h, &body, d, g->member, g->member_n);
    }
}

static void draw_map(uint32_t *px, int w, int h, const struct view_hud_layout *L,
                     const struct view_hud_draw *d)
{
    const struct platrevamp_hud_map *m = &d->snap->map;
    int row = L->body_y;
    int line_h = h / 13;
    char tile[48];
    unsigned i;

    if (line_h < 12)
        line_h = 12;
    hud_text(px, w, h, d, L->pad, row,
             m->region[0] ? m->region : "Sinnoh", 0x40D0FFu);
    row += line_h;
    hud_text(px, w, h, d, L->pad, row, m->name[0] ? m->name : "?", 0xF0F0F0u);
    row += line_h;
    snprintf(tile, sizeof tile, "tile %u, %u", m->x, m->y);
    hud_text(px, w, h, d, L->pad, row, tile, 0xA0A0A8u);
    row += line_h;
    for (i = 0; i < m->peer_n && i < PLATREVAMP_HUD_PEER_N; i++) {
        if (row + line_h > L->body_y + L->body_h)
            break;
        hud_text(px, w, h, d, L->pad, row,
                 m->peer[i][0] ? m->peer[i] : "?", 0xF0F0F0u);
        row += line_h;
    }
}

static void draw_net(uint32_t *px, int w, int h, const struct view_hud_layout *L,
                     const struct view_hud_draw *d)
{
    const struct platrevamp_hud_net *n = &d->snap->net;
    int row = L->body_y;
    int line_h = h / 13;
    uint32_t col = platrevamp_status_colour(n->state);
    const char *cap = platrevamp_status_caption(n->state, PLATREVAMP_STATUS_F_SESSION);
    char lat[32];
    int x = L->pad;

    if (line_h < 12)
        line_h = 12;
    fill_rect(px, w, h, x, row, 10, line_h - 4,
              argb(255, (col >> 16) & 255, (col >> 8) & 255, col & 255));
    hud_text(px, w, h, d, x + 16, row, cap, col);
    row += line_h;
    if (n->latency_ms >= 0)
        snprintf(lat, sizeof lat, "%d ms", n->latency_ms);
    else
        snprintf(lat, sizeof lat, "latency none");
    hud_text(px, w, h, d, x, row, lat, 0xA0A0A8u);
    row += line_h;
    if (n->reason[0]) {
        hud_text(px, w, h, d, x, row, n->reason, 0xFFD040u);
        row += line_h;
    }
    if (n->battle[0])
        hud_text(px, w, h, d, x, row, n->battle, 0xFF5050u);
}

void view_hud_raster(uint32_t *px, int w, int h, const struct view_hud_draw *d)
{
    struct view_hud_layout L;
    int i, scale, rail_y, rail_b, x0;
    uint32_t accent = 0x40D0FFu;
    uint32_t line = argb(255, 42, 51, 64);
    const struct platrevamp_hud_snap *s;

    if (px == NULL || w < 8 || h < 8 || d == NULL || d->snap == NULL)
        return;
    memset(px, 0, (size_t)w * (size_t)h * 4);
    s = d->snap;
    view_hud_layout(w, h, &L);
    fill_rect(px, w, h, 0, 0, w, h, argb(255, 18, 22, 28));
    fill_rect(px, w, h, 0, 0, w, 1, line);

    rail_y = L.pad;
    rail_b = L.pad + L.tab_h;
    x0 = L.pad;
    scale = text_scale(h);
    for (i = 0; i < (int)PLATREVAMP_HUD_APP_N; i++) {
        int tx = x0 + i * L.tab_w;
        uint32_t col = (unsigned)i == s->app ? accent : 0xA0A0A8u;

        if (i > 0)
            fill_rect(px, w, h, tx, rail_y, 1, L.tab_h, line);
        hud_text(px, w, h, d, tx + L.pad / 2,
                 rail_y + (L.tab_h - scale * 8) / 2, app_name[i], col);
        if ((unsigned)i == s->app)
            fill_rect(px, w, h, tx + 4, rail_b - 3, L.tab_w - 8, 2,
                      argb(255, 64, 208, 255));
    }
    fill_rect(px, w, h, x0, rail_b, L.tab_w * (int)PLATREVAMP_HUD_APP_N, 1, line);

    switch (s->app) {
    case PLATREVAMP_HUD_APP_CHAT:
        draw_chat(px, w, h, &L, d);
        break;
    case PLATREVAMP_HUD_APP_FRIENDS:
        draw_people(px, w, h, &L, d, s->friends, s->friends_n);
        break;
    case PLATREVAMP_HUD_APP_GUILD:
        draw_guild(px, w, h, &L, d);
        break;
    case PLATREVAMP_HUD_APP_MAP:
        draw_map(px, w, h, &L, d);
        break;
    case PLATREVAMP_HUD_APP_PARTY:
        draw_party(px, w, h, &L, d);
        break;
    default:
        draw_net(px, w, h, &L, d);
        break;
    }

    if (s->composing || s->app == PLATREVAMP_HUD_APP_CHAT) {
        int fy = h - L.footer_h - L.pad;
        char hint[96];

        if (s->composing) {
            if (s->compose[0] != '\0')
                snprintf(hint, sizeof hint, "%s_", s->compose);
            else
                snprintf(hint, sizeof hint, "_");
        } else {
            snprintf(hint, sizeof hint, "Enter to chat");
        }
        fill_rect(px, w, h, L.pad, fy, w - 2 * L.pad, 1, line);
        hud_text(px, w, h, d, L.pad, fy + 4, hint,
                 s->composing ? 0xF0F0F0u : 0xA0A0A8u);
    }
}
