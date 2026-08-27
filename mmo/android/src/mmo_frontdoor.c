/*
 * mmo_frontdoor.c -- the launcher's login face, inside the app.
 *
 * On the desktop the front door is a separate program: the retail logingui
 * face, drawn with raylib, that collects a name and password (or announces
 * the saved sign-in), then forks the game. An app has no second program and
 * does not fork, so the same face runs HERE, on the viewer's thread, drawn
 * with the viewer's own primitives over the SDL shim -- which also means the
 * shim's on-screen keyboard is the way a name gets typed. Only the LOGIC of
 * the desktop door is mirrored; launch_gui.c's raylib drawing is not ported.
 *
 * WHAT IT DECIDES, and it is exactly what the desktop door decides: which
 * account the session is for. It performs no login itself -- the client
 * authenticates when the game boots, the same as the desktop -- and an empty
 * password is not a missing field, it is how the client is asked to use the
 * saved sign-in (token.h). Sign out clears that token; Remember My Name
 * keeps the NAME only, in launcher.cfg beside the token, never a password.
 *
 * The layout mirrors launch_gui_logingui: the wordmark high and centered,
 * a 440-wide LOGIN frame under it, name and password in two columns, the
 * LOGIN button on the right, the green signed-in note when a token is this
 * account's. While a field is focused the frame slides to the top-left so
 * the keyboard does not sit on the boxes being typed into.
 */

#include "SDL.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "platform.h"
#include "token.h"
#include "view_ui.h"
#include "view_ui_draw.h"
#include "view_ui_theme.h"

#define FD_USER_MAX 64
#define FD_PASS_MAX 64

enum { FOCUS_NONE = 0, FOCUS_USER, FOCUS_PASS };

/*
 * The settings, in the desktop file's own keys (fd_settings_load below says
 * which). Held on the door so the settings face edits what LOGIN applies.
 */
struct fd_settings {
    char user[FD_USER_MAX];
    int camera;        /* 100..130, step 5 */
    int hd3d;          /* 1..3 on this silicon */
    int viewport;      /* 0 auto, 1 native */
    int filter;        /* 0 nearest, 1 linear, 2 scale2x */
    int rs;            /* 1..4 */
    int layout;        /* 0 smart, 1 stacked, 2 wide, 3 fill */
    int ui_scale;      /* 1..4, the shim's own */
    int music, sfx;    /* 0..100 */
    int button;        /* 0 normal, 1 start-is-x, 2 l-is-a */
};

struct frontdoor {
    SDL_Renderer *ren;
    struct view_ui_gpu gpu;
    SDL_Texture *bg, *mark;
    int bg_w, bg_h, mark_w, mark_h;
    char user[FD_USER_MAX];
    char pass[FD_PASS_MAX];
    int focus;
    int remember;
    int on_settings;
    struct fd_settings set;
};

/* ------------------------------------------------------------------ */
/* Art and small files                                                 */
/* ------------------------------------------------------------------ */

static unsigned char *fd_slurp(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    unsigned char *buf;
    long n;

    if (f == NULL)
        return NULL;
    if (fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) <= 0
        || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return NULL;
    }
    buf = malloc((size_t)n);
    if (buf == NULL || fread(buf, 1, (size_t)n, f) != (size_t)n) {
        free(buf);
        fclose(f);
        return NULL;
    }
    fclose(f);
    *len = (size_t)n;
    return buf;
}

static SDL_Texture *fd_texture(SDL_Renderer *ren, const char *dir,
                               const char *name, int *w, int *h)
{
    char path[1024];
    unsigned char *buf, *rgba;
    size_t len = 0;
    SDL_Texture *t;

    snprintf(path, sizeof path, "%s/%s", dir, name);
    buf = fd_slurp(path, &len);
    if (buf == NULL)
        return NULL;
    rgba = view_ui_png(buf, len, w, h);
    free(buf);
    if (rgba == NULL)
        return NULL;
    t = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ABGR8888,
                          SDL_TEXTUREACCESS_STATIC, *w, *h);
    if (t != NULL) {
        SDL_UpdateTexture(t, NULL, rgba, *w * 4);
        SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    }
    free(rgba);
    return t;
}

/*
 * launcher.cfg beside the token, in the DESKTOP FILE'S OWN KEYS, so either
 * file reads as the other: user, camera-distance, hd3d, viewport, filter,
 * render-scale, layout, music, sfx, button-mode -- plus `ui-scale`, which
 * only the device has. The defaults are mmo_launch_defaults' (camera 130 --
 * retail's own per-map distance is 100 and the desktop stands the field
 * camera farther out for everybody; a device with no file must match the
 * desktop with no file).
 */
static const char *const fd_layouts[4] = { "smart", "stacked", "wide",
                                           "fill" };
static const char *const fd_filters[3] = { "nearest", "linear", "scale2x" };
static const char *const fd_buttons[3] = { "normal", "start-is-x", "l-is-a" };

static void fd_settings_defaults(struct fd_settings *s)
{
    memset(s, 0, sizeof *s);
    s->camera = 130;
    s->hd3d = 1;
    s->viewport = 0;
    s->filter = 1;
    s->rs = 2;
    s->layout = 3;
    s->ui_scale = 2;
    s->music = 100;
    s->sfx = 100;
    s->button = 0;
}

static void fd_cfg_path(char *out, size_t cap)
{
    char base[512];

    out[0] = '\0';
    if (mmo_plat_config_home(base, sizeof base) != 0)
        return;
    snprintf(out, cap, "%s%splatrevamp", base, mmo_plat_sep());
    mmo_plat_mkdir(out);
    snprintf(out, cap, "%s%splatrevamp%slauncher.cfg", base, mmo_plat_sep(),
             mmo_plat_sep());
}

static int fd_name_index(const char *const names[], int n, const char *v,
                         int fallback)
{
    int i;

    for (i = 0; i < n; i++) {
        if (strcmp(names[i], v) == 0)
            return i;
    }
    return fallback;
}

static int fd_clampi(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static void fd_settings_load(struct fd_settings *s)
{
    char path[560], line[256];
    FILE *f;

    fd_settings_defaults(s);
    fd_cfg_path(path, sizeof path);
    if (path[0] == '\0' || (f = fopen(path, "r")) == NULL)
        return;
    while (fgets(line, sizeof line, f) != NULL) {
        char *nl = strchr(line, '\n');
        char *sp;

        if (nl != NULL)
            *nl = '\0';
        if (line[0] == '#' || (sp = strchr(line, ' ')) == NULL)
            continue;
        *sp = '\0';
        if (strcmp(line, "user") == 0)
            snprintf(s->user, sizeof s->user, "%s", sp + 1);
        else if (strcmp(line, "camera-distance") == 0)
            s->camera = fd_clampi(atoi(sp + 1), 100, 130);
        else if (strcmp(line, "hd3d") == 0)
            s->hd3d = fd_clampi(atoi(sp + 1), 1, 3);
        else if (strcmp(line, "viewport") == 0)
            s->viewport = strcmp(sp + 1, "native") == 0;
        else if (strcmp(line, "filter") == 0)
            s->filter = fd_name_index(fd_filters, 3, sp + 1, 1);
        else if (strcmp(line, "render-scale") == 0)
            s->rs = fd_clampi(atoi(sp + 1), 1, 4);
        else if (strcmp(line, "layout") == 0)
            s->layout = fd_name_index(fd_layouts, 4, sp + 1, 3);
        else if (strcmp(line, "ui-scale") == 0)
            s->ui_scale = fd_clampi(atoi(sp + 1), 1, 4);
        else if (strcmp(line, "music") == 0)
            s->music = fd_clampi(atoi(sp + 1), 0, 100);
        else if (strcmp(line, "sfx") == 0)
            s->sfx = fd_clampi(atoi(sp + 1), 0, 100);
        else if (strcmp(line, "button-mode") == 0)
            s->button = fd_name_index(fd_buttons, 3, sp + 1, 0);
    }
    fclose(f);
}

static void fd_settings_save(const struct fd_settings *s)
{
    char path[560];
    FILE *f;

    fd_cfg_path(path, sizeof path);
    if (path[0] == '\0')
        return;
    f = fopen(path, "w");
    if (f == NULL)
        return;
    fprintf(f, "# platrevamp settings; delete this file for defaults\n");
    if (s->user[0] != '\0')
        fprintf(f, "user %s\n", s->user);
    fprintf(f, "camera-distance %d\n", s->camera);
    fprintf(f, "hd3d %d\n", s->hd3d);
    fprintf(f, "viewport %s\n", s->viewport ? "native" : "auto");
    fprintf(f, "filter %s\n", fd_filters[s->filter]);
    fprintf(f, "render-scale %d\n", s->rs);
    fprintf(f, "layout %s\n", fd_layouts[s->layout]);
    fprintf(f, "ui-scale %d\n", s->ui_scale);
    fprintf(f, "music %d\n", s->music);
    fprintf(f, "sfx %d\n", s->sfx);
    fprintf(f, "button-mode %s\n", fd_buttons[s->button]);
    fclose(f);
}

/*
 * The half of launch_plan this device keeps: the settings become the game's
 * environment and the window's arguments, exactly the rows the desktop plan
 * pushes. setenv with no overwrite, so platrevamp.env stays the development
 * seam the way a direct `play.sh` launch is on the desktop -- and the file
 * re-states every knob every boot, so nothing lingers from an old run.
 * Called whether or not the door was shown: a scripted run gets its
 * settings too.
 */
void mmo_frontdoor_apply(char *view_args, size_t cap)
{
    struct fd_settings s;
    char buf[16];
    int rs;

    fd_settings_load(&s);
    snprintf(buf, sizeof buf, "%d", s.camera);
    setenv("PLATREVAMP_CAMERA_DISTANCE", buf, 0);
    snprintf(buf, sizeof buf, "%d", s.hd3d);
    setenv("PC_HD3D", buf, 0);
    setenv("PC_ASPECT", s.viewport ? "native" : "auto", 0);
    snprintf(buf, sizeof buf, "%d", s.music);
    setenv("PLATREVAMP_MUSIC", buf, 0);
    snprintf(buf, sizeof buf, "%d", s.sfx);
    setenv("PLATREVAMP_SFX", buf, 0);
    setenv("PLATREVAMP_BUTTON_MODE", fd_buttons[s.button], 0);
    snprintf(buf, sizeof buf, "%d", s.ui_scale);
    setenv("PLATREVAMP_UI_SCALE", buf, 0);

    /* The desktop plan's own rule: at hd3d 2+ the frame already carries the
     * engine's sub-pixels and the window's CPU prescale would re-replicate
     * them; scale2x is the one filter with an opinion and keeps its scale. */
    rs = (s.hd3d > 1 && s.filter != 2) ? 1 : s.rs;
    if (view_args != NULL)
        snprintf(view_args, cap, "--layout %s --filter %s --render-scale %d",
                 fd_layouts[s.layout], fd_filters[s.filter], rs);
}

/* ------------------------------------------------------------------ */
/* Drawing                                                             */
/* ------------------------------------------------------------------ */

static void fd_text(struct frontdoor *d, int x, int y, const char *s,
                    uint32_t rgb)
{
    view_ui_text(d->ren, &d->gpu, x, y, s, view_ui_col(rgb));
}

static void fd_text_centred(struct frontdoor *d, const struct platrevamp_rect *r,
                            const char *s, uint32_t rgb)
{
    int w = view_ui_text_width(&d->gpu, s);

    view_ui_text(d->ren, &d->gpu, r->x + (r->w - w) / 2,
                 r->y + (r->h - d->gpu.px) / 2, s, view_ui_col(rgb));
}

/* The launcher's draw_frame: a dark rounded panel with a centred title. */
static void fd_frame(struct frontdoor *d, const struct platrevamp_rect *r,
                     const char *title)
{
    view_ui_fill(d->ren, r->x, r->y, r->w, r->h, 28, 32, 38, 235);
    view_ui_border(d->ren, r->x, r->y, r->w, r->h, 74, 85, 96);
    if (title != NULL) {
        int w = view_ui_text_width(&d->gpu, title);

        fd_text(d, r->x + (r->w - w) / 2, r->y + 10, title, 0xFFFFFFu);
    }
}

/* A field, the TEXTBOX style: 0x161a20 ground, focus turns the border to
 * the launcher's own focus blue, and the caret blinks at the tail. */
static void fd_field(struct frontdoor *d, const struct platrevamp_rect *r,
                     const char *shown, int focused, const char *hint)
{
    char line[FD_PASS_MAX + 2];
    SDL_Rect saved;

    view_ui_fill(d->ren, r->x, r->y, r->w, r->h, 0x16, 0x1a, 0x20, 255);
    if (focused)
        view_ui_border(d->ren, r->x, r->y, r->w, r->h, 0x6a, 0x88, 0x9b);
    else
        view_ui_border(d->ren, r->x, r->y, r->w, r->h, 0x4a, 0x55, 0x60);
    if (shown[0] == '\0' && !focused) {
        view_ui_text_in(d->ren, &d->gpu, r, 8, 0, hint, 0x77818Bu);
        return;
    }
    snprintf(line, sizeof line, "%s%s", shown,
             focused && (SDL_GetTicks64() / 500) % 2 == 0 ? "_" : "");
    /* A long mask stays inside its box; the tail is the part being typed,
     * so it is the tail that stays in view. */
    view_ui_clip_push(d->ren, r, &saved);
    if (view_ui_text_width(&d->gpu, line) > r->w - 16) {
        int x = r->x + r->w - 8 - view_ui_text_width(&d->gpu, line);

        view_ui_text(d->ren, &d->gpu, x, r->y + (r->h - d->gpu.px) / 2, line,
                     view_ui_col(0xF2F2F2u));
    } else {
        view_ui_text_in(d->ren, &d->gpu, r, 8, 0, line, 0xF2F2F2u);
    }
    view_ui_clip_pop(d->ren, &saved);
}

static void fd_button(struct frontdoor *d, const struct platrevamp_rect *r,
                      const char *label)
{
    view_ui_fill(d->ren, r->x, r->y, r->w, r->h, 0x3a, 0x44, 0x50, 255);
    view_ui_border(d->ren, r->x, r->y, r->w, r->h, 0x5a, 0x66, 0x70);
    fd_text_centred(d, r, label, 0xF2F2F2u);
}

static int fd_hit(const struct platrevamp_rect *r, int x, int y)
{
    return x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h;
}

/* ------------------------------------------------------------------ */
/* The face                                                            */
/* ------------------------------------------------------------------ */

struct fd_rects {
    struct platrevamp_rect panel, user_b, pass_b, rem_b, login_b, out_b, exit_b;
    struct platrevamp_rect settings_b;
    int saved;
};

/*
 * The settings face: the device-shaped rows of the desktop panel, each a
 * value between < and > at a finger's size, in the order a player meets
 * their effects -- the camera first because it is the one whose absence was
 * noticed, the window rows after, sound last.
 */
#define FD_SROWS 10

struct fd_srects {
    struct platrevamp_rect panel, row[FD_SROWS], dec[FD_SROWS], inc[FD_SROWS];
    struct platrevamp_rect done_b;
};

static void fd_slayout(int sw, int sh, struct fd_srects *o)
{
    int ww = 460, wh = 52 + FD_SROWS * 34 + 56;
    int wx = (sw - ww) / 2, wy = (sh - wh) / 2;
    int i;

    if (wy < 4)
        wy = 4;
    o->panel = (struct platrevamp_rect){ wx, wy, ww, wh };
    for (i = 0; i < FD_SROWS; i++) {
        int ry = wy + 46 + i * 34;

        o->row[i] = (struct platrevamp_rect){ wx + 16, ry, ww - 32, 30 };
        o->dec[i] = (struct platrevamp_rect){ wx + ww - 16 - 176, ry + 1, 28,
                                           28 };
        o->inc[i] = (struct platrevamp_rect){ wx + ww - 16 - 28, ry + 1, 28,
                                           28 };
    }
    o->done_b = (struct platrevamp_rect){ wx + ww - 16 - 120,
                                       wy + wh - 44, 120, 32 };
}

static void fd_srow_value(const struct fd_settings *s, int i, char *out,
                          size_t cap)
{
    switch (i) {
    case 0: snprintf(out, cap, "%d%%", s->camera); break;
    case 1: snprintf(out, cap, "%dx", s->hd3d); break;
    case 2: snprintf(out, cap, "%s", s->viewport ? "native" : "auto"); break;
    case 3: snprintf(out, cap, "%s", fd_filters[s->filter]); break;
    case 4: snprintf(out, cap, "%dx", s->rs); break;
    case 5: snprintf(out, cap, "%s", fd_layouts[s->layout]); break;
    case 6: snprintf(out, cap, "%dx", s->ui_scale); break;
    case 7: snprintf(out, cap, "%d", s->music); break;
    case 8: snprintf(out, cap, "%d", s->sfx); break;
    default: snprintf(out, cap, "%s", fd_buttons[s->button]); break;
    }
}

static void fd_srow_step(struct fd_settings *s, int i, int dir)
{
    switch (i) {
    case 0: s->camera = fd_clampi(s->camera + dir * 5, 100, 130); break;
    case 1: s->hd3d = fd_clampi(s->hd3d + dir, 1, 3); break;
    case 2: s->viewport = !s->viewport; break;
    case 3: s->filter = (s->filter + dir + 3) % 3; break;
    case 4: s->rs = fd_clampi(s->rs + dir, 1, 4); break;
    case 5: s->layout = (s->layout + dir + 4) % 4; break;
    case 6: s->ui_scale = fd_clampi(s->ui_scale + dir, 1, 4); break;
    case 7: s->music = fd_clampi(s->music + dir * 10, 0, 100); break;
    case 8: s->sfx = fd_clampi(s->sfx + dir * 10, 0, 100); break;
    default: s->button = (s->button + dir + 3) % 3; break;
    }
}

static const char *const fd_srow_label[FD_SROWS] = {
    "Camera distance", "3D resolution", "Viewport", "Filter", "Render scale",
    "Layout", "UI scale (next start)", "Music", "SFX", "Button mode"
};

static void fd_draw_settings(struct frontdoor *d, int sw, int sh,
                             const struct fd_srects *S)
{
    int i;

    SDL_SetRenderDrawColor(d->ren, 0x1c, 0x22, 0x28, 255);
    SDL_RenderClear(d->ren);
    if (d->bg != NULL) {
        SDL_Rect dst = { 0, 0, sw, sh };

        SDL_RenderCopy(d->ren, d->bg, NULL, &dst);
    }
    fd_frame(d, &S->panel, "SETTINGS");
    for (i = 0; i < FD_SROWS; i++) {
        char val[24];

        fd_text(d, S->row[i].x, S->row[i].y + 5, fd_srow_label[i],
                0xF2F2F2u);
        fd_button(d, &S->dec[i], "<");
        fd_button(d, &S->inc[i], ">");
        fd_srow_value(&d->set, i, val, sizeof val);
        {
            struct platrevamp_rect mid = { S->dec[i].x + S->dec[i].w,
                                        S->row[i].y, S->inc[i].x
                                            - (S->dec[i].x + S->dec[i].w),
                                        S->row[i].h };

            fd_text_centred(d, &mid, val, 0x81DDF1u);
        }
    }
    fd_button(d, &S->done_b, "DONE");
    SDL_RenderPresent(d->ren);
}

static void fd_layout(struct frontdoor *d, int sw, int sh, int saved,
                      struct fd_rects *o)
{
    int ww = 440, wh = saved ? 268 : 214;
    int pad = 20, top = 52, gap = 16, col_w;
    int wx, wy;

    if (ww > sw - 40)
        ww = sw - 40;
    col_w = (ww - pad * 2 - gap) / 2;
    if (d->focus != FOCUS_NONE) {
        /* The keyboard owns the bottom-right; the frame yields to it. */
        wx = 16;
        wy = 30;
    } else {
        wx = (sw - ww) / 2;
        wy = sh * 16 / 100 + sh * 14 / 100 + 18;
        if (wy + wh > sh - 56)
            wy = sh - wh - 56;
    }
    o->saved = saved;
    o->panel = (struct platrevamp_rect){ wx, wy, ww, wh };
    o->user_b = (struct platrevamp_rect){ wx + pad, wy + top + 22, col_w, 28 };
    o->pass_b = (struct platrevamp_rect){ wx + pad + col_w + gap, wy + top + 22,
                                       col_w, 28 };
    o->rem_b = (struct platrevamp_rect){ wx + pad, wy + top + 70, 20, 20 };
    o->login_b = (struct platrevamp_rect){ wx + pad + col_w + gap, wy + top + 56,
                                        col_w, 50 };
    o->out_b = (struct platrevamp_rect){ wx + ww - pad - 86,
                                      wy + top + 112 + 13, 86, 24 };
    /* The right rail, stacked from the bottom the way the desktop's is. */
    o->exit_b = (struct platrevamp_rect){ sw - 208, sh - 34, 200, 26 };
    o->settings_b = (struct platrevamp_rect){ sw - 208, sh - 66, 200, 26 };
}

static void fd_draw(struct frontdoor *d, int sw, int sh, const char *who,
                    const struct fd_rects *R)
{
    char masked[FD_PASS_MAX], line[MMO_TOKEN_NAME + 40];
    size_t i;

    /* The picture, covering the window the way the desktop door covers
     * its own; the flat launcher ground where the art is not on the
     * device. */
    SDL_SetRenderDrawColor(d->ren, 0x1c, 0x22, 0x28, 255);
    SDL_RenderClear(d->ren);
    if (d->bg != NULL) {
        SDL_Rect dst = { 0, 0, sw, sh };
        SDL_Rect src;
        /* Cover, not stretch: crop the art to the window's own shape. */
        int vw = d->bg_w, vh = d->bg_h;

        if (vw * sh > vh * sw)
            vw = vh * sw / sh;
        else
            vh = vw * sh / sw;
        src.x = (d->bg_w - vw) / 2;
        src.y = (d->bg_h - vh) / 2;
        src.w = vw;
        src.h = vh;
        SDL_RenderCopy(d->ren, d->bg, &src, &dst);
    }

    if (d->focus == FOCUS_NONE) {
        if (d->mark != NULL) {
            int mw = d->mark_w, mh = d->mark_h;
            SDL_Rect dst;

            if (mw > sw * 48 / 100) {
                mh = mh * (sw * 48 / 100) / mw;
                mw = sw * 48 / 100;
            }
            dst.x = (sw - mw) / 2;
            dst.y = sh * 16 / 100;
            dst.w = mw;
            dst.h = mh;
            SDL_RenderCopy(d->ren, d->mark, NULL, &dst);
        } else {
            int w = view_ui_text_width(&d->gpu, "PLATREVAMP");

            fd_text(d, (sw - w) / 2, sh * 16 / 100, "PLATREVAMP", 0xFFFFFFu);
        }
    }

    fd_frame(d, &R->panel, "LOGIN");
    fd_text(d, R->user_b.x, R->user_b.y - 20, "Username:", 0xF2F2F2u);
    fd_text(d, R->pass_b.x, R->pass_b.y - 20, "Password:", 0xF2F2F2u);
    fd_field(d, &R->user_b, d->user, d->focus == FOCUS_USER, "account name");
    if (R->saved) {
        fd_text(d, R->pass_b.x + 2, R->pass_b.y + 5, "not needed", 0x929AA2u);
    } else {
        /* Retail's editfield masks with '#' (passwordChar 35). */
        for (i = 0; d->pass[i] != '\0' && i < sizeof masked - 1; i++)
            masked[i] = '#';
        masked[i] = '\0';
        fd_field(d, &R->pass_b, masked, d->focus == FOCUS_PASS, "password");
    }

    view_ui_fill(d->ren, R->rem_b.x, R->rem_b.y, R->rem_b.w, R->rem_b.h,
                 0x16, 0x1a, 0x20, 255);
    view_ui_border(d->ren, R->rem_b.x, R->rem_b.y, R->rem_b.w, R->rem_b.h,
                   0x6a, 0x88, 0x9b);
    if (d->remember)
        view_ui_fill(d->ren, R->rem_b.x + 4, R->rem_b.y + 4, R->rem_b.w - 8,
                     R->rem_b.h - 8, 0x81, 0xdd, 0xf1, 255);
    fd_text(d, R->rem_b.x + R->rem_b.w + 8, R->rem_b.y + 1,
            "Remember My Name", 0xF2F2F2u);

    fd_button(d, &R->login_b, "LOGIN");

    if (R->saved) {
        struct platrevamp_rect note = { R->panel.x + 20, R->panel.y + 52 + 112,
                                     R->panel.w - 40, 50 };

        view_ui_fill(d->ren, note.x, note.y, note.w, note.h, 26, 34, 30, 255);
        view_ui_border(d->ren, note.x, note.y, note.w, note.h, 58, 92, 74);
        snprintf(line, sizeof line, "Signed in as %.24s", who);
        fd_text(d, note.x + 12, note.y + 6, line, 0x96DE96u);
        fd_text(d, note.x + 12, note.y + 26,
                "No password is stored on this device.", 0x929AA2u);
        fd_button(d, &R->out_b, "Sign out");
    }

    fd_button(d, &R->settings_b, "SETTINGS");
    fd_button(d, &R->exit_b, "EXIT");
    SDL_RenderPresent(d->ren);
}

/* ------------------------------------------------------------------ */
/* The loop                                                            */
/* ------------------------------------------------------------------ */

static void fd_focus(struct frontdoor *d, int what)
{
    if (d->focus == what)
        return;
    d->focus = what;
    if (what == FOCUS_NONE)
        SDL_StopTextInput();
    else
        SDL_StartTextInput();
}

static void fd_type(char *buf, size_t cap, const char *text)
{
    size_t at = strlen(buf), i;

    for (i = 0; text[i] != '\0'; i++) {
        unsigned char c = (unsigned char)text[i];

        /* An account name and a password are ASCII on the wire; the odd
         * multi-byte press from the keyboard is dropped, not mangled. */
        if (c >= 32 && c < 127 && at + 1 < cap)
            buf[at++] = (char)c;
    }
    buf[at] = '\0';
}

int mmo_frontdoor_run(const char *art_dir, char *user, size_t ucap,
                      char *pass, size_t pcap)
{
    struct frontdoor d;
    SDL_Window *win;
    char who[MMO_TOKEN_NAME];
    int sw = 0, sh = 0, submitted = 0, want_exit = 0;

    memset(&d, 0, sizeof d);
    /* The renderer reads PLATREVAMP_UI_SCALE as it comes up, so the setting
     * must be in the environment before it does -- which is why the file is
     * read here and not after the window exists. */
    fd_settings_load(&d.set);
    {
        char buf[8];

        snprintf(buf, sizeof buf, "%d", d.set.ui_scale);
        setenv("PLATREVAMP_UI_SCALE", buf, 0);
    }
    win = SDL_CreateWindow("platrevamp", 0, 0, 0, 0, 0);
    d.ren = SDL_CreateRenderer(win, -1, 0);
    if (d.ren == NULL)
        return 0;               /* no screen to ask on: token or env decide */
    view_ui_gpu_init(&d.gpu);
    if (!view_ui_font_ready(&d.gpu, d.ren, 16))
        fprintf(stderr, "front door: no face to draw text with\n");
    if (art_dir != NULL) {
        d.bg = fd_texture(d.ren, art_dir, "bg.png", &d.bg_w, &d.bg_h);
        d.mark = fd_texture(d.ren, art_dir, "wordmark.png", &d.mark_w,
                            &d.mark_h);
    }
    snprintf(d.user, sizeof d.user, "%s", d.set.user);
    d.remember = d.user[0] != '\0';

    while (!submitted && !want_exit) {
        SDL_Event ev;
        struct fd_rects R;
        struct fd_srects S;
        const char *saved_who = NULL;
        int saved;

        SDL_GetRendererOutputSize(d.ren, &sw, &sh);
        saved = mmo_token_who(who, sizeof who) && d.user[0] != '\0'
                && mmo_token_name_is(who, d.user);
        if (saved)
            saved_who = who;
        fd_layout(&d, sw, sh, saved, &R);
        fd_slayout(sw, sh, &S);

        if (d.on_settings) {
            while (SDL_PollEvent(&ev)) {
                int i;

                if (ev.type == SDL_QUIT) {
                    want_exit = 1;
                } else if (ev.type == SDL_MOUSEBUTTONDOWN) {
                    if (fd_hit(&S.done_b, ev.button.x, ev.button.y)) {
                        d.on_settings = 0;
                        d.set.user[0] = '\0';
                        if (d.remember)
                            snprintf(d.set.user, sizeof d.set.user, "%s",
                                     d.user);
                        fd_settings_save(&d.set);
                    }
                    for (i = 0; i < FD_SROWS; i++) {
                        if (fd_hit(&S.dec[i], ev.button.x, ev.button.y))
                            fd_srow_step(&d.set, i, -1);
                        else if (fd_hit(&S.inc[i], ev.button.x, ev.button.y))
                            fd_srow_step(&d.set, i, +1);
                    }
                } else if (ev.type == SDL_KEYDOWN
                           && ev.key.keysym.sym == SDLK_ESCAPE) {
                    d.on_settings = 0;
                }
            }
            fd_draw_settings(&d, sw, sh, &S);
            continue;
        }

        while (SDL_PollEvent(&ev)) {
            switch (ev.type) {
            case SDL_QUIT:
                want_exit = 1;
                break;
            case SDL_MOUSEBUTTONDOWN:
                if (fd_hit(&R.user_b, ev.button.x, ev.button.y)) {
                    fd_focus(&d, FOCUS_USER);
                } else if (!saved
                           && fd_hit(&R.pass_b, ev.button.x, ev.button.y)) {
                    fd_focus(&d, FOCUS_PASS);
                } else if (fd_hit(&R.rem_b, ev.button.x, ev.button.y)) {
                    d.remember = !d.remember;
                } else if (fd_hit(&R.login_b, ev.button.x, ev.button.y)) {
                    submitted = 1;
                } else if (saved
                           && fd_hit(&R.out_b, ev.button.x, ev.button.y)) {
                    mmo_token_clear();
                } else if (fd_hit(&R.settings_b, ev.button.x, ev.button.y)) {
                    fd_focus(&d, FOCUS_NONE);
                    d.on_settings = 1;
                } else if (fd_hit(&R.exit_b, ev.button.x, ev.button.y)) {
                    want_exit = 1;
                } else {
                    fd_focus(&d, FOCUS_NONE);
                }
                break;
            case SDL_TEXTINPUT:
                if (d.focus == FOCUS_USER)
                    fd_type(d.user, sizeof d.user, ev.text.text);
                else if (d.focus == FOCUS_PASS)
                    fd_type(d.pass, sizeof d.pass, ev.text.text);
                break;
            case SDL_KEYDOWN:
                if (ev.key.keysym.sym == SDLK_BACKSPACE) {
                    char *buf = d.focus == FOCUS_USER ? d.user
                                : d.focus == FOCUS_PASS ? d.pass : NULL;

                    if (buf != NULL && buf[0] != '\0')
                        buf[strlen(buf) - 1] = '\0';
                } else if (ev.key.keysym.sym == SDLK_RETURN) {
                    /* The keyboard's SEND: the name field hands over to the
                     * password; the password (or a saved sign-in) is the
                     * press. */
                    if (d.focus == FOCUS_USER && !saved)
                        fd_focus(&d, FOCUS_PASS);
                    else if (d.focus != FOCUS_NONE)
                        submitted = 1;
                } else if (ev.key.keysym.sym == SDLK_ESCAPE) {
                    fd_focus(&d, FOCUS_NONE);
                }
                break;
            default:
                break;
            }
        }

        /* An empty name cannot be a session; the press just keeps the form. */
        if (submitted && d.user[0] == '\0') {
            submitted = 0;
            fd_focus(&d, FOCUS_USER);
        }

        fd_draw(&d, sw, sh, saved_who, &R);
    }

    fd_focus(&d, FOCUS_NONE);
    d.set.user[0] = '\0';
    if (d.remember)
        snprintf(d.set.user, sizeof d.set.user, "%s", d.user);
    fd_settings_save(&d.set);
    if (d.bg != NULL)
        SDL_DestroyTexture(d.bg);
    if (d.mark != NULL)
        SDL_DestroyTexture(d.mark);
    view_ui_gpu_free(&d.gpu);
    if (want_exit)
        return 1;
    snprintf(user, ucap, "%s", d.user);
    snprintf(pass, pcap, "%s", d.pass);
    return 0;
}
