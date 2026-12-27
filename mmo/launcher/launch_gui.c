/* launch_gui.c — the front door as the retail login screen.
 *
 * origin: retail | launch_gui_logingui — login-window widget tree and
 * strings 1000–1002, 1008–1009, 1025 from 31914 rF0 / strings_en.xml /
 * main-widgets.xml logingui. Art is original; theme PNGs are not shipped.
 *
 * raylib draws; raygui is the widgets. The face is a full-window picture, the
 * wordmark, a small centered PLAY frame (PLAY, Saved games, Play online) and
 * Settings / Exit on the right rail. The game is offline; Play online opens
 * logingui's LOGIN frame (username and password side by side, Remember Me,
 * LOGIN) in the same place. Everything else lives behind Settings. Browse is
 * a file list in this window.
 */

#include "launch_gui.h"
#include "battle3dcompose.h"
#include "launch_hand.h"

#include "host_rules.h"
#include "launch_plan.h"
#include "token.h"
#include "soundcompose.h"

#include <dirent.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "endpoint.h" /* platrevamp_dev_env, for the screenshot the suite takes */
#include "platform.h"

#include "raylib.h"
#include "rlgl.h" /* rlGetProcAddress, to ask GL what draws here */

#if defined(PLATREVAMP_HANDHELD)
/* raygui takes the pad's lower button for a click, by its place. There it is
 * B, and the pad is launch_hand.c's to read. */
#define GUI_BUTTON_DOWN     IsMouseButtonDown(MOUSE_LEFT_BUTTON)
#define GUI_BUTTON_PRESSED  IsMouseButtonPressed(MOUSE_LEFT_BUTTON)
#define GUI_BUTTON_RELEASED IsMouseButtonReleased(MOUSE_LEFT_BUTTON)
#endif
#define RAYGUI_IMPLEMENTATION
#include "raygui.h"

#if defined(PLATREVAMP_HANDHELD)
/* Every control the pages draw, told to the D-pad as it is drawn. The text
 * boxes are not: there is nothing on a handheld to type with. */
static void mark(Rectangle r, int list)
{
    if (GuiGetState() != STATE_DISABLED)
        hand_mark(r, list);
}

static int marked_button(Rectangle r, const char *text)
{
    mark(r, 0);
    return GuiButton(r, text);
}

static int marked_check(Rectangle r, const char *text, bool *on)
{
    mark(r, 0);
    return GuiCheckBox(r, text, on);
}

static int marked_combo(Rectangle r, const char *text, int *active)
{
    mark(r, 0);
    return GuiComboBox(r, text, active);
}

static int marked_spinner(Rectangle r, const char *text, int *v, int lo,
                          int hi, bool edit)
{
    float w = (float)GuiGetStyle(VALUEBOX, SPINNER_BUTTON_WIDTH);

    mark((Rectangle){ r.x, r.y, w, r.height }, 0);
    mark((Rectangle){ r.x + r.width - w, r.y, w, r.height }, 0);
    return GuiSpinner(r, text, v, lo, hi, edit);
}

static int marked_group(Rectangle r, const char *text, int *active)
{
    Rectangle one = r;
    const char *c;

    for (c = text; c != NULL; c = strchr(c, ';')) {
        c += *c == ';';
        mark(one, 0);
        one.x += r.width + (float)GuiGetStyle(TOGGLE, GROUP_PADDING);
    }
    return GuiToggleGroup(r, text, active);
}

static int marked_list(Rectangle r, char **text, int n, int *scroll,
                       int *active, int *focus)
{
    if (n > 0)
        mark(r, 4 | (*active > 0 ? 1 : 0) | (*active < n - 1 ? 2 : 0));
    return GuiListViewEx(r, text, n, scroll, active, focus);
}

#define GuiButton      marked_button
#define GuiCheckBox    marked_check
#define GuiComboBox    marked_combo
#define GuiSpinner     marked_spinner
#define GuiToggleGroup marked_group
#define GuiListViewEx  marked_list
#endif

#define WIN_W 1024
#define WIN_H 640

#define BROWSE_MAX 256
#define BROWSE_NAME 256

enum {
    ED_USER = 0,
    ED_PASS,
    ED_ROM,
    ED_ROM_HG,
    ED_ROM_BW,
    ED_ROM_XY,
    ED_N
};

enum {
    VIEW_LOGIN = 0,
    VIEW_SETTINGS,
    VIEW_GRAPHICS,
    VIEW_CONTROLS,
    VIEW_BROWSE,
    VIEW_RESTORE,
    VIEW_ONLINE
};

static const char *const layout_opts = "smart;stacked;wide;fill";
static const char *const filter_opts = "nearest;linear;scale2x";
static const char *const fit_opts    = "fit to window;integer;stretch";
static const char *const button_opts = "normal;start-is-x;l-is-a";
/* The launch_plan soundtrack enum, in its order, spelled the way the
 * cartridges are named on the box (mmo/data/CARTRIDGES' slot names). */
static const char *const soundtrack_opts = "Platinum;Heart Gold;Black & White";
/* The three 3D resolutions, in step order from MMO_LAUNCH_HD3D_MIN up. The
 * multiplier behind each one is the plan's business, not the panel's. */
static const char *const hd3d_opts   = "SD;HD;ULTRA";
/* The overworld's tick rate: the console's 30, or once a vblank. */
static const char *const field_hz_opts = "30 fps (console);60 fps";
/* The launch_plan light enum, in its order. */
static const char *const light_opts = "DS (vanilla);per pixel;per pixel + shadows";
static const char *const scale_opts  = "auto;1x;2x;3x;4x;5x;6x;7x;8x";
static const char *const viewport_names[] = {
    "auto", "native", "16:9", "16:10", "4:3"
};
#define VIEWPORT_NAMED 5

struct place {
    char label[32];
    char dir[MMO_LAUNCH_PATH];
};

struct browse {
    int  on;
    int  back;                  /* the view to return to when it closes */
    char dir[MMO_LAUNCH_PATH];
    char names[BROWSE_MAX][BROWSE_NAME];
    char *ptr[BROWSE_MAX];
    int  kind[BROWSE_MAX];      /* 0 up, 1 dir, 2 file */
    int  n;
    int  scroll;
    int  active;
    int  focus;
    /* A second click on the row already under the cursor opens it, which is
     * what every other file window on the machine does. */
    double click_at;
    int    click_row;
    struct place places[5];
    int    nplaces;
    /* Whether this folder is one the game could start from, in words. */
    char note[192];
    int  note_ok;
};

static struct browse br;

/*
 * A bitmap face only looks like itself at the size it was baked at. One
 * 16px atlas drawn at 12 for the picture credit and 13 for an error is a
 * smear -- the two lines nobody can afford to squint at -- and one 22px
 * atlas stretched to 42 blurs the wordmark fallback with it. So bake an
 * atlas per size the window actually asks for, on demand, and keep it for
 * the run. Eight sizes is more than this face has, at each of three zooms.
 */
#define FONT_CACHE_MAX 24

/* How much larger than laid out the page is drawn: 1 on a desktop, more on a
 * handheld's small screen (launch_hand.h). The layout, the mouse and every
 * size below are in the page's own units; only the glyphs are baked at what
 * they come to on the glass. */
static float ui_zoom = 1.0f;

static char  font_face[2][512];
static Font  font_bake[2][FONT_CACHE_MAX];
static int   font_bake_px[2][FONT_CACHE_MAX];
static int   font_bake_n[2];
static float font_scale = 1.0f;
static int   have_font;

/*
 * Two faces at one nominal size are not one size on the page. DejaVu, which
 * this window was laid out against, puts a capital at 0.64 of the em; Segoe
 * UI, which is what Windows hands us, puts it at 0.53. Same 15, a fifth
 * smaller, and the lines that were already the smallest are the ones that
 * lose it. So measure the face and ask for the pixels that give the letter
 * the height the layout meant, never fewer.
 */
#define FACE_CAP 0.64f

static void face_metrics(void)
{
    Font probe;
    float cap;

    font_scale = 1.0f;
    if (!have_font)
        return;
    probe = LoadFontEx(font_face[0], 64, NULL, 0);
    if (probe.texture.id == 0)
        return;
    cap = probe.recs[GetGlyphIndex(probe, 'H')].height / 64.0f;
    UnloadFont(probe);
    if (cap > 0.05f && cap < FACE_CAP) {
        font_scale = FACE_CAP / cap;
        /* A face this far from the layout's is a face we have measured
         * wrong; growing the type past a quarter would break rows before it
         * fixed anything. */
        if (font_scale > 1.25f)
            font_scale = 1.25f;
    }
}

/* The nominal size a caller asks for, in the pixels this face needs to draw
 * it that big. */
static int ui_px(float size)
{
    return (int)(size * font_scale + 0.5f);
}

static Font ui_font(int bold, int px)
{
    Font f;
    int i;

    if (!have_font)
        return GetFontDefault();
    px = (int)((float)px * ui_zoom + 0.5f);
    if (bold != 0 && font_face[1][0] == '\0')
        bold = 0;
    for (i = 0; i < font_bake_n[bold]; i++)
        if (font_bake_px[bold][i] == px)
            return font_bake[bold][i];
    if (font_bake_n[bold] >= FONT_CACHE_MAX)
        return font_bake[bold][0];
    f = LoadFontEx(font_face[bold], px, NULL, 0);
    if (f.texture.id == 0)
        return font_bake_n[bold] > 0 ? font_bake[bold][0] : GetFontDefault();
    /* Drawn one atlas texel to one pixel, so point sampling is the sharp
     * choice here; bilinear would only put the blur back. Zoomed, the two
     * can be a fraction apart, and points then lose a row of a letter. */
    SetTextureFilter(f.texture, ui_zoom > 1.0f ? TEXTURE_FILTER_BILINEAR
                                               : TEXTURE_FILTER_POINT);
    i = font_bake_n[bold]++;
    font_bake_px[bold][i] = px;
    font_bake[bold][i] = f;
    return f;
}

/*
 * Every line of text in this window goes through these three, so the atlas
 * that was baked and the size it is drawn at can never come apart -- which
 * is the bug this whole arrangement exists to close. `size` is nominal: the
 * face correction and the bake are theirs to do.
 */
static Vector2 text_dim(int bold, const char *s, float size)
{
    int px = ui_px(size);

    return MeasureTextEx(ui_font(bold, px), s, (float)px, 1.0f);
}

/* The page's size in its own units. */
static int gui_w(void)
{
    return (int)((float)GetScreenWidth() / ui_zoom);
}

static int gui_h(void)
{
    return (int)((float)GetScreenHeight() / ui_zoom);
}

static void gui_begin(void)
{
    BeginDrawing();
    if (ui_zoom > 1.0f)
        BeginMode2D((Camera2D){ .zoom = ui_zoom });
}

static void gui_end(void)
{
    if (ui_zoom > 1.0f)
        EndMode2D();
    EndDrawing();
}

/* Glyphs land on whole pixels or they sample between two of them, which is
 * the other half of a soft line of small type. */
static void text_at(int bold, const char *s, float x, float y, float size,
                    Color c)
{
    int px = ui_px(size);

    DrawTextEx(ui_font(bold, px), s,
               (Vector2){ floorf(x * ui_zoom + 0.5f) / ui_zoom,
                          floorf(y * ui_zoom + 0.5f) / ui_zoom }, (float)px,
               1.0f, c);
}

/* Over the picture a colour is not enough on its own: a bright sky takes a
 * pale grey line with it. One dark pixel behind the glyphs is what keeps a
 * credit or an error readable wherever the art happens to be light. */
static void text_over_art(int bold, const char *s, float x, float y,
                          float size, Color c)
{
    Color sh = { 0, 0, 0, (unsigned char)(c.a > 200 ? 200 : c.a) };

    text_at(bold, s, x + 1.0f, y + 1.0f, size, sh);
    text_at(bold, s, x, y, size, c);
}

/* The top of the tree, where ".." has nowhere left to go: "/" here, and a
 * drive letter's own root ("C:\\") on Windows. */
static int at_root(const char *dir)
{
    if (dir[0] == '/' && dir[1] == '\0')
        return 1;
    return dir[0] != '\0' && dir[1] == ':' && dir[2] != '\0' && dir[3] == '\0';
}

static void parent_dir(char *dir, size_t cap)
{
    char *slash;

    (void)cap;
    if (at_root(dir))
        return;
    slash = (char *)mmo_plat_last_sep(dir);
    if (slash == NULL)
        return;
    if (slash == dir || (slash == dir + 2 && dir[1] == ':'))
        slash[1] = '\0';
    else
        *slash = '\0';
}

static int join_path(char *out, size_t cap, const char *dir, const char *name)
{
    if (at_root(dir))
        return snprintf(out, cap, "%s%s", dir, name);
    return snprintf(out, cap, "%s%s%s", dir, mmo_plat_sep(), name);
}

static int is_nds(const char *name)
{
    size_t L = strlen(name);

    return L >= 4 && strcasecmp(name + L - 4, ".nds") == 0;
}

/* Folders first and then names, both without regard to case: a list in
 * readdir order is a list nobody can find anything in. */
static int name_before(const char *a, int ka, const char *b, int kb)
{
    if (ka != kb)
        return ka < kb;
    return strcasecmp(a, b) < 0;
}

/*
 * The `rom/` the game program resolves on its own, as a folder. This is the
 * one place a cartridge has to be for a launch to work without naming it, so
 * it is where Browse starts and the first place it offers.
 */
static int game_rom_dir(char *out, size_t cap)
{
    char exe[MMO_LAUNCH_PATH];
    char port[MMO_LAUNCH_PATH], view[MMO_LAUNCH_PATH];
    char rom[MMO_LAUNCH_PATH];
    struct stat st;

    if (mmo_plat_exe_path(exe, sizeof exe) != 0)
        snprintf(exe, sizeof exe, "platrevamp-launch");
    mmo_launch_paths(exe, port, sizeof port, view, sizeof view,
                     rom, sizeof rom);
    if (rom[0] == '\0')
        return -1;
    snprintf(out, cap, "%s", rom);
    parent_dir(out, cap);
    return out[0] != '\0' && stat(out, &st) == 0 && S_ISDIR(st.st_mode)
        ? 0 : -1;
}

/* What this folder means to the game, said in the words the check itself
 * uses so the browse window and a refused launch never disagree. */
static void browse_note(void)
{
    char romfile[MMO_LAUNCH_PATH];
    char other[MMO_LAUNCH_PATH];

    if (mmo_launch_rom_file(br.dir, romfile, sizeof romfile) == 0) {
        const char *base = mmo_plat_last_sep(romfile);
        int hg = mmo_launch_cart_scan(br.dir, MMO_LAUNCH_CART_HEARTGOLD,
                                      other, sizeof other);
        int bw = mmo_launch_cart_scan(br.dir, MMO_LAUNCH_CART_BLACK,
                                      other, sizeof other);

        /* The folder can be chosen on Platinum alone; the footer says what
         * is still missing, in the check's own words. */
        if (hg && bw)
            snprintf(br.note, sizeof br.note,
                     "Platinum, Heart Gold and Black are here -- Use this folder");
        else
            snprintf(br.note, sizeof br.note,
                     "%s is here, no %s beside it -- Use this folder",
                     base != NULL ? base + 1 : romfile,
                     !hg && !bw ? "Heart Gold or Black"
                                : !hg ? "Heart Gold" : "Black");
        br.note_ok = 1;
        return;
    }
    snprintf(br.note, sizeof br.note,
             "no Platinum image here -- open a folder, or pick a .nds below");
    br.note_ok = 0;
}

static void browse_load(void)
{
    DIR *d;
    struct dirent *de;
    struct stat st;
    char path[MMO_LAUNCH_PATH];
    int n = 0, i;

    if (!at_root(br.dir)) {
        snprintf(br.names[n], BROWSE_NAME, "[ .. ]");
        br.kind[n++] = 0;
    }
    d = opendir(br.dir);
    if (d != NULL) {
        while ((de = readdir(d)) != NULL && n < BROWSE_MAX) {
            if (de->d_name[0] == '.')
                continue;
            if (join_path(path, sizeof path, br.dir, de->d_name) >= (int)sizeof path)
                continue;
            if (stat(path, &st) != 0)
                continue;
            if (S_ISDIR(st.st_mode)) {
                snprintf(br.names[n], BROWSE_NAME, "%s/", de->d_name);
                br.kind[n++] = 1;
                continue;
            }
            if (!S_ISREG(st.st_mode) || !is_nds(de->d_name))
                continue;
            snprintf(br.names[n], BROWSE_NAME, "%s", de->d_name);
            br.kind[n++] = 2;
        }
        closedir(d);
    }
    /* An insertion sort over at most BROWSE_MAX names, which is a folder
     * listing and not a data structure worth more than this. */
    for (i = 1; i < n; i++) {
        char name[BROWSE_NAME];
        int kind = br.kind[i];
        int j = i - 1;

        snprintf(name, sizeof name, "%s", br.names[i]);
        while (j >= 0 && br.kind[j] != 0 &&
               name_before(name, kind, br.names[j], br.kind[j])) {
            snprintf(br.names[j + 1], BROWSE_NAME, "%s", br.names[j]);
            br.kind[j + 1] = br.kind[j];
            j--;
        }
        snprintf(br.names[j + 1], BROWSE_NAME, "%s", name);
        br.kind[j + 1] = kind;
    }
    for (i = 0; i < n; i++)
        br.ptr[i] = br.names[i];
    br.n = n;
    br.active = -1;
    br.focus = -1;
    br.scroll = 0;
    br.click_row = -1;
    /* If the image this build wants is in here, start on it: folders sort
     * first, so the one file a player came for would otherwise be off the
     * bottom of a long listing. */
    for (i = 0; i < n; i++)
        if (br.kind[i] == 2 && strcasecmp(br.names[i], MMO_LAUNCH_ROM_NAME) == 0)
            br.active = i;
    browse_note();
}

static void browse_go(const char *dir)
{
    snprintf(br.dir, sizeof br.dir, "%s", dir);
    browse_load();
}

/* The two or three folders a player's cartridge is actually in, as buttons:
 * their home, the roms folder this install drops images into, and the engine
 * tree's own build output. Typing any of them is what this replaces. */
static void browse_places(const mmo_launch_settings *s)
{
    struct stat st;
    char buf[MMO_LAUNCH_PATH];
    const char *eng = getenv("ENGINE_DIR");
    int n = 0;

    if (mmo_plat_home(buf, sizeof buf) == 0 && stat(buf, &st) == 0) {
        snprintf(br.places[n].label, sizeof br.places[n].label, "Home");
        snprintf(br.places[n].dir, sizeof br.places[n].dir, "%s", buf);
        n++;
    }
    if (game_rom_dir(buf, sizeof buf) == 0) {
        snprintf(br.places[n].label, sizeof br.places[n].label, "Game rom");
        snprintf(br.places[n].dir, sizeof br.places[n].dir, "%s", buf);
        n++;
    }
    {
        char exe[MMO_LAUNCH_PATH];

        if (mmo_plat_exe_path(exe, sizeof exe) != 0)
            snprintf(exe, sizeof exe, "platrevamp-launch");
        mmo_launch_roms_dir(exe, buf, sizeof buf);
    }
    if (buf[0] != '\0' && stat(buf, &st) == 0 && S_ISDIR(st.st_mode)) {
        snprintf(br.places[n].label, sizeof br.places[n].label, "Roms folder");
        snprintf(br.places[n].dir, sizeof br.places[n].dir, "%s", buf);
        n++;
    }
    if (eng != NULL && eng[0] != '\0') {
        snprintf(buf, sizeof buf, "%s/build/rom", eng);
        if (stat(buf, &st) == 0 && S_ISDIR(st.st_mode)) {
            snprintf(br.places[n].label, sizeof br.places[n].label, "Engine build");
            snprintf(br.places[n].dir, sizeof br.places[n].dir, "%s", buf);
            n++;
        }
    }
    if (s->rom[0] != '\0' && n < (int)(sizeof br.places / sizeof br.places[0])) {
        int i, dup = 0;

        snprintf(buf, sizeof buf, "%s", s->rom);
        if (stat(buf, &st) != 0 || !S_ISDIR(st.st_mode))
            parent_dir(buf, sizeof buf);
        /* The chosen ROM usually IS the game's own rom/, and two buttons on
         * the same folder is a row that reads as a mistake. */
        for (i = 0; i < n; i++)
            if (strcmp(br.places[i].dir, buf) == 0)
                dup = 1;
        if (!dup && buf[0] != '\0' && stat(buf, &st) == 0) {
            snprintf(br.places[n].label, sizeof br.places[n].label, "Current");
            snprintf(br.places[n].dir, sizeof br.places[n].dir, "%s", buf);
            n++;
        }
    }
    br.nplaces = n;
}

static void browse_open(const mmo_launch_settings *s, int back)
{
    struct stat st;
    char home[MMO_LAUNCH_PATH];
    const char *eng = getenv("ENGINE_DIR");

    br.dir[0] = '\0';
    if (s->rom[0] != '\0') {
        if (stat(s->rom, &st) == 0 && S_ISDIR(st.st_mode))
            snprintf(br.dir, sizeof br.dir, "%s", s->rom);
        else {
            snprintf(br.dir, sizeof br.dir, "%s", s->rom);
            parent_dir(br.dir, sizeof br.dir);
        }
    }
    if (br.dir[0] == '\0' && game_rom_dir(br.dir, sizeof br.dir) != 0)
        br.dir[0] = '\0';
    if (br.dir[0] == '\0' && eng != NULL && eng[0] != '\0') {
        snprintf(br.dir, sizeof br.dir, "%s/build/rom", eng);
        if (stat(br.dir, &st) != 0)
            br.dir[0] = '\0';
    }
    if (br.dir[0] == '\0' && mmo_plat_home(home, sizeof home) == 0)
        snprintf(br.dir, sizeof br.dir, "%s", home);
    if (br.dir[0] == '\0')
        snprintf(br.dir, sizeof br.dir, "%s", mmo_plat_sep());
    br.on = 1;
    br.back = back;
    browse_places(s);
    browse_load();
}

/* Enter a folder, or take a file as the ROM. */
static void browse_pick(mmo_launch_settings *s, int idx)
{
    char path[MMO_LAUNCH_PATH];

    if (idx < 0 || idx >= br.n)
        return;
    if (br.kind[idx] == 0) {
        parent_dir(br.dir, sizeof br.dir);
        browse_load();
        return;
    }
    if (br.kind[idx] == 1) {
        char name[BROWSE_NAME];

        snprintf(name, sizeof name, "%s", br.names[idx]);
        name[strlen(name) - 1] = '\0'; /* drop trailing / */
        if (join_path(path, sizeof path, br.dir, name) < (int)sizeof path)
            browse_go(path);
        return;
    }
    if (join_path(path, sizeof path, br.dir, br.names[idx]) < (int)sizeof path) {
        snprintf(s->rom, sizeof s->rom, "%s", path);
        br.on = 0;
    }
}

/*
 * One line about the ROM: what it is when it works, and what is wrong when it
 * does not. The words are mmo_launch_check's own, so this line, the browse
 * window and a refused launch never say three different things.
 */
/* LOGIN was pressed with a cartridge missing; cleared once they are all
 * there. */
static int rom_warn;

/*
 * Asked every frame by the login screen and the settings panel, and answering
 * it opens two cartridge headers and scans the folder, opening every .nds in
 * it. At sixty frames a second that was a tenth of the idle front door's CPU
 * on Windows, most of it in the filesystem and the antivirus filter under it
 * (measured 2026-10-02, `windows/dev.sh trace hot`). So the answer is kept,
 * and asked again when one of the three paths changes or a second has passed:
 * a cartridge copied into the folder still turns the line green unprompted.
 */
static int rom_status(const mmo_launch_settings *s, char *out, size_t cap)
{
    static char last_rom[MMO_LAUNCH_PATH], last_hg[MMO_LAUNCH_PATH],
                last_bw[MMO_LAUNCH_PATH];
    static char last_why[220];
    static int last_ok = -1;
    static double checked;
    double now = GetTime();
    mmo_launch_roms roms;
    char err[220];
    const char *base;

    if (s->rom[0] == '\0') {
        snprintf(out, cap, "No cartridges chosen yet -- Play needs Platinum,"
                           " Heart Gold and Black");
        return 0;
    }
    if (last_ok >= 0 && now - checked < 1.0 && strcmp(s->rom, last_rom) == 0
        && strcmp(s->rom_hg, last_hg) == 0 && strcmp(s->rom_bw, last_bw) == 0) {
        snprintf(out, cap, "%s", last_why);
        return last_ok;
    }
    checked = now;
    snprintf(last_rom, sizeof last_rom, "%s", s->rom);
    snprintf(last_hg, sizeof last_hg, "%s", s->rom_hg);
    snprintf(last_bw, sizeof last_bw, "%s", s->rom_bw);
    if (mmo_launch_roms_resolve(s, &roms, err, sizeof err) != 0) {
        snprintf(last_why, sizeof last_why, "%s", err);
        last_ok = 0;
    } else {
        base = mmo_plat_last_sep(roms.platinum);
        snprintf(last_why, sizeof last_why, "Platinum, Heart Gold and Black ready: %s",
                 base != NULL ? base + 1 : roms.platinum);
        last_ok = 1;
    }
    snprintf(out, cap, "%s", last_why);
    return last_ok;
}

/*
 * The host's own file window first, this one only when the machine has
 * none. On Windows that is always the system dialog; on a Linux desktop it
 * is zenity or kdialog; on a bare box (this repo's own test host is one)
 * there is nothing, and the list below is the whole answer rather than a
 * Browse button that does nothing.
 *
 * Returns the view to show next.
 */
static int rom_browse(mmo_launch_settings *s, int back)
{
    char start[MMO_LAUNCH_PATH];
    char chosen[MMO_LAUNCH_PATH];
    struct stat st;
    int rc;

    start[0] = '\0';
    if (s->rom[0] != '\0') {
        snprintf(start, sizeof start, "%s", s->rom);
        if (stat(start, &st) != 0 || !S_ISDIR(st.st_mode))
            parent_dir(start, sizeof start);
    }
    rc = mmo_plat_pick_file("Choose a Nintendo DS ROM",
                            start[0] != '\0' ? start : NULL,
                            "Nintendo DS ROM", "*.nds",
                            chosen, sizeof chosen);
    if (rc == 0) {
        snprintf(s->rom, sizeof s->rom, "%s", chosen);
        return back;
    }
    if (rc == 1)
        return back;
    browse_open(s, back);
    return VIEW_BROWSE;
}

/* The two other cartridge slots' Browse. No list-window fallback here:
 * that window is built around the Platinum row, and a box with no file
 * dialog still takes a typed path. */
static void slot_browse(mmo_launch_settings *s, int slot)
{
    char start[MMO_LAUNCH_PATH];
    char chosen[MMO_LAUNCH_PATH];
    char *dst = slot == 1 ? s->rom_hg : s->rom_bw;
    struct stat st;
    int rc;

    start[0] = '\0';
    if (dst[0] != '\0')
        snprintf(start, sizeof start, "%s", dst);
    else if (s->rom[0] != '\0')
        snprintf(start, sizeof start, "%s", s->rom);
    if (start[0] != '\0' && (stat(start, &st) != 0 || !S_ISDIR(st.st_mode)))
        parent_dir(start, sizeof start);
    rc = mmo_plat_pick_file(slot == 1 ? "Choose your Heart Gold cartridge"
                                      : "Choose your Black or White cartridge",
                            start[0] != '\0' ? start : NULL,
                            "Nintendo DS ROM", "*.nds",
                            chosen, sizeof chosen);
    if (rc == 0)
        snprintf(dst, sizeof s->rom_hg, "%s", chosen);
}

/* The X/Y slot's Browse: a 3DS image, not a DS one. */
static void xy_browse(mmo_launch_settings *s)
{
    char start[MMO_LAUNCH_PATH];
    char chosen[MMO_LAUNCH_PATH];
    struct stat st;

    start[0] = '\0';
    if (s->rom_xy[0] != '\0')
        snprintf(start, sizeof start, "%s", s->rom_xy);
    else if (s->rom[0] != '\0')
        snprintf(start, sizeof start, "%s", s->rom);
    if (start[0] != '\0' && (stat(start, &st) != 0 || !S_ISDIR(st.st_mode)))
        parent_dir(start, sizeof start);
    if (mmo_plat_pick_file("Choose your Pokemon X or Y (decrypted)",
                           start[0] != '\0' ? start : NULL, "Nintendo 3DS image",
#ifdef _WIN32
                           "*.3ds;*.cci;*.cxi",
#else
                           "*.3ds *.cci *.cxi",
#endif
                           chosen, sizeof chosen) == 0)
        snprintf(s->rom_xy, sizeof s->rom_xy, "%s", chosen);
}

/* What the X/Y slot holds, said under its row. Opening a 3DS image reads its
 * headers and RomFS tables, so the answer is kept until the path changes
 * rather than asked every frame. */
static int xy_status(const mmo_launch_settings *s, char *out, size_t cap)
{
    static char path[MMO_LAUNCH_PATH] = "\x01";
    static char why[160];
    static int ok;

    if (strcmp(path, s->rom_xy) != 0) {
        snprintf(path, sizeof path, "%s", s->rom_xy);
        ok = mmo_battle3dcompose_identify(s->rom_xy, why, sizeof why);
        if (ok)
            snprintf(why + strlen(why), sizeof why - strlen(why), " read");
    }
    snprintf(out, cap, "%s", why);
    return ok;
}

static int find_res(char *out, size_t cap, const char *name)
{
    char exe[512];
    const char *suffix[] = {
        "/../res/launcher/",
        "/res/launcher/",
        "/../share/platrevamp/launcher/",
        NULL
    };
    int i;

    if (mmo_plat_exe_path(exe, sizeof exe) != 0)
        return -1;
    {
        char *slash = (char *)mmo_plat_last_sep(exe);

        if (slash != NULL)
            *slash = '\0';
    }
    for (i = 0; suffix[i] != NULL; i++) {
        snprintf(out, cap, "%s%s%s", exe, suffix[i], name);
        if (FileExists(out))
            return 0;
    }
    return -1;
}

static Texture2D load_res(const char *name)
{
    char path[768];

    if (find_res(path, sizeof path, name) == 0)
        return LoadTexture(path);
    return (Texture2D){ 0 };
}

static void cover_texture(Texture2D tex, int sw, int sh)
{
    float sx, sy, sc, dw, dh, dx, dy;

    if (tex.id == 0 || tex.width <= 0 || tex.height <= 0)
        return;
    sx = (float)sw / (float)tex.width;
    sy = (float)sh / (float)tex.height;
    sc = sx > sy ? sx : sy;
    dw = (float)tex.width * sc;
    dh = (float)tex.height * sc;
    dx = ((float)sw - dw) * 0.5f;
    dy = ((float)sh - dh) * 0.5f;
    DrawTexturePro(tex,
                   (Rectangle){ 0, 0, (float)tex.width, (float)tex.height },
                   (Rectangle){ dx, dy, dw, dh },
                   (Vector2){ 0, 0 }, 0.0f, WHITE);
}

static void style_login(void)
{
    GuiSetStyle(DEFAULT, BACKGROUND_COLOR, 0x1c2228ff);
    GuiSetStyle(DEFAULT, TEXT_SIZE, ui_px(16.0f));
    GuiSetStyle(DEFAULT, TEXT_SPACING, 1);
    GuiSetStyle(DEFAULT, TEXT_COLOR_NORMAL, 0xf2f2f2ff);
    GuiSetStyle(DEFAULT, TEXT_COLOR_FOCUSED, 0xffffffff);
    GuiSetStyle(DEFAULT, TEXT_COLOR_PRESSED, 0xffffffff);
    GuiSetStyle(DEFAULT, BASE_COLOR_NORMAL, 0x2a333cff);
    GuiSetStyle(DEFAULT, BASE_COLOR_FOCUSED, 0x3a4652ff);
    GuiSetStyle(DEFAULT, BASE_COLOR_PRESSED, 0x4a5a68ff);
    GuiSetStyle(DEFAULT, BORDER_COLOR_NORMAL, 0x4a5560ff);
    GuiSetStyle(DEFAULT, BORDER_COLOR_FOCUSED, 0x6a889bff);
    GuiSetStyle(DEFAULT, BORDER_COLOR_PRESSED, 0x81ddf1ff);
    GuiSetStyle(DEFAULT, BORDER_WIDTH, 1);
    GuiSetStyle(BUTTON, BASE_COLOR_NORMAL, 0x3a4450ff);
    GuiSetStyle(BUTTON, BASE_COLOR_FOCUSED, 0x4a5866ff);
    GuiSetStyle(BUTTON, BASE_COLOR_PRESSED, 0x2a333cff);
    GuiSetStyle(BUTTON, TEXT_COLOR_NORMAL, 0xf2f2f2ff);
    GuiSetStyle(BUTTON, BORDER_COLOR_NORMAL, 0x5a6670ff);
    GuiSetStyle(TEXTBOX, BASE_COLOR_NORMAL, 0x161a20ff);
    GuiSetStyle(TEXTBOX, BASE_COLOR_FOCUSED, 0x161a20ff);
    GuiSetStyle(TEXTBOX, BASE_COLOR_PRESSED, 0x161a20ff);
    GuiSetStyle(TEXTBOX, BORDER_COLOR_FOCUSED, 0x6a889bff);
    GuiSetStyle(CHECKBOX, TEXT_COLOR_NORMAL, 0xf2f2f2ff);
    GuiSetStyle(CHECKBOX, BASE_COLOR_NORMAL, 0x161a20ff);
    GuiSetStyle(CHECKBOX, BASE_COLOR_FOCUSED, 0x2a333cff);
    GuiSetStyle(CHECKBOX, BASE_COLOR_PRESSED, 0x6a889bff);
    GuiSetStyle(CHECKBOX, BORDER_COLOR_NORMAL, 0x6a889bff);
    GuiSetStyle(CHECKBOX, BORDER_COLOR_FOCUSED, 0x81ddf1ff);
    /* raygui's own disabled colours are a pale grey meant for a light theme,
     * and a greyed-out button here came out brighter than a live one. */
    GuiSetStyle(DEFAULT, BASE_COLOR_DISABLED, 0x232a31ff);
    GuiSetStyle(DEFAULT, BORDER_COLOR_DISABLED, 0x3a444eff);
    GuiSetStyle(DEFAULT, TEXT_COLOR_DISABLED, 0x77818bff);
    /* A file list reads down its left edge; raygui centres rows by default,
     * which turns a folder listing into a poem. */
    GuiSetStyle(LISTVIEW, TEXT_ALIGNMENT, TEXT_ALIGN_LEFT);
    GuiSetStyle(LISTVIEW, TEXT_PADDING, 10);
    GuiSetStyle(LISTVIEW, LIST_ITEMS_HEIGHT, 26);
    GuiSetStyle(LISTVIEW, LIST_ITEMS_SPACING, 2);
    /* raygui draws its widgets at TEXT_SIZE and nothing else, so its face is
     * the atlas baked at exactly that. */
    if (have_font)
        GuiSetFont(ui_font(0, GuiGetStyle(DEFAULT, TEXT_SIZE)));
}

static void draw_frame(Rectangle r, const char *title)
{
    DrawRectangleRounded(r, 0.03f, 6, (Color){ 28, 32, 38, 235 });
    DrawRectangleRoundedLinesEx(r, 0.03f, 6, 1.5f, (Color){ 74, 85, 96, 255 });
    if (title != NULL && title[0] != '\0') {
        float size = 18.0f;
        Vector2 ts = text_dim(1, title, size);

        text_at(1, title, r.x + (r.width - ts.x) * 0.5f, r.y + 14.0f,
                size, WHITE);
    }
}

/* Password field: retail editfield passwordChar is 35 ('#'). Enter submits. */
static int password_box(Rectangle r, char *pass, int cap, bool *edit)
{
    Vector2 mouse = GetMousePosition();
    char shown[128];
    int n, ch;
    Color border;

    if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
        *edit = CheckCollisionPointRec(mouse, r);
    if (*edit) {
        while ((ch = GetCharPressed()) > 0) {
            int len = (int)strlen(pass);

            if (len + 1 < cap && ch >= 32 && ch < 127) {
                pass[len] = (char)ch;
                pass[len + 1] = '\0';
            }
        }
        if (IsKeyPressed(KEY_BACKSPACE)) {
            int len = (int)strlen(pass);

            if (len > 0)
                pass[len - 1] = '\0';
        }
        if (IsKeyPressed(KEY_ENTER))
            return 1;
        if (IsKeyPressed(KEY_TAB))
            *edit = false;
    }

    n = (int)strlen(pass);
    if (n > (int)sizeof shown - 1)
        n = (int)sizeof shown - 1;
    memset(shown, '#', (size_t)n);
    shown[n] = '\0';

    border = *edit ? (Color){ 106, 136, 155, 255 } : (Color){ 74, 85, 96, 255 };
    DrawRectangleRec(r, (Color){ 22, 26, 32, 255 });
    DrawRectangleLinesEx(r, 1.0f, border);
    text_at(0, shown, r.x + 8.0f, r.y + (r.height - 16.0f) * 0.5f,
            16.0f, WHITE);
    if (*edit && (((int)(GetTime() * 2.0)) & 1)) {
        Vector2 tw = text_dim(0, shown, 16.0f);

        DrawRectangle((int)(r.x + 8.0f + tw.x), (int)(r.y + 6.0f),
                      1, (int)(r.height - 12.0f), WHITE);
    }
    return 0;
}

void launch_gui_hide_for_session(void)
{
    if (IsWindowReady()) {
        SetWindowState(FLAG_WINDOW_HIDDEN);
        hand_session(1);
    }
}

static int do_play(struct launch_gui_host *host, int *playing)
{
    if (host->play == NULL || *playing)
        return 0;
    *playing = 1;
    gui_end();
    /* Stay mapped until the game window exists. Hiding first leaves WSLg
     * with nothing to hand keyboard focus to, and the new X11 window
     * never sees a key. */
    host->play(host->ctx);
    hand_session(0);
    ClearWindowState(FLAG_WINDOW_HIDDEN);
    SetWindowFocused();
    *playing = 0;
    return 1;
}

/* The other row, the same handover. */
static int do_play_offline(struct launch_gui_host *host, int *playing)
{
    if (host->play_offline == NULL || *playing)
        return 0;
    *playing = 1;
    gui_end();
    host->play_offline(host->ctx);
    hand_session(0);
    ClearWindowState(FLAG_WINDOW_HIDDEN);
    SetWindowFocused();
    *playing = 0;
    return 1;
}

/* ------------------------------------------------------------------ */
/* The saved games: which one is played, going back, and carrying one  */
/* ------------------------------------------------------------------ */

/* The offline row keeps the last few images it played, stamped. This is the
 * list of them and the one press that puts one back -- the whole of "restore
 * an earlier save". Nothing here deletes anything: the image being replaced
 * is kept first, so a wrong choice is one more restore to undo.
 *
 * The same window is where a slot is chosen and where a saved game is carried
 * out to a file or brought in from one, because all four are the same
 * question: which of this machine's games, and where does it go. The front
 * door keeps its two rows.
 */
static struct {
    char  stamp[MMO_LAUNCH_SAVE_KEEP][MMO_LAUNCH_STAMP];
    char  shown[MMO_LAUNCH_SAVE_KEEP][32];
    char *ptr[MMO_LAUNCH_SAVE_KEEP];
    int   n;
    int   active;
    int   focus;
    int   scroll;
    int   loaded;
} rs;

/* `20260904-113015` as `2026-09-04 11:30:15`: the stamp is a file name and
 * this is a date, and a player is being asked to recognise an afternoon. */
static void stamp_pretty(const char *st, char *out, size_t cap)
{
    snprintf(out, cap, "%.4s-%.2s-%.2s %.2s:%.2s:%.2s",
             st, st + 4, st + 6, st + 9, st + 11, st + 13);
}

static void restore_load(struct launch_gui_host *host)
{
    int i;

    rs.n = 0;
    rs.active = -1;
    rs.scroll = 0;
    rs.loaded = 1;
    if (host->saves != NULL)
        rs.n = host->saves(host->ctx, rs.stamp, MMO_LAUNCH_SAVE_KEEP);
    if (rs.n > MMO_LAUNCH_SAVE_KEEP)
        rs.n = MMO_LAUNCH_SAVE_KEEP;
    for (i = 0; i < rs.n; i++) {
        stamp_pretty(rs.stamp[i], rs.shown[i], sizeof rs.shown[i]);
        rs.ptr[i] = rs.shown[i];
    }
    if (rs.n > 0)
        rs.active = 0;
}

/* `1;2;3;4`, built rather than written out, so the row is however many slots
 * MMO_LAUNCH_SLOTS says there are. */
static const char *slot_labels(void)
{
    static char text[MMO_LAUNCH_SLOTS * 2 + 1];
    int i, at = 0;

    for (i = 1; i <= MMO_LAUNCH_SLOTS; i++) {
        if (i > 1)
            text[at++] = ';';
        text[at++] = (char)('0' + i);
    }
    text[at] = '\0';
    return text;
}

static int draw_restore(struct launch_gui_host *host)
{
    int sw = gui_w();
    int sh = gui_h();
    float ww = 520.0f, wh = 392.0f;
    float wx, wy, by, listy;
    Rectangle panel, box;
    int slot = host->slot != NULL ? host->slot(host->ctx) : 1;
    int chosen;

    if (!rs.loaded)
        restore_load(host);
    if (ww > (float)sw - 24.0f) ww = (float)sw - 24.0f;
    if (wh > (float)sh - 24.0f) wh = (float)sh - 24.0f;
    wx = ((float)sw - ww) * 0.5f;
    wy = ((float)sh - wh) * 0.5f;
    panel = (Rectangle){ wx, wy, ww, wh };
    draw_frame(panel, "Saved games");

    listy = wy + 74.0f;
    if (host->slot != NULL && host->set_slot != NULL) {
        Rectangle cell = { wx + 74.0f, wy + 44.0f, 34.0f, 24.0f };

        text_at(0, "Slot", wx + 20.0f, wy + 48.0f, 15.0f,
                (Color){ 206, 206, 206, 255 });
        chosen = slot - 1;
        GuiToggleGroup(cell, slot_labels(), &chosen);
        /* A slot is a whole other saved game, so the list under it is a list
         * of another game's copies: reloaded on the press rather than left
         * showing the one that was there. */
        if (chosen + 1 != slot && chosen >= 0 && chosen < MMO_LAUNCH_SLOTS) {
            host->set_slot(host->ctx, chosen + 1);
            rs.loaded = 0;
        }
        text_at(0, "each slot is a saved game of its own",
                cell.x + (float)MMO_LAUNCH_SLOTS * 36.0f + 8.0f, wy + 48.0f,
                14.0f, (Color){ 146, 154, 162, 255 });
        listy = wy + 104.0f;
    }

    text_at(0, rs.n > 0 ? "The games this slot kept, newest first."
                        : "Nothing has been saved offline in this slot yet.",
            wx + 20.0f, listy - 26.0f, 15.0f, (Color){ 206, 206, 206, 255 });

    box = (Rectangle){ wx + 20.0f, listy, ww - 40.0f,
                       wy + wh - listy - 96.0f };
    GuiListViewEx(box, rs.ptr, rs.n, &rs.scroll, &rs.active, &rs.focus);
    if (IsKeyPressed(KEY_DOWN) && rs.active < rs.n - 1)
        rs.active++;
    if (IsKeyPressed(KEY_UP) && rs.active > 0)
        rs.active--;

    /*
     * Carrying the game to another machine, which is the row that needs the
     * sentence: the file this writes holds the play behind the save as well as
     * the save, and that is what lets the far machine's server still check it.
     * A bare `platinum.sav` copied by hand arrives with none of that.
     */
    if (!HAND_BUILD) {     /* both open a desktop's file window */
    by = wy + wh - 76.0f;
    if (host->save_export == NULL)
        GuiDisable();
    if (GuiButton((Rectangle){ wx + 20.0f, by, 190, 28 },
                  "Carry out to a file...")) {
        host->save_export(host->ctx);
        rs.loaded = 0;
    }
    if (host->save_export == NULL)
        GuiEnable();
    if (host->save_import == NULL)
        GuiDisable();
    if (GuiButton((Rectangle){ wx + 220.0f, by, 190, 28 },
                  "Bring one in from a file...")) {
        host->save_import(host->ctx);
        rs.loaded = 0;
    }
    if (host->save_import == NULL)
        GuiEnable();
    }

    by = wy + wh - 40.0f;
    if (rs.active < 0 || rs.active >= rs.n || host->restore == NULL)
        GuiDisable();
    if (GuiButton((Rectangle){ wx + 20.0f, by, 150, 28 }, "Restore this one")) {
        host->restore(host->ctx, rs.stamp[rs.active]);
        rs.loaded = 0;
    }
    if (rs.active < 0 || rs.active >= rs.n || host->restore == NULL)
        GuiEnable();
    if (GuiButton((Rectangle){ wx + ww - 110.0f, by, 90, 28 }, "Back")
        || IsKeyPressed(KEY_ESCAPE)) {
        rs.loaded = 0;
        return VIEW_LOGIN;
    }
    return VIEW_RESTORE;
}

static void label_left(Rectangle r, const char *s)
{
    GuiLabel(r, s);
}

/*
 * A text box that says what it is for while it is empty. The words are the
 * keyboard menu's own (launch_menu.c's value()), so a row means the same
 * thing in both front doors. raygui has no placeholder of its own, so the
 * grey is drawn over the empty box afterwards.
 */
static int hint_box(Rectangle r, char *text, int cap, bool *edit,
                    const char *hint)
{
    int toggled = GuiTextBox(r, text, cap, *edit);

    if (toggled)
        *edit = !*edit;
    if (text[0] == '\0' && !*edit) {
        text_at(0, hint, r.x + 8.0f, r.y + (r.height - 14.0f) * 0.5f,
                14.0f, (Color){ 138, 146, 154, 255 });
    }
    return toggled;
}

/* The retail login face: logo, login-window, right-rail Settings / Exit. */
/*
 * Whose saved sign-in is on this device, or NULL for none.
 *
 * Re-read rather than cached for the session, because a session that just
 * ended may have minted one and the front door is still the same process; a
 * quarter of a second is often enough for that and rare enough not to open a
 * file on every frame. `forget` is the sign-out, which has to be seen at once.
 */
static const char *saved_signin(int forget)
{
    static char who[MMO_TOKEN_NAME];
    static double checked;
    static int present;
    double now = GetTime();

    if (forget) {
        mmo_token_clear();
        present = 0;
        who[0] = '\0';
        checked = now;
        return NULL;
    }
    if (checked == 0.0 || now - checked > 0.25) {
        checked = now;
        present = mmo_token_who(who, sizeof who);
    }
    return present ? who : NULL;
}

static int launch_gui_logingui(struct launch_gui_host *host, Texture2D wordmark,
                               bool *edit, bool *remember, int *playing,
                               int online)
{
    mmo_launch_settings *s = host->set;
    int sw = gui_w();
    int sh = gui_h();
    float ww, wh, wx, wy;
    float logo_w, logo_h, logo_x, logo_y;
    Rectangle panel, user_l, pass_l, user_b, pass_b, login_b, rem_b;
    float col_w, gap, pad, top;
    int submitted = 0;
    int browse = 0;
    int offline = 0;
    int restore = 0;
    int go_online = 0;
    int go_back = 0;
    /* Latched across frames: the answer is a session's, so it survives a
     * repaint, and the poll behind it opens files and must not run per frame. */
    static mmo_launch_import offer;
    static int offered;
    static int offer_asked;
    static double offer_at;
    static bool take;
    char rom_why[220];
    int rom_ok = rom_status(s, rom_why, sizeof rom_why);
    /* Only when it is this account's: a token minted for somebody else is not
     * a sign-in this player is about to get, so announcing one would be a
     * promise the server would then refuse. */
    const char *who = saved_signin(0);
    int saved = who != NULL && s->user[0] != '\0' && mmo_token_name_is(who, s->user);

    /* Wordmark: retail logo widget is 484x143, centered, lifted above mid. */
    if (wordmark.id != 0) {
        logo_w = (float)wordmark.width;
        logo_h = (float)wordmark.height;
        if (logo_w > (float)sw * 0.48f) {
            float sc = (float)sw * 0.48f / logo_w;

            logo_w *= sc;
            logo_h *= sc;
        }
        logo_x = ((float)sw - logo_w) * 0.5f;
        logo_y = (float)sh * 0.16f;
        DrawTexturePro(wordmark,
                       (Rectangle){ 0, 0, (float)wordmark.width, (float)wordmark.height },
                       (Rectangle){ logo_x, logo_y, logo_w, logo_h },
                       (Vector2){ 0, 0 }, 0.0f, WHITE);
    } else {
        const char *t = "PLATINUM REVAMPED";
        Vector2 ts = text_dim(1, t, 42.0f);

        logo_y = (float)sh * 0.18f;
        logo_h = 56.0f;
        text_over_art(1, t, ((float)sw - ts.x) * 0.5f, logo_y, 42.0f, WHITE);
    }

    /*
     * Is there an offline save newer than the copy the server was last given?
     * Asked once a second rather than every frame: it opens files, and the
     * answer only changes when a game ends. `offered` latching means the box
     * stays put while the player reads it rather than blinking with the poll.
     */
    if (host->offer != NULL &&
        (!offer_asked || GetTime() - offer_at > 1.0)) {
        offer_asked = 1;
        offer_at = GetTime();
        offered = host->offer(host->ctx, &offer);
    }

    if (!online) {
        /*
         * THE GAME IS THE SAVE FILE. Offline is the front door: one press,
         * no account and no server, and the character select it opens is
         * this game's own. Online is a door beside it, never in the way.
         */
        Rectangle play_b, res_b, on_b;
        char title[32];
        int slot = host->slot != NULL ? host->slot(host->ctx) : 1;
        /* A handheld has nothing to type an account with: its row in
         * settings.txt is what offers this. */
        int can_online = !HAND_BUILD || s->user[0] != '\0';

        ww = 440.0f;
        wh = 174.0f + (rom_warn ? 22.0f : 0.0f);
        if (ww > (float)sw - 40.0f)
            ww = (float)sw - 40.0f;
        wx = ((float)sw - ww) * 0.5f;
        wy = logo_y + logo_h + 18.0f;
        if (wy + wh > (float)sh - 56.0f)
            wy = (float)sh - wh - 56.0f;
        if (wy < 8.0f)
            wy = 8.0f;
        panel = (Rectangle){ wx, wy, ww, wh };
        /* The frame names the save the button plays, so the panel does not
         * say PLAY twice. */
        snprintf(title, sizeof title, "SAVE SLOT %d", slot > 0 ? slot : 1);
        draw_frame(panel, title);

        pad = 20.0f;
        top = 52.0f;
        gap = 16.0f;
        col_w = (ww - pad * 2.0f - gap) * 0.5f;
        play_b = (Rectangle){ wx + pad, wy + top, ww - pad * 2.0f, 50.0f };
        res_b = (Rectangle){ wx + pad, wy + top + 62.0f,
                             can_online ? col_w : ww - pad * 2.0f, 30.0f };
        on_b = (Rectangle){ wx + pad + col_w + gap, wy + top + 62.0f,
                            col_w, 30.0f };

        if (host->play_offline == NULL)
            GuiDisable();
        if (GuiButton(play_b, "PLAY"))
            offline = 1;
        if (host->play_offline == NULL)
            GuiEnable();
        if (offline && !rom_ok) {
            offline = 0;
            rom_warn = 1;
        }
        if (rom_ok)
            rom_warn = 0;
        if (host->saves == NULL)
            GuiDisable();
        if (GuiButton(res_b, "Saved games..."))
            restore = 1;
        if (host->saves == NULL)
            GuiEnable();
        if (host->play == NULL)
            GuiDisable();
        if (can_online && GuiButton(on_b, "Play online..."))
            go_online = 1;
        if (host->play == NULL)
            GuiEnable();
        if (rom_warn)
            text_at(0, "Choose your three cartridges first (button below).",
                    wx + pad, wy + top + 100.0f, 15.0f,
                    (Color){ 240, 176, 150, 255 });
    } else {
        /* login-window: min 300x150, dialog padding 60,20,20,20, two columns. */
        ww = 440.0f;
        /* The login form, and a row under it for the way back to the offline
         * door. A save waiting to go online adds the line that says so and
         * the box that answers it. */
        wh = (saved ? 268.0f : 214.0f) + 44.0f + (offered ? 42.0f : 0.0f);
        if (ww > (float)sw - 40.0f)
            ww = (float)sw - 40.0f;
        wx = ((float)sw - ww) * 0.5f;
        wy = logo_y + logo_h + 18.0f;
        if (wy + wh > (float)sh - 56.0f)
            wy = (float)sh - wh - 56.0f;
        if (wy < 8.0f)
            wy = 8.0f;
        panel = (Rectangle){ wx, wy, ww, wh };
        draw_frame(panel, "LOGIN");

        pad = 20.0f;
        top = 52.0f;
        gap = 16.0f;
        col_w = (ww - pad * 2.0f - gap) * 0.5f;
        user_l = (Rectangle){ wx + pad, wy + top, col_w, 20.0f };
        pass_l = (Rectangle){ wx + pad + col_w + gap, wy + top, col_w, 20.0f };
        user_b = (Rectangle){ wx + pad, wy + top + 22.0f, col_w, 28.0f };
        pass_b = (Rectangle){ wx + pad + col_w + gap, wy + top + 22.0f, col_w, 28.0f };
        rem_b  = (Rectangle){ wx + pad, wy + top + 70.0f, 20.0f, 20.0f };
        login_b = (Rectangle){ wx + pad + col_w + gap, wy + top + 56.0f, col_w, 50.0f };

        GuiLabel(user_l, "Username:");
        GuiLabel(pass_l, "Password:");
        hint_box(user_b, s->user, (int)sizeof s->user, &edit[ED_USER],
                 "account name");
        if (saved) {
            /*
             * THE FORM IS GONE, NOT IGNORED. A box that still takes a password
             * while a saved sign-in is being used is the confusing part: either it
             * does nothing, or it quietly overrides the thing the panel below says
             * is happening. So there is no box, the label answers the question a
             * player will actually ask of the empty space, and Sign out is the way
             * back to it. Typing another name in the box beside it does the same,
             * because a saved sign-in belongs to one account.
             */
            edit[ED_PASS] = false;
            s->pass[0] = '\0';
            text_at(0, "not needed", pass_b.x + 2.0f,
                    pass_b.y + (pass_b.height - 15.0f) * 0.5f, 15.0f,
                    (Color){ 146, 154, 162, 255 });
            /* Nothing to tab to, so the name field's Enter is the press. */
            if (edit[ED_USER] && IsKeyPressed(KEY_ENTER)) {
                edit[ED_USER] = false;
                submitted = 1;
            }
            if (edit[ED_USER] && IsKeyPressed(KEY_TAB))
                edit[ED_USER] = false;
        } else {
            if (edit[ED_USER] && IsKeyPressed(KEY_TAB)) {
                edit[ED_USER] = false;
                edit[ED_PASS] = true;
            }
            if (edit[ED_USER] && IsKeyPressed(KEY_ENTER)) {
                edit[ED_USER] = false;
                edit[ED_PASS] = true;
            }
            if (password_box(pass_b, s->pass, (int)sizeof s->pass, &edit[ED_PASS]))
                submitted = 1;
        }
        /* The name only. The password used to be written beside it as plain text
         * and is not written anywhere now, so the box must not promise otherwise. */
        GuiCheckBox(rem_b, "Remember My Name", remember);
        /* Nothing can start without a game to start. The press used to open
         * the file browser, under a button renamed for it; a button that keeps
         * changing its name is what made the cartridges hard to understand. So
         * LOGIN stays LOGIN, a press with a cartridge missing says why under
         * the button and does nothing else, and the footer's own button is the
         * way to the folder. Enter in the password field does the same. */
        if (GuiButton(login_b, "LOGIN"))
            submitted = 1;
        if (submitted && !rom_ok) {
            submitted = 0;
            rom_warn = 1;
        }
        if (rom_ok)
            rom_warn = 0;
        if (rom_warn)
            text_at(0, "Choose your three cartridges first (button below).",
                    wx + pad, login_b.y + login_b.height + 10.0f, 15.0f,
                    (Color){ 240, 176, 150, 255 });

        /*
         * The bottom row is the way back to the offline door, and above it the
         * box that offers an offline save to the server.
         */
        if (offered) {
            /*
             * THE ONE PRESS ON THIS DOOR THAT OVERWRITES SOMETHING, so it says
             * which side is newer in the numbers a player can check against their
             * own trainer card, and it is off until they tick it. A save that
             * never came from a session has no server-side reading to compare
             * against and says so instead of showing a fake one.
             */
            Rectangle box = { wx + pad, wy + wh - 78.0f, 20.0f, 20.0f };
            char line[192];
            /*
             * WHOSE SAVE IT IS. A save with no export beside it used to be read
             * out here as a New Game played offline, which is the truth on an
             * install that has never been online and a lie on the machine the save
             * was carried to -- where the box would have told a player their
             * fortnight of play was a new file, in the one press on this door that
             * overwrites a character. A save that came in from a file says so.
             */
            const char *what = offer.from_elsewhere
                ? "Take the save from another machine online"
                : "Take your offline save online";

            if (offer.server_seconds < 0)
                snprintf(line, sizeof line, "%s (%ldh %02ldm played)", what,
                         offer.save_seconds / 3600,
                         (offer.save_seconds / 60) % 60);
            else
                snprintf(line, sizeof line,
                         "%s (%ldh %02ldm, %ldh %02ldm newer)", what,
                         offer.save_seconds / 3600, (offer.save_seconds / 60) % 60,
                         (offer.save_seconds - offer.server_seconds) / 3600,
                         ((offer.save_seconds - offer.server_seconds) / 60) % 60);
            GuiCheckBox(box, line, &take);
            if (host->take != NULL)
                host->take(host->ctx, take);
        }

        {
            Rectangle back_b = { wx + pad, wy + wh - 40.0f, col_w, 30.0f };

            /* The way back to the game that needs no server. */
            if (GuiButton(back_b, "< Back"))
                go_back = 1;
            if (IsKeyPressed(KEY_ESCAPE) && !edit[ED_USER] && !edit[ED_PASS])
                go_back = 1;
        }

        /*
         * WHY THIS IS HERE AT ALL. With a saved sign-in the player presses LOGIN
         * on an empty password box and is let straight in, and a login window that
         * does that without a word reads as broken authentication rather than as a
         * session being resumed. So it says whose session it is, says the thing a
         * player actually wants to know -- that no password of theirs is sitting
         * on this disk -- and offers the one thing they can do about a credential
         * they cannot see, which is end it.
         *
         * It follows the box rather than sitting still: type a password and this
         * says the typed one wins, because that is what the client does with it.
         */
        if (saved) {
            Rectangle note = { wx + pad, wy + top + 112.0f,
                               ww - pad * 2.0f, 50.0f };
            Rectangle out_b = { note.x + note.width - 86.0f, note.y + 13.0f,
                                78.0f, 24.0f };
            char line[MMO_TOKEN_NAME + 40];

            DrawRectangleRounded(note, 0.18f, 6, (Color){ 26, 34, 30, 255 });
            DrawRectangleRoundedLinesEx(note, 0.18f, 6, 1.0f,
                                        (Color){ 58, 92, 74, 255 });
            /* Capped: a long account name would otherwise run under the Sign out
             * button rather than stopping before it. */
            snprintf(line, sizeof line, "Signed in as %.24s", who);
            text_at(0, line, note.x + 12.0f, note.y + 9.0f, 15.0f,
                    (Color){ 150, 222, 150, 255 });
            text_at(0, "No password is stored on this device.",
                    note.x + 12.0f, note.y + 27.0f, 14.0f,
                    (Color){ 146, 154, 162, 255 });
            /* No sentence needed underneath: the green block goes, the panel
             * closes up and the box turns into an ordinary empty one, which is
             * the whole of what signing out means. */
            if (GuiButton(out_b, "Sign out"))
                saved_signin(1);
        }
    }

    /* Right rail: retail CP1 buttons are 200x26, stacked from the bottom. */
    if (HAND_BUILD) {
        float bw = 200.0f, bh = 38.0f;
        float bx = (float)sw - bw - 12.0f;
        float by = (float)sh - (bh * 2.0f + 20.0f);

        DrawRectangleRounded((Rectangle){ bx - 6.0f, by - 6.0f, bw + 12.0f,
                                          bh * 2.0f + 20.0f },
                             0.12f, 4, (Color){ 20, 24, 28, 200 });
        if (GuiButton((Rectangle){ bx, by, bw, bh }, "Settings"))
            return VIEW_SETTINGS;
        if (GuiButton((Rectangle){ bx, by + bh + 8.0f, bw, bh }, "Exit"))
            return -1;
    } else {
        float bw = 200.0f, bh = 26.0f;
        float bx = (float)sw - bw - 8.0f;
        float by = (float)sh - (bh * 4.0f + 20.0f);

        DrawRectangleRounded((Rectangle){ bx - 6.0f, by - 6.0f, bw + 12.0f, bh * 4.0f + 24.0f },
                             0.12f, 4, (Color){ 20, 24, 28, 200 });
        if (GuiButton((Rectangle){ bx, by, bw, bh }, "Settings"))
            return VIEW_SETTINGS;
        if (GuiButton((Rectangle){ bx, by + bh + 4.0f, bw, bh }, "Graphics"))
            return VIEW_GRAPHICS;
        if (GuiButton((Rectangle){ bx, by + (bh + 4.0f) * 2.0f, bw, bh }, "Controls"))
            return VIEW_CONTROLS;
        if (GuiButton((Rectangle){ bx, by + (bh + 4.0f) * 3.0f, bw, bh }, "Exit"))
            return -1;
    }

    {
        const char *line = host->status != NULL ? host->status : "";
        Color c = (host->status_bad != NULL && *host->status_bad)
            ? (Color){ 240, 153, 153, 255 }
            : (Color){ 206, 206, 206, 255 };
        float y = panel.y + panel.height + 10.0f;

        if (host->conn != NULL && host->conn[0] != '\0') {
            Color cc = {
                (unsigned char)((host->conn_colour >> 16) & 0xFF),
                (unsigned char)((host->conn_colour >> 8) & 0xFF),
                (unsigned char)(host->conn_colour & 0xFF), 255
            };

            text_over_art(0, host->conn, panel.x, y, 15.0f, cc);
            y += 19.0f;
        }
        /* A handheld's front page has no room for the sentences, only for
         * what went wrong. */
        if (line[0] != '\0'
            && (!HAND_BUILD || (host->status_bad != NULL && *host->status_bad)))
            text_over_art(0, line, panel.x, y, 15.0f, c);
    }

    /* The footer is the ROM, because a first run cannot start without one and
     * a path in small grey type at the bottom of the window is not a thing
     * anybody reads. Green when the game could start; a button when it could
     * not, so choosing one never means finding Settings first. */
    {
        const char *why = rom_why;
        int ok = rom_ok;
        float bh = 28.0f;
        float by = (float)sh - bh - 10.0f;
        Vector2 ts = text_dim(0, why, 15.0f);
        float pill = ts.x + 24.0f + (ok ? 0.0f : 172.0f);

        DrawRectangleRounded((Rectangle){ 10.0f, by - 4.0f, pill, bh + 8.0f },
                             0.35f, 6, (Color){ 20, 24, 28, 200 });
        text_at(0, why, 22.0f, by + (bh - ts.y) * 0.5f, 15.0f,
                ok ? (Color){ 150, 222, 150, 255 }
                   : (Color){ 240, 176, 150, 255 });
        if (!ok && GuiButton((Rectangle){ ts.x + 30.0f, by, 160.0f, bh },
                             "Choose cartridges..."))
            browse = 1;
        {
            const char *cr = "Albert Bierstadt, Rocky Mountain Landscape, "
                             "1870. Public domain.";

            text_over_art(0, cr, 12.0f, by - 26.0f, 15.0f,
                          (Color){ 232, 232, 232, 255 });
        }
    }

    if (browse)
        return rom_browse(s, online ? VIEW_ONLINE : VIEW_LOGIN);
    if (offline)
        do_play_offline(host, playing);
    else if (submitted)
        do_play(host, playing);
    if (restore)
        return VIEW_RESTORE;
    if (go_online)
        return VIEW_ONLINE;
    if (go_back)
        return VIEW_LOGIN;
    return online ? VIEW_ONLINE : VIEW_LOGIN;
}

/*
 * The handheld's, which is all of them. The rest of this window's settings are
 * a desktop's -- the shape of a window, a keyboard's keys, a file manager, a
 * graphics card's lighting -- or are settled there by the start script: the
 * cartridges, both screens and the console's own picture (docs/ANBERNIC.md).
 */
static int draw_hand_settings(mmo_launch_settings *s)
{
    float ww = 520.0f, wh = 254.0f;
    float wx = ((float)gui_w() - ww) * 0.5f, wy = ((float)gui_h() - wh) * 0.5f;
    float lx = wx + 24.0f, fx = wx + 180.0f, fw = ww - 204.0f, y = wy + 56.0f;
    bool sound = s->audio != 0;

    draw_frame((Rectangle){ wx, wy, ww, wh }, "Settings");
    label_left((Rectangle){ lx, y, 150, 34 }, "Buttons");
    GuiComboBox((Rectangle){ fx, y, fw, 34 },
                "normal;Start opens the menu;L works as A", &s->button_mode);
    y += 46;
    label_left((Rectangle){ lx, y, 150, 34 }, "Soundtrack");
    GuiComboBox((Rectangle){ fx, y, fw, 34 }, soundtrack_opts, &s->soundtrack);
    y += 50;
    GuiCheckBox((Rectangle){ fx, y, 26, 26 }, "Sound", &sound);
    s->audio = sound;
    if (GuiButton((Rectangle){ wx + ww - 144.0f, wy + wh - 52.0f, 120, 36 }, "Back")
        || IsKeyPressed(KEY_ESCAPE))
        return VIEW_LOGIN;
    return VIEW_SETTINGS;
}

static int draw_settings(struct launch_gui_host *host, bool *edit)
{
    mmo_launch_settings *s = host->set;
    int sw = gui_w();
    int sh = gui_h();
    float ww = 640.0f, wh = 418.0f;
    float wx, wy, y, lx, fx, fw;
    Rectangle panel;
    /* An `imports` staged by hand: asked every two seconds rather than every
     * frame, because the answer is a walk of its port.log. */
    static char staged_what[400];
    static int staged = -1, staged_age;

    if (host->imports_staged != NULL && (staged < 0 || ++staged_age >= 120)) {
        staged_age = 0;
        staged = host->imports_staged(host->ctx, staged_what, sizeof staged_what);
    }
    /* the row only a staged package draws, on a panel grown to hold it */
    if (staged > 0)
        wh += 34.0f;

    if (ww > (float)sw - 24.0f)
        ww = (float)sw - 24.0f;
    if (wh > (float)sh - 24.0f)
        wh = (float)sh - 24.0f;
    wx = ((float)sw - ww) * 0.5f;
    wy = ((float)sh - wh) * 0.5f;
    panel = (Rectangle){ wx, wy, ww, wh };
    draw_frame(panel, "Settings");

    lx = wx + 24.0f;
    fx = wx + 150.0f;
    fw = ww - 174.0f;
    y = wy + 52.0f;

    /* No address, no port and no on/off: which server this client belongs to is
     * compiled into it, and going there is what Play means. The row that used
     * to ask, and the save-file row that only meant anything with it answered
     * "single player", are both gone. So is the row that named a character:
     * the engine's own list is where one is chosen, made and deleted, and a
     * name typed here was a second, staler answer to that question.
     *
     * The cartridges are the retail arrangement: every one a labelled slot
     * of its own. Platinum is the game; the other two feed the soundtrack
     * row below, and each says under its row what was read there -- the
     * same words Play's compose uses. The line over them says the part a
     * row of three fields does not: every one is needed before Play. */
    text_at(0, "Cartridges -- your own backups of all three are needed to play:",
            lx, y + 4.0f, 15.0f, (Color){ 232, 232, 232, 255 });
    y += 22;
    label_left((Rectangle){ lx, y, 120, 26 }, "Platinum");
    hint_box((Rectangle){ fx, y, fw - 100, 26 }, s->rom, (int)sizeof s->rom,
             &edit[ED_ROM], "(a folder with " MMO_LAUNCH_ROM_NAME ")");
    if (GuiButton((Rectangle){ fx + fw - 96, y, 96, 26 }, "Browse..."))
        return rom_browse(s, VIEW_SETTINGS);
    y += 24;
    {
        char why[220];
        int ok;

        /* Under its own row the line is about this slot; the heading above
         * has already said three, and the footer's long form would run out
         * past the panel's edge here. */
        if (s->rom[0] == '\0') {
            snprintf(why, sizeof why, "No Platinum cartridge chosen yet");
            ok = 0;
        } else {
            ok = rom_status(s, why, sizeof why);
        }
        text_at(0, why, fx + 2.0f, y, 15.0f,
                ok ? (Color){ 150, 222, 150, 255 }
                   : (Color){ 236, 170, 150, 255 });
    }
    y += 22;
    label_left((Rectangle){ lx, y, 120, 26 }, "Heart Gold");
    hint_box((Rectangle){ fx, y, fw - 100, 26 }, s->rom_hg,
             (int)sizeof s->rom_hg, &edit[ED_ROM_HG], "(beside Platinum, or name it here)");
    if (GuiButton((Rectangle){ fx + fw - 96, y, 96, 26 }, "Browse..."))
        slot_browse(s, 1);
    y += 24;
    {
        char why[160];
        int ok = mmo_sound_slot_status(s, 1, NULL, 0, why, sizeof why);

        text_at(0, why, fx + 2.0f, y, 15.0f,
                ok ? (Color){ 150, 222, 150, 255 }
                   : (Color){ 200, 200, 170, 255 });
    }
    y += 22;
    label_left((Rectangle){ lx, y, 120, 26 }, "Black / White");
    hint_box((Rectangle){ fx, y, fw - 100, 26 }, s->rom_bw,
             (int)sizeof s->rom_bw, &edit[ED_ROM_BW], "(beside Platinum, or name it here)");
    if (GuiButton((Rectangle){ fx + fw - 96, y, 96, 26 }, "Browse..."))
        slot_browse(s, 2);
    y += 24;
    {
        char why[160];
        int ok = mmo_sound_slot_status(s, 2, NULL, 0, why, sizeof why);

        text_at(0, why, fx + 2.0f, y, 15.0f,
                ok ? (Color){ 150, 222, 150, 255 }
                   : (Color){ 200, 200, 170, 255 });
    }
    y += 22;
    /* Optional, unlike the three above: a Pokemon X or Y the battlers' 3D
     * models are made from (battle3dcompose.c), and the switch that uses
     * them. The models are made once, at the next Play. */
    label_left((Rectangle){ lx, y, 120, 26 }, "X / Y");
    hint_box((Rectangle){ fx, y, fw - 100, 26 }, s->rom_xy,
             (int)sizeof s->rom_xy, &edit[ED_ROM_XY], "(optional: a decrypted .3ds)");
    if (GuiButton((Rectangle){ fx + fw - 96, y, 96, 26 }, "Browse..."))
        xy_browse(s);
    y += 24;
    {
        char why[160];
        int ok = xy_status(s, why, sizeof why);
        bool on = s->battle3d != 0;

        text_at(0, s->rom_xy[0] != '\0' ? why : "3D battle models need your own X or Y",
                fx + 2.0f, y + 3.0f, 15.0f,
                ok ? (Color){ 150, 222, 150, 255 } : (Color){ 200, 200, 170, 255 });
        GuiCheckBox((Rectangle){ fx + fw - 170.0f, y + 2, 22, 22 }, "3D battle models", &on);
        s->battle3d = on;
    }
    y += 26;
    {
        float half = (fw - 12.0f) * 0.5f;
        bool au = s->audio != 0;
        bool dc = s->discord != 0;

        label_left((Rectangle){ lx, y, 120, 26 }, "Buttons");
        GuiComboBox((Rectangle){ fx, y, half, 26 }, button_opts, &s->button_mode);
        GuiCheckBox((Rectangle){ fx + half + 12.0f, y + 2, 22, 22 }, "Sound", &au);
        /* Beside Sound rather than on a row of its own: this panel's last row
         * sits 30 pixels above the buttons along the bottom. */
        GuiCheckBox((Rectangle){ fx + half + 122.0f, y + 2, 22, 22 }, "Discord", &dc);
        s->audio = au;
        s->discord = dc;
    }
    y += 30;
    /* Whose sound Sinnoh plays, the composed packages behind mmo/data/SOUNDTRACKS
     * and mmo/data/SOUNDFONTS. The choice is checked at Play, which refuses by
     * name if the named package has not been composed into the install's
     * mods folder. The instruments follow the tracks: pinning a font away
     * from its own soundtrack is not finished and has no row here, and
     * neither does the mixer's output -- every session mixes at 48 kHz with
     * cubic interpolation, the console's grain being nobody's preference. */
    label_left((Rectangle){ lx, y, 120, 26 }, "Soundtrack");
    GuiComboBox((Rectangle){ fx, y, fw, 26 }, soundtrack_opts,
                &s->soundtrack);
    /* A hand-staged `imports` is loaded as it stands and never refilled, and
     * whatever it swaps looks like the game's own art. Said here with what it
     * changes, beside the press that keeps it under another name and fills a
     * fresh one. No off switch: the composed package carries every species
     * past 493, and a game without it declines them by name. */
    if (staged > 0) {
        char line[440];
        size_t n;
        int cut = 0;
        float tw = fw - 104.0f;

        y += 34;
        label_left((Rectangle){ lx, y, 120, 26 }, "Imports");
        snprintf(line, sizeof line, "Your own package: %s", staged_what);
        n = strlen(line);
        while (n > 3 && text_dim(0, line, 15.0f).x > tw) {
            line[--n] = '\0';
            cut = 1;
        }
        if (cut && n > 3)
            memcpy(line + n - 3, "...", 3);
        text_at(0, line, fx + 2.0f, y + 5.0f, 15.0f, (Color){ 236, 170, 150, 255 });
        if (host->imports_rebuild != NULL
            && GuiButton((Rectangle){ fx + fw - 96, y, 96, 26 }, "Rebuild")) {
            host->imports_rebuild(host->ctx);
            staged = -1;
        }
    }

    if (GuiButton((Rectangle){ wx + 24.0f, wy + wh - 44.0f, 120, 28 }, "Graphics"))
        return VIEW_GRAPHICS;
    if (GuiButton((Rectangle){ wx + 152.0f, wy + wh - 44.0f, 120, 28 }, "Controls"))
        return VIEW_CONTROLS;
    /* The folder every log in this client is written into, opened in the
     * player's own file manager. Being asked for a log should not be being
     * asked to find a path: this is the whole of what "send me your logs"
     * costs a player now. */
    if (GuiButton((Rectangle){ wx + 280.0f, wy + wh - 44.0f, 120, 28 }, "Logs")) {
        char logs[MMO_LAUNCH_PATH];

        if (mmo_plat_log_dir(logs, sizeof logs) == 0)
            mmo_plat_open_folder(logs);
    }
    if (GuiButton((Rectangle){ wx + ww - 120.0f, wy + wh - 44.0f, 96, 28 }, "Back")
        || IsKeyPressed(KEY_ESCAPE))
        return VIEW_LOGIN;
    return VIEW_SETTINGS;
}

/* The window before a frame exists: everything the plan turns into --scale,
 * --layout, PC_ASPECT and PC_HD3D, on its own panel behind one button. */
static int draw_graphics(struct launch_gui_host *host, int from_settings)
{
    mmo_launch_settings *s = host->set;
    int sw = gui_w();
    int sh = gui_h();
    /* 492: the 460 this was after it lost its pacing row (the frame shrank
     * with the content, rather than leaving a hand's width of nothing
     * between Fullscreen and Back), one row more for the season's colour
     * under the lighting's other two switches, and one for the textures
     * with the outlines beside them. */
    float ww = 560.0f, wh = 556.0f;
    float wx, wy, y, lx, fx, fw, half;
    int rs, hd;
    Rectangle panel;

    if (ww > (float)sw - 24.0f)
        ww = (float)sw - 24.0f;
    if (wh > (float)sh - 24.0f)
        wh = (float)sh - 24.0f;
    wx = ((float)sw - ww) * 0.5f;
    wy = ((float)sh - wh) * 0.5f;
    panel = (Rectangle){ wx, wy, ww, wh };
    draw_frame(panel, "Graphics");

    lx = wx + 24.0f;
    fx = wx + 170.0f;
    fw = ww - 194.0f;
    half = (fw - 12.0f) * 0.5f;
    y = wy + 52.0f;
    rs = s->render_scale;
    hd = s->hd3d - MMO_LAUNCH_HD3D_MIN;

    /* Scale as a combo so auto reads as a word, not a zero. AUTO is 0 and
     * the sizes are 1..MAX, so the value is the combo index. */
    label_left((Rectangle){ lx, y, 140, 26 }, "Window scale");
    GuiComboBox((Rectangle){ fx, y, fw, 26 }, scale_opts, &s->scale);
    y += 32;

    /* Viewport: the named shapes, plus a hand-typed width from the config
     * shown as its own entry so opening this panel cannot erase it. */
    {
        char opts[MMO_LAUNCH_VIEWPORT + 40];
        int vp = 0, named = 0, i;

        for (i = 0; i < VIEWPORT_NAMED; i++)
            if (strcmp(s->viewport, viewport_names[i]) == 0) {
                vp = i;
                named = 1;
            }
        if (s->viewport[0] == '\0')
            named = 1;
        if (!named) {
            snprintf(opts, sizeof opts, "auto;native;16:9;16:10;4:3;%s",
                     s->viewport);
            vp = VIEWPORT_NAMED;
        } else
            snprintf(opts, sizeof opts, "auto;native;16:9;16:10;4:3");
        label_left((Rectangle){ lx, y, 140, 26 }, "Viewport");
        GuiComboBox((Rectangle){ fx, y, fw, 26 }, opts, &vp);
        if (vp < VIEWPORT_NAMED)
            snprintf(s->viewport, sizeof s->viewport, "%s", viewport_names[vp]);
    }
    y += 32;

    label_left((Rectangle){ lx, y, 140, 26 }, "Render scale");
    GuiSpinner((Rectangle){ fx, y, half, 26 }, NULL, &rs, 1,
               MMO_LAUNCH_RS_MAX, false);
    s->render_scale = rs;
    y += 32;
    label_left((Rectangle){ lx, y, 140, 26 }, "3D detail");
    GuiComboBox((Rectangle){ fx, y, fw, 26 }, hd3d_opts, &hd);
    s->hd3d = MMO_LAUNCH_HD3D_MIN + hd;
    y += 32;
    label_left((Rectangle){ lx, y, 140, 26 }, "Overworld rate");
    GuiComboBox((Rectangle){ fx, y, fw, 26 }, field_hz_opts, &s->field_hz);
    y += 32;
    label_left((Rectangle){ lx, y, 140, 26 }, "Lighting");
    GuiComboBox((Rectangle){ fx, y, fw, 26 }, light_opts, &s->light);
    y += 32;
    /*
     * The three the lit producer draws, on the rows under the one that turns
     * it on, and greyed at vanilla because that is where they draw
     * nothing. A player comparing a lamp's pool, the water's sparkle or the
     * season's colour against the DS's own picture does it here rather than
     * with an environment variable.
     */
    {
        int lit = s->light != MMO_LIGHT_VANILLA;
        /*
         * TICKED FOR WHAT THEY DRAW, not for what they hold. At the DS's
         * lighting the producer's lit program never runs, so a ticked box
         * would promise a pool of light that is not on the screen -- the
         * keyboard menu says "OFF (DS LIGHTING)" in words and this is the
         * same sentence in a box. The stored value is left alone, and the
         * write-back is guarded for that: drawn false and written back, a
         * player who merely OPENED this panel while the lighting was
         * vanilla would have lost both rows.
         */
        bool lamps = lit && s->lamps != 0;
        bool water = lit && s->water != 0;
        bool grade = lit && s->grade != 0;
        bool clouds = lit && s->clouds != 0;

        if (!lit)
            GuiDisable();
        GuiCheckBox((Rectangle){ fx, y + 2, 22, 22 }, "Lamps at night", &lamps);
        GuiCheckBox((Rectangle){ fx + half + 12.0f, y + 2, 22, 22 },
                    "Water", &water);
        GuiCheckBox((Rectangle){ fx, y + 34, 22, 22 }, "Seasons", &grade);
        GuiCheckBox((Rectangle){ fx, y + 98, 22, 22 }, "Cloud shadows",
                    &clouds);
        /* A debug build row (mmo_launch_smoothing_allowed): a release
         * leaves the space empty and launches it off. */
        if (mmo_launch_smoothing_allowed()) {
            bool filt = lit && s->filter_world != 0;

            GuiCheckBox((Rectangle){ fx, y + 66, 22, 22 }, "Smooth textures",
                        &filt);
            if (lit)
                s->filter_world = filt;
        }
        {
            bool ol = lit && s->outlines_ds != 0;

            GuiCheckBox((Rectangle){ fx + half + 12.0f, y + 66, 22, 22 },
                        "Outlines at the DS's width", &ol);
            if (lit)
                s->outlines_ds = ol;
        }
        if (!lit)
            GuiEnable();
        if (lit) {
            s->lamps = lamps;
            s->water = water;
            s->grade = grade;
            s->clouds = clouds;
        }
    }
    /* Beside them and never greyed: the 2D engine's fades and blends at
     * eight bits do not depend on the lighting (PC_VIEW_DEPTH). */
    {
        bool smooth = s->view_depth == 8;

        GuiCheckBox((Rectangle){ fx + half + 12.0f, y + 34, 22, 22 },
                    "Smooth fades", &smooth);
        s->view_depth = smooth ? 8 : 6;
    }
    y += 128;

    /*
     * And whether the game may take the level above away again. It can:
     * a scene the 3D layer cannot hold steps the internal resolution down
     * a notch at a time. Left on that is the right trade on a machine that
     * needs it and an invisible one on a machine that does not -- a
     * desktop asking for ULTRA walked to SD in twenty seconds and stayed,
     * at sixty fps the whole way, so the steps bought nothing and spent
     * the sharpness. Off, the row above is the answer.
     */
    {
        bool dyn = s->hd3d_dynamic != 0;

        GuiCheckBox((Rectangle){ fx, y + 2, 22, 22 },
                    "Lower it for a heavy scene", &dyn);
        s->hd3d_dynamic = dyn;
    }
    /* Beside it because it is the same question asked of the 2D layer: at
     * an internal resolution above one, text and menus filled by their own
     * edges instead of copied in blocks (PC_VIEW_2D). */
    if (mmo_launch_smoothing_allowed()) {   /* a debug build row, as above */
        bool smooth = s->smooth_2d != 0;

        GuiCheckBox((Rectangle){ fx + half + 12.0f, y + 2, 22, 22 },
                    "Smooth text", &smooth);
        s->smooth_2d = smooth;
    }
    y += 32;

    label_left((Rectangle){ lx, y, 140, 26 }, "Layout");
    GuiComboBox((Rectangle){ fx, y, fw, 26 }, layout_opts, &s->layout);
    y += 32;
    label_left((Rectangle){ lx, y, 140, 26 }, "Filter");
    GuiComboBox((Rectangle){ fx, y, fw, 26 }, filter_opts, &s->filter);
    y += 32;
    label_left((Rectangle){ lx, y, 140, 26 }, "Scaling");
    GuiComboBox((Rectangle){ fx, y, fw, 26 }, fit_opts, &s->fit);
    y += 32;
    {
        bool fs = s->fullscreen != 0;

        GuiCheckBox((Rectangle){ fx, y, 22, 22 }, "Fullscreen", &fs);
        s->fullscreen = fs;
    }
    /* A development build's own: the first-person, free-movement and Quake
     * mods, off until ticked; a release has no row and no gate to open. */
    if (platrevamp_dev_features()) {
        bool dm = s->dev_mods != 0;

        GuiCheckBox((Rectangle){ fx + 160.0f, y, 22, 22 }, "Developer mods", &dm);
        s->dev_mods = dm;
    }

    if (GuiButton((Rectangle){ wx + ww - 120.0f, wy + wh - 44.0f, 96, 28 }, "Back")
        || IsKeyPressed(KEY_ESCAPE))
        return from_settings ? VIEW_SETTINGS : VIEW_LOGIN;
    return VIEW_GRAPHICS;
}

/* ------------------------------------------------------------------ */
/* Controls: the window's key map, rebound from the front door         */
/* ------------------------------------------------------------------ */

/*
 * raylib key -> the SDL scancode name the window's --bind resolves with
 * SDL_GetScancodeFromName. The two libraries name the same physical keys, so
 * this table is the bridge; a key outside it is refused with a line rather
 * than bound to a name the window would then error the whole launch on.
 */
static const struct { int rl; const char *sdl; } RL_SDL[] = {
    { KEY_SPACE, "Space" }, { KEY_ENTER, "Return" }, { KEY_TAB, "Tab" },
    { KEY_BACKSPACE, "Backspace" },
    { KEY_UP, "Up" }, { KEY_DOWN, "Down" },
    { KEY_LEFT, "Left" }, { KEY_RIGHT, "Right" },
    { KEY_INSERT, "Insert" }, { KEY_DELETE, "Delete" },
    { KEY_HOME, "Home" }, { KEY_END, "End" },
    { KEY_PAGE_UP, "PageUp" }, { KEY_PAGE_DOWN, "PageDown" },
    { KEY_CAPS_LOCK, "CapsLock" },
    { KEY_LEFT_SHIFT, "Left Shift" }, { KEY_RIGHT_SHIFT, "Right Shift" },
    { KEY_LEFT_CONTROL, "Left Ctrl" }, { KEY_RIGHT_CONTROL, "Right Ctrl" },
    { KEY_LEFT_ALT, "Left Alt" }, { KEY_RIGHT_ALT, "Right Alt" },
    { KEY_APOSTROPHE, "'" }, { KEY_COMMA, "," }, { KEY_MINUS, "-" },
    { KEY_PERIOD, "." }, { KEY_SLASH, "/" }, { KEY_SEMICOLON, ";" },
    { KEY_EQUAL, "=" }, { KEY_LEFT_BRACKET, "[" },
    { KEY_BACKSLASH, "\\" }, { KEY_RIGHT_BRACKET, "]" }, { KEY_GRAVE, "`" },
    { KEY_KP_DECIMAL, "Keypad ." }, { KEY_KP_DIVIDE, "Keypad /" },
    { KEY_KP_MULTIPLY, "Keypad *" }, { KEY_KP_SUBTRACT, "Keypad -" },
    { KEY_KP_ADD, "Keypad +" }, { KEY_KP_ENTER, "Keypad Enter" },
};

static const char *rl_key_name(int k)
{
    static char buf[16];
    int i;

    if (k >= KEY_A && k <= KEY_Z) {
        snprintf(buf, sizeof buf, "%c", 'A' + (k - KEY_A));
        return buf;
    }
    if (k >= KEY_ZERO && k <= KEY_NINE) {
        snprintf(buf, sizeof buf, "%c", '0' + (k - KEY_ZERO));
        return buf;
    }
    if (k >= KEY_F1 && k <= KEY_F12) {
        snprintf(buf, sizeof buf, "F%d", 1 + (k - KEY_F1));
        return buf;
    }
    if (k >= KEY_KP_0 && k <= KEY_KP_9) {
        snprintf(buf, sizeof buf, "Keypad %d", k - KEY_KP_0);
        return buf;
    }
    for (i = 0; i < (int)(sizeof RL_SDL / sizeof RL_SDL[0]); i++)
        if (RL_SDL[i].rl == k)
            return RL_SDL[i].sdl;
    return NULL;
}

static int  ctl_wait = -1;      /* the pad listening for its key, -1 none */
static char ctl_note[96];

/* The login art, at file scope so a frame pumped mid-update draws the same
 * face the menu does. Loaded and unloaded by launch_gui_run. */
static Texture2D gui_bg;

/*
 * One frame of "the launcher is doing something", drawn from inside the
 * blocking update: do_play runs the Play callback outside Begin/EndDrawing,
 * so pumping a whole frame here is legal — and it is what keeps the window
 * repainting (and, on Windows, out of "Not Responding") while a download
 * runs. Throttled by wall clock so a fast download is not slowed to the
 * vsync: a skipped frame only delays the next line by 50 ms.
 */
void launch_gui_progress(const char *line)
{
    static double last;
    double now;
    int sw, sh;
    Rectangle panel;

    if (!IsWindowReady())
        return;
    now = GetTime();
    if (now - last < 0.05)
        return;
    last = now;
    sw = gui_w();
    sh = gui_h();
    gui_begin();
    if (gui_bg.id != 0)
        cover_texture(gui_bg, sw, sh);
    else
        ClearBackground((Color){ 18, 28, 36, 255 });
    DrawRectangle(0, 0, sw, sh, (Color){ 0, 0, 0, 70 });
    panel = (Rectangle){ ((float)sw - 560.0f) * 0.5f,
                         ((float)sh - 128.0f) * 0.5f, 560.0f, 128.0f };
    draw_frame(panel, "Updating");
    text_at(0, line, panel.x + 24.0f, panel.y + 56.0f, 15.0f,
            (Color){ 224, 224, 224, 255 });
    text_at(0, "the game starts when this finishes",
            panel.x + 24.0f, panel.y + 84.0f, 15.0f,
            (Color){ 150, 160, 170, 255 });
    gui_end();
}

static int draw_controls(struct launch_gui_host *host, int from_settings)
{
    mmo_launch_settings *s = host->set;
    int sw = gui_w();
    int sh = gui_h();
    int leave;
    float ww = 640.0f, wh = 336.0f;
    float wx, wy, y0, colw;
    Rectangle panel;
    int i;

    if (ww > (float)sw - 24.0f)
        ww = (float)sw - 24.0f;
    if (wh > (float)sh - 24.0f)
        wh = (float)sh - 24.0f;
    wx = ((float)sw - ww) * 0.5f;
    wy = ((float)sh - wh) * 0.5f;
    panel = (Rectangle){ wx, wy, ww, wh };
    draw_frame(panel, "Controls");

    /* Two columns of six, the DS order reading down. Each row is the button,
     * what the field does with it, and the key it answers to; the key IS the
     * control, so clicking it is how it changes. */
    y0 = wy + 52.0f;
    colw = (ww - 60.0f) * 0.5f;
    for (i = 0; i < MMO_LAUNCH_PADS; i++) {
        float cx = wx + 24.0f + (float)(i / 6) * (colw + 12.0f);
        float cy = y0 + (float)(i % 6) * 34.0f;
        char cur[MMO_LAUNCH_TEXT], shown[MMO_LAUNCH_TEXT + 12];
        int dup = 0, j;

        mmo_launch_bind_get(s->bind, i, cur, sizeof cur);
        for (j = 0; j < MMO_LAUNCH_PADS && !dup; j++) {
            char other[MMO_LAUNCH_TEXT];

            if (j != i &&
                mmo_launch_bind_get(s->bind, j, other, sizeof other) == 0 &&
                strcasecmp(other, cur) == 0)
                dup = 1;
        }
        label_left((Rectangle){ cx, cy, colw - 134.0f, 26 },
                   mmo_launch_pad_label(i));
        if (ctl_wait == i)
            snprintf(shown, sizeof shown, "press a key...");
        else
            snprintf(shown, sizeof shown, dup ? "%s (shared)" : "%s", cur);
        if (GuiButton((Rectangle){ cx + colw - 130.0f, cy, 130, 26 }, shown)) {
            ctl_wait = (ctl_wait == i) ? -1 : i;
            ctl_note[0] = '\0';
        }
    }

    /* The listening row takes the next key. Esc backs out; a key this table
     * cannot name is refused with a line, never bound to a guess. */
    leave = ctl_wait < 0 && IsKeyPressed(KEY_ESCAPE);
    if (ctl_wait >= 0) {
        if (IsKeyPressed(KEY_ESCAPE)) {
            ctl_wait = -1;
        } else {
            int k = GetKeyPressed();

            if (k > 0) {
                const char *name = rl_key_name(k);

                if (name == NULL) {
                    snprintf(ctl_note, sizeof ctl_note,
                             "that key has no name here -- try another");
                } else if (mmo_launch_bind_set(s->bind, sizeof s->bind,
                                               ctl_wait, name) != 0) {
                    snprintf(ctl_note, sizeof ctl_note,
                             "that key cannot be bound");
                } else {
                    ctl_note[0] = '\0';
                    ctl_wait = -1;
                }
            }
        }
    }

    {
        char line[160];
        Color c = { 206, 206, 206, 255 };

        if (ctl_wait >= 0)
            snprintf(line, sizeof line, "press the key for %s (Esc cancels)",
                     mmo_launch_pad_label(ctl_wait));
        else if (ctl_note[0] != '\0')
            snprintf(line, sizeof line, "%s", ctl_note);
        else
            snprintf(line, sizeof line,
                     "click a key to change it; two rows sharing a key both fire");
        if (ctl_note[0] != '\0' && ctl_wait < 0)
            c = (Color){ 236, 170, 150, 255 };
        text_at(0, line, wx + 24.0f, y0 + 6.0f * 34.0f + 6.0f, 15.0f, c);
    }

    /* Defaults erases the row, because empty IS the default map — there is
     * no second copy to restore from. */
    if (GuiButton((Rectangle){ wx + 24.0f, wy + wh - 44.0f, 120, 28 },
                  "Defaults")) {
        s->bind[0] = '\0';
        ctl_wait = -1;
        ctl_note[0] = '\0';
    }
    if (GuiButton((Rectangle){ wx + ww - 120.0f, wy + wh - 44.0f, 96, 28 },
                  "Back") || leave) {
        ctl_wait = -1;
        ctl_note[0] = '\0';
        return from_settings ? VIEW_SETTINGS : VIEW_LOGIN;
    }
    return VIEW_CONTROLS;
}

static int draw_browse(mmo_launch_settings *s)
{
    int sw = gui_w();
    int sh = gui_h();
    float ww = (float)sw - 120.0f, wh = (float)sh - 80.0f;
    float wx = 60.0f, wy = 40.0f;
    Rectangle panel, box;
    float y;
    int i, opened = -1;

    if (ww < 480.0f)
        ww = (float)sw - 16.0f, wx = 8.0f;
    if (wh < 300.0f)
        wh = (float)sh - 16.0f, wy = 8.0f;
    panel = (Rectangle){ wx, wy, ww, wh };
    draw_frame(panel, "Choose your cartridges");

    y = wy + 48.0f;

    /* Three, not one, said before the path: a window titled after a single
     * ROM had players bringing Platinum alone and learning about the other
     * two from the refusal. */
    text_at(0, "Play needs all three cartridges in one folder: Platinum,"
               " Heart Gold and Black.",
            wx + 20.0f, y, 15.0f, (Color){ 232, 232, 232, 255 });
    y += 22.0f;

    /* Where it is, in one line that ellipsises from the FRONT: the end of a
     * path is the part that tells a person where they are. */
    {
        const char *shown = br.dir;
        char cut[MMO_LAUNCH_PATH + 4];
        float room = ww - 40.0f;

        if (text_dim(0, shown, 15.0f).x > room) {
            size_t L = strlen(shown);
            size_t drop = 0;

            while (drop < L) {
                snprintf(cut, sizeof cut, "...%s", shown + drop);
                if (text_dim(0, cut, 15.0f).x <= room)
                    break;
                drop++;
            }
            shown = cut;
        }
        text_at(0, shown, wx + 20.0f, y, 15.0f,
                (Color){ 224, 224, 224, 255 });
    }
    y += 24.0f;

    /* The folders a cartridge is actually in, one press each. */
    {
        float bx = wx + 20.0f;

        for (i = 0; i < br.nplaces; i++) {
            float bwid = text_dim(0, br.places[i].label, 15.0f).x + 24.0f;

            if (bx + bwid > wx + ww - 20.0f)
                break;
            if (GuiButton((Rectangle){ bx, y, bwid, 26 }, br.places[i].label))
                browse_go(br.places[i].dir);
            bx += bwid + 8.0f;
        }
    }
    y += 34.0f;

    box = (Rectangle){ wx + 20.0f, y, ww - 40.0f, wh - (y - wy) - 100.0f };
    {
        int before = br.active;

        GuiListViewEx(box, br.ptr, br.n, &br.scroll, &br.active, &br.focus);

        /* Double-click is what a file window does. raygui reports only which
         * row is active AND clears it when the row already selected is
         * pressed again -- which is exactly the press a double-click is made
         * of -- so the row from before the call is the one that was hit. */
        if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) &&
            CheckCollisionPointRec(GetMousePosition(), box)) {
            int row = br.active >= 0 ? br.active : before;
            double now = GetTime();

            if (row >= 0) {
                if (row == br.click_row && now - br.click_at < 0.5)
                    opened = row;
                br.click_row = row;
                br.click_at = now;
                br.active = row;
            }
        }
    }

    /* And the keys, so the whole window works without the mouse. */
    if (IsKeyPressed(KEY_DOWN) && br.n > 0)
        br.active = br.active + 1 >= br.n ? br.n - 1 : br.active + 1;
    if (IsKeyPressed(KEY_UP) && br.n > 0)
        br.active = br.active <= 0 ? 0 : br.active - 1;
    if (IsKeyPressed(KEY_ENTER) && br.active >= 0)
        opened = br.active;
    if (IsKeyPressed(KEY_BACKSPACE))
        parent_dir(br.dir, sizeof br.dir), browse_load();
    if (IsKeyPressed(KEY_ESCAPE))
        br.on = 0;
    /* Keep the chosen row on screen when the keys moved it. The row pitch is
     * the list's own, and raygui throws the scroll back to the top if it is
     * ever past the last full page. */
    if (br.active >= 0) {
        int pitch = GuiGetStyle(LISTVIEW, LIST_ITEMS_HEIGHT)
            + GuiGetStyle(LISTVIEW, LIST_ITEMS_SPACING);
        int rows = pitch > 0 ? (int)box.height / pitch : 1;

        if (rows < 1)
            rows = 1;
        if (rows > br.n)
            rows = br.n;
        if (br.active < br.scroll)
            br.scroll = br.active;
        else if (br.active >= br.scroll + rows)
            br.scroll = br.active - rows + 1;
        if (br.scroll > br.n - rows)
            br.scroll = br.n - rows;
        if (br.scroll < 0)
            br.scroll = 0;
    }

    /* Whether this folder is one the game could start from. */
    {
        const char *keys = "Enter opens   Backspace goes up   Esc closes";
        Vector2 ks = text_dim(0, keys, 15.0f);

        text_at(0, br.note, wx + 20.0f, wy + wh - 62.0f, 15.0f,
                br.note_ok ? (Color){ 150, 222, 150, 255 }
                           : (Color){ 214, 200, 150, 255 });
        text_at(0, keys, wx + ww - 20.0f - ks.x, wy + wh - 61.0f, 15.0f,
                (Color){ 170, 178, 186, 255 });
    }

    {
        float by = wy + wh - 40.0f;
        int can_folder = br.note_ok;
        int can_file = br.active >= 0 && br.active < br.n && br.kind[br.active] == 2;

        if (!can_folder)
            GuiDisable();
        if (GuiButton((Rectangle){ wx + 20.0f, by, 150, 28 }, "Use this folder")) {
            snprintf(s->rom, sizeof s->rom, "%s", br.dir);
            br.on = 0;
        }
        if (!can_folder)
            GuiEnable();
        if (!can_file)
            GuiDisable();
        if (GuiButton((Rectangle){ wx + 178.0f, by, 130, 28 }, "Use this file"))
            browse_pick(s, br.active);
        if (!can_file)
            GuiEnable();
        if (GuiButton((Rectangle){ wx + ww - 120.0f, by, 100, 28 }, "Cancel"))
            br.on = 0;
    }

    if (opened >= 0)
        browse_pick(s, opened);
    return br.on ? VIEW_BROWSE : br.back;
}

/*
 * ------------------------------------------------------ what machine this is
 *
 * GL_RENDERER, off the context raylib has just made. raylib publishes no
 * renderer name of its own, so the name comes from GL -- through raylib's own
 * loader (rlGetProcAddress) rather than by calling glGetString directly, which
 * would mean a GL header and a GL library on the link line on each of the
 * three hosts this builds for. The loader is already there and already knows
 * where the symbol lives on each.
 *
 * AND THE POINTER IS __stdcall ON WINDOWS, WHICH IS NOT A DETAIL HERE. That
 * build is a 32-bit PE, where a stdcall callee pops the arguments itself;
 * calling one through a cdecl pointer leaves the stack four bytes out at every
 * call and the damage shows up somewhere else entirely.
 */
#ifdef _WIN32
#define MMO_GLAPI __stdcall
#else
#define MMO_GLAPI
#endif
#define MMO_GL_RENDERER 0x1F01u
typedef const unsigned char *(MMO_GLAPI *mmo_gl_string_fn)(unsigned int);

static void probe_machine(struct mmo_host_facts *f)
{
    mmo_gl_string_fn get_string;
    const unsigned char *name;
    int monitor;

    memset(f, 0, sizeof *f);
    f->cpus = mmo_plat_cpus();
    monitor = GetCurrentMonitor();
    f->screen_w = GetMonitorWidth(monitor);
    f->screen_h = GetMonitorHeight(monitor);
    get_string = (mmo_gl_string_fn)rlGetProcAddress("glGetString");
    if (get_string == NULL)
        return;
    name = get_string(MMO_GL_RENDERER);
    if (name != NULL)
        snprintf(f->gpu, sizeof f->gpu, "%s", (const char *)name);
}

/*
 * The graphics rows an install gets the first time it is opened, from the
 * machine rather than from a constant (host_rules.h). Once only: this runs
 * when there was no launcher.cfg to read, before the first frame is drawn, so
 * the panel shows what was chosen and the file the session writes keeps it.
 *
 * THE NAME IS THIS PROCESS'S DEVICE, NOT NECESSARILY THE GAME'S. A laptop with
 * two GPUs hands each program whichever one its driver's rules pick, so the
 * game can be drawing on the other one. Both answers are defaults a player can
 * move, and of the two the conservative one is the right one to be wrong with.
 */
static void first_launch_defaults(struct launch_gui_host *host)
{
    struct mmo_host_facts f;
    struct mmo_host_defaults d;

    probe_machine(&f);
    mmo_host_decide(&f, &d);
    host->set->hd3d  = d.hd3d;
    host->set->light = d.light;
    host->set->lamps = d.lamps;
    host->set->water = d.water;
    if (host->note != NULL) {
        char line[320];

        snprintf(line, sizeof line, "first launch: %s", d.why);
        host->note(host->ctx, line);
    }
}

/* The vsync fallback. Past 30 frames of warm-up (textures and fonts load in
 * the first ones), if most of the next 30 took under 1/240 s, nothing is
 * holding the swap and the loop would draw a menu as fast as the GPU can: cap
 * it. Decided once; a display that changes rate later is still paced by the
 * swap. */
static void frame_pacing(void)
{
    static int frames, fast;

    if (frames < 0)
        return;
    if (++frames <= 30)
        return;
    if (GetFrameTime() < 1.0f / 240.0f)
        fast++;
    if (frames < 60)
        return;
    if (fast > 15)
        SetTargetFPS(60);
    frames = -1;
}

/* A page as large as this screen has room for it, on a handheld; the numbers
 * are each page's own with a margin. A desktop's window is the player's. */
static void zoom_for(int view)
{
    float z = view == VIEW_GRAPHICS ? hand_zoom(584.0f, 580.0f)
                                    : hand_zoom(680.0f, 512.0f);

    if (z == ui_zoom)
        return;
    ui_zoom = z;
    SetMouseScale(1.0f / z, 1.0f / z);
    style_login();
}

int launch_gui_run(struct launch_gui_host *host)
{
    mmo_launch_settings *s;
    bool edit[ED_N] = { 0 };
    bool remember;
    int  playing = 0;
    int view = VIEW_LOGIN;
    int gfx_from_settings = 0;
    int ctl_from_settings = 0;
    int shot_left = 0;
    const char *shot_path;
    Texture2D wordmark;

    if (host == NULL || host->set == NULL)
        return 1;
    s = host->set;
    remember = s->pass[0] != '\0' || s->user[0] != '\0';

    /* ONE PACER. This used to be SetTargetFPS(60) over a swap the driver
     * already holds to the display -- raylib sleeps most of a frame, the swap
     * then waits for the next vblank, and the two beat: a fifth of the frames
     * on Windows took two vblanks, and raylib's spin at the end of each sleep
     * was 8% of the idle front door's CPU (2026-10-02, PresentMon and
     * `windows/dev.sh trace hot`). The display paces it now; the cap is only
     * the fallback for a driver that overrides vsync off, found by the first
     * frames arriving faster than any display draws them (frame_pacing). */
    hand_begin();
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(WIN_W, WIN_H, "Platinum Revamped");
    {
        char pic[1024] = "", name[1024] = "";

        find_res(pic, sizeof pic, "bg.png");
        find_res(name, sizeof name, "wordmark.png");
        hand_open(pic, name);
    }
    SetExitKey(KEY_NULL);
    SetTargetFPS(0);

    /* The window is up, so there is a GL context to ask what this machine
     * draws with, and an install that has never been opened is still holding
     * the constants. */
    if (host->first_run)
        first_launch_defaults(host);

    /* The face is whatever this machine has (platform.h): DejaVu where a
     * distribution ships it, the system UI face on Windows. Without one the
     * built-in raylib font draws, which is legible and plain. */
    have_font = 0;
    font_bake_n[0] = font_bake_n[1] = 0;
    font_face[0][0] = font_face[1][0] = '\0';
    if (mmo_plat_ui_font(0, font_face[0], sizeof font_face[0]) == 0) {
        if (mmo_plat_ui_font(1, font_face[1], sizeof font_face[1]) != 0)
            snprintf(font_face[1], sizeof font_face[1], "%s", font_face[0]);
        have_font = 1;
        /* One bake up front says whether the face on this machine loads at
         * all; style_login() below is what hands raygui its own. */
        face_metrics();
        ui_font(0, ui_px(16.0f));
        if (font_bake_n[0] == 0)
            have_font = 0;
    }
    style_login();
    gui_bg = load_res("bg.png");
    wordmark = load_res("wordmark.png");
    if (gui_bg.id != 0)
        SetTextureFilter(gui_bg, TEXTURE_FILTER_BILINEAR);
    if (wordmark.id != 0)
        SetTextureFilter(wordmark, TEXTURE_FILTER_BILINEAR);
    shot_path = platrevamp_dev_env("PLATREVAMP_LAUNCH_SHOT");
    if (shot_path != NULL && shot_path[0] != '\0') {
        const char *shot_view = platrevamp_dev_env("PLATREVAMP_LAUNCH_SHOT_VIEW");

        shot_left = 10;
        if (shot_view != NULL) {
            if (strcmp(shot_view, "settings") == 0)
                view = VIEW_SETTINGS;
            else if (strcmp(shot_view, "graphics") == 0)
                view = VIEW_GRAPHICS;
            else if (strcmp(shot_view, "controls") == 0)
                view = VIEW_CONTROLS;
            else if (strcmp(shot_view, "online") == 0)
                view = VIEW_ONLINE;
            else if (strcmp(shot_view, "browse") == 0) {
                browse_open(s, VIEW_LOGIN);
                view = VIEW_BROWSE;
            }
        }
    }

    while (!WindowShouldClose()) {
        int next;
        if (br.on)
            view = VIEW_BROWSE;
        zoom_for(view);

        gui_begin();
        if (gui_bg.id != 0)
            cover_texture(gui_bg, gui_w(), gui_h());
        else
            ClearBackground((Color){ 18, 28, 36, 255 });
        DrawRectangle(0, 0, gui_w(), gui_h(),
                      (Color){ 0, 0, 0, 70 });

        if (view == VIEW_BROWSE)
            next = draw_browse(s);
        else if (view == VIEW_SETTINGS)
            next = HAND_BUILD ? draw_hand_settings(s) : draw_settings(host, edit);
        else if (view == VIEW_RESTORE)
            next = draw_restore(host);
        else if (view == VIEW_GRAPHICS)
            next = draw_graphics(host, gfx_from_settings);
        else if (view == VIEW_CONTROLS)
            next = draw_controls(host, ctl_from_settings);
        else
            next = launch_gui_logingui(host, wordmark, edit, &remember, &playing,
                                       view == VIEW_ONLINE);

        if (next == VIEW_GRAPHICS && view != VIEW_GRAPHICS)
            gfx_from_settings = view == VIEW_SETTINGS;
        if (next == VIEW_CONTROLS && view != VIEW_CONTROLS)
            ctl_from_settings = view == VIEW_SETTINGS;

        hand_frame(view, ui_zoom);
        gui_end();
        frame_pacing();
        if (shot_left > 0 && --shot_left == 0) {
            TakeScreenshot(shot_path);
            break;
        }
        if (next < 0)
            break;
        view = next;
    }

    if (!remember)
        s->pass[0] = '\0';

    if (gui_bg.id != 0)
        UnloadTexture(gui_bg);
    if (wordmark.id != 0)
        UnloadTexture(wordmark);
    {
        int b, i;

        for (b = 0; b < 2; b++)
            for (i = 0; i < font_bake_n[b]; i++)
                UnloadFont(font_bake[b][i]);
        font_bake_n[0] = font_bake_n[1] = 0;
    }
    hand_close();
    CloseWindow();
    return 0;
}
