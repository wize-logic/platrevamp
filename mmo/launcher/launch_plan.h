/*
 * launch_plan.h — what the front door remembers, and the two command lines it
 * turns that into.
 *
 * Starting this game means starting two programs: the port, which renders into
 * a /dev/shm page, and the window, which presents it. The port takes its
 * settings from the environment and the window from its argv, so "play" is not
 * one exec but a pair of them plus a channel name they agree on. Everything in
 * this file is that arithmetic — settings in, a channel and two argument
 * vectors out — and none of it is SDL, so the suite can hold it to its
 * properties without a screen (the same split view_geom.c is built on).
 *
 * Every flag the plan emits is one the receiving program documents on its own
 * --help; nothing here invents an option. Where the window would refuse a
 * combination (scale2x below render scale 2), mmo_launch_check refuses it here,
 * with the same reason, rather than launching into a window that exits 2.
 */

#ifndef PLATREVAMP_LAUNCH_PLAN_H
#define PLATREVAMP_LAUNCH_PLAN_H

#include <stddef.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MMO_LAUNCH_PATH  512
/* The package the X/Y battle models are composed into, under the mods root. */
#define MMO_BATTLE3D_PACKAGE "xymodels"
#define MMO_LAUNCH_TEXT  128
#define MMO_LAUNCH_NAME   64
#define MMO_LAUNCH_BIND  256
#define MMO_LAUNCH_PADS   12

/* The window's --layout, --filter and its two fitting flags, in the order the
 * menu cycles them. The names are the window's own spelling. */
enum { MMO_LAYOUT_SMART = 0, MMO_LAYOUT_STACKED, MMO_LAYOUT_WIDE, MMO_LAYOUT_FILL,
       MMO_LAYOUT_N };
enum { MMO_FILTER_NEAREST = 0, MMO_FILTER_LINEAR, MMO_FILTER_SCALE2X, MMO_FILTER_N };
enum { MMO_FIT_ASPECT = 0, MMO_FIT_INTEGER, MMO_FIT_STRETCH, MMO_FIT_N };

/*
 * THE PACER IS NOT A SETTING. The mixer produces one frame of audio per
 * emulated frame and the ring is one second long, so a run above realtime
 * overruns it and the sound breaks up -- which is why the port's own
 * --pace help says so in those words. It is a development flag, and the
 * suite drives it directly. There was a `pace console|unlimited` row until
 * 2026-09-14; the key is still read and ignored so a config written while
 * it existed starts the front door, and a run that really wants it sets
 * PC_PACE in the environment.
 */

/* How often the overworld ticks. The console's loop waits two vblanks a tick
 * in the field, so a 60 Hz panel shows every field picture twice; 60 makes
 * the port tick the field once a vblank with steps halved and counters gated
 * so nothing plays faster (PC_FIELD_HZ). Battles, menus and the title stay
 * at 30 either way. 60 is the front door's default; the engine's own stays
 * 30, the console's, and the diff instrument's oracle. */
enum { MMO_FIELD_HZ_30 = 0, MMO_FIELD_HZ_60, MMO_FIELD_HZ_N };

/*
 * How the 3D layer is lit, and WHICH PRODUCER DRAWS IT, because until
 * 2026-09-14 those were two questions and only one of them was asked.
 *
 * vanilla is the DS's own per-vertex light; soft lights every lit polygon
 * per pixel from the game's material and lights; full is soft plus the
 * sun's shadow, the hour's daylight on the land and the people, the map's
 * lamps and the water (PC_GPU3D_LIGHT).
 *
 * ONLY THE GL PRODUCER DRAWS ANY OF IT. The handheld's keep mode is gl
 * already, and the desktop's default is the software rasterizer -- so a
 * desktop session read this row, passed it on and then drew vanilla
 * whatever it said, which is a setting that is not one. Anything but
 * vanilla now asks for the producer too (PC_GPU3D=gl). A machine that
 * cannot give it a context is not a failure: the producer says so on
 * stderr and the run stays soft, which draws exactly what vanilla would
 * have drawn.
 */
enum { MMO_LIGHT_VANILLA = 0, MMO_LIGHT_SOFT, MMO_LIGHT_FULL, MMO_LIGHT_N };

/*
 * The three things the lit producer draws that a player might want back.
 * All on by default, all meaningless at vanilla, and all wanted as
 * switches rather than as taste: a lamp's pool, the water's sparkle and
 * the season's colour are the newest things in the picture, so the front
 * door keeps the way to turn one off and compare (PC_GPU3D_LAMPS,
 * PC_GPU3D_WATER, PC_GPU3D_GRADE).
 */

/* WHAT THE MIXER PUTS OUT IS NOT A SETTING. Every session mixes at 48,000
 * samples a second with cubic interpolation between a channel's samples
 * (PC_AUDIO_RATE=48000, PC_AUDIO_INTERP=cubic): the stream a device plays as
 * it is. The console's own 32,728 Hz sample-and-hold is what the engine's
 * oracle measures, and its grain -- images sitting around -33 dB above
 * 16 kHz -- is not something to offer a player; the interpolation takes them
 * 10 to 15 dB further down and leaves the band the instruments are in alone.
 * There was a `sound ds|hd` row until 2026-09-07; the key is still read and
 * ignored so a config written while it existed starts the front door. */

/* Whose music Sinnoh plays. Platinum is the game's own archive; anything
 * else is a composed package (`make -C mmo soundtrack`) built from the
 * player's own cartridges, one per soundtrack/soundfont pair, and picking
 * one that is not composed yet is refused by name rather than played past. */
enum { MMO_SOUNDTRACK_PLATINUM = 0, MMO_SOUNDTRACK_HEARTGOLD,
       MMO_SOUNDTRACK_BLACKWHITE, MMO_SOUNDTRACK_N };

/* Whose instruments play under whatever Platinum still renders.
 *
 * HELD AT FOLLOW. Only the one-knob behaviour works: the font pass does not
 * play correctly yet with a font pinned away from its own soundtrack, so the
 * front door has no row for this and the config key is read and ignored. The
 * other three names stay because the plan below and the composed packages are
 * already written in terms of them, and because this comes back when the pass
 * is finished rather than being removed. */
enum { MMO_SOUNDFONT_FOLLOW = 0, MMO_SOUNDFONT_PLATINUM,
       MMO_SOUNDFONT_HEARTGOLD, MMO_SOUNDFONT_BLACKWHITE, MMO_SOUNDFONT_N };

/*
 * What a pad button means, which on a DS was the only rebinding there was and
 * here is the one control setting the game itself used to keep. The front
 * door holds it rather than the save so that a change survives the screen it
 * was made on; the game's own options row reports it and no longer writes it.
 * Only the gamepad still needs it — a keyboard rebinds in the window.
 */
enum { MMO_BUTTON_NORMAL = 0, MMO_BUTTON_START_IS_X, MMO_BUTTON_L_IS_A,
       MMO_BUTTON_N };

#define MMO_LAUNCH_SCALE_AUTO 0
#define MMO_LAUNCH_SCALE_MAX  8
#define MMO_LAUNCH_RS_MAX     4
/*
 * The internal 3D resolution, sold as the three steps a player recognises:
 * SD is the engine drawing at 2x, HD at 3x, ULTRA at 4x -- the port's own
 * ceiling (PC_VIEW_HD_MAX).
 *
 * NATIVE IS GONE, AND A CONFIG THAT STILL SAYS 1 MOVES UP RATHER THAN BEING
 * REFUSED. Every step was measured to hold its frames on the machines we
 * ship to, and 1x was only ever the DS's own resolution on a screen many
 * times its size, so the bottom step sold nothing anybody wanted. The file's
 * old numbers migrate once, 1 to SD and 2 or more to HD, and the next save
 * writes the name instead. The front door stopped at 3 for a year of
 * measurements because 4 smeared the 3D layer on the one Windows machine;
 * that smear was the perspective divide overflowing 32 bits on a wide HD
 * viewport (patches/pc/hw/pc_gpu3d.c.patch, 2026-09-03), and with it fixed
 * the top step is the port's own ceiling. Whether a machine holds its
 * frames there is the pacer's report to make, not this table's.
 */
#define MMO_LAUNCH_HD3D_MIN   2
#define MMO_LAUNCH_HD3D_MAX   4
#define MMO_LAUNCH_HD3D_N     (MMO_LAUNCH_HD3D_MAX - MMO_LAUNCH_HD3D_MIN + 1)
#define MMO_LAUNCH_VIEWPORT   16
/*
 * How far out the field camera stands, as a percentage of retail's own
 * per-map distance.
 *
 * NOT A SETTING. It was one, and it went badly twice: 200 was too far and
 * showed the corners of maps the field had not loaded, and then narrowing the
 * ceiling to 130 refused every config that still said 200 and stopped the
 * front door starting at all. One value, compiled in, is the end of both.
 * MIN and MAX stay because the range is what the number means.
 */
#define MMO_LAUNCH_CAMERA_MIN 100
#define MMO_LAUNCH_CAMERA_MAX 130
#define MMO_LAUNCH_CAMERA     MMO_LAUNCH_CAMERA_MAX

/*
 * One session's settings. An empty string means "not chosen", and the plan
 * omits what was not chosen rather than substituting a value of its own.
 *
 * THERE IS NO SERVER ADDRESS HERE, AND NO WAY TO NOT HAVE ONE. Which world
 * this client belongs to is compiled into it (mmo/include/endpoint.h) and is
 * not a preference, so there is no address field, no game-port field and no
 * key for either; whether to join it is not a preference either, so there is
 * no `session` field and no `save` beside it. Every plan forces
 * `PC_SAVE=none`, because the party and position it would write down are the
 * server's.
 *
 * THERE IS NO CHARACTER FIELD AND NO WORLD FIELD EITHER. Which character a
 * session plays is asked once, in the engine's own list, where the row can be
 * read beside the others and a new one made; a name typed into the front door
 * a week earlier is a second answer to that question, and the two disagree the
 * moment a character is renamed or deleted. `world` was its neighbour -- a boot
 * that skipped the title into a local field -- and skipping a title screen to
 * reach a world this client does not hold is a measurement seam, not a
 * preference, so it stays where the seams are (`PLATREVAMP_BOOT_WORLD`,
 * `mmo/play.sh`).
 */
typedef struct {
    char user[MMO_LAUNCH_NAME];
    char pass[MMO_LAUNCH_NAME];
    char rom[MMO_LAUNCH_PATH];
    char audio_device[MMO_LAUNCH_TEXT];
    /* Where the signed inventory lives and which key signs it. Both empty is
     * an install nobody publishes updates for, which is what a build tree is,
     * and the check is skipped. One set without the other is refused: a feed
     * read without a key is a feed nobody vouched for. */
    char feed[MMO_LAUNCH_PATH];         /* directory holding the four feed files */
    char feed_key[MMO_LAUNCH_PATH];     /* PEM public key the feeds are signed by */
    char feed_url[MMO_LAUNCH_PATH];     /* https:// (or http://) base the update
                                         * is fetched from; empty = the install
                                         * only checks, never fetches. The
                                         * signature is the trust either way
                                         * (update.h); TLS keeps the path honest
                                         * (fetch.h). */
    char feed_ca[MMO_LAUNCH_PATH];      /* PEM certificates trusted beside the
                                         * compiled-in roots, for an https
                                         * channel under a private authority;
                                         * empty = the public roots alone */
    int  scale;                         /* 0 = auto, else 1..MMO_LAUNCH_SCALE_MAX */
    char viewport[MMO_LAUNCH_VIEWPORT]; /* auto, native, 16:9, 16:10, 4:3, or N */
    int  camera;                        /* field camera distance, percent of
                                         * retail's per-map value; 100..130,
                                         * PLATREVAMP_CAMERA_DISTANCE when not 100 */
    int  render_scale;                  /* 1..MMO_LAUNCH_RS_MAX */
    int  hd3d;                          /* MMO_LAUNCH_HD3D_MIN..MAX, PC_HD3D;
                                         * written to the file as sd or hd */
    int  field_hz;                      /* MMO_FIELD_HZ_*, PC_FIELD_HZ */
    int  light;                         /* MMO_LIGHT_*, PC_GPU3D_LIGHT, and
                                         * PC_GPU3D=gl when not vanilla */
    int  lamps;                         /* PC_GPU3D_LAMPS, default 1 */
    /*
     * Whether the game may lower hd3d under a heavy scene
     * (PC_HD3D_DYNAMIC, default 1). It is a row because without one the
     * level a player picks is not the level they get and nothing says so:
     * a desktop asking for ULTRA walked down to SD in twenty seconds and
     * stayed there, while holding sixty at every step (owner, 2026-09-15).
     * Off means the row above is the answer and a scene that cannot be
     * drawn at it drops pictures instead.
     */
    int  hd3d_dynamic;
    int  water;                         /* PC_GPU3D_WATER, default 1 */
    int  clouds;                        /* PC_GPU3D_CLOUDS, default 1: cloud
                                         * shadows drifting over the ground */
    int  grade;                         /* PC_GPU3D_GRADE, default 1: the
                                         * season and the place over the
                                         * world's colour */
    int  view_depth;                    /* PC_VIEW_DEPTH, 8 (default) or 6:
                                         * fades and blends at eight bits,
                                         * or the DS's six */
    int  filter_world;                  /* PC_GPU3D_FILTER world (1, default)
                                         * or off: the world's textures
                                         * trilinear, sprites nearest */
    int  outlines_ds;                   /* PC_GPU3D_OUTLINE 1 (default) or
                                         * 0: the game's outlines the DS's
                                         * width at any 3D detail, or one
                                         * pixel */
    int  smooth_2d;                     /* PC_VIEW_2D smooth (1, default) or
                                         * nearest: text and menus at the
                                         * internal resolution by their own
                                         * edges */
    int  layout;
    int  filter;
    int  fit;
    int  button_mode;
    int  fullscreen;
    int  dev_mods;                      /* 0/1, off by default: the development
                                         * build's first-person, free-movement
                                         * and Quake mods may be turned on
                                         * (PLATREVAMP_DEV_MODS); a release build
                                         * ignores it either way */
    int  audio;                         /* 0 emits --no-audio */
    /* Whether Discord is told where the player is and who they are. On by
     * default, the way a game with a presence line normally ships; the game
     * reads it as PLATREVAMP_DISCORD and opens nothing without it. */
    int  discord;
    int  music;                         /* 0..100, default 100; PLATREVAMP_MUSIC */
    int  sfx;                           /* 0..100, default 100; PLATREVAMP_SFX */
    int  soundtrack;                    /* MMO_SOUNDTRACK_*, appends the
                                         * composed package to PC_MODS */
    int  soundfont;                     /* MMO_SOUNDFONT_*, picks which
                                         * pair's package that is */
    char rom_hg[MMO_LAUNCH_PATH];       /* a Heart Gold cartridge, when it
                                         * is not beside the Platinum one */
    char rom_bw[MMO_LAUNCH_PATH];       /* a Black or White cartridge, same */
    char rom_xy[MMO_LAUNCH_PATH];       /* a decrypted Pokemon X or Y image
                                         * (.3ds/.cci/.cxi): the battle
                                         * models' source (battle3dcompose) */
    int  battle3d;                      /* 0/1, default 0: battlers drawn as
                                         * their X/Y models, composed at Play
                                         * out of rom_xy into `xymodels` */
    /* Runtime content packages. The engine reads these as PC_MODS / PC_MODS_DIR
     * at boot (pc_modfs_boot). Empty means not chosen: the plan omits them,
     * and an unset PC_MODS loads nothing. Listing the compile-time plugin
     * (`platrevamp`) here is a boot error on the engine. */
    char mods[MMO_LAUNCH_TEXT];         /* package list, e.g. bodies,hub */
    char mods_dir[MMO_LAUNCH_PATH];     /* folder of packages; empty = omit */
    /* The retail client's theme for the window's in-game UI: an extracted
     * client's data/themes/default. The art never ships with this client
     * (mmo/docs/UI.md), so empty means the window's own primitive look. */
    char theme[MMO_LAUNCH_PATH];        /* --theme for the window; empty = omit */
    /* The player's rebinds, in the window's own --bind syntax
     * (`a=Z,start=Space`, SDL key names), holding ONLY what differs from the
     * window's defaults. The map still belongs to the window — this is the
     * row it is handed, written by the launcher's Controls panel. Empty is
     * every key at its default. */
    char bind[MMO_LAUNCH_BIND];
    /*
     * Which offline saved game this install plays, 1..MMO_LAUNCH_SLOTS.
     *
     * One install used to have exactly one: `save/platinum.sav`, one lock
     * beside it, one folder of session records. That is one saved game for a
     * machine, not for a person, and two people on one computer -- or one
     * person who wants a second run -- had nowhere to put the other. A slot is
     * a whole save folder of its own, and slot 1 IS the folder that was always
     * there, so nothing an install already holds moves.
     */
    int  slot;
} mmo_launch_settings;

/* The window's own names for the cycled settings; NULL for an out-of-range id. */
const char *mmo_launch_layout_name(int layout);
const char *mmo_launch_filter_name(int filter);
const char *mmo_launch_fit_name(int fit);
/* 1 when smooth text and smooth textures may be on: a debug build only. */
int mmo_launch_smoothing_allowed(void);
const char *mmo_launch_field_hz_name(int field_hz);
const char *mmo_launch_light_name(int light);
const char *mmo_launch_button_mode_name(int mode);
/* sd or hd for the two resolutions; the number stays out of sight. */
const char *mmo_launch_hd3d_name(int hd3d);

/*
 * The twelve pad buttons the window binds, indexed 0..MMO_LAUNCH_PADS-1 in
 * the DS's own order. `name` is --bind's spelling ("a", "start"), `label` is
 * what a player is shown ("A (confirm)"), `default` the SDL key name the
 * window's own table holds — transcribed from viewer/view_input.c, and
 * tests/settings_test.sh holds the two tables together. NULL past the end.
 */
const char *mmo_launch_pad_name(int pad);
const char *mmo_launch_pad_label(int pad);
const char *mmo_launch_pad_default(int pad);

/*
 * Read one pad's current key out of a bind spec — the default when the spec
 * does not name it, the LAST item when it names it twice, which is how the
 * window reads the same string. Returns 0, or -1 for a pad out of range.
 */
int mmo_launch_bind_get(const char *spec, int pad, char *key, size_t cap);

/*
 * Rebind one pad and rewrite the spec, keeping only what differs from the
 * defaults — so a spec that says nothing but the defaults is the empty
 * string, and the row disappears from the file. Returns 0, or -1 when it
 * does not fit or the arguments are out of range.
 */
int mmo_launch_bind_set(char *spec, size_t cap, int pad, const char *key);

/* Whether a spec is well-formed: PAD=KEY items joined by commas, every pad
 * one of the twelve, every key non-empty. The key NAMES are SDL's and only
 * the window can resolve them; a name it does not know fails the launch
 * with the window's own message. Returns 0, or -1. */
int mmo_launch_bind_check(const char *spec);

/* Everything unset, the window's own defaults for the rest. */
void mmo_launch_defaults(mmo_launch_settings *s);

/*
 * Where the settings are kept: $XDG_CONFIG_HOME/platrevamp/launcher.cfg, or
 * $HOME/.config/... . Returns the length written, or -1 if neither variable is
 * set — there is no sensible third guess, and writing a dotfile into whatever
 * directory the launcher happens to be started from is not one.
 */
int mmo_launch_config_path(char *out, size_t cap);

/*
 * The config file is `key value` lines, `#` comments, one setting per line, and
 * an unknown key is an error rather than a silent drop — a typo that reads as a
 * default is the failure this format exists to avoid. Parsing starts from
 * `s` as given, so a caller fills it with defaults first.
 *
 * Returns 0, or -1 with the line number and reason in `err`.
 */
int mmo_launch_parse(const char *text, mmo_launch_settings *s,
                     char *err, size_t errcap);

/* The inverse: the bytes a config file should hold. Returns the length, or -1
 * if `cap` is too small. Round-trips through mmo_launch_parse. */
int mmo_launch_format(const mmo_launch_settings *s, char *out, size_t cap);

/* Read/write that file. load returns 0 on success, 1 if there is no file yet
 * (leaving `s` untouched), 2 on success from a file that still holds the
 * retired `pass` row and wants writing back out without it, -1 on a malformed
 * one. save returns 0 or -1. */
int mmo_launch_load(const char *path, mmo_launch_settings *s,
                    char *err, size_t errcap);
int mmo_launch_save(const char *path, const mmo_launch_settings *s);

/*
 * Whether these settings can start a game, with the reason if not. Checks what
 * the front door can check before spending a fork: a ROM that is named and
 * readable (a file, or a folder that holds pokeplatinum.us.nds), a port number
 * that is a port number, an account that has a name to go with its password,
 * and the one combination the window rejects on sight.
 */
int mmo_launch_check(const mmo_launch_settings *s, char *err, size_t errcap);

/*
 * The cartridge the game will open. `path` may be the .nds itself or the
 * directory that holds pokeplatinum.us.nds. Writes the file into `out`.
 * Returns 0, or -1 if nothing readable is there.
 */
int mmo_launch_rom_file(const char *path, char *out, size_t cap);

/*
 * THREE CARTRIDGES, NOT ONE. A session needs the player's own backups of
 * Platinum, which the game runs on, and of Heart Gold and Black, which the
 * packages it cooks are filled from, and the front door refuses Play until
 * all three are there. `rom` names the Platinum image or the folder holding
 * it; the other two are `rom-hg` / `rom-bw` when set, otherwise the image
 * found beside Platinum by the code in its header, otherwise one in the
 * working tree's own roms/ folder (mmo_launch_roms_fallback). Any file name
 * does: a backup is called whatever the dumper called it, and the header at
 * 0x0C says what it is. SoulSilver stands for Heart Gold and White for Black,
 * the way the sound compose already takes them (mmo/data/CARTRIDGES).
 */
typedef struct {
    char platinum[MMO_LAUNCH_PATH];
    char heartgold[MMO_LAUNCH_PATH];
    char black[MMO_LAUNCH_PATH];
} mmo_launch_roms;

/* Fill `out` from the settings. Returns 0 with all three resolved, or -1 with
 * `err` naming what is missing or what a named file turned out to be, in the
 * words the front door shows. */
int mmo_launch_roms_resolve(const mmo_launch_settings *s, mmo_launch_roms *out,
                            char *err, size_t errcap);

/* The slots, in the order the sentence names them. */
enum {
    MMO_LAUNCH_CART_PLATINUM = 0,
    MMO_LAUNCH_CART_HEARTGOLD = 1,
    MMO_LAUNCH_CART_BLACK = 2
};

/* The slot's name on the box. */
const char *mmo_launch_cart_name(int slot);

/* The four-character game code at 0x0C of an .nds image, into `code` (five
 * bytes), or NULL when the file cannot be read that far. */
const char *mmo_launch_rom_code(const char *path, char *code);

/* Whether a header code is a cartridge that fills `slot`. */
int mmo_launch_cart_is(int slot, const char *code);

/* The first .nds in `dir` whose header fills `slot`, into `out`. 1 when one
 * was found; 0 otherwise, an empty or unreadable `dir` included. */
int mmo_launch_cart_scan(const char *dir, int slot, char *out, size_t cap);

/* The folder the working tree keeps cartridges in (mmo_launch_roms_dir),
 * searched after the Platinum image's own folder. A release names none. */
void mmo_launch_roms_fallback(const char *dir);
const char *mmo_launch_roms_fallback_dir(void);

/* A per-process channel name, so two launchers on one machine cannot publish
 * into one page. */
void mmo_launch_chan(char *out, size_t cap, long pid);

/* The cartridge image the game reads its assets out of. Not supplied by this
 * build and never shipped beside it: it is game data a player builds or owns.
 * The name is the one the game's own default lookup uses. */
#define MMO_LAUNCH_ROM_NAME "pokeplatinum.us.nds"

/*
 * Where a player's cartridge images live: the repo's own `roms/` beside this
 * program, which is also where codegen's GBA images already are. Written empty
 * when there is no such folder. $PLATREVAMP_ROMS overrides. The file browser
 * offers it as a place to look; nothing else reads it.
 */
void mmo_launch_roms_dir(const char *argv0, char *roms, size_t rcap);

/*
 * Where the three files a launch needs are, given this program's own argv[0].
 * Two layouts have to work and they differ: a built tree, where the game sits
 * in `fused/` beside this binary, and an unpacked release, where the two
 * programs are flat in `bin/` and the ROM is the directory beside it. Both are
 * probed rather than assumed, and $PLATREVAMP_PORT / $PLATREVAMP_VIEWER override
 * either. Nothing is searched for on $PATH: launching some other pokeplatinum a
 * player happens to have installed is the failure that avoids.
 *
 * `rom` is the game's own default — `../rom/` from the GAME program plus the
 * name above, which is what the game itself resolves when $PC_ROM is unset,
 * falling back to `../rom/` from this program — and is left EMPTY when
 * there is no readable file there, so an unnamed ROM stays an unnamed ROM for
 * mmo_launch_check to refuse rather than becoming a path that does not exist.
 */
void mmo_launch_paths(const char *argv0, char *port, size_t pcap,
                      char *view, size_t vcap, char *rom, size_t rcap);

#define MMO_LAUNCH_MAX_ARGV 32
/* Twenty-eight names on the fullest plan, now that every panel setting is
 * stated rather than left to whatever the environment already said, and an
 * offline one names a save file, a clock and a recording as well (a
 * session's names one place to export to). Room for a few more, because a
 * plan that runs out refuses to start the game at all -- which is what the
 * twenty-ninth did, the frame the 3D scaler's own row was added, and the
 * offline plan is the fullest so it was the one that would not print. */
#define MMO_LAUNCH_MAX_ENV  40
#define MMO_LAUNCH_ARENA    6144

/* ------------------------------------------------------------------ */
/* Playing with no server                                              */
/* ------------------------------------------------------------------ */

/*
 * The second row on the front door. Offline the save file is the truth: the
 * game is the port, the clock is the host's, and the session is recorded, so
 * everything about that run lives under one folder the update never touches.
 *
 * `<install>/save/platinum.sav`          the image the engine loads and writes
 * `<install>/save/platinum.sav.<stamp>`  the last MMO_LAUNCH_SAVE_KEEP of them
 * `<install>/save/sessions/<stamp>.inp`  what the pad did, frame by frame
 * `<install>/save/sessions/<stamp>.link` what that session was
 */
#define MMO_LAUNCH_STAMP     20     /* YYYYmmdd-HHMMSS and a terminator */
#define MMO_LAUNCH_SAVE_KEEP 10
/*
 * How many offline saved games one install holds. Four, because the list is
 * drawn as a row of buttons a player reads at a glance and because every slot
 * costs the disk another ten kept images; the number is not a limit anything
 * in the format cares about, so it can grow the day somebody wants it to.
 *
 * SLOT 1 IS THE FOLDER THAT WAS ALWAYS THERE. An install written before slots
 * existed has its game in `save/`, and that is slot 1 for ever: no migration,
 * no move, and an install downgraded to an older launcher still finds its
 * saved game exactly where that launcher looks.
 */
#define MMO_LAUNCH_SLOTS     4

/*
 * What a slot's first offline game starts with in its pocket, which is the
 * cartridge's own opening wallet (Platinum hands the player 3000 at its new
 * game, `TrainerInfo` at `sub_020270AC`).
 *
 * It is here because the two homes keep SEPARATE wallets. Money does not cross
 * the import door in either direction: an offline wallet cannot be spent on
 * somebody else's game, and the online one is not quietly poured into the
 * offline game each time a session is carried out to it. So a slot that has
 * never held an offline game does not inherit a wallet -- it opens one, at the
 * number the cartridge itself opens one at.
 */
#define MMO_LAUNCH_FRESH_MONEY 3000

typedef struct {
    char stamp[MMO_LAUNCH_STAMP];   /* this session's name on disk */
    char dir[MMO_LAUNCH_PATH];      /* <install>/save */
    char save[MMO_LAUNCH_PATH];     /* PC_SAVE */
    char record[MMO_LAUNCH_PATH];   /* PC_RECORD_INPUT */
    char link[MMO_LAUNCH_PATH];     /* the record of this session */
    char rtc[MMO_LAUNCH_TEXT];      /* PC_RTC, as mmo_plat_stamp writes it */
    /* Held for as long as this session owns the save file, and dropped by
     * _end or _close. Never copied: a struct with this in it names one lock,
     * and the copy would drop a lock it does not own. */
    struct mmo_plat_lock *lock;
} mmo_launch_offline;

/*
 * The install root the save folder hangs off, given the GAME program's path:
 * one above `bin/` in a release and one above `fused/` in a built tree, and
 * the folder holding the program anywhere else. $PLATREVAMP_ROOT overrides, which
 * is how a test points the whole of this at a temporary directory.
 */
void mmo_launch_install_root(const char *port_exe, char *out, size_t cap);

/*
 * The folder packages live in: the settings' own row when it names a directory
 * that exists, and otherwise the `mods` beside the game program's `bin/`.
 *
 * Three composers ask this -- the soundtrack, the follower and the species fill
 * -- and each carried its own copy of it until the third was written. They must
 * agree: a composer that writes into one folder while the launch plan names
 * another produces a package the game never loads, which is a fill that appears
 * to do nothing.
 */
void mmo_launch_mods_root(const mmo_launch_settings *s, const char *port_exe,
                          char *out, size_t cap);

/*
 * Where one slot's saved game lives, given the install root: `<root>/save` for
 * slot 1 and `<root>/save/slot<n>` for the rest. A slot outside 1..SLOTS is
 * clamped rather than refused -- a config file naming a slot this build does
 * not have must not stop the front door starting, and slot 1 is the game
 * everybody has.
 *
 * INSIDE `save/` RATHER THAN BESIDE IT, so that everything a player would ever
 * copy, back up or delete is still one folder, and so that an install with a
 * slot 2 in it still reads to an older launcher as a save folder with a
 * directory in it that it does not know about.
 */
void mmo_launch_slot_dir(const char *root, int slot, char *out, size_t cap);

/* The same from the game's own path, which is what every caller has. */
void mmo_launch_save_dir(const char *port_exe, int slot, char *out,
                         size_t cap);

/*
 * Name a session and make its folders, and take the save file for it. `wall`
 * is the local clock as mmo_plat_stamp writes it (`YYYY-MM-DD HH:MM:SS`);
 * NULL asks the host. The stamp is that same reading with the punctuation
 * taken out, so the recording and the clock a replay would need are one
 * answer and not two.
 *
 * ONE SESSION AT A TIME OWNS THE SAVE. Two launchers on one install both play
 * `save/platinum.sav`, both write it, and both keep a stamped copy of what the
 * other left -- so the game a player was in the middle of is the one that
 * loses. The second open is refused with a sentence saying so. The lock is
 * dropped by _end, or by _close for a session that never started.
 */
int mmo_launch_offline_open(const char *port_exe, int slot, const char *wall,
                            mmo_launch_offline *o, char *err, size_t errcap);

/*
 * Write the opening half of the session's record: `version` first, then the
 * build, the clock and the image this session started from. Written before
 * the game starts, so a session that crashes still leaves one.
 */
int mmo_launch_offline_begin(const mmo_launch_offline *o, int revision,
                             char *err, size_t errcap);

/*
 * Close it: hash the recording and the image the session left, keep a stamped
 * copy of that image beside the save, and drop the oldest past
 * MMO_LAUNCH_SAVE_KEEP. What was kept beside the image being put back comes
 * back with it (the report and the server's answer about it), and the live
 * pair goes aside with the game it described, so the front door offers the
 * game that is actually at the name. The save file is released whether or not any of that
 * worked. Nothing here ever writes the save file itself.
 */
int mmo_launch_offline_end(mmo_launch_offline *o, char *err, size_t errcap);

/*
 * Let the save file go without writing anything down. For the paths between a
 * successful _open and a session that never started -- a record that would not
 * write, a plan that would not build, a plan only printed -- which would
 * otherwise hold the save for as long as the front door stayed open. Calling
 * it twice, or on a session already ended, does nothing.
 */
void mmo_launch_offline_close(mmo_launch_offline *o);

/*
 * The stamped images in `dir`, newest first, as the "restore an earlier save"
 * row reads them. Returns how many were written.
 */
int mmo_launch_offline_list(const char *dir,
                            char out[][MMO_LAUNCH_STAMP], int max);

/*
 * Put `stamp` back as the save file. The image being replaced is kept first,
 * under a stamp of its own, so restoring the wrong one is itself one restore
 * to undo.
 *
 * A restore also writes `<install>/save/platinum.sav.restore`, and writes it
 * BEFORE the save file moves: the record that the game at this name was put
 * back rather than played to here, which is what a bundle carries to another
 * machine as the honest answer to where the file came from. It is cleared by
 * the next export adopt, which replaces the save outright.
 *
 * It does NOT gate the chain any more. It did until 2026-09-07, when the chain
 * was gathered by stamp and a restore made that arithmetic a lie; the chain is
 * walked by hash now (mmo_launch_chain_collect), so a restored game whose
 * sessions genuinely reach it is gathered and checked like any other, and one
 * whose sessions do not is refused whether or not anybody wrote a marker.
 *
 * The save is claimed for the whole of it, the way the offline row and the
 * adopt claim it, and a restore asked for while another launcher is playing
 * that file is refused with a sentence rather than landing under it. Nothing
 * moves on that refusal: the image asked for is still under its own stamp and
 * the row works once that game is closed.
 */
int mmo_launch_offline_restore(const char *dir, const char *stamp,
                               const char *wall, char *err, size_t errcap);

/* ------------------------------------------------------------------ */
/* Carrying a session out to the offline row                           */
/* ------------------------------------------------------------------ */

/*
 * A session's party, bag, money, flags and tile are the server's, seated into
 * the engine's RAM save and never written anywhere. "Continue Offline" asks
 * the game to write that image out once, on its way out, and this is where it
 * lands and how it becomes the offline save.
 *
 * `<install>/save/export-<pid>.sav`         what the game writes
 * `<install>/save/export-<pid>.sav.ok`      the player asked, and as whom
 * `<install>/save/sessions/<stamp>.export`  what the offline chain starts from
 *
 * The marker is separate from the image because the image is not proof of
 * anything: a script inside the session that saves writes the handoff too, and
 * only the row the player pressed writes the marker beside it.
 */
typedef struct {
    char save[MMO_LAUNCH_PATH];   /* the handoff, and the session's PC_SAVE */
    char mark[MMO_LAUNCH_PATH];   /* the marker beside it */
    char dir[MMO_LAUNCH_PATH];    /* <install>/save */
    /* The save report this session was told to offer, or empty for none. The
     * other direction of the same handoff: one file the front door names for
     * the session to write, one it names for the session to read. Set by the
     * caller after the player has answered the offer, never by _open. */
    char import[MMO_LAUNCH_PATH];
    /* The session records behind that report, gathered into one file, or empty
     * when there are none to gather. Evidence for the import and nothing else:
     * a session told to offer a save with no chain beside it offers the save
     * all the same, and the import simply stays marked. */
    char chain[MMO_LAUNCH_PATH];
} mmo_launch_export;

/*
 * Name this session's handoff and clear anything left at those names, so the
 * game cannot load one as a player save and cannot adopt a stale one. -1 with
 * a reason when a name will not clear: the caller plays on WITHOUT an export
 * rather than with one it cannot trust.
 */
int mmo_launch_export_open(const char *port_exe, int slot, long pid,
                           mmo_launch_export *x, char *err, size_t errcap);

/*
 * After the session: 1 when an export was adopted, 0 when none was asked for,
 * -1 with a reason. The image being replaced is kept under a stamp first, the
 * oldest past MMO_LAUNCH_SAVE_KEEP dropped, and the chain's anchor written to
 * `sessions/<stamp>.export` so an offline session that boots from this image
 * can say where it came from. `stamp` takes that name.
 *
 * The replaced image's `.report` and the `.report.landed` beside it go with
 * it, to `<save>.<stamp>.report` and `<save>.<stamp>.report.landed`: both
 * describe a save that is no longer at the live name, and either one outliving
 * it is a wrong answer from mmo_launch_import_offer or
 * mmo_launch_import_landed below. Kept beside the image rather than deleted,
 * so mmo_launch_offline_restore can hand back a save the front door will
 * offer -- a game that was waiting to go online is one press away after this
 * rather than one press and another offline session.
 *
 * The live save is claimed for the whole of it, on the same lock an offline
 * session takes (mmo_launch_offline_open above): replacing a file somebody is
 * playing would leave that session writing over a game it never loaded. A
 * refusal moves nothing, so the settle after it keeps the image and the next
 * launch asks again.
 */
int mmo_launch_export_adopt(const mmo_launch_export *x, const char *wall,
                            int revision, char *stamp, size_t stampcap,
                            char *err, size_t errcap);

/* Drop the handoff and its marker, whatever the session did with them. */
void mmo_launch_export_close(const mmo_launch_export *x);

/*
 * The same, once the adopt above has had its answer: the pair goes, UNLESS
 * the adopt refused and the image is still where the game left it. 1 when the
 * image was kept and the caller should say where it is, 0 when it was dropped.
 */
int mmo_launch_export_settle(const mmo_launch_export *x, int adopted);

/*
 * Every handoff an earlier launch kept, adopted now. A refused adopt leaves
 * the image and its marker where the game wrote them (mmo_launch_export_settle
 * above), which is only worth anything if somebody comes back for them: this
 * is who comes back. Oldest marker first, so the newest session is the one
 * left standing as the offline save. Returns how many landed; `note` is told
 * about the ones that did not, and may be NULL.
 *
 * The save is claimed once for the whole pass, not once per handoff: an
 * offline session holding it stops the sweep before it starts, with a line for
 * `note` and every marker left where it was.
 *
 * EVERY SLOT, not the one being played. A handoff is written into the folder of
 * the slot whose session made it, and a player who carried a game out to slot 2
 * and then started the front door on slot 1 must not find that game waiting
 * for ever. Each slot is claimed and swept on its own, so one being played
 * stops that slot and not the pass.
 */
int mmo_launch_export_sweep(const char *port_exe, int revision,
                            void (*note)(void *ud, const char *line), void *ud);

/* ------------------------------------------------------------------ */
/* Taking an offline save back online                                  */
/* ------------------------------------------------------------------ */

/*
 * Which side is newer, and what it would cost to say so.
 *
 * The offline game writes a REPORT of its save beside the save on its way out
 * (`platinum.sav.report`, offline_import.h); the marker of the last export
 * says what the character's clock read when the server handed the save over.
 * The two are the same number measured on the two sides, so comparing them is
 * the whole of "which side is newer" -- and both are lines this front door
 * already writes, so no Gen 4 save parser is needed here and none is coming.
 *
 * `server_seconds` is -1 when this save never came from a session at all,
 * which is a New Game played offline: there is nothing of the character on the
 * server for the import to replace, so the offer stands on its own. It is -1
 * with `unsure` filled in when there IS such a session and its marker could
 * not be read -- a different answer, and one that must not be played as a New
 * Game.
 */
typedef struct {
    char report[MMO_LAUNCH_PATH];   /* the report to offer, when there is one */
    long save_seconds;              /* the offline save's own play time */
    long server_seconds;            /* the last export's, or -1 for none */
    /* Why the two sides could not be compared, or empty. An export marker
     * that will not open, or one with no play time in it, is not the same
     * thing as no export at all: it is a character the server does have, whose
     * clock this front door cannot read. Offering the save then would ask the
     * player to overwrite a character with something that might be older, so
     * nothing is offered and this says why. */
    char unsure[MMO_LAUNCH_TEXT];
    /*
     * 1 when this saved game was carried in from a file rather than played
     * here (mmo_launch_bundle_read below wrote the marker that says so), and
     * the name it was carried out under.
     *
     * WHAT THIS IS FOR IS A SENTENCE THAT WAS A LIE. `server_seconds` is -1
     * for a save with no export beside it, and the box on the front door reads
     * that as "a New Game played offline" -- correct on an install that has
     * never been online, and false on the very next machine the save is copied
     * to, where it would tell a player their weeks of play are a new file.
     * A save that came from elsewhere says so instead.
     */
    int  from_elsewhere;
    char from[MMO_LAUNCH_TEXT];
} mmo_launch_import;

/*
 * 1 when there is a save worth offering and `out` is filled in, 0 when there
 * is not. Never an error: a front door that cannot read a report simply does
 * not offer one, and the player plays. A 0 with `out->unsure` set is one the
 * caller should repeat to the player -- it is the front door declining to
 * guess, not the ordinary "the server already has this".
 *
 * "Worth offering" is deliberately narrow. A report that is not newer than the
 * copy the server was handed is one the server already has, and offering it
 * would ask a player to overwrite their own character with something older.
 */
int mmo_launch_import_offer(const char *port_exe, int slot,
                            mmo_launch_import *out);

/*
 * 1 when the report at `report` was taken by the server during the session
 * that offered it. The game retires a landed report under `<report>.landed`
 * on the server's word, which is also what keeps this front door from
 * offering the same save twice; this reads that name rather than the report's
 * absence, which a report that never read is too. 0 for an empty name.
 */
int mmo_launch_import_landed(const char *report);

/*
 * Gather the session records behind the offline save into one file, and name
 * it in `out`.
 *
 * The chain is the `sessions/<stamp>.link` records that actually produced the
 * file, oldest first, each with the input recording its own record names --
 * the evidence the server replays to decide whether the save being offered is
 * one this play could have produced.
 *
 * WHICH ONES THOSE ARE IS FOLLOWED BY HASH. Every record says the hash it
 * booted from and the hash it left, so the save on disk is hashed and the
 * records are walked backwards from it: the session that left this file, the
 * session that left what THAT booted from, and so on until the trail reaches
 * an export this front door adopted or the `none` a New Game starts from.
 * A chain gathered that way joins up by construction, which is what the server
 * checks it for, and it is right about a folder holding more than one line of
 * play: a second game carried out since, an image put back from Restore save,
 * a branch the player abandoned. Taking the newest export and everything
 * stamped after it -- what this did until 2026-09-07 -- was right only while a
 * slot held one line of play, and gathered NOTHING for the commonest way out
 * of that, which is playing offline, going back online once, and then trying
 * to bring the offline run up.
 *
 * 1 when a chain was written, 0 when there is nothing to gather (the save is
 * an export this front door adopted, so the server's copy and this one are the
 * same thing), -1 with a sentence in `err`. A failure here never stops the
 * save itself going up: evidence is what makes a save CHECKABLE, not what
 * makes it allowed.
 *
 * The one failure is a save the records here do not reach -- one that arrived
 * without them, a folder edited by hand, an image restored from a copy that
 * was never played from here. Evidence for a game the player no longer has is
 * worse than no evidence, so nothing is sent and the sentence says so.
 */
int mmo_launch_chain_collect(const char *port_exe, int slot, char *out,
                             size_t outcap, char *err, size_t errcap);

/* ------------------------------------------------------------------ */
/* Carrying a saved game to another machine                            */
/* ------------------------------------------------------------------ */

/*
 * A slot's whole save folder, out to one file and back.
 *
 * The image alone is portable already -- it is a Platinum backup chip, and a
 * player who copies `platinum.sav` to a stick has their game. What they do not
 * have is everything the folder around it holds: the report the game wrote of
 * what is in the file, the anchor naming the export the play started from, and
 * the session records and recordings since. Without those the front door on
 * the far machine has nothing to offer until the game has been played there
 * once, it calls the save a New Game, and the play behind it can never be
 * checked -- so everything it brings online stays marked for ever, however
 * honestly it was played.
 *
 * So the row that carries a save to another machine writes a bundle
 * (save_bundle.h), and the row on the far machine reads one. A save that
 * travels this way keeps its chain, and a chain that reaches the server with
 * the anchor still on it is one the server can replay: the same account's
 * second computer is not a different player, and this is what stops it looking
 * like one.
 *
 * NEITHER OF THESE IS A TRUST BOUNDARY. A bundle is not signed and not
 * encrypted, and anybody may write one: what stops an edited save hurting
 * somebody else is the server's own door and the provenance mark behind it,
 * never a checksum in a file the editor is also holding. The reader refuses
 * malformed files, not dishonest ones.
 */

/*
 * Write slot `slot` of this install to `path`. The live save is claimed for
 * the read the way every other toucher of it claims it, so a bundle can never
 * be half of a game a session is in the middle of writing.
 *
 * 0, or -1 with a sentence in `err`. Nothing on this side is changed either
 * way: an export is a read.
 */
int mmo_launch_bundle_write(const char *port_exe, int slot, const char *path,
                            char *err, size_t errcap);

/*
 * Read `path` into slot `slot`, replacing what is there.
 *
 * THE GAME BEING REPLACED IS KEPT FIRST, under a stamp of its own, exactly as
 * a restore keeps it -- so importing the wrong file is one press of "restore
 * an earlier save" to undo. The session records the bundle carries land beside
 * it under their own stamps, the anchor with them, and a marker is written
 * saying the game came from elsewhere (the `from_elsewhere` field above).
 *
 * `landed` takes a sentence for the player about what came across, and may be
 * NULL. 0, or -1 with a sentence in `err` and nothing moved.
 */
int mmo_launch_bundle_read(const char *port_exe, int slot, const char *path,
                           char *landed, size_t landedcap,
                           char *err, size_t errcap);

/*
 * What a bundle says about itself, without unpacking it: the character it was
 * carried out as, its play time, and the slot's name for it. For the row that
 * asks "replace this saved game with that one?" before it does.
 *
 * 0 and `out` filled, or -1 with a sentence in `err`.
 */
typedef struct {
    char from[MMO_LAUNCH_TEXT];   /* the character it was carried out as */
    long play_seconds;            /* its play time, or -1 */
    long written;                 /* the unix time it was written, or -1 */
    int  sessions;                /* how many offline sessions travel with it */
    int  has_report;              /* whether it can be offered without a play */
    int  has_anchor;              /* whether its play can still be checked */
} mmo_launch_bundle_info;

int mmo_launch_bundle_look(const char *path, mmo_launch_bundle_info *out,
                           char *err, size_t errcap);

/*
 * The two command lines and the environment between them. Every pointer in the
 * argv and env arrays points into `arena`, so a plan is one self-contained
 * object a caller may build, print, and hand to fork/exec without owning any
 * other allocation. Both argv arrays are NULL-terminated.
 */
typedef struct {
    char   chan[MMO_LAUNCH_NAME];
    char  *port_argv[MMO_LAUNCH_MAX_ARGV];
    char  *view_argv[MMO_LAUNCH_MAX_ARGV];
    char  *env[MMO_LAUNCH_MAX_ENV];     /* NAME=VALUE for the port */
    int    port_argc;
    int    view_argc;
    int    envc;
    char   arena[MMO_LAUNCH_ARENA];
    size_t used;
} mmo_launch_plan;

/*
 * Compose both command lines. `chan` may be NULL, in which case the plan names
 * one from `pid`. Returns 0, or -1 with a reason in `err` — which includes
 * everything mmo_launch_check refuses, so a caller that only builds plans is
 * still never handed one the window would reject.
 */
/* Which packages this session loads before the launcher adds its own: the
 * `mods` row, or loadorder.txt in the mods folder when that row is empty --
 * the same fallback the engine makes when PC_MODS is unset. */
void mmo_launch_mods_list(const mmo_launch_settings *s, const char *modroot,
                          char *out, size_t cap);

int mmo_launch_plan_build(const mmo_launch_settings *s, const char *port_exe,
                          const char *view_exe, const char *chan, long pid,
                          mmo_launch_plan *p, char *err, size_t errcap);

/*
 * The same plan for the offline row: no session, the save file `o` names, the
 * host's clock, and the pad recorded into `o`. The window is told `--offline`
 * so it draws no screen that would need a server.
 */
int mmo_launch_plan_build_offline(const mmo_launch_settings *s,
                                  const char *port_exe, const char *view_exe,
                                  const char *chan, long pid,
                                  const mmo_launch_offline *o,
                                  mmo_launch_plan *p, char *err, size_t errcap);

/*
 * The session plan again, with somewhere for "Continue Offline" to write. Only
 * PLATREVAMP_EXPORT is added: PC_SAVE stays `none`, and the game itself is what
 * points the engine's backup chip at the handoff (mods/platrevamp/src's
 * platrevamp_save.c), so a plan still names no player save.
 */
int mmo_launch_plan_build_export(const mmo_launch_settings *s,
                                 const char *port_exe, const char *view_exe,
                                 const char *chan, long pid,
                                 const mmo_launch_export *x,
                                 mmo_launch_plan *p, char *err, size_t errcap);

/*
 * The whole of a session launch in one call: name the handoff this session may
 * write itself out to, offer the offline save when `take_save_online` says the
 * player asked for it, and build the plan around whichever of the two exist.
 * `x` is filled in for the caller to adopt and settle after the session ends.
 *
 * This is one function because it was three: Play built the plan one way, the
 * printed plan built it another, and playing from the command line built it
 * with no handoff at all -- so a session started without the menu could not be
 * carried offline afterwards and the box on the front door did nothing.
 *
 * `note` and `warn` take the lines a player is meant to read; either may be
 * NULL, which is what printing a plan passes. Returns 0, or -1 with a reason
 * in `err`.
 */
int mmo_launch_plan_build_session(const mmo_launch_settings *s,
                                  const char *port_exe, const char *view_exe,
                                  const char *chan, long pid,
                                  int take_save_online,
                                  void (*note)(void *ud, const char *line),
                                  void (*warn)(void *ud, const char *line),
                                  void *ud, mmo_launch_export *x,
                                  mmo_launch_plan *p, char *err, size_t errcap);

/*
 * The plan as text, one `chan` / `env` / `port` / `view` line each. The
 * password is printed as `<hidden>`: this is what --print-plan writes to a
 * terminal and into whatever captured it, and a plan is for reading the shape
 * of a launch, not for reading a credential back out.
 */
void mmo_launch_plan_print(const mmo_launch_plan *p, FILE *out);

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_LAUNCH_PLAN_H */
