/* mk_view.c -- the interactive viewer: modelkit view SOURCE [-t TEX] [-a ANIM]...
 *
 * SOURCE may name one G3D file or a whole archive (a NARC on disk or inside a
 * cartridge), in which case PageUp/PageDown walk every model in it. The
 * picture is the same software rasterizer the PNG snapshots use, blitted to an
 * SDL2 window, so what the window shows is what `render` writes and what
 * `export` exports.
 *
 * Without SDL2 the command reports that and exits; everything else in the tool
 * works headless.
 */

#include "mk.h"

#include <math.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#ifndef MK_SDL
int mk_view_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    fprintf(stderr, "modelkit: this build has no window (built without SDL2); use render/export\n");
    return 1;
}
#else
#include <SDL.h>

typedef struct {
    char label[600];
    u8 *bytes;
    size_t len;
} entry;

typedef struct {
    int nent;
    entry *ent;
    int cur;
    mk_g3d g;           /* current file */
    int model;
    mk_g3d tex;         /* external texset */
    int has_tex;
    const char *texSpec;
    /* animations: every one loaded, any kind */
    int nanimFiles;
    mk_g3d *animFiles;
    int nanim;
    const mk_anim **anims;
    int sel[MK_ANM_KINDS];   /* index into anims per kind, -1 none */
    float frame;
    int playing;
    float speed;
    /* camera */
    float yaw, pitch, zoom, panx, pany;
    float center[3], radius;
    int fitted;
    int wire, notex, nolight, bones, help, hud;
    char status[256];
    float statusT;
} viewer;

static void add_entry(viewer *v, const char *label, const u8 *d, size_t n)
{
    v->ent = mk_grow(v->ent, sizeof(entry) * (size_t)(v->nent + 1));
    entry *e = &v->ent[v->nent++];
    snprintf(e->label, sizeof e->label, "%s", label);
    e->bytes = mk_alloc(n);
    memcpy(e->bytes, d, n);
    e->len = n;
}

/* every model a source holds */
static int catalog(viewer *v, const char *spec, char *err, size_t ec)
{
    mk_src s;
    if (mk_src_load(spec, &s, err, ec))
        return -1;
    mk_narc nc;
    if (s.len >= 4 && !memcmp(s.data, "NARC", 4) && !mk_narc_parse(s.data, s.len, &nc)) {
        for (int k = 0; k < nc.count; k++) {
            u8 *own;
            size_t ml;
            const u8 *d = mk_member_g3d(nc.img + nc.off[k], nc.len[k], &ml, &own);
            if (d && ml >= 4 && !memcmp(d, "BMD0", 4)) {
                char lb[600];
                snprintf(lb, sizeof lb, "%s:%d", spec, k);
                add_entry(v, lb, d, ml);
            }
            free(own);
        }
        mk_narc_free(&nc);
    } else
        add_entry(v, spec, s.data, s.len);
    free(s.data);
    if (!v->nent) {
        snprintf(err, ec, "%s holds no models", spec);
        return -1;
    }
    return 0;
}

/* animations from a source: a file, or every member of an archive */
static void load_anims(viewer *v, const char *spec)
{
    char err[512];
    mk_src s;
    if (mk_src_load(spec, &s, err, sizeof err)) {
        mk_warn("%s", err);
        return;
    }
    mk_narc nc;
    int isNarc = s.len >= 4 && !memcmp(s.data, "NARC", 4) && !mk_narc_parse(s.data, s.len, &nc);
    int count = isNarc ? nc.count : 1;
    for (int k = 0; k < count; k++) {
        u8 *own = NULL;
        size_t ml = s.len;
        const u8 *d = isNarc ? mk_member_g3d(nc.img + nc.off[k], nc.len[k], &ml, &own) : s.data;
        mk_g3d g;
        if (d && !mk_g3d_load(d, ml, &g, err, sizeof err)) {
            if (g.nanim) {
                v->animFiles = mk_grow(v->animFiles, sizeof(mk_g3d) * (size_t)(v->nanimFiles + 1));
                v->animFiles[v->nanimFiles++] = g;
            } else
                mk_g3d_free(&g);
        }
        free(own);
    }
    if (isNarc)
        mk_narc_free(&nc);
    free(s.data);
}

static void rebuild_anim_list(viewer *v)
{
    free(v->anims);
    v->anims = NULL;
    v->nanim = 0;
    for (int f = 0; f < v->nanimFiles; f++)
        for (int a = 0; a < v->animFiles[f].nanim; a++) {
            v->anims = mk_grow(v->anims, sizeof(*v->anims) * (size_t)(v->nanim + 1));
            v->anims[v->nanim++] = &v->animFiles[f].anims[a];
        }
    for (int a = 0; a < v->g.nanim; a++) {
        v->anims = mk_grow(v->anims, sizeof(*v->anims) * (size_t)(v->nanim + 1));
        v->anims[v->nanim++] = &v->g.anims[a];
    }
    for (int k = 0; k < MK_ANM_KINDS; k++)
        v->sel[k] = -1;
    /* start with the first of each kind whose name matches the model, else
     * the first of each kind */
    mk_model *m = v->g.nmodel ? &v->g.models[v->model] : NULL;
    for (int pass = 0; pass < 2 && m; pass++)
        for (int i = 0; i < v->nanim; i++) {
            int k = v->anims[i]->kind;
            if (v->sel[k] >= 0)
                continue;
            if (pass == 0 && strcmp(v->anims[i]->name.s, m->name.s))
                continue;
            v->sel[k] = i;
        }
}

static void set_status(viewer *v, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void set_status(viewer *v, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(v->status, sizeof v->status, fmt, ap);
    va_end(ap);
    v->statusT = 3;
}

static int open_entry(viewer *v, int i)
{
    char err[512];
    if (v->g.bytes)
        mk_g3d_free(&v->g);
    if (v->has_tex) {
        mk_g3d_free(&v->tex);
        v->has_tex = 0;
    }
    v->cur = (i % v->nent + v->nent) % v->nent;
    entry *e = &v->ent[v->cur];
    if (mk_g3d_load(e->bytes, e->len, &v->g, err, sizeof err)) {
        set_status(v, "%s: %s", e->label, err);
        return -1;
    }
    v->model = 0;
    if (v->texSpec && v->g.nmodel) {
        if (!mk_texset_pick(v->texSpec, &v->g.models[0], &v->tex, NULL, err, sizeof err))
            v->has_tex = 1;
        else
            set_status(v, "%s", err);
    }
    rebuild_anim_list(v);
    v->frame = 0;
    v->fitted = 0;
    return 0;
}

static const mk_texset *cur_tex(viewer *v)
{
    if (v->has_tex)
        return &v->tex.tex;
    return v->g.has_tex ? &v->g.tex : NULL;
}

static int anim_frames(viewer *v)
{
    int nf = 0;
    for (int k = 0; k < MK_ANM_KINDS; k++)
        if (v->sel[k] >= 0 && v->anims[v->sel[k]]->numFrame > nf)
            nf = v->anims[v->sel[k]]->numFrame;
    return nf;
}

static void build_scene(viewer *v, mk_scene *sc)
{
    mk_model *m = &v->g.models[v->model];
    const mk_texset *ts = cur_tex(v);
    mk_bind_textures(m, ts);
    mk_scene_init(sc, m, ts);
    for (int k = 0; k < MK_ANM_KINDS; k++)
        if (v->sel[k] >= 0) {
            const mk_anim *a = v->anims[v->sel[k]];
            sc->anm[k] = a;
            sc->frame[k] = a->numFrame > 0 ? fmodf(v->frame, (float)a->numFrame) : 0;
        }
}

static void camera(viewer *v, int w, int h, mat4 *view, mat4 *proj)
{
    if (!v->fitted) {
        mk_scene sc;
        build_scene(v, &sc);
        mk_drawlist d;
        mk_render_model(&sc, &d);
        mat4 a, b;
        mk_fit_camera(&d, 0, 0, 1, 1, &a, &b, v->center, &v->radius);
        mk_drawlist_free(&d);
        v->fitted = 1;
    }
    float fov = 0.6f;
    float dist = v->radius / sinf(fov / 2) * v->zoom;
    float c[3] = {v->center[0], v->center[1], v->center[2]};
    /* pan in the view plane */
    float right[3] = {cosf(v->yaw), 0, -sinf(v->yaw)};
    c[0] += right[0] * v->panx * v->radius;
    c[2] += right[2] * v->panx * v->radius;
    c[1] += v->pany * v->radius;
    float eye[3] = {c[0] + dist * cosf(v->pitch) * sinf(v->yaw), c[1] + dist * sinf(v->pitch),
                    c[2] + dist * cosf(v->pitch) * cosf(v->yaw)};
    float up[3] = {0, 1, 0};
    m4_lookat(view, eye, c, up);
    float zn = fmaxf(dist - v->radius * 3, dist * 0.01f);
    m4_perspective(proj, fov, (float)w / (float)h, zn, dist + v->radius * 4);
}

static int mk_export_current(viewer *v, const char *path, char *err, size_t ec)
{
    const mk_anim *list[MK_ANM_KINDS];
    int n = 0;
    for (int k = 0; k < MK_ANM_KINDS; k++)
        if (v->sel[k] >= 0)
            list[n++] = v->anims[v->sel[k]];
    mk_export_opts o = {&v->g, v->model, cur_tex(v), n, list, 30, 1};
    return mk_export_gltf(&o, path, err, ec);
}

static void draw_frame(viewer *v, mk_raster *r)
{
    mk_scene sc;
    build_scene(v, &sc);
    mat4 view, proj;
    camera(v, r->w, r->h, &view, &proj);
    sc.view = view;
    mk_drawlist d;
    mk_render_model(&sc, &d);
    r->wire = v->wire;
    r->notex = v->notex;
    r->nolight = v->nolight;
    mk_raster_clear(r);
    mk_raster_draw(r, &d, sc.tex, &proj);
    mk_model *m = &v->g.models[v->model];
    if (v->bones) {
        int *parent = mk_alloc(sizeof(int) * (size_t)(m->numNode + 1));
        mk_sbc_parents(m, parent, NULL);
        for (int i = 0; i < m->numNode; i++) {
            float o[3] = {0, 0, 0}, a[3], b[3];
            m4_xform(&d.world[i], o, a);
            m4_xform(&view, a, a);
            if (parent[i] >= 0) {
                m4_xform(&d.world[parent[i]], o, b);
                m4_xform(&view, b, b);
                mk_raster_line(r, &proj, a, b, 0xFF00E0FFu);
            }
            float c1[3] = {a[0] - v->radius * 0.01f, a[1], a[2]}, c2[3] = {a[0] + v->radius * 0.01f, a[1], a[2]};
            mk_raster_line(r, &proj, c1, c2, 0xFF40FF40u);
        }
        free(parent);
    }
    if (v->hud) {
        char line[800];
        int y = 8;
        snprintf(line, sizeof line, "%d/%d %s", v->cur + 1, v->nent, v->ent[v->cur].label);
        mk_text(r->rgba, r->w, r->h, 8, y, 2, 0xFFFFFFFFu, line);
        y += 18;
        snprintf(line, sizeof line, "MODEL %d/%d %s: %d NODES %d MATS %d SHAPES %d TRIS%s", v->model + 1,
                 v->g.nmodel, m->name.s, m->numNode, m->numMat, m->numShp, d.npoly,
                 cur_tex(v) ? "" : " (NO TEXTURES)");
        mk_text(r->rgba, r->w, r->h, 8, y, 2, 0xFFC0E0FFu, line);
        y += 18;
        for (int k = 0; k < MK_ANM_KINDS; k++) {
            if (v->sel[k] < 0)
                continue;
            const mk_anim *a = v->anims[v->sel[k]];
            snprintf(line, sizeof line, "%s %s  %d/%d", mk_anm_kind_names[k], a->name.s,
                     a->numFrame ? (int)fmodf(v->frame, (float)a->numFrame) : 0, a->numFrame);
            mk_text(r->rgba, r->w, r->h, 8, y, 2, 0xFF80FFC0u, line);
            y += 18;
        }
        if (v->help) {
            static const char *const h[] = {
                "DRAG ORBIT  RIGHT-DRAG PAN  WHEEL ZOOM  R RESET",
                "PGUP/PGDN MODEL IN ARCHIVE  M NEXT MODEL IN FILE",
                "UP/DOWN ANIMATION  C CLEAR ANIMS  SPACE PLAY",
                "LEFT/RIGHT STEP  [ ] SPEED  HOME FIRST FRAME",
                "W WIRE  T TEXTURES  L LIGHTING  B BONES  F1 HUD",
                "E EXPORT GLB  P SCREENSHOT  H HELP  ESC QUIT"};
            for (int i = 0; i < 6; i++)
                mk_text(r->rgba, r->w, r->h, 8, r->h - 8 - 16 * (6 - i), 2, 0xFFFFE080u, h[i]);
        } else
            mk_text(r->rgba, r->w, r->h, 8, r->h - 22, 2, 0xFFA0A0A0u, "H HELP");
        if (v->statusT > 0)
            mk_text(r->rgba, r->w, r->h, 8, y + 6, 2, 0xFF60FFFFu, v->status);
    }
    mk_drawlist_free(&d);
}

static void safe_name(const char *in, char *out, size_t cap)
{
    snprintf(out, cap, "%s", in);
    for (char *c = out; *c; c++)
        if (*c == '/' || *c == '\\' || *c == ':' || *c == ' ')
            *c = '_';
}

int mk_view_main(int argc, char **argv)
{
    viewer v;
    memset(&v, 0, sizeof v);
    v.zoom = 1;
    v.yaw = 0.6f;
    v.pitch = 0.35f;
    v.playing = 1;
    v.speed = 1;
    v.hud = 1;
    const char *src = NULL, *shot = NULL;
    int frames = 0, keys = 0;
    const char *script = NULL;
    for (int i = 0; i < argc; i++) {
        if (!strcmp(argv[i], "-t") && i + 1 < argc) v.texSpec = argv[++i];
        /* --shot PATH: run a few frames (SDL_VIDEODRIVER=dummy works), save
         * the window's picture and quit; --keys "..." feeds keys first */
        else if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot = argv[++i];
        else if (!strcmp(argv[i], "--keys") && i + 1 < argc) script = argv[++i];
        else if (!strcmp(argv[i], "-a") && i + 1 < argc) load_anims(&v, argv[++i]);
        else src = argv[i];
    }
    if (!src) {
        fprintf(stderr, "usage: modelkit view SOURCE [-t TEX] [-a ANIM|ARCHIVE]...\n");
        return 1;
    }
    char err[512];
    if (catalog(&v, src, err, sizeof err))
        mk_die("%s", err);
    open_entry(&v, 0);
    if (SDL_Init(SDL_INIT_VIDEO) != 0)
        mk_die("SDL: %s", SDL_GetError());
    int W = 1024, H = 768;
    SDL_Window *win = SDL_CreateWindow("modelkit", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, W, H,
                                       SDL_WINDOW_RESIZABLE);
    if (!win)
        mk_die("SDL: %s", SDL_GetError());
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_PRESENTVSYNC);
    if (!ren)
        ren = SDL_CreateRenderer(win, -1, 0);
    SDL_Texture *tx = NULL;
    mk_raster r;
    memset(&r, 0, sizeof r);
    int drag = 0, quit = 0;
    Uint64 last = SDL_GetPerformanceCounter();
    while (!quit) {
        SDL_Event e;
        if (script && script[keys]) {
            /* one scripted key per frame: letters, digits, space, '>' PageDown,
             * '<' PageUp, '^' Up, 'v' Down */
            char ch = script[keys++];
            SDL_Event k;
            memset(&k, 0, sizeof k);
            k.type = SDL_KEYDOWN;
            k.key.keysym.sym = ch == '>' ? SDLK_PAGEDOWN : ch == '<' ? SDLK_PAGEUP :
                               ch == '^' ? SDLK_UP : ch == 'v' ? SDLK_DOWN : (SDL_Keycode)ch;
            SDL_PushEvent(&k);
        }
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT)
                quit = 1;
            else if (e.type == SDL_MOUSEBUTTONDOWN)
                drag = e.button.button;
            else if (e.type == SDL_MOUSEBUTTONUP)
                drag = 0;
            else if (e.type == SDL_MOUSEMOTION && drag) {
                if (drag == SDL_BUTTON_LEFT) {
                    v.yaw -= (float)e.motion.xrel * 0.01f;
                    v.pitch += (float)e.motion.yrel * 0.01f;
                    if (v.pitch > 1.5f) v.pitch = 1.5f;
                    if (v.pitch < -1.5f) v.pitch = -1.5f;
                } else {
                    v.panx -= (float)e.motion.xrel * 0.003f * v.zoom;
                    v.pany += (float)e.motion.yrel * 0.003f * v.zoom;
                }
            } else if (e.type == SDL_MOUSEWHEEL) {
                v.zoom *= e.wheel.y > 0 ? 0.9f : 1.1f;
            } else if (e.type == SDL_KEYDOWN) {
                SDL_Keycode k = e.key.keysym.sym;
                int nf = anim_frames(&v);
                switch (k) {
                case SDLK_ESCAPE: quit = 1; break;
                case SDLK_PAGEDOWN: open_entry(&v, v.cur + 1); break;
                case SDLK_PAGEUP: open_entry(&v, v.cur - 1); break;
                case SDLK_m:
                    if (v.g.nmodel > 1) {
                        v.model = (v.model + 1) % v.g.nmodel;
                        v.fitted = 0;
                    }
                    break;
                case SDLK_UP: case SDLK_DOWN: {
                    if (!v.nanim)
                        break;
                    /* walk the whole list; the chosen one takes its kind's slot */
                    static int cursor = -1;
                    cursor = (cursor + (k == SDLK_UP ? 1 : -1) + v.nanim) % v.nanim;
                    v.sel[v.anims[cursor]->kind] = cursor;
                    v.frame = 0;
                    set_status(&v, "%s %s", mk_anm_kind_names[v.anims[cursor]->kind], v.anims[cursor]->name.s);
                    break;
                }
                case SDLK_c:
                    for (int i = 0; i < MK_ANM_KINDS; i++)
                        v.sel[i] = -1;
                    break;
                case SDLK_SPACE: v.playing = !v.playing; break;
                case SDLK_RIGHT: v.playing = 0; v.frame = nf ? fmodf(floorf(v.frame) + 1, (float)nf) : 0; break;
                case SDLK_LEFT: v.playing = 0; v.frame = nf ? fmodf(floorf(v.frame) - 1 + (float)nf, (float)nf) : 0; break;
                case SDLK_HOME: v.frame = 0; break;
                case SDLK_LEFTBRACKET: v.speed *= 0.5f; break;
                case SDLK_RIGHTBRACKET: v.speed *= 2; break;
                case SDLK_w: v.wire = !v.wire; break;
                case SDLK_t: v.notex = !v.notex; break;
                case SDLK_l: v.nolight = !v.nolight; break;
                case SDLK_b: v.bones = !v.bones; break;
                case SDLK_h: v.help = !v.help; break;
                case SDLK_F1: v.hud = !v.hud; break;
                case SDLK_r: v.zoom = 1; v.yaw = 0.6f; v.pitch = 0.35f; v.panx = v.pany = 0; break;
                case SDLK_e: {
                    char nm[256], path[300];
                    safe_name(v.g.models[v.model].name.s, nm, sizeof nm);
                    snprintf(path, sizeof path, "%s.glb", nm);
                    if (mk_export_current(&v, path, err, sizeof err))
                        set_status(&v, "EXPORT FAILED: %s", err);
                    else
                        set_status(&v, "WROTE %s", path);
                    break;
                }
                case SDLK_p: {
                    char nm[256], path[300];
                    safe_name(v.g.models[v.model].name.s, nm, sizeof nm);
                    snprintf(path, sizeof path, "%s_%d.png", nm, (int)v.frame);
                    int hud = v.hud;
                    v.hud = 0;
                    draw_frame(&v, &r);
                    v.hud = hud;
                    if (mk_png_write(path, r.rgba, r.w, r.h))
                        set_status(&v, "SCREENSHOT FAILED");
                    else
                        set_status(&v, "WROTE %s", path);
                    break;
                }
                default: break;
                }
            }
        }
        Uint64 now = SDL_GetPerformanceCounter();
        float dt = (float)(now - last) / (float)SDL_GetPerformanceFrequency();
        last = now;
        if (v.statusT > 0)
            v.statusT -= dt;
        int nf = anim_frames(&v);
        if (v.playing && nf > 0)
            v.frame = fmodf(v.frame + dt * 30 * v.speed, (float)nf);
        SDL_GetWindowSize(win, &W, &H);
        if (W < 64) W = 64;
        if (H < 64) H = 64;
        if (r.w != W || r.h != H) {
            mk_raster_free(&r);
            mk_raster_init(&r, W, H);
            if (tx)
                SDL_DestroyTexture(tx);
            tx = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, W, H);
        }
        if (v.g.nmodel)
            draw_frame(&v, &r);
        if (shot && ++frames >= 3 && (!script || !script[keys])) {
            if (mk_png_write(shot, r.rgba, r.w, r.h))
                mk_die("cannot write %s", shot);
            printf("%s: %dx%d, %s\n", shot, r.w, r.h, v.status[0] ? v.status : "ok");
            quit = 1;
        }
        SDL_UpdateTexture(tx, NULL, r.rgba, W * 4);
        SDL_RenderClear(ren);
        SDL_RenderCopy(ren, tx, NULL, NULL);
        SDL_RenderPresent(ren);
        char title[800];
        snprintf(title, sizeof title, "modelkit - %s", v.ent[v.cur].label);
        SDL_SetWindowTitle(win, title);
    }
    mk_raster_free(&r);
    if (tx)
        SDL_DestroyTexture(tx);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
#endif
