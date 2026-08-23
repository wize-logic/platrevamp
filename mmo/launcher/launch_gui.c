/* launch_gui.c — the front door as the retail login screen.
 *
 * origin: retail | launch_gui_logingui — login-window widget tree and
 * strings 1000–1002, 1008–1009, 1025 from 31914 rF0 / strings_en.xml /
 * main-widgets.xml logingui. Art is original; theme PNGs are not shipped.
 *
 * raylib draws; raygui is the widgets. The face is logingui: a full-window
 * picture, the wordmark, a small centered LOGIN frame (username and password
 * side by side, Remember Me, LOGIN), and Settings / Exit on the right rail.
 * Everything else lives behind Settings. Browse is a file list in this window.
 */

#include "launch_gui.h"

#include "launch_plan.h"

#include <dirent.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "platform.h"

#include "raylib.h"

#define RAYGUI_IMPLEMENTATION
#include "raygui.h"

#define WIN_W 1024
#define WIN_H 640

#define BROWSE_MAX 256
#define BROWSE_NAME 256

enum {
    ED_USER = 0,
    ED_PASS,
    ED_CHARACTER,
    ED_ROM,
    ED_SAVE,
    ED_BIND,
    ED_N
};

enum {
    VIEW_LOGIN = 0,
    VIEW_SETTINGS,
    VIEW_GRAPHICS,
    VIEW_BROWSE
};

static const char *const layout_opts = "smart;stacked;wide;fill";
static const char *const filter_opts = "nearest;linear;scale2x";
static const char *const fit_opts    = "aspect;integer;stretch";
static const char *const button_opts = "normal;start-is-x;l-is-a";
static const char *const start_opts  = "the title screen;the world";
/* Index 0 is off, so this indexes `session` directly. */
static const char *const session_opts = "single player;online";
static const char *const pace_opts   = "console rate (60 fps);unlimited";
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
    struct place places[4];
    int    nplaces;
    /* Whether this folder is one the game could start from, in words. */
    char note[192];
    int  note_ok;
};

static struct browse br;
static Font font_ui;
static Font font_title;
static int  have_font;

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

/* What this folder means to the game, said in the words the check itself
 * uses so the browse window and a refused launch never disagree. */
static void browse_note(void)
{
    char romfile[MMO_LAUNCH_PATH];

    if (mmo_launch_rom_file(br.dir, romfile, sizeof romfile) == 0) {
        const char *base = mmo_plat_last_sep(romfile);

        snprintf(br.note, sizeof br.note, "%s is here -- Use this folder",
                 base != NULL ? base + 1 : romfile);
        br.note_ok = 1;
        return;
    }
    snprintf(br.note, sizeof br.note,
             "no %s here -- open a folder, or pick a .nds below",
             MMO_LAUNCH_ROM_NAME);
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
    char manifest[MMO_LAUNCH_PATH];
    char driver[MMO_LAUNCH_PATH];
    const char *eng = getenv("ENGINE_DIR");
    int n = 0;

    if (mmo_plat_home(buf, sizeof buf) == 0 && stat(buf, &st) == 0) {
        snprintf(br.places[n].label, sizeof br.places[n].label, "Home");
        snprintf(br.places[n].dir, sizeof br.places[n].dir, "%s", buf);
        n++;
    }
    {
        char exe[MMO_LAUNCH_PATH];

        if (mmo_plat_exe_path(exe, sizeof exe) != 0)
            snprintf(exe, sizeof exe, "platrevamp-launch");
        mmo_launch_import_paths(exe, buf, sizeof buf, manifest, sizeof manifest,
                                driver, sizeof driver);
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
    if (s->rom[0] != '\0' && n < 4) {
        snprintf(buf, sizeof buf, "%s", s->rom);
        if (stat(buf, &st) != 0 || !S_ISDIR(st.st_mode))
            parent_dir(buf, sizeof buf);
        if (buf[0] != '\0' && stat(buf, &st) == 0) {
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
static int rom_status(const mmo_launch_settings *s, char *out, size_t cap)
{
    char romfile[MMO_LAUNCH_PATH];
    const char *base;
    struct stat st;

    if (s->rom[0] == '\0') {
        snprintf(out, cap, "No ROM chosen yet");
        return 0;
    }
    if (mmo_launch_rom_file(s->rom, romfile, sizeof romfile) != 0) {
        if (stat(s->rom, &st) == 0 && S_ISDIR(st.st_mode))
            snprintf(out, cap, "No %s in that folder", MMO_LAUNCH_ROM_NAME);
        else
            snprintf(out, cap, "That ROM cannot be read");
        return 0;
    }
    base = mmo_plat_last_sep(romfile);
    snprintf(out, cap, "ROM ready: %s", base != NULL ? base + 1 : romfile);
    return 1;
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
    GuiSetStyle(DEFAULT, TEXT_SIZE, 16);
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
    if (have_font)
        GuiSetFont(font_ui);
}

static void draw_frame(Rectangle r, const char *title)
{
    DrawRectangleRounded(r, 0.03f, 6, (Color){ 28, 32, 38, 235 });
    DrawRectangleRoundedLinesEx(r, 0.03f, 6, 1.5f, (Color){ 74, 85, 96, 255 });
    if (title != NULL && title[0] != '\0') {
        float size = 18.0f;
        Font f = have_font ? font_title : GetFontDefault();
        Vector2 ts = MeasureTextEx(f, title, size, 1.0f);

        DrawTextEx(f, title,
                   (Vector2){ r.x + (r.width - ts.x) * 0.5f, r.y + 14.0f },
                   size, 1.0f, WHITE);
    }
}

/* Password field: retail editfield passwordChar is 35 ('#'). Enter submits. */
static int password_box(Rectangle r, char *pass, int cap, bool *edit)
{
    Vector2 mouse = GetMousePosition();
    char shown[128];
    int n, ch;
    Font f = have_font ? font_ui : GetFontDefault();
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
    DrawTextEx(f, shown,
               (Vector2){ r.x + 8.0f, r.y + (r.height - 16.0f) * 0.5f },
               16.0f, 1.0f, WHITE);
    if (*edit && (((int)(GetTime() * 2.0)) & 1)) {
        Vector2 tw = MeasureTextEx(f, shown, 16.0f, 1.0f);

        DrawRectangle((int)(r.x + 8.0f + tw.x), (int)(r.y + 6.0f),
                      1, (int)(r.height - 12.0f), WHITE);
    }
    return 0;
}

void launch_gui_hide_for_session(void)
{
    if (IsWindowReady())
        SetWindowState(FLAG_WINDOW_HIDDEN);
}

static int do_play(struct launch_gui_host *host, int *playing)
{
    if (host->play == NULL || *playing)
        return 0;
    *playing = 1;
    EndDrawing();
    /* Stay mapped until the game window exists. Hiding first leaves WSLg
     * with nothing to hand keyboard focus to, and the new X11 window
     * never sees a key. */
    host->play(host->ctx);
    ClearWindowState(FLAG_WINDOW_HIDDEN);
    SetWindowFocused();
    *playing = 0;
    return 1;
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
        Font f = have_font ? font_ui : GetFontDefault();

        DrawTextEx(f, hint,
                   (Vector2){ r.x + 8.0f, r.y + (r.height - 14.0f) * 0.5f },
                   14.0f, 1.0f, (Color){ 138, 146, 154, 255 });
    }
    return toggled;
}

/* The retail login face: logo, login-window, right-rail Settings / Exit. */
static int launch_gui_logingui(struct launch_gui_host *host, Texture2D wordmark,
                               bool *edit, bool *remember, int *playing)
{
    mmo_launch_settings *s = host->set;
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();
    float ww, wh, wx, wy;
    float logo_w, logo_h, logo_x, logo_y;
    Rectangle panel, user_l, pass_l, user_b, pass_b, login_b, rem_b;
    float col_w, gap, pad, top;
    int submitted = 0;
    int browse = 0;
    char rom_why[220];
    int rom_ok = rom_status(s, rom_why, sizeof rom_why);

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
        const char *t = "PLATREVAMP";
        Font f = have_font ? font_title : GetFontDefault();
        Vector2 ts = MeasureTextEx(f, t, 42.0f, 1.0f);

        logo_y = (float)sh * 0.18f;
        logo_h = 56.0f;
        DrawTextEx(f, t,
                   (Vector2){ ((float)sw - ts.x) * 0.5f, logo_y },
                   42.0f, 1.0f, WHITE);
    }

    /* login-window: min 300x150, dialog padding 60,20,20,20, two columns. */
    ww = 440.0f;
    wh = 214.0f;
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
    GuiCheckBox(rem_b, "Remember Me", remember);
    /* Nothing can start without a game to start, so the button says so
     * rather than taking the press and failing a second later. */
    if (!rom_ok)
        GuiDisable();
    if (GuiButton(login_b, rom_ok ? "LOGIN" : "NO ROM"))
        submitted = 1;
    if (!rom_ok) {
        GuiEnable();
        submitted = 0;
    }

    /* Right rail: retail CP1 buttons are 200x26, stacked from the bottom. */
    {
        float bw = 200.0f, bh = 26.0f;
        float bx = (float)sw - bw - 8.0f;
        float by = (float)sh - (bh * 3.0f + 16.0f);

        DrawRectangleRounded((Rectangle){ bx - 6.0f, by - 6.0f, bw + 12.0f, bh * 3.0f + 20.0f },
                             0.12f, 4, (Color){ 20, 24, 28, 200 });
        if (GuiButton((Rectangle){ bx, by, bw, bh }, "Settings"))
            return VIEW_SETTINGS;
        if (GuiButton((Rectangle){ bx, by + bh + 4.0f, bw, bh }, "Graphics"))
            return VIEW_GRAPHICS;
        if (GuiButton((Rectangle){ bx, by + (bh + 4.0f) * 2.0f, bw, bh }, "Exit"))
            return -1;
    }

    {
        const char *line = host->status != NULL ? host->status : "";
        Color c = (host->status_bad != NULL && *host->status_bad)
            ? (Color){ 240, 153, 153, 255 }
            : (Color){ 206, 206, 206, 255 };
        Font f = have_font ? font_ui : GetFontDefault();
        float y = panel.y + panel.height + 10.0f;

        if (host->conn != NULL && host->conn[0] != '\0') {
            Color cc = {
                (unsigned char)((host->conn_colour >> 16) & 0xFF),
                (unsigned char)((host->conn_colour >> 8) & 0xFF),
                (unsigned char)(host->conn_colour & 0xFF), 255
            };

            DrawTextEx(f, host->conn,
                       (Vector2){ panel.x, y }, 14.0f, 1.0f, cc);
            y += 18.0f;
        }
        if (line[0] != '\0')
            DrawTextEx(f, line, (Vector2){ panel.x, y }, 14.0f, 1.0f, c);
    }

    /* The footer is the ROM, because a first run cannot start without one and
     * a path in small grey type at the bottom of the window is not a thing
     * anybody reads. Green when the game could start; a button when it could
     * not, so choosing one never means finding Settings first. */
    {
        const char *why = rom_why;
        int ok = rom_ok;
        Font f = have_font ? font_ui : GetFontDefault();
        float bh = 28.0f;
        float by = (float)sh - bh - 10.0f;
        Vector2 ts = MeasureTextEx(f, why, 15.0f, 1.0f);
        float pill = ts.x + 24.0f + (ok ? 0.0f : 132.0f);

        DrawRectangleRounded((Rectangle){ 10.0f, by - 4.0f, pill, bh + 8.0f },
                             0.35f, 6, (Color){ 20, 24, 28, 200 });
        DrawTextEx(f, why, (Vector2){ 22.0f, by + (bh - ts.y) * 0.5f },
                   15.0f, 1.0f,
                   ok ? (Color){ 150, 222, 150, 255 }
                      : (Color){ 240, 176, 150, 255 });
        if (!ok && GuiButton((Rectangle){ ts.x + 30.0f, by, 120.0f, bh },
                             "Choose ROM..."))
            browse = 1;
        DrawTextEx(f, "Albert Bierstadt, Rocky Mountain Landscape, 1870. Public domain.",
                   (Vector2){ 10.0f, by - 22.0f },
                   12.0f, 1.0f, (Color){ 220, 220, 220, 190 });
    }

    if (browse)
        return rom_browse(s, VIEW_LOGIN);
    if (submitted)
        do_play(host, playing);
    return VIEW_LOGIN;
}

static int draw_settings(struct launch_gui_host *host, bool *edit)
{
    mmo_launch_settings *s = host->set;
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();
    float ww = 640.0f, wh = 400.0f;
    float wx, wy, y, lx, fx, fw;
    Rectangle panel;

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

    /* No address and no port: which server this client belongs to is compiled
     * into it. All that is left of that row is whether to go there at all. */
    label_left((Rectangle){ lx, y, 120, 26 }, "Session");
    GuiComboBox((Rectangle){ fx, y, fw, 26 }, session_opts, &s->session);
    y += 32;
    label_left((Rectangle){ lx, y, 120, 26 }, "Character");
    hint_box((Rectangle){ fx, y, fw, 26 }, s->character,
             (int)sizeof s->character, &edit[ED_CHARACTER],
             "(ask at the character list)");
    y += 32;
    label_left((Rectangle){ lx, y, 120, 26 }, "ROM");
    hint_box((Rectangle){ fx, y, fw - 100, 26 }, s->rom, (int)sizeof s->rom,
             &edit[ED_ROM], "(a folder with " MMO_LAUNCH_ROM_NAME ")");
    if (GuiButton((Rectangle){ fx + fw - 96, y, 96, 26 }, "Browse..."))
        return rom_browse(s, VIEW_SETTINGS);
    y += 24;
    /* Whether what is typed above is a game, said under the row rather than
     * saved up for the moment LOGIN is pressed. */
    {
        char why[220];
        int ok = rom_status(s, why, sizeof why);
        Font f = have_font ? font_ui : GetFontDefault();

        DrawTextEx(f, why, (Vector2){ fx + 2.0f, y }, 13.0f, 1.0f,
                   ok ? (Color){ 150, 222, 150, 255 }
                      : (Color){ 236, 170, 150, 255 });
    }
    y += 22;
    /* A player's own second cartridge. The row says which one this install
     * wants and whether it is here, and the button appears only when there is
     * something to press -- a button that runs and reports nothing is what
     * this replaces, which is a make line in a terminal. */
    if (host->import_state != NULL) {
        const char *v = host->import_value != NULL ? host->import_value : "";
        int st = *host->import_state;

        label_left((Rectangle){ lx, y, 120, 26 }, "Cartridge art");
        if (st == MMO_LAUNCH_IMPORT_READY) {
            GuiLabel((Rectangle){ fx, y + 2, fw - 92, 22 }, v);
            if (GuiButton((Rectangle){ fx + fw - 88, y, 88, 26 }, "Import")) {
                if (host->import != NULL)
                    host->import(host->ctx);
            }
        } else {
            GuiLabel((Rectangle){ fx, y + 2, fw, 22 }, v);
        }
        y += 32;
    }
    label_left((Rectangle){ lx, y, 120, 26 }, "Save");
    hint_box((Rectangle){ fx, y, fw, 26 }, s->save, (int)sizeof s->save,
             &edit[ED_SAVE], "(the port's own save file)");
    y += 32;
    label_left((Rectangle){ lx, y, 120, 26 }, "Key map");
    hint_box((Rectangle){ fx, y, fw, 26 }, s->bind, (int)sizeof s->bind,
             &edit[ED_BIND], "(the default keys)");
    y += 36;
    label_left((Rectangle){ lx, y, 120, 26 }, "Start in");
    GuiComboBox((Rectangle){ fx, y, fw, 26 }, start_opts, &s->world);
    y += 32;
    {
        float half = (fw - 12.0f) * 0.5f;
        bool au = s->audio != 0;

        label_left((Rectangle){ lx, y, 120, 26 }, "Buttons");
        GuiComboBox((Rectangle){ fx, y, half, 26 }, button_opts, &s->button_mode);
        GuiCheckBox((Rectangle){ fx + half + 12.0f, y + 2, 22, 22 }, "Sound", &au);
        s->audio = au;
    }

    if (GuiButton((Rectangle){ wx + 24.0f, wy + wh - 44.0f, 120, 28 }, "Graphics"))
        return VIEW_GRAPHICS;
    if (GuiButton((Rectangle){ wx + ww - 120.0f, wy + wh - 44.0f, 96, 28 }, "Back"))
        return VIEW_LOGIN;
    return VIEW_SETTINGS;
}

/* The window before a frame exists: everything the plan turns into --scale,
 * --layout, PC_ASPECT and PC_HD3D, on its own panel behind one button. */
static int draw_graphics(struct launch_gui_host *host, int from_settings)
{
    mmo_launch_settings *s = host->set;
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();
    float ww = 560.0f, wh = 456.0f;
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
    hd = s->hd3d;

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

    /* Retail's per-map distance is 100; farther out shows more world. */
    {
        int cam = s->camera;

        label_left((Rectangle){ lx, y, 140, 26 }, "Camera dist %");
        GuiSpinner((Rectangle){ fx, y, half, 26 }, NULL, &cam,
                   MMO_LAUNCH_CAMERA_MIN, MMO_LAUNCH_CAMERA_MAX, false);
        s->camera = cam;
    }
    y += 32;

    label_left((Rectangle){ lx, y, 140, 26 }, "Render scale");
    GuiSpinner((Rectangle){ fx, y, half, 26 }, NULL, &rs, 1,
               MMO_LAUNCH_RS_MAX, false);
    s->render_scale = rs;
    y += 32;
    label_left((Rectangle){ lx, y, 140, 26 }, "HD 3D");
    GuiSpinner((Rectangle){ fx, y, half, 26 }, NULL, &hd, 1,
               MMO_LAUNCH_HD3D_MAX, false);
    s->hd3d = hd;
    y += 32;
    label_left((Rectangle){ lx, y, 140, 26 }, "Frame pacing");
    GuiComboBox((Rectangle){ fx, y, fw, 26 }, pace_opts, &s->pace);
    y += 32;

    label_left((Rectangle){ lx, y, 140, 26 }, "Layout");
    GuiComboBox((Rectangle){ fx, y, fw, 26 }, layout_opts, &s->layout);
    y += 32;
    label_left((Rectangle){ lx, y, 140, 26 }, "Filter");
    GuiComboBox((Rectangle){ fx, y, fw, 26 }, filter_opts, &s->filter);
    y += 32;
    label_left((Rectangle){ lx, y, 140, 26 }, "Fit");
    GuiComboBox((Rectangle){ fx, y, fw, 26 }, fit_opts, &s->fit);
    y += 32;
    {
        bool fs = s->fullscreen != 0;

        GuiCheckBox((Rectangle){ fx, y, 22, 22 }, "Fullscreen", &fs);
        s->fullscreen = fs;
    }

    if (GuiButton((Rectangle){ wx + ww - 120.0f, wy + wh - 44.0f, 96, 28 }, "Back"))
        return from_settings ? VIEW_SETTINGS : VIEW_LOGIN;
    return VIEW_GRAPHICS;
}

static int draw_browse(mmo_launch_settings *s)
{
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();
    float ww = (float)sw - 120.0f, wh = (float)sh - 80.0f;
    float wx = 60.0f, wy = 40.0f;
    Rectangle panel, box;
    Font f = have_font ? font_ui : GetFontDefault();
    float y;
    int i, opened = -1;

    if (ww < 480.0f)
        ww = (float)sw - 16.0f, wx = 8.0f;
    if (wh < 300.0f)
        wh = (float)sh - 16.0f, wy = 8.0f;
    panel = (Rectangle){ wx, wy, ww, wh };
    draw_frame(panel, "Choose your ROM");

    y = wy + 48.0f;

    /* Where it is, in one line that ellipsises from the FRONT: the end of a
     * path is the part that tells a person where they are. */
    {
        const char *shown = br.dir;
        char cut[MMO_LAUNCH_PATH + 4];
        float room = ww - 40.0f;

        if (MeasureTextEx(f, shown, 15.0f, 1.0f).x > room) {
            size_t L = strlen(shown);
            size_t drop = 0;

            while (drop < L) {
                snprintf(cut, sizeof cut, "...%s", shown + drop);
                if (MeasureTextEx(f, cut, 15.0f, 1.0f).x <= room)
                    break;
                drop++;
            }
            shown = cut;
        }
        DrawTextEx(f, shown, (Vector2){ wx + 20.0f, y }, 15.0f, 1.0f,
                   (Color){ 224, 224, 224, 255 });
    }
    y += 24.0f;

    /* The folders a cartridge is actually in, one press each. */
    {
        float bx = wx + 20.0f;

        for (i = 0; i < br.nplaces; i++) {
            float bwid = MeasureTextEx(f, br.places[i].label, 15.0f, 1.0f).x + 24.0f;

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
        Vector2 ks = MeasureTextEx(f, keys, 13.0f, 1.0f);

        DrawTextEx(f, br.note, (Vector2){ wx + 20.0f, wy + wh - 62.0f }, 14.0f,
                   1.0f,
                   br.note_ok ? (Color){ 150, 222, 150, 255 }
                              : (Color){ 214, 200, 150, 255 });
        DrawTextEx(f, keys,
                   (Vector2){ wx + ww - 20.0f - ks.x, wy + wh - 61.0f }, 13.0f,
                   1.0f, (Color){ 170, 178, 186, 255 });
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

int launch_gui_run(struct launch_gui_host *host)
{
    mmo_launch_settings *s;
    bool edit[ED_N] = { 0 };
    bool remember;
    int  playing = 0;
    int view = VIEW_LOGIN;
    int gfx_from_settings = 0;
    int shot_left = 0;
    const char *shot_path;
    Texture2D bg, wordmark;

    if (host == NULL || host->set == NULL)
        return 1;
    s = host->set;
    remember = s->pass[0] != '\0' || s->user[0] != '\0';

    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(WIN_W, WIN_H, "PlatRevamp");
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);

    /* The face is whatever this machine has (platform.h): DejaVu where a
     * distribution ships it, the system UI face on Windows. Without one the
     * built-in raylib font draws, which is legible and plain. */
    have_font = 0;
    {
        char face[512], bold[512];

        if (mmo_plat_ui_font(0, face, sizeof face) == 0) {
            font_ui = LoadFontEx(face, 16, NULL, 0);
            if (mmo_plat_ui_font(1, bold, sizeof bold) != 0)
                snprintf(bold, sizeof bold, "%s", face);
            font_title = LoadFontEx(bold, 22, NULL, 0);
            if (font_ui.texture.id != 0)
                have_font = 1;
        }
    }
    style_login();
    bg = load_res("bg.png");
    wordmark = load_res("wordmark.png");
    if (bg.id != 0)
        SetTextureFilter(bg, TEXTURE_FILTER_BILINEAR);
    if (wordmark.id != 0)
        SetTextureFilter(wordmark, TEXTURE_FILTER_BILINEAR);
    shot_path = getenv("PLATREVAMP_LAUNCH_SHOT");
    if (shot_path != NULL && shot_path[0] != '\0') {
        const char *shot_view = getenv("PLATREVAMP_LAUNCH_SHOT_VIEW");

        shot_left = 10;
        if (shot_view != NULL) {
            if (strcmp(shot_view, "settings") == 0)
                view = VIEW_SETTINGS;
            else if (strcmp(shot_view, "graphics") == 0)
                view = VIEW_GRAPHICS;
            else if (strcmp(shot_view, "browse") == 0) {
                browse_open(s, VIEW_LOGIN);
                view = VIEW_BROWSE;
            }
        }
    }

    while (!WindowShouldClose()) {
        int next;
        static int poll_tick;

        if (br.on)
            view = VIEW_BROWSE;

        /* Once a second, not once a frame: a cartridge dropped in with this
         * window open should change the row without a restart, and reading
         * two small files sixty times a second to notice it would be silly. */
        if (host->import_poll != NULL && ++poll_tick >= 60) {
            poll_tick = 0;
            host->import_poll(host->ctx);
        }

        BeginDrawing();
        if (bg.id != 0)
            cover_texture(bg, GetScreenWidth(), GetScreenHeight());
        else
            ClearBackground((Color){ 18, 28, 36, 255 });
        DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(),
                      (Color){ 0, 0, 0, 70 });

        if (view == VIEW_BROWSE)
            next = draw_browse(s);
        else if (view == VIEW_SETTINGS)
            next = draw_settings(host, edit);
        else if (view == VIEW_GRAPHICS)
            next = draw_graphics(host, gfx_from_settings);
        else
            next = launch_gui_logingui(host, wordmark, edit, &remember, &playing);

        if (next == VIEW_GRAPHICS && view != VIEW_GRAPHICS)
            gfx_from_settings = view == VIEW_SETTINGS;

        EndDrawing();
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

    if (bg.id != 0)
        UnloadTexture(bg);
    if (wordmark.id != 0)
        UnloadTexture(wordmark);
    if (have_font) {
        UnloadFont(font_ui);
        UnloadFont(font_title);
    }
    CloseWindow();
    return 0;
}
