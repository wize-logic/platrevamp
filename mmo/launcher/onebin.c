/*
 * onebin.c -- the one program a desktop player starts.
 *
 * The fused game binary carries the front door and the window as well
 * (include/inproc.h). This file is what decides which of them a process is,
 * and holds the two threads the game and the window run on when the front
 * door starts a session: the game where a child process used to be, the
 * window where a second program used to be, both meeting the front door in
 * the same named pages they always met in.
 *
 * It is linked into the one-program build and nothing else, with
 * -Wl,--wrap=main and -Wl,--wrap=exit (mmo/Makefile, ONEBIN):
 *
 *   main   started as `pokeplatinum` it is the engine's own main, untouched,
 *          which is how the build tree and every check run it. Under any
 *          other name it is the front door's.
 *
 *   exit   the game ends a session by leaving -- Continue Offline, a landed
 *          save, a server that hung up. As its own process that was the end
 *          of a child; as a thread of the front door it would take the front
 *          door and the window down with it before either could say what
 *          happened. So on the game's thread exit() writes down the status
 *          and stops that thread for good, and the front door reads the
 *          status the way it used to read a child's. On any other thread it
 *          is the real exit().
 *
 * Nothing here is ever undone: a game thread that has run, or stopped, leaves
 * the console's memory claimed and its globals spent, so a second session is
 * a fresh start of the program (the front door restarts itself for it).
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(_WIN32)
#include <windows.h>
#include <process.h>
#else
#include <pthread.h>
#include <unistd.h>
#endif

#include "inproc.h"
#include "platform.h"

#if defined(_WIN32)
/*
 * THE CONSOLE'S ADDRESSES, AS PART OF THIS PROGRAM'S IMAGE.
 *
 * The engine maps the console's memory at its own addresses -- ITCM at
 * 0x01FF8000 up to the GBA slot's end at 0x0A010000 -- and on Windows those
 * addresses are not reliably free: sections nobody in the process asked for
 * arrive before the program's entry point and land across them, at a
 * different base every run. The launcher used to win that race from outside,
 * reserving them in its child while the child was still suspended. A program
 * that is its own front door has no parent to do that, so it carries the
 * addresses itself: this section is uninitialised (no bytes in the file), the
 * link places it first, at the image base plus one page, and the loader maps
 * the image before anything else in the process exists. The engine's own
 * claim then finds the range already this process's (armrec_rt.c, win_fixed).
 *
 * The link: --image-base=0x01FF0000 and tools/onebin_lds.py's script, which
 * puts .platrevamp_guest at 0x01FF1000 and everything else after 0x0A010000.
 * Windows will not load an image whose sections leave a gap, so it begins
 * right after the headers rather than at ITCM itself.
 */
__asm__(".section .platrevamp_guest,\"bw\"\n"
        ".globl _platrevamp_guest_arena\n"
        "_platrevamp_guest_arena:\n"
        ".space 0x0801F000\n"
        ".text\n");
#endif

int __real_main(int argc, char **argv);
void __real_exit(int code) __attribute__((noreturn));
int __wrap_main(int argc, char **argv);
void __wrap_exit(int code) __attribute__((noreturn));

int platrevamp_launcher_main(int argc, char **argv);
int platrevamp_viewer_main(int argc, char **argv);
void platrevamp_mod_boot(void);

enum { ROLE_FRONT = 0, ROLE_GAME, ROLE_VIEW };

/* Which of the three this thread is. Thread-local, so exit() can tell. */
static __thread int this_role;

struct task {
    int           role;
    int           argc;
    char        **argv;
    volatile int  started;
    volatile int  done;
    volatile int  code;
};

static struct task game_task = { ROLE_GAME, 0, NULL, 0, 0, 0 };
static struct task view_task = { ROLE_VIEW, 0, NULL, 0, 0, 0 };

/* The game's stack. The engine was built expecting a process's main thread
 * -- the PE header asks for 8 MB -- and decompiled code keeps its locals on
 * the host stack, so this is that and some room. Reserved, not committed. */
#define GAME_STACK (16u * 1024u * 1024u)
#define VIEW_STACK (8u * 1024u * 1024u)

int __wrap_main(int argc, char **argv)
{
    if (!mmo_inproc_front_door())
        return __real_main(argc, argv);
    /* Read by mmo_plat_exec_self (the game's logout), so a fresh boot of
     * this program comes back as a session rather than as the front door. */
    mmo_plat_setenv("PLATREVAMP_INPROC", "1", 1);
    this_role = ROLE_FRONT;
    return platrevamp_launcher_main(argc, argv);
}

static void park_forever(void)
{
    for (;;)
        mmo_plat_sleep_us(1000 * 1000);
}

void __wrap_exit(int code)
{
    if (this_role == ROLE_GAME) {
        fflush(NULL);
        game_task.code = code;
        game_task.done = 1;
        park_forever();
    }
    if (this_role == ROLE_VIEW) {
        fflush(NULL);
        view_task.code = code;
        view_task.done = 1;
#if defined(_WIN32)
        _endthreadex((unsigned)code);
#else
        pthread_exit(NULL);
#endif
    }
    __real_exit(code);
}

static void task_run(struct task *t)
{
    int code;

    this_role = t->role;
    if (t->role == ROLE_GAME) {
        /* The constructor's half of the game's boot, which the front door
         * put off until there was a session to do it for (inproc.h). */
        platrevamp_mod_boot();
        code = __real_main(t->argc, t->argv);
    } else {
        code = platrevamp_viewer_main(t->argc, t->argv);
    }
    fflush(NULL);
    t->code = code;
    t->done = 1;
}

#if defined(_WIN32)
static unsigned __stdcall task_entry(void *arg)
{
    task_run(arg);
    return 0;
}
#else
static void *task_entry(void *arg)
{
    task_run(arg);
    return NULL;
}
#endif

/* A copy of a NULL-terminated argv that outlives the plan it came from: the
 * engine keeps argv[0] for its symbol table, and the plan is a local of the
 * front door's that is gone by the time anyone asks. Never freed. */
static char **argv_keep(char *const argv[], int *argc)
{
    char **out;
    int n = 0, i;

    while (argv[n] != NULL)
        n++;
    out = calloc((size_t)n + 1, sizeof *out);
    if (out == NULL)
        return NULL;
    for (i = 0; i < n; i++) {
        out[i] = strdup(argv[i]);
        if (out[i] == NULL)
            return NULL;
    }
    *argc = n;
    return out;
}

static int task_start(struct task *t, char *const argv[], unsigned stack)
{
    if (t->started)
        return -1;
    t->argv = argv_keep(argv, &t->argc);
    if (t->argv == NULL)
        return -1;
    t->started = 1;
#if defined(_WIN32)
    {
        uintptr_t h = _beginthreadex(NULL, stack, task_entry, t,
                                     STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);

        if (h == 0) {
            t->done = 1;
            t->code = -1;
            return -1;
        }
        CloseHandle((HANDLE)h);
    }
#else
    {
        pthread_attr_t at;
        pthread_t th;
        int rc;

        pthread_attr_init(&at);
        pthread_attr_setstacksize(&at, stack);
        pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
        rc = pthread_create(&th, &at, task_entry, t);
        pthread_attr_destroy(&at);
        if (rc != 0) {
            t->done = 1;
            t->code = -1;
            return -1;
        }
    }
#endif
    return 0;
}

static int task_state(const struct task *t, int *code)
{
    if (!t->started)
        return MMO_INPROC_IDLE;
    if (!t->done)
        return MMO_INPROC_RUNNING;
    if (code != NULL)
        *code = t->code;
    return MMO_INPROC_DONE;
}

int mmo_inproc_game_start(char *const argv[])
{
    return task_start(&game_task, argv, GAME_STACK);
}

int mmo_inproc_game_state(int *code)
{
    return task_state(&game_task, code);
}

int mmo_inproc_view_start(char *const argv[])
{
    return task_start(&view_task, argv, VIEW_STACK);
}

int mmo_inproc_view_state(int *code)
{
    return task_state(&view_task, code);
}

#if !defined(_WIN32)
/*
 * THE ENVIRONMENT, SAFE TO WRITE WHILE ANOTHER THREAD READS IT.
 *
 * glibc's setenv grows the environment by reallocating the array and freeing
 * the old one, and its getenv walks whatever array it found without a lock.
 * Three programs in one process means three sets of code doing both at once:
 * the game's renderer (Mesa asks getenv on every shader it builds), the window
 * (SDL sets variables as it opens audio), the libraries each of them loads.
 * Measured: a getenv in the game's first frame walking an array SDL had just
 * freed, every session, as a crash at glibc's mangled tcache pointer.
 *
 * So the program supplies the three writers itself. An executable's own
 * definition of a name the C library also defines is the one every library
 * binds to, loaded at run time or not, so this covers code we did not write.
 * Writers take one lock; an array is never changed in place except to swap one
 * entry's pointer, which a reader sees whole either way; a grown or shrunk
 * environment is a NEW array published with one store; and nothing is ever
 * freed -- an old array or an old string may still be under a reader. The
 * cost is what a long session's handful of variables leaks, which is nothing.
 */
extern char **environ;

static pthread_mutex_t env_lock = PTHREAD_MUTEX_INITIALIZER;

static int env_find(const char *name, size_t len)
{
    int i;

    for (i = 0; environ != NULL && environ[i] != NULL; i++) {
        if (strncmp(environ[i], name, len) == 0 && environ[i][len] == '=')
            return i;
    }
    return -1;
}

static int env_count(void)
{
    int n = 0;

    while (environ != NULL && environ[n] != NULL)
        n++;
    return n;
}

/* Put `entry` ("NAME=VALUE", owned by the caller from now on) in place of
 * NAME, or on the end. Called with the lock held. */
static int env_put(char *entry, size_t len)
{
    int at = env_find(entry, len);
    char **grown;
    int n;

    if (at >= 0) {
        __atomic_store_n(&environ[at], entry, __ATOMIC_RELEASE);
        return 0;
    }
    n = env_count();
    grown = malloc(((size_t)n + 2) * sizeof *grown);
    if (grown == NULL) {
        errno = ENOMEM;
        return -1;
    }
    if (n > 0)
        memcpy(grown, environ, (size_t)n * sizeof *grown);
    grown[n] = entry;
    grown[n + 1] = NULL;
    __atomic_store_n(&environ, grown, __ATOMIC_RELEASE);
    return 0;
}

int setenv(const char *name, const char *value, int overwrite)
{
    size_t len, vlen;
    char *entry;
    int rc;

    if (name == NULL || name[0] == '\0' || strchr(name, '=') != NULL) {
        errno = EINVAL;
        return -1;
    }
    len = strlen(name);
    vlen = value != NULL ? strlen(value) : 0;
    pthread_mutex_lock(&env_lock);
    if (!overwrite && env_find(name, len) >= 0) {
        pthread_mutex_unlock(&env_lock);
        return 0;
    }
    entry = malloc(len + vlen + 2);
    if (entry == NULL) {
        pthread_mutex_unlock(&env_lock);
        errno = ENOMEM;
        return -1;
    }
    memcpy(entry, name, len);
    entry[len] = '=';
    memcpy(entry + len + 1, value != NULL ? value : "", vlen + 1);
    rc = env_put(entry, len);
    pthread_mutex_unlock(&env_lock);
    return rc;
}

int putenv(char *string)
{
    const char *eq = string != NULL ? strchr(string, '=') : NULL;
    int rc;

    if (eq == NULL)
        return unsetenv(string);
    pthread_mutex_lock(&env_lock);
    rc = env_put(string, (size_t)(eq - string));
    pthread_mutex_unlock(&env_lock);
    return rc;
}

int unsetenv(const char *name)
{
    size_t len;
    char **shrunk;
    int n, i, j;

    if (name == NULL || name[0] == '\0' || strchr(name, '=') != NULL) {
        errno = EINVAL;
        return -1;
    }
    len = strlen(name);
    pthread_mutex_lock(&env_lock);
    if (env_find(name, len) < 0) {
        pthread_mutex_unlock(&env_lock);
        return 0;
    }
    n = env_count();
    shrunk = malloc(((size_t)n + 1) * sizeof *shrunk);
    if (shrunk == NULL) {
        pthread_mutex_unlock(&env_lock);
        errno = ENOMEM;
        return -1;
    }
    for (i = 0, j = 0; i < n; i++) {
        if (!(strncmp(environ[i], name, len) == 0 && environ[i][len] == '='))
            shrunk[j++] = environ[i];
    }
    shrunk[j] = NULL;
    __atomic_store_n(&environ, shrunk, __ATOMIC_RELEASE);
    pthread_mutex_unlock(&env_lock);
    return 0;
}
#endif

#if defined(_WIN32)
/*
 * _strlwr and _strupr for the window, through the import pointers it was
 * compiled to call them by (mmo/Makefile.win, ONEBIN_REDEF says why they are
 * not msvcrt's own in this program).
 */
static char *front_strlwr(char *s)
{
    char *p;

    for (p = s; *p != '\0'; p++)
        if (*p >= 'A' && *p <= 'Z')
            *p = (char)(*p - 'A' + 'a');
    return s;
}

static char *front_strupr(char *s)
{
    char *p;

    for (p = s; *p != '\0'; p++)
        if (*p >= 'a' && *p <= 'z')
            *p = (char)(*p - 'a' + 'A');
    return s;
}

char *(*_imp__mmo_front_strlwr)(char *) = front_strlwr;
char *(*_imp__mmo_front_strupr)(char *) = front_strupr;
#endif

/*
 * The real time of day, for the front door's and the window's code. In this
 * binary `time` is the DS network stack's and answers 0 for the whole run
 * (platform.h), and the link that carries the two of them renames their own
 * calls to this one (mmo/Makefile, ONEBIN_FRONT) rather than let them meet it.
 */
time_t mmo_front_time(time_t *out)
{
    time_t t = (time_t)mmo_plat_unix_time();

    if (out != NULL)
        *out = t;
    return t;
}
