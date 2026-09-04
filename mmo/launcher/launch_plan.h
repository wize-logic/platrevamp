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
#define MMO_LAUNCH_BIND  256
#define MMO_LAUNCH_PADS   12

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

/* What the game's mixer puts out. hd is 48,000 samples a second with cubic
 * interpolation between a channel's samples (PC_AUDIO_RATE=48000,
 * PC_AUDIO_INTERP=cubic): the stream a device plays as it is, without the
 * console's sample-and-hold grain. ds is the console's own 32,728 Hz hold,
 * the stream every oracle measures. */
enum { MMO_SOUND_DS = 0, MMO_SOUND_HD, MMO_SOUND_N };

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
    char feed_url[MMO_LAUNCH_PATH];     /* http:// base the update is fetched from;
                                         * empty = the install only checks, never
                                         * fetches. Plain http on purpose: the
                                         * signature is the trust (update.h). */
    int  scale;                         /* 0 = auto, else 1..MMO_LAUNCH_SCALE_MAX */
    char viewport[MMO_LAUNCH_VIEWPORT]; /* auto, native, 16:9, 16:10, 4:3, or N */
    int  camera;                        /* field camera distance, percent of
                                         * retail's per-map value; 100..130,
                                         * PLATREVAMP_CAMERA_DISTANCE when not 100 */
    int  render_scale;                  /* 1..MMO_LAUNCH_RS_MAX */
    int  hd3d;                          /* MMO_LAUNCH_HD3D_MIN..MAX, PC_HD3D;
                                         * written to the file as sd or hd */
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
    int  sound;                         /* MMO_SOUND_*, default hd;
                                         * PC_AUDIO_RATE + PC_AUDIO_INTERP */
    int  soundtrack;                    /* MMO_SOUNDTRACK_*, appends the
                                         * composed package to PC_MODS */
    int  soundfont;                     /* MMO_SOUNDFONT_*, picks which
                                         * pair's package that is */
    char rom_hg[MMO_LAUNCH_PATH];       /* a Heart Gold cartridge, when it
                                         * is not beside the Platinum one */
    char rom_bw[MMO_LAUNCH_PATH];       /* a Black or White cartridge, same */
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
    /* The player's rebinds, in the window's own --bind syntax
     * (`a=Z,start=Space`, SDL key names), holding ONLY what differs from the
     * window's defaults. The map still belongs to the window — this is the
     * row it is handed, written by the launcher's Controls panel. Empty is
     * every key at its default. */
    char bind[MMO_LAUNCH_BIND];
} mmo_launch_settings;

/* The window's own names for the cycled settings; NULL for an out-of-range id. */
const char *mmo_launch_layout_name(int layout);
const char *mmo_launch_filter_name(int filter);
const char *mmo_launch_fit_name(int fit);
const char *mmo_launch_pace_name(int pace);
const char *mmo_launch_button_mode_name(int mode);
/* sd or hd for the two resolutions; the number stays out of sight. */
const char *mmo_launch_hd3d_name(int hd3d);
/* ds or hd for the mixer's output. */
const char *mmo_launch_sound_name(int sound);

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
 * the way the sound compose already takes them (mmo/CARTRIDGES).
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
