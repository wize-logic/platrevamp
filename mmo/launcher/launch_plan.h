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
#define MMO_LAUNCH_TEXT  128
#define MMO_LAUNCH_NAME   64
#define MMO_LAUNCH_BIND  512

/* The window's --layout, --filter and its two fitting flags, in the order the
 * menu cycles them. The names are the window's own spelling. */
enum { MMO_LAYOUT_SMART = 0, MMO_LAYOUT_STACKED, MMO_LAYOUT_WIDE, MMO_LAYOUT_FILL,
       MMO_LAYOUT_N };
enum { MMO_FILTER_NEAREST = 0, MMO_FILTER_LINEAR, MMO_FILTER_SCALE2X, MMO_FILTER_N };
enum { MMO_FIT_ASPECT = 0, MMO_FIT_INTEGER, MMO_FIT_STRETCH, MMO_FIT_N };

/* The port's frame pacing: the console's 60 fps, or as fast as the machine
 * runs. Unlimited is PC_PACE=0; console is the port's default and travels as
 * nothing at all. */
enum { MMO_PACE_CONSOLE = 0, MMO_PACE_UNLIMITED, MMO_PACE_N };

/*
 * What a pad button means, which on a DS was the only rebinding there was and
 * here is the one control setting the game itself used to keep. It is stored
 * beside the key map rather than in the save so that there is a single place a
 * player changes the controls; the game's own options row reports it and no
 * longer writes it. Only the gamepad still needs it — a keyboard rebinds.
 */
enum { MMO_BUTTON_NORMAL = 0, MMO_BUTTON_START_IS_X, MMO_BUTTON_L_IS_A,
       MMO_BUTTON_N };

#define MMO_LAUNCH_SCALE_AUTO 0
#define MMO_LAUNCH_SCALE_MAX  8
#define MMO_LAUNCH_RS_MAX     4
/* The port itself rasterizes up to 4x (PC_VIEW_HD_MAX), but the front door
 * stops at 3: at 4 the one Windows machine measured cannot hold half its
 * frames AND draws a smeared 3D layer (a compose-side fault, still open), so
 * the top step sold nothing but a broken picture. A hand-set PC_HD3D=4 in
 * the environment still reaches the port for whoever is debugging that. */
#define MMO_LAUNCH_HD3D_MAX   3
#define MMO_LAUNCH_VIEWPORT   16
#define MMO_LAUNCH_CAMERA_MIN 100
#define MMO_LAUNCH_CAMERA_MAX 200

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
 */
typedef struct {
    char user[MMO_LAUNCH_NAME];
    char pass[MMO_LAUNCH_NAME];
    char character[MMO_LAUNCH_NAME];    /* which character to join as; empty = first */
    char rom[MMO_LAUNCH_PATH];
    char bind[MMO_LAUNCH_BIND];         /* --bind PAD=KEY[,...], passed through */
    char audio_device[MMO_LAUNCH_TEXT];
    /* Where the signed inventory lives and which key signs it. Both empty is
     * an install nobody publishes updates for, which is what a build tree is,
     * and the check is skipped. One set without the other is refused: a feed
     * read without a key is a feed nobody vouched for. */
    char feed[MMO_LAUNCH_PATH];         /* directory holding the four feed files */
    char feed_key[MMO_LAUNCH_PATH];     /* PEM public key the feeds are signed by */
    int  scale;                         /* 0 = auto, else 1..MMO_LAUNCH_SCALE_MAX */
    char viewport[MMO_LAUNCH_VIEWPORT]; /* auto, native, 16:9, 16:10, 4:3, or N */
    int  camera;                        /* field camera distance, percent of
                                         * retail's per-map value; 100..200,
                                         * PLATREVAMP_CAMERA_DISTANCE when not 100 */
    int  render_scale;                  /* 1..MMO_LAUNCH_RS_MAX */
    int  hd3d;                          /* 1..MMO_LAUNCH_HD3D_MAX, PC_HD3D */
    int  pace;                          /* MMO_PACE_*, unlimited = PC_PACE=0 */
    int  layout;
    int  filter;
    int  fit;
    int  button_mode;
    int  fullscreen;
    int  audio;                         /* 0 emits --no-audio */
    /* Whether Discord is told where the player is and who they are. On by
     * default, the way a game with a presence line normally ships; the game
     * reads it as PLATREVAMP_DISCORD and opens nothing without it. */
    int  discord;
    int  music;                         /* 0..100, default 100; PLATREVAMP_MUSIC */
    int  sfx;                           /* 0..100, default 100; PLATREVAMP_SFX */
    int  world;                         /* boot straight into the connected map */
    /* Runtime content packages. The engine reads these as PC_MODS / PC_MODS_DIR
     * at boot (pc_modfs_boot). Empty means not chosen: the plan omits them,
     * and an unset PC_MODS loads nothing. Listing the compile-time plugin
     * (`platrevamp`) here is a boot error on the engine. */
    char mods[MMO_LAUNCH_TEXT];         /* package list, e.g. bodies,hub */
    char mods_dir[MMO_LAUNCH_PATH];     /* folder of packages; empty = omit */
    /* The retail client's theme for the window's in-game UI: an extracted
     * client's data/themes/default. The art never ships with this client
     * (mmo/UI.md), so empty means the window's own primitive look. */
    char theme[MMO_LAUNCH_PATH];        /* --theme for the window; empty = omit */
} mmo_launch_settings;

/* The window's own names for the cycled settings; NULL for an out-of-range id. */
const char *mmo_launch_layout_name(int layout);
const char *mmo_launch_filter_name(int filter);
const char *mmo_launch_fit_name(int fit);
const char *mmo_launch_pace_name(int pace);
const char *mmo_launch_button_mode_name(int mode);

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
 * (leaving `s` untouched), -1 on a malformed one. save returns 0 or -1. */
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

/* A per-process channel name, so two launchers on one machine cannot publish
 * into one page. */
void mmo_launch_chan(char *out, size_t cap, long pid);

/* The cartridge image the game reads its assets out of. Not supplied by this
 * build and never shipped beside it: it is game data a player builds or owns.
 * The name is the one the game's own default lookup uses. */
#define MMO_LAUNCH_ROM_NAME "pokeplatinum.us.nds"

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

/*
 * Where a player's cartridges are, and what fills a package from them. Same
 * shape as mmo_launch_paths: probe the two layouts rather than assume one, let
 * the environment override, and leave a path EMPTY when there is nothing
 * readable there so a missing folder stays missing instead of becoming a path
 * that does not exist.
 *
 * `roms` is the folder a player drops images into (the repo's own `roms/`,
 * which codegen's GBA images already use), `manifest` the `cartridges.found`
 * a scan leaves in it, and `driver` the tool that fills a package from one.
 * $PLATREVAMP_ROMS and $PLATREVAMP_IMPORT_DRIVER override.
 */
void mmo_launch_import_paths(const char *argv0, char *roms, size_t rcap,
                             char *manifest, size_t mcap,
                             char *driver, size_t dcap);

enum {
    MMO_LAUNCH_IMPORT_NONE = 0,  /* no package here to fill */
    MMO_LAUNCH_IMPORT_FILLED,    /* a cartridge has filled it */
    MMO_LAUNCH_IMPORT_READY,     /* unfilled, and the image is in the folder */
    MMO_LAUNCH_IMPORT_MISSING    /* unfilled, and no image of it has been seen */
};

/*
 * What the import row says. Writes a short value for the row itself and
 * returns one of the four states above, so the caller can colour it and decide
 * whether pressing enter has anything to do. SDL-free and cartridge-free: it
 * reads the package's own two files and the manifest a scan wrote.
 */
int mmo_launch_import_state(const char *pkgdir, const char *manifest,
                            char *value, size_t vcap);

#define MMO_LAUNCH_MAX_ARGV 32
/* Eighteen names on the fullest plan, now that every panel setting is stated
 * rather than left to whatever the environment already said. Room for a few
 * more, because a plan that runs out refuses to start the game at all. */
#define MMO_LAUNCH_MAX_ENV  24
#define MMO_LAUNCH_ARENA    4096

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
int mmo_launch_plan_build(const mmo_launch_settings *s, const char *port_exe,
                          const char *view_exe, const char *chan, long pid,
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
