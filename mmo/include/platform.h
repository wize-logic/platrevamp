/*
 * platform.h — the three things this client asks of the machine underneath.
 *
 * Shared pages, child processes, and the handful of directories a program has
 * to be told about. Everything else in this tree is C the two toolchains
 * compile the same way; these are the places where Linux and Windows genuinely
 * disagree, and they are gathered here so there is ONE of each rather than one
 * per caller. Four programs map the frame channel — the game, the window, the
 * launcher and the drive harness — and before this each carried its own pair
 * of #ifdefs around the same eight calls.
 *
 * NOTHING PLATFORM-SPECIFIC IS VISIBLE HERE, on purpose. The game half of this
 * client compiles as engine code, and the engine's Windows build hides _WIN32
 * from every DS translation unit (pc_prelude.h, PC_HIDE_WIN32) because the
 * wifi-era sources pick winsock the moment they see it. A header that branched
 * on _WIN32 would therefore compile its POSIX half into the Windows game. The
 * declarations below are the same on every host and the choice is made once,
 * inside src/platform.c, which is ours and compiles with the real macro.
 *
 * The Windows spellings are the port's (pc/src/pc_win_ipc.c): a section in the
 * session's Local\ namespace, whose lifetime is its last handle rather than an
 * unlink, and CreateProcess with inherited handles.
 */
#ifndef MMO_PLATFORM_H
#define MMO_PLATFORM_H

#include <stddef.h>
#include <stdio.h>

/* The longest channel name any of this passes around, Local\ prefix and page
 * suffix included. Channels are "platrevamp-<pid>" plus a short suffix. */
#define MMO_PLAT_NAME 160

/* ------------------------------------------------------------------ */
/* Shared pages                                                        */
/* ------------------------------------------------------------------ */

/*
 * One mapped page. `fd` is the POSIX descriptor and -1 elsewhere; `handle` is
 * the Windows section handle and NULL elsewhere. Both are kept for the whole
 * life of the mapping: POSIX can close the descriptor once the map exists, but
 * a Windows section is a temporary object whose NAME disappears with its last
 * handle, so a publisher that closed it would still be publishing to a page
 * nobody could ever find by name.
 *
 * Zero-initialise before first use (MMO_SHM_INIT, or memset).
 */
typedef struct {
    void  *addr;                  /* the mapping, NULL when there is none */
    size_t size;                  /* bytes the caller asked for */
    int    fd;                    /* POSIX descriptor, -1 elsewhere */
    void  *handle;                /* Windows section handle, NULL elsewhere */
    char   name[MMO_PLAT_NAME];   /* as the caller spelled it */
    int    inproc;                /* one-process page: slot + 1, else 0 */
} mmo_shm;

#define MMO_SHM_INIT { NULL, 0, -1, NULL, { 0 }, 0 }

/* ------------------------------------------------------------------ */
/* One process, one page                                               */
/* ------------------------------------------------------------------ */

/*
 * The desktop runs three programs meeting in a POSIX shared page. An Android
 * app is ONE process: there is no /dev/shm, a process is one ABI, and the
 * window is a surface the framework hands this program rather than another
 * program's. The page stays and becomes a plain allocation inside that one
 * address space — Makefile.win already made this call in the other direction,
 * so the page is the design and not a workaround.
 *
 * Turned on, mmo_shm_create() registers a name against an allocation and
 * mmo_shm_attach() under the same name hands back THE SAME memory. Every
 * publisher and every reader in this tree keeps the code it has: the frame
 * protocol, the magic, the sequence counters and the orphan check all mean
 * what they meant, because the only thing that changed is who owns the bytes.
 *
 * Off by default. `on` < 0 reads PLATREVAMP_ONE_PROCESS from the environment
 * instead, which is how the suite drives the same binary both ways; anything
 * else is the answer. That variable is a development build's (endpoint.h,
 * platrevamp_dev_env), so a release reads it as unset and takes the default --
 * off on a desktop, and on Android the one arrangement bionic allows. Decide
 * before the first page is made — a session that switched halfway would have
 * one publisher in each world.
 */
void mmo_shm_one_process(int on);

/* Which way it is set, after the environment has been consulted. */
int mmo_shm_is_one_process(void);

/*
 * Publish: make the page (or take over one of this name that already exists)
 * and map it read-write. The bytes are NOT zeroed — every publisher in this
 * tree zeroes the page itself and writes its magic last, so a reader that
 * arrives mid-setup waits instead of reading a previous session's words.
 * 0 on success; -1 with mmo_plat_error() set.
 */
int mmo_shm_create(mmo_shm *m, const char *name, size_t size);

/*
 * Attach to a page somebody else published. `writable` maps it read-write —
 * the window writes keys back into the frame page, the launcher only reads the
 * status one. -1 when there is no such page, which is a wait and not an error
 * for every caller here.
 */
int mmo_shm_attach(mmo_shm *m, const char *name, size_t size, int writable);

/*
 * Is the publisher's page the size this build expects? The magic and the
 * version cannot answer it: the frame page's pixel arrays grew once without a
 * version bump, and a window that read the old layout would have found keys
 * and audio sitting inside the picture.
 *
 * Exact on POSIX, where the object carries its own length. Page-granular on
 * Windows, where a section only remembers how many pages it took — which still
 * catches every layout change this page has had, all of which moved it by far
 * more than a page. 1 when it cannot be told at all.
 */
int mmo_shm_size_matches(const mmo_shm *m, size_t want);

/* The publisher's object size, for the sentence a mismatch prints. Rounded up
 * to a page on Windows; 0 when it cannot be told. */
size_t mmo_shm_object_size(const mmo_shm *m);

/* 1 while somebody is publishing under this name. */
int mmo_shm_exists(const char *name);

/*
 * 1 once the name this mapping was attached under is gone — the session ended
 * and the page was taken down, while this mapping is still perfectly valid.
 * That difference is how the window tells "the game ended" from "the game died
 * hard": the first unlinks, the second just stops moving.
 */
int mmo_shm_orphaned(const mmo_shm *m);

/* Unmap and let go. Safe on a zeroed struct, and safe twice. */
void mmo_shm_close(mmo_shm *m);

/*
 * Take the name down so the next session does not find this one's page. POSIX
 * needs it said; on Windows the name went away with the last handle, which is
 * what mmo_shm_close() already did, so this is where that difference stops.
 */
void mmo_shm_unlink(const char *name);

/* ------------------------------------------------------------------ */
/* Child processes                                                     */
/* ------------------------------------------------------------------ */

/* One started program. Opaque: a pid on POSIX, a process handle on Windows. */
typedef struct mmo_proc mmo_proc;

/*
 * Start argv[0] with `argv`, with `env` (NAME=VALUE, NULL-terminated, may be
 * NULL) laid OVER this process's environment rather than replacing it — the
 * game wants the session's own HOME and loader paths, and a plan that composed
 * the whole environment would be a second thing to get right for no gain.
 *
 * When `logpath` is given, the child's stdout and stderr are appended to it,
 * opening with a dated line. A windowed session has no terminal, and the
 * client narrates every seat, spawn and scene into stdout; that file is the
 * playthrough's trace.
 *
 * NULL on failure with mmo_plat_error() set.
 */
mmo_proc *mmo_proc_spawn(char *const argv[], char *const env[],
                         const char *logpath);

/*
 * The same, for the one child that identity-maps a console.
 *
 * The game needs fixed addresses -- ITCM at 0x01FF8000, main RAM at
 * 0x02000000 -- and on Windows it cannot be relied upon to get them: a host
 * can have something that maps into every 32-bit process, before the entry
 * point, on top of exactly those addresses. Nothing the child does is early
 * enough, because the child does not exist yet when it happens.
 *
 * So the parent starts it suspended -- image and ntdll mapped, nothing loaded,
 * no injection yet -- reserves the regions across the process boundary, and
 * only then lets it run. The child releases them on the line before the engine
 * claims them, so they are never free for anyone else to take. On POSIX this
 * is mmo_proc_spawn under another name, because there the range is never
 * contested.
 */
mmo_proc *mmo_proc_spawn_guest(char *const argv[], char *const env[],
                               const char *logpath);

/*
 * Has it finished? Never blocks. 1 when it has, with *code its exit status
 * (-1 when it was killed or the status cannot be told); 0 while it runs.
 * On POSIX this is also what reaps it, so ask through one owner.
 */
int mmo_proc_exited(mmo_proc *p, int *code);

/* Ask it to stop — SIGTERM, so whichever half is still up runs its own
 * shutdown. Does not wait. Safe from a signal handler. */
void mmo_proc_stop(mmo_proc *p);

/* Wait for it to end. *code as above; NULL if the status is not wanted. */
void mmo_proc_wait(mmo_proc *p, int *code);

/* Let go of the handle without waiting. */
void mmo_proc_free(mmo_proc *p);

/*
 * Tie every process started after this call to the life of this one, so a
 * launcher that is killed does not leave a game running with no window and no
 * menu. A no-op where the system has no such idea (POSIX keeps doing it by
 * hand, in the launcher's own signal handler).
 */
void mmo_proc_bind_children(void);

/* ------------------------------------------------------------------ */
/* Where things are                                                    */
/* ------------------------------------------------------------------ */

/* This executable's full path. 0 on success, -1 when it cannot be told. */
int mmo_plat_exe_path(char *out, size_t cap);

/* Drop one variable from this process's environment. */
void mmo_plat_unsetenv(const char *name);

/* Become a fresh boot of this same program — the guest's logout. The
 * environment carries over; the shared pages are reopened by name, so an
 * attached window rides through (exec on POSIX; spawn-and-leave on
 * Windows, whose named sections live while the window holds them).
 * Returns only on failure. */
void mmo_plat_exec_self(void);

/* The same, with these arguments after the program's own path (a NULL-ended
 * list, NULL for none). The one program's front door starts itself again this
 * way for a second session (include/inproc.h), and mmo_plat_exec_self comes
 * back as a session with "--resume-session" when the environment says this is
 * the one program (PLATREVAMP_INPROC=1). Returns only on failure, with the reason
 * in mmo_plat_error(). */
void mmo_plat_exec_self_args(const char *const *args);

/* The player's home directory: $HOME, or the profile directory on Windows. */
int mmo_plat_home(char *out, size_t cap);

/* Where a program's own settings belong: $XDG_CONFIG_HOME or ~/.config,
 * %APPDATA% on Windows. No trailing separator. */
int mmo_plat_config_home(char *out, size_t cap);

/* Where a scratch file belongs: $TMPDIR or /tmp, %TEMP% on Windows. No
 * trailing separator. */
int mmo_plat_temp_dir(char *out, size_t cap);

/*
 * Where every log this client writes belongs: `logs/` beside the install, so a
 * player who is asked for one opens the folder they unpacked the game into and
 * finds all of it in one place. Created on first use -- an install that
 * auto-updated from a build before this one has no such folder, and a feed
 * cannot carry an empty directory, so nothing but this makes it.
 *
 * $PLATREVAMP_LOGS overrides. Where the install cannot be written to (unpacked
 * under Program Files), the settings directory takes it instead, and the
 * scratch directory above is the last resort -- which is where all of this
 * used to go. No trailing separator. -1 only when even that fails.
 */
int mmo_plat_log_dir(char *out, size_t cap);

/* The same, with one file name joined onto it. */
int mmo_plat_log_path(const char *name, char *out, size_t cap);

/*
 * The local wall clock as `YYYY-MM-DD HH:MM:SS`. NOT time(): the fused binary
 * links the DS network library, whose own time() answers 0 for the whole run
 * (see mmo_plat_seconds below), so anything in the game that dated a file with
 * it would date it 1970.
 */
void mmo_plat_stamp(char *out, size_t cap);

/*
 * Seconds since 1970-01-01 00:00:00 UTC, from the operating system's clock.
 * NOT time(), for the reason mmo_plat_stamp gives: in the fused binary that
 * name is the DS network library's and answers 0 for the whole run. This is
 * what dates a certificate (launcher/tls.c).
 */
long long mmo_plat_unix_time(void);

/*
 * Leave a crash report in the logs folder rather than dying silently: a
 * signal on one host, an unhandled structured exception on the other, and one
 * file either way naming the reason, the faulting address and the return
 * addresses above it. `program` is what the file is named for.
 *
 * Called once, as early as a program can manage — everything the handler needs
 * is resolved here, because a process that is already crashing cannot be asked
 * to allocate or to look anything up. The process still dies exactly as it
 * would have: the report is written and the default handler takes it from
 * there. 0 when armed.
 */
int mmo_plat_crash_install(const char *program);

/*
 * Show `path` to the player in whatever this host calls its file manager --
 * how the front door hands over the logs folder rather than reciting a path at
 * someone who then has to type it. 0 when something was opened.
 */
int mmo_plat_open_folder(const char *path);

/* The path separator this host writes, as a string: "/" or "\\". Every path
 * this client builds is read back by the same host, so one is enough. */
const char *mmo_plat_sep(void);

/* The last separator in `path`, or NULL. Reading a path apart is not the same
 * as writing one: Windows hands a program an argv[0] with backslashes in it
 * and accepts forward slashes everywhere else, so both count when splitting. */
const char *mmo_plat_last_sep(const char *path);

/* What a program is called here: "" or ".exe". The three programs find each
 * other by name beside the one that is running, so the name has to be the
 * host's. */
const char *mmo_plat_exe_suffix(void);

/*
 * Is there a program at `path` this host would run? Not access(X_OK): Windows
 * has no execute bit and rejects that mode outright, so asking it that way
 * says "no" about every program on the machine.
 */
int mmo_plat_is_executable(const char *path);

/* mkdir, with the mode POSIX wants and Windows has no use for. 0 on success,
 * and 0 when the directory is already there. */
int mmo_plat_mkdir(const char *path);

/*
 * Rename `from` onto `to`, replacing `to` if it is already there. 0 or -1.
 *
 * This exists because plain rename() does not do that on Windows: the C
 * runtime refuses when the destination exists, where POSIX quietly replaces
 * it. Every write-beside-then-rename in this tree is that shape, so a save
 * that works on the machine the tests run on can fail on every machine a
 * player has, and fail silently, from the second time onward. Use this
 * instead of rename() for any file that gets written more than once.
 */
int mmo_plat_rename_over(const char *from, const char *to);

/*
 * Push everything written to `f` down to the disk itself. 0 or -1.
 *
 * For the write-beside-then-rename above: the rename is ordered against the
 * file's METADATA, not its contents, so a host that loses power between the
 * two can bring back the new name over a file whose bytes never landed --
 * which is a save file full of zeroes where there used to be a good one. Call
 * this before the fclose that precedes the rename.
 */
int mmo_plat_fsync(FILE *f);

/*
 * One holder at a time for a file two programs would otherwise both write.
 *
 * The lock is taken on a file of its own beside the thing being protected,
 * never on the thing itself: Windows enforces a share mode on the handle, so
 * an exclusive open of the save file would stop the GAME opening it, which is
 * the one program that has to.
 *
 * 0 took it, 1 somebody else holds it, -1 the lock file could not be opened at
 * all. `*out` is the holder on 0 and NULL otherwise; the handle closes -- and
 * the lock drops -- in mmo_plat_lock_drop. A holder is not inherited by a
 * child, so the game the launcher starts does not keep it alive.
 */
typedef struct mmo_plat_lock mmo_plat_lock;

int mmo_plat_lock_take(const char *path, mmo_plat_lock **out);
void mmo_plat_lock_drop(mmo_plat_lock *l);

/*
 * Create or truncate `path` so that only this user can read it, before
 * anything is written to it. 0 or -1.
 *
 * For the files that hold a credential. On POSIX the config directory is
 * usually group and world readable, so the mode has to be set on the file and
 * it has to be set at creation: a chmod after the write leaves a window where
 * the secret is readable. Windows already keeps the profile to its owner, so
 * this only has to make sure the file is there.
 */
int mmo_plat_private_file(const char *path);

/* Set a variable in THIS process's environment, leaving an existing one alone
 * unless `overwrite`. What a child is given is mmo_proc_spawn()'s `env`; this
 * is for the few settings a program has to make for itself before it opens its
 * own window. */
int mmo_plat_setenv(const char *name, const char *value, int overwrite);

/*
 * What this host is called, in the spelling the update feed and the login
 * stream both use: "linux", "windows", "macos", or "" where it cannot be
 * named. Decided at compile time — a cross-built binary is for exactly one of
 * them.
 */
const char *mmo_plat_os_name(void);

/*
 * How many cores this machine is running on, or 0 when it will not say. The
 * front door asks before it chooses a first-launch detail level: the engine
 * sizes its raster pool from the same count (host_cpus minus two), so a
 * machine with three cores has one worker and cannot hold what a machine with
 * twelve holds. Online cores, not installed ones -- a core the scheduler is
 * not using is not one the raster can band across.
 */
int mmo_plat_cpus(void);

/*
 * This installation's own id, which the login stream hashes into its `hwid`.
 * /etc/machine-id (or dbus's copy) on Linux; the MachineGuid the Windows
 * installer wrote, which is that idea's opposite number there. Returns the
 * length written, or 0 when the machine will not say — the caller then sends
 * an empty hwid rather than a guess, which is what a machine with no id has
 * always done.
 */
size_t mmo_plat_machine_id(char *out, size_t cap);

/*
 * A face for the two windows' own text: DejaVu where a distribution ships it,
 * the system UI face on Windows. `bold` picks the heavier one. 0 on success,
 * -1 when nothing was found — both callers then fall back to their built-in
 * glyphs rather than refusing to draw.
 */
int mmo_plat_ui_font(int bold, char *out, size_t cap);

/*
 * The host's own "open a file" window, where the host has one. `title` names
 * it, `start_dir` is where it opens, and `filter_name`/`filter_glob` are the
 * one kind it offers ("DS ROM", "*.nds"); any of them may be NULL. The chosen
 * path lands in `out`.
 *
 * 0 chosen, 1 the person closed it without choosing, -1 there is no such
 * window on this machine -- which is the ordinary answer on a Linux box with
 * no desktop portal, and the caller then draws its own list rather than
 * refusing to browse at all. Windows has GetOpenFileName and always answers;
 * elsewhere this is zenity, its clones, or kdialog, run as a child.
 */
int mmo_plat_pick_file(const char *title, const char *start_dir,
                       const char *filter_name, const char *filter_glob,
                       char *out, size_t cap);

/*
 * The same window with the other question: where should this be WRITTEN. Used
 * by the row that carries a saved game out to a file of the player's choosing,
 * which is a name that does not exist yet -- so the open dialog above, which
 * refuses a file that is not there, cannot ask it. `suggest` is the name it
 * opens with; the rest is as above, and the host is asked to confirm an
 * overwrite where it knows how.
 *
 * Same three answers, and the -1 matters more here than it does above: a
 * machine with no portal has no list this could fall back on (there is nothing
 * to list), so the caller writes to a name of its own and says where it put it.
 */
int mmo_plat_pick_save_file(const char *title, const char *start_dir,
                            const char *suggest, const char *filter_name,
                            const char *filter_glob, char *out, size_t cap);

/*
 * Fill `buf` with entropy the operating system stands behind. 0 on success,
 * -1 when the machine will not supply it — the caller then fails loudly rather
 * than proceeding with a predictable key. /dev/urandom on POSIX; on Windows
 * the CSPRNG behind RtlGenRandom, because there is no such file there and a
 * session that shrugged would be a session with a guessable ephemeral key.
 */
int mmo_plat_random(void *buf, size_t n);

/* Sleep, in microseconds. */
void mmo_plat_sleep_us(unsigned us);

/*
 * This process's id, as the shared pages stamp it. It goes through here rather
 * than being called directly because on Windows a call with no prototype gets
 * the cdecl symbol while the import library exports the stdcall one, which is
 * a link error if you are lucky.
 */
unsigned mmo_plat_pid(void);

/*
 * Seconds from an unspecified fixed point, counting forward and never
 * backward. For pacing something against the wall clock -- how long since the
 * last one, not what the date is.
 *
 * IT EXISTS BECAUSE time() IS NOT LIBC'S IN THE FUSED BINARY. The engine links
 * the DS network library, which defines a time() of its own (the port's own
 * pc_prelude.h says so, and says that on every non-Windows host the tree's
 * definition wins over the C library's); inside the game it answers 0 for the
 * whole run. Anything that timed itself with time() there would wait forever
 * for a second that never arrives. clock_gettime and the performance counter
 * have no such shadow. (On Windows this is QueryPerformanceCounter, not
 * GetTickCount64: the 64-bit tick is a Vista import and the loader refuses
 * the whole exe on XP over it.)
 */
long mmo_plat_seconds(void);

/*
 * The same clock in nanoseconds, for the things a second is far too coarse
 * for -- a frame is sixteen milliseconds and a display's refresh has to be
 * predicted to a fraction of one. Same contract and the same reason for
 * existing as mmo_plat_seconds above: every caller takes differences, and
 * time() is not libc's in the fused binary.
 */
long long mmo_plat_mono_ns(void);

/*
 * THE DISPLAY'S OWN CLOCK, and the reason it is in the platform layer rather
 * than in the window is that the two ends are in different files and, on the
 * desktop, in different PROCESSES.
 *
 * A game paced against CLOCK_MONOTONIC and a window presenting on the panel's
 * vsync are two clocks that will never agree: they are different crystals, so
 * they run at different rates, and the phase between them walks. What the
 * player sees when it walks past the moment the window samples the page is a
 * frame shown twice and then one never shown at all -- the pair that reads as
 * a stutter. Measured on the RG556 at about two pairs a SECOND, against the
 * one every 5.75 s the rate difference alone accounts for; the rest is the
 * publish instant itself moving, because it lands at the end of the frame's
 * work and the work is 3 ms on a quiet frame and 15 on a busy one.
 *
 * The cure is for both ends to keep the SAME clock, which they can do when
 * they are in one process (an app is): the window marks each refresh here, and
 * the pacer asks here when the next one is due instead of adding a sixtieth to
 * its own deadline. It then wakes on a refresh, spends the interval on the
 * frame, and publishes before the next one -- so the window's next sample
 * always finds exactly one new frame.
 *
 * Where nothing marks (the desktop's separate window process, a headless run,
 * an app whose surface has gone away), `next` answers 0 and the caller keeps
 * its own clock. That is the fallback, not a failure.
 *
 * `next` also hands back the interval it measured, because a caller pacing
 * against refreshes needs it to tell a frame that fitted in one from a frame
 * the display went past while it was still being made.
 */
void mmo_plat_vsync_mark(void);
int mmo_plat_vsync_next(long long *when_ns, long long *period_ns);

/*
 * ...AND ACROSS TWO PROCESSES, which is the desktop and is where the cure
 * above was doing nothing at all. The window calls publish() with the frame
 * channel's name once it has a vsynced renderer; every mark after that is
 * copied onto a small page of its own (vsync_channel.h) and `next` reads it
 * there when nothing has marked in its own process. unpublish() takes the page
 * down with the window, so a game cannot pace itself against the refreshes of
 * a window that has gone.
 *
 * Publishing is harmless where it is not needed: in one process the static
 * record answers first and the page is never read.
 */
void mmo_plat_vsync_publish(const char *channel);
void mmo_plat_vsync_unpublish(void);

/* 1 while that id still belongs to a live process — how a page's publisher or
 * reader is noticed to have gone away without saying so. */
int mmo_plat_pid_alive(unsigned pid);

/*
 * The return addresses above the caller, for a trap that has to say where it
 * was reached from. Frame 0 is whoever called this. Returns how many were
 * written, or 0 where the host cannot say. `addr2line -e <the binary> <addr>`
 * resolves them; on Windows the exe's image base is fixed
 * (--disable-dynamicbase), so the same arithmetic works there.
 */
int mmo_plat_backtrace(void **frames, int max);

/* The last failure in this file, as text. Never NULL. */
const char *mmo_plat_error(void);

/*
 * Every reservation the process holds between two addresses, printed to
 * stdout, and where the host can say so, what BACKS each one.
 *
 * This exists for one failure. The engine identity-maps the console at fixed
 * addresses -- ITCM at 0x01FF8000, main RAM at 0x02000000 -- so the guest map
 * is not a request but a requirement, and on Windows it competes for those
 * addresses with everything the process did before it. A 32-bit Windows
 * process hands out mappings bottom-up from 0x00010000, which walks straight
 * into 32 MB; Linux's mmap picks high addresses and never does. So the same
 * code claims the map every time on one host and can lose the race on the
 * other, and the error it loses with -- "VirtualAlloc failed for ITCM ...
 * error 487" -- names the victim and not the offender.
 *
 * `why` heads the dump. Printing the region alone was tried and is not
 * enough: knowing that 0x01FF8000 is taken does not say by what, and the two
 * offenders found so far were a thread stack (from a DLL loaded at link time,
 * see src/sockets.c) and a file section that no reading of this tree
 * identifies. So a mapped region is resolved to its backing file where the
 * host offers a way to ask, because that name is the whole answer.
 */
void mmo_plat_map_report(const char *why, unsigned long lo, unsigned long hi);

/*
 * The guest's address space, held from before the process has a C runtime and
 * handed over the moment the engine wants it.
 *
 * The engine identity-maps the console at fixed addresses and cannot be talked
 * out of them, so on Windows the only question is who reaches 0x01FF8000
 * first. Measured on a failing machine: the range is free while the CRT is
 * starting -- locale tables and heaps sit below 0x01000000 -- and a 21 MB
 * pagefile-backed section lands across ITCM and main RAM after that and before
 * the first constructor runs. Windows hands out addresses bottom-up, so the
 * high base of that section is what dates it.
 *
 * So the range is reserved at the PE entry point, which is the earliest code
 * in the process that is ours, and released immediately before the engine
 * claims it. Nothing runs in between. On POSIX both are no-ops: mmap places
 * mappings from the top and the range is never contested, which is why this
 * whole mechanism has one host.
 *
 * mmo_plat_guest_release() returns 0 when it handed over a range it was
 * holding, and -1 when there was nothing held -- the entry point never ran,
 * or its reservation had already lost the race. The caller reports the
 * difference rather than assuming, because "held it" and "never had it" fail
 * in the same place and want different answers.
 */
int mmo_plat_guest_release(void);

/* What the entry point managed, as text, for the line that reports it. */
const char *mmo_plat_guest_hold_status(void);

/*
 * Claim the guest's regions the way the engine will, say how it went, and let
 * them go again. Call it after mmo_plat_guest_release().
 *
 * This is the question the game answers by living or dying, asked by a program
 * small enough to run in a second. The engine reserves and commits each region
 * at a fixed address; so does this, one at a time, and it names the ones that
 * were refused. A run that claims all of them is a run where the game boots,
 * and finding that out should not cost 94 MB, a cartridge and a server.
 */
int mmo_plat_guest_claim_test(char *out, size_t cap);

#endif /* MMO_PLATFORM_H */
