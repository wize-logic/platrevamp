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

struct browse {
    int  on;
    char dir[MMO_LAUNCH_PATH];
    char names[BROWSE_MAX][BROWSE_NAME];
    int  kind[BROWSE_MAX]; /* 0 use, 1 up, 2 dir, 3 file */
    int  n;
    int  scroll;
    int  active;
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

static void browse_load(void)
{
    DIR *d;
    struct dirent *de;
    struct stat st;
    char path[MMO_LAUNCH_PATH];
    int n = 0;

    snprintf(br.names[n], BROWSE_NAME, "Use this folder");
    br.kind[n++] = 0;
    if (!at_root(br.dir)) {
        snprintf(br.names[n], BROWSE_NAME, "..");
        br.kind[n++] = 1;
    }
    d = opendir(br.dir);
    if (d != NULL) {
        while ((de = readdir(d)) != NULL && n < BROWSE_MAX) {
            size_t L;

            if (de->d_name[0] == '.')
                continue;
            if (join_path(path, sizeof path, br.dir, de->d_name) >= (int)sizeof path)
                continue;
            if (stat(path, &st) != 0)
                continue;
            if (S_ISDIR(st.st_mode)) {
                snprintf(br.names[n], BROWSE_NAME, "%s/", de->d_name);
                br.kind[n++] = 2;
                continue;
            }
            if (!S_ISREG(st.st_mode))
                continue;
            L = strlen(de->d_name);
            if (L < 4 || strcasecmp(de->d_name + L - 4, ".nds") != 0)
                continue;
            snprintf(br.names[n], BROWSE_NAME, "%s", de->d_name);
            br.kind[n++] = 3;
        }
        closedir(d);
    }
    br.n = n;
    br.active = 0;
    br.scroll = 0;
}

static void browse_open(const mmo_launch_settings *s)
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
    browse_load();
}

static void browse_pick(mmo_launch_settings *s, int idx)
{
    char path[MMO_LAUNCH_PATH];

    if (idx < 0 || idx >= br.n)
        return;
    if (br.kind[idx] == 0) {
        snprintf(s->rom, sizeof s->rom, "%s", br.dir);
        br.on = 0;
        return;
    }
    if (br.kind[idx] == 1) {
        parent_dir(br.dir, sizeof br.dir);
        browse_load();
        return;
    }
    if (br.kind[idx] == 2) {
        char name[BROWSE_NAME];

        snprintf(name, sizeof name, "%s", br.names[idx]);
        name[strlen(name) - 1] = '\0'; /* drop trailing / */
        if (join_path(path, sizeof path, br.dir, name) < (int)sizeof path) {
            snprintf(br.dir, sizeof br.dir, "%s", path);
            browse_load();
        }
        return;
    }
    if (join_path(path, sizeof path, br.dir, br.names[idx]) < (int)sizeof path) {
        snprintf(s->rom, sizeof s->rom, "%s", path);
        br.on = 0;
    }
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
    if (GuiTextBox(user_b, s->user, (int)sizeof s->user, edit[ED_USER]))
        edit[ED_USER] = !edit[ED_USER];
    if (edit[ED_USER] && IsKeyPressed(KEY_TAB)) {
        edit[ED_USER] = false;
        edit[ED_PASS] = true;
    }
    if (password_box(pass_b, s->pass, (int)sizeof s->pass, &edit[ED_PASS]))
        submitted = 1;
    GuiCheckBox(rem_b, "Remember Me", remember);
    if (GuiButton(login_b, "LOGIN"))
        submitted = 1;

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

    {
        char romline[540];
        const char *rom = s->rom[0] != '\0' ? s->rom : "--";
        Font f = have_font ? font_ui : GetFontDefault();

        snprintf(romline, sizeof romline, "NDS: %s", rom);
        DrawTextEx(f, "Albert Bierstadt, Rocky Mountain Landscape, 1870. Public domain.",
                   (Vector2){ 10.0f, (float)sh - 38.0f },
                   12.0f, 1.0f, (Color){ 220, 220, 220, 200 });
        DrawTextEx(f, romline, (Vector2){ 10.0f, (float)sh - 22.0f },
                   12.0f, 1.0f, (Color){ 200, 200, 200, 220 });
    }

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
    if (GuiTextBox((Rectangle){ fx, y, fw, 26 }, s->character, (int)sizeof s->character, edit[ED_CHARACTER]))
        edit[ED_CHARACTER] = !edit[ED_CHARACTER];
    y += 32;
    label_left((Rectangle){ lx, y, 120, 26 }, "ROM");
    if (GuiTextBox((Rectangle){ fx, y, fw - 92, 26 }, s->rom, (int)sizeof s->rom, edit[ED_ROM]))
        edit[ED_ROM] = !edit[ED_ROM];
    if (GuiButton((Rectangle){ fx + fw - 88, y, 88, 26 }, "Browse")) {
        browse_open(s);
        return VIEW_BROWSE;
    }
    y += 32;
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
    if (GuiTextBox((Rectangle){ fx, y, fw, 26 }, s->save, (int)sizeof s->save, edit[ED_SAVE]))
        edit[ED_SAVE] = !edit[ED_SAVE];
    y += 32;
    label_left((Rectangle){ lx, y, 120, 26 }, "Key map");
    if (GuiTextBox((Rectangle){ fx, y, fw, 26 }, s->bind, (int)sizeof s->bind, edit[ED_BIND]))
        edit[ED_BIND] = !edit[ED_BIND];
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
    float ww = (float)sw - 80.0f, wh = (float)sh - 80.0f;
    float wx = 40.0f, wy = 40.0f;
    Rectangle panel, box;
    char list[4096];
    int i, n = 0;

    if (ww < 320.0f)
        ww = (float)sw - 16.0f, wx = 8.0f;
    if (wh < 240.0f)
        wh = (float)sh - 16.0f, wy = 8.0f;
    panel = (Rectangle){ wx, wy, ww, wh };
    draw_frame(panel, "Choose a ROM");
    GuiLabel((Rectangle){ wx + 20, wy + 48, ww - 40, 22 }, br.dir);

    list[0] = '\0';
    for (i = 0; i < br.n; i++) {
        int add = (int)strlen(br.names[i]) + 1;

        if (n + add >= (int)sizeof list)
            break;
        if (n > 0)
            list[n - 1] = ';';
        memcpy(list + n, br.names[i], (size_t)add);
        n += add;
    }
    box = (Rectangle){ wx + 20, wy + 76, ww - 40, wh - 140 };
    GuiListView(box, list, &br.scroll, &br.active);
    if (GuiButton((Rectangle){ wx + 20, wy + wh - 48, 140, 32 }, "Open"))
        browse_pick(s, br.active);
    if (GuiButton((Rectangle){ wx + 172, wy + wh - 48, 120, 32 }, "Cancel"))
        br.on = 0;
    return br.on ? VIEW_BROWSE : VIEW_SETTINGS;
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
