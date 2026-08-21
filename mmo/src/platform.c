/*
 * platform.c — the one place this client knows which machine it is on.
 *
 * Two halves of the same contract (platform.h). The POSIX half is the code the
 * four callers used to carry a copy of each; the Windows half is the port's own
 * spelling of it (pc/src/pc_win_ipc.c), which was measured against a real
 * session before it was written down.
 *
 * This file is compiled with the host's real macros — it is ours, not engine
 * code — so <windows.h> may be included here and nowhere else this tree
 * reaches. Nothing in it includes an engine or SDK header, which is the rule
 * that makes that safe.
 *
 * origin: engine | mmo_shm_create, quote_arg, mmo_proc_spawn — the Windows
 * half's shapes are pc/src/pc_win_ipc.c's: an inheritable-or-named section in
 * the Local\ namespace whose lifetime is its last handle, and one quoted
 * command line because Windows hands a child a single string. Carried as
 * design rather than as lines, because that file was measured against a real
 * session before it was written down.
 */

#include "platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static char plat_err[256];

const char *mmo_plat_error(void)
{
    return plat_err[0] != '\0' ? plat_err : "no error";
}

/* Copy `src` into `out` and say whether it fitted. */
static int put(char *out, size_t cap, const char *src)
{
    size_t n;

    if (out == NULL || cap == 0 || src == NULL || src[0] == '\0')
        return -1;
    n = strlen(src);
    if (n >= cap)
        return -1;
    memcpy(out, src, n + 1);
    return 0;
}

#if defined(_WIN32)

/* ================================================================== */
/* Windows                                                             */
/* ================================================================== */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

static void fail(const char *what)
{
    snprintf(plat_err, sizeof plat_err, "%s failed, error %lu", what,
             (unsigned long)GetLastError());
}

/*
 * A POSIX shared-object name becomes a section in the session's own namespace.
 * Local\ rather than Global\ on purpose: two players logged into one machine
 * get a channel each, and neither needs the privilege the global namespace
 * asks for. A leading slash is how POSIX spells the same "not a path"; it is
 * dropped rather than turned into a directory nobody meant.
 */
static void local_name(const char *name, char *out, size_t cap)
{
    while (*name == '/')
        name++;
    snprintf(out, cap, "Local\\%s", name);
}

/* The section's size, as Windows can tell it: the mapped region rounded up to
 * a page. 0 when there is nothing mapped. */
size_t mmo_shm_object_size(const mmo_shm *m)
{
    MEMORY_BASIC_INFORMATION mbi;

    if (m == NULL || m->addr == NULL)
        return 0;
    if (VirtualQuery(m->addr, &mbi, sizeof mbi) == 0)
        return 0;
    return (size_t)mbi.RegionSize;
}

int mmo_shm_size_matches(const mmo_shm *m, size_t want)
{
    SYSTEM_INFO si;
    size_t have = mmo_shm_object_size(m), page, rounded;

    if (have == 0)
        return 1;                 /* cannot be told; not a refusal */
    GetSystemInfo(&si);
    page = si.dwPageSize ? (size_t)si.dwPageSize : 4096u;
    rounded = (want + page - 1) & ~(page - 1);
    return have == rounded;
}

int mmo_shm_create(mmo_shm *m, const char *name, size_t size)
{
    char local[MMO_PLAT_NAME];
    HANDLE h;
    void *view;

    memset(m, 0, sizeof *m);
    m->fd = -1;
    local_name(name, local, sizeof local);

    h = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0,
                           (DWORD)size, local);
    if (h == NULL) {
        fail("CreateFileMapping");
        return -1;
    }
    /* Mapping the whole section rather than `size` of it: an existing section
     * SMALLER than this build expects is exactly the mismatch
     * mmo_shm_size_matches() is for, and a view clipped to our own idea of the
     * size would hide it until the first read past the end. */
    view = MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    if (view == NULL) {
        fail("MapViewOfFile");
        CloseHandle(h);
        return -1;
    }
    m->addr = view;
    m->size = size;
    m->handle = (void *)h;
    put(m->name, sizeof m->name, name);
    return 0;
}

int mmo_shm_attach(mmo_shm *m, const char *name, size_t size, int writable)
{
    char local[MMO_PLAT_NAME];
    DWORD access = writable ? FILE_MAP_ALL_ACCESS : FILE_MAP_READ;
    HANDLE h;
    void *view;

    memset(m, 0, sizeof *m);
    m->fd = -1;
    local_name(name, local, sizeof local);

    h = OpenFileMappingA(access, FALSE, local);
    if (h == NULL) {
        fail("OpenFileMapping");
        return -1;
    }
    view = MapViewOfFile(h, access, 0, 0, 0);
    if (view == NULL) {
        fail("MapViewOfFile");
        CloseHandle(h);
        return -1;
    }
    m->addr = view;
    m->size = size;
    m->handle = (void *)h;
    put(m->name, sizeof m->name, name);
    return 0;
}

int mmo_shm_exists(const char *name)
{
    char local[MMO_PLAT_NAME];
    HANDLE h;

    local_name(name, local, sizeof local);
    h = OpenFileMappingA(FILE_MAP_READ, FALSE, local);
    if (h == NULL)
        return 0;
    CloseHandle(h);
    return 1;
}

int mmo_shm_orphaned(const mmo_shm *m)
{
    if (m == NULL || m->addr == NULL || m->name[0] == '\0')
        return 0;
    return !mmo_shm_exists(m->name);
}

void mmo_shm_close(mmo_shm *m)
{
    if (m == NULL)
        return;
    if (m->addr != NULL)
        UnmapViewOfFile(m->addr);
    if (m->handle != NULL)
        CloseHandle((HANDLE)m->handle);
    memset(m, 0, sizeof *m);
    m->fd = -1;
}

void mmo_shm_unlink(const char *name)
{
    (void)name;   /* the name went away with the last handle */
}

/* ------------------------------------------------------------------ */
/* Child processes                                                     */
/* ------------------------------------------------------------------ */

struct mmo_proc {
    HANDLE h;
    DWORD  id;
    int    code;
    int    done;
};

/*
 * One argument, quoted the way every Windows CRT re-splits it: wrapped when it
 * holds a space or a quote, with interior quotes and the backslashes before
 * them escaped. Windows hands a child ONE string and each runtime splits it
 * again, so this is the only place the argv this client builds survives the
 * crossing. Everything actually passed is a flag, a number or a path — but a
 * rule half-done is a rule that breaks on the first save directory with a
 * space in it, which on Windows is most of them.
 */
static void quote_arg(const char *a, char *out, size_t cap, size_t *used)
{
    size_t n = 0;
    int need = (a[0] == '\0');
    const char *p;

    for (p = a; *p != '\0'; p++)
        if (*p == ' ' || *p == '\t' || *p == '"')
            need = 1;

#define PUT(ch) do { if (n + 1 < cap) out[n] = (ch); n++; } while (0)
    if (!need) {
        for (p = a; *p != '\0'; p++)
            PUT(*p);
        out[n < cap ? n : cap - 1] = '\0';
        *used = n;
        return;
    }
    PUT('"');
    for (p = a; *p != '\0'; p++) {
        size_t slashes = 0;

        while (*p == '\\') { slashes++; p++; }
        if (*p == '\0') {
            /* Backslashes before the closing quote are doubled. */
            for (; slashes > 0; slashes--) { PUT('\\'); PUT('\\'); }
            break;
        }
        if (*p == '"') {
            for (; slashes > 0; slashes--) { PUT('\\'); PUT('\\'); }
            PUT('\\');
            PUT('"');
        } else {
            for (; slashes > 0; slashes--) PUT('\\');
            PUT(*p);
        }
    }
    PUT('"');
#undef PUT
    out[n < cap ? n : cap - 1] = '\0';
    *used = n;
}

/* The parent's environment with `env`'s NAME=VALUE entries laid over it, as
 * the doubly-NUL-terminated block CreateProcess takes. NULL when there is
 * nothing to override, which tells CreateProcess to inherit as-is. */
static char *env_block(char *const env[])
{
    char *parent, *p, *block;
    size_t cap = 4096, len = 0;
    int i;

    if (env == NULL || env[0] == NULL)
        return NULL;
    parent = GetEnvironmentStringsA();
    if (parent == NULL)
        return NULL;

    block = malloc(cap);
    if (block == NULL) {
        FreeEnvironmentStringsA(parent);
        return NULL;
    }

#define APPEND(s, n) do {                                    \
        while (len + (n) + 2 > cap) {                        \
            char *bigger = realloc(block, cap * 2);          \
            if (bigger == NULL) {                            \
                free(block);                                 \
                FreeEnvironmentStringsA(parent);             \
                return NULL;                                 \
            }                                                \
            block = bigger; cap *= 2;                        \
        }                                                    \
        memcpy(block + len, (s), (n));                       \
        len += (n);                                          \
        block[len++] = '\0';                                 \
    } while (0)

    for (p = parent; *p != '\0'; p += strlen(p) + 1) {
        const char *eq = strchr(p, '=');
        size_t namelen = eq != NULL ? (size_t)(eq - p) : strlen(p);
        int shadowed = 0;

        for (i = 0; env[i] != NULL; i++) {
            const char *oeq = strchr(env[i], '=');
            size_t olen = oeq != NULL ? (size_t)(oeq - env[i]) : strlen(env[i]);

            if (olen == namelen && _strnicmp(env[i], p, namelen) == 0) {
                shadowed = 1;
                break;
            }
        }
        if (!shadowed)
            APPEND(p, strlen(p));
    }
    for (i = 0; env[i] != NULL; i++)
        APPEND(env[i], strlen(env[i]));
    block[len++] = '\0';           /* the block's own terminator */
#undef APPEND

    FreeEnvironmentStringsA(parent);
    return block;
}

/* Everything this launcher starts belongs to one job, so a launcher that is
 * killed takes the game and the window with it. The POSIX half does the same
 * thing by hand, in a signal handler, because there is nothing to hold them. */
static HANDLE job_of_children;

void mmo_proc_bind_children(void)
{
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim;

    if (job_of_children != NULL)
        return;
    job_of_children = CreateJobObjectA(NULL, NULL);
    if (job_of_children == NULL)
        return;
    memset(&lim, 0, sizeof lim);
    lim.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!SetInformationJobObject(job_of_children,
                                 JobObjectExtendedLimitInformation,
                                 &lim, sizeof lim)) {
        CloseHandle(job_of_children);
        job_of_children = NULL;
    }
}

mmo_proc *mmo_proc_spawn(char *const argv[], char *const env[],
                         const char *logpath)
{
    char cmdline[4096];
    size_t len = 0;
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    SECURITY_ATTRIBUTES sa;
    HANDLE log = INVALID_HANDLE_VALUE;
    char *block;
    mmo_proc *p;
    int i;

    for (i = 0; argv[i] != NULL; i++) {
        size_t used = 0;

        if (i > 0 && len + 1 < sizeof cmdline)
            cmdline[len++] = ' ';
        quote_arg(argv[i], cmdline + len, sizeof cmdline - len, &used);
        len += used;
        if (len >= sizeof cmdline) {
            snprintf(plat_err, sizeof plat_err, "the command line is too long");
            return NULL;
        }
    }
    cmdline[len] = '\0';

    memset(&sa, 0, sizeof sa);
    sa.nLength = sizeof sa;
    sa.bInheritHandle = TRUE;

    if (logpath != NULL) {
        log = CreateFileA(logpath, FILE_APPEND_DATA,
                          FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                          OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (log != INVALID_HANDLE_VALUE) {
            time_t now = time(NULL);
            struct tm *tm = localtime(&now);
            char head[96];
            DWORD wrote = 0;

            if (tm != NULL) {
                snprintf(head, sizeof head,
                         "\r\n==== session %04d-%02d-%02d %02d:%02d:%02d ====\r\n",
                         tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday,
                         tm->tm_hour, tm->tm_min, tm->tm_sec);
                WriteFile(log, head, (DWORD)strlen(head), &wrote, NULL);
            }
        }
    }

    memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    if (log != INVALID_HANDLE_VALUE) {
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
        si.hStdOutput = log;
        si.hStdError = log;
    }
    memset(&pi, 0, sizeof pi);

    block = env_block(env);
    if (!CreateProcessA(argv[0], cmdline, NULL, NULL, TRUE, 0, block, NULL,
                        &si, &pi)) {
        fail("CreateProcess");
        free(block);
        if (log != INVALID_HANDLE_VALUE)
            CloseHandle(log);
        return NULL;
    }
    free(block);
    if (log != INVALID_HANDLE_VALUE)
        CloseHandle(log);
    CloseHandle(pi.hThread);

    if (job_of_children != NULL)
        AssignProcessToJobObject(job_of_children, pi.hProcess);

    p = calloc(1, sizeof *p);
    if (p == NULL) {
        CloseHandle(pi.hProcess);
        snprintf(plat_err, sizeof plat_err, "out of memory");
        return NULL;
    }
    p->h = pi.hProcess;
    p->id = pi.dwProcessId;
    p->code = -1;
    return p;
}

int mmo_proc_exited(mmo_proc *p, int *code)
{
    DWORD st = 0;

    if (p == NULL)
        return 0;
    if (!p->done) {
        if (WaitForSingleObject(p->h, 0) != WAIT_OBJECT_0)
            return 0;
        p->done = 1;
        p->code = GetExitCodeProcess(p->h, &st) ? (int)st : -1;
    }
    if (code != NULL)
        *code = p->code;
    return 1;
}

/*
 * There is no SIGTERM here. A Windows process is asked to stop through its own
 * window, and neither of the two this launcher starts has one it would answer
 * on — the game presents through a page and the window is SDL. TerminateProcess
 * is what is left, and it is what the session's own teardown already tolerates:
 * the page is the launcher's to remove, and the save was written at the last
 * save point either way.
 */
void mmo_proc_stop(mmo_proc *p)
{
    if (p == NULL || p->done)
        return;
    TerminateProcess(p->h, 1);
}

void mmo_proc_wait(mmo_proc *p, int *code)
{
    DWORD st = 0;

    if (p == NULL)
        return;
    if (!p->done) {
        WaitForSingleObject(p->h, INFINITE);
        p->done = 1;
        p->code = GetExitCodeProcess(p->h, &st) ? (int)st : -1;
    }
    if (code != NULL)
        *code = p->code;
}

void mmo_proc_free(mmo_proc *p)
{
    if (p == NULL)
        return;
    if (p->h != NULL)
        CloseHandle(p->h);
    free(p);
}

/* ------------------------------------------------------------------ */
/* Where things are                                                    */
/* ------------------------------------------------------------------ */

int mmo_plat_exe_path(char *out, size_t cap)
{
    DWORD n = GetModuleFileNameA(NULL, out, (DWORD)cap);

    if (n == 0 || n >= cap)
        return -1;
    return 0;
}

int mmo_plat_home(char *out, size_t cap)
{
    const char *up = getenv("USERPROFILE");
    const char *drive, *path;
    int n;

    if (up != NULL && up[0] != '\0')
        return put(out, cap, up);
    drive = getenv("HOMEDRIVE");
    path = getenv("HOMEPATH");
    if (drive == NULL || path == NULL)
        return -1;
    n = snprintf(out, cap, "%s%s", drive, path);
    return (n < 0 || (size_t)n >= cap) ? -1 : 0;
}

int mmo_plat_config_home(char *out, size_t cap)
{
    const char *appdata = getenv("APPDATA");

    if (appdata != NULL && appdata[0] != '\0')
        return put(out, cap, appdata);
    return mmo_plat_home(out, cap);
}

int mmo_plat_temp_dir(char *out, size_t cap)
{
    DWORD n = GetTempPathA((DWORD)cap, out);

    if (n == 0 || n >= cap)
        return -1;
    while (n > 1 && (out[n - 1] == '\\' || out[n - 1] == '/'))
        out[--n] = '\0';
    return 0;
}

const char *mmo_plat_sep(void)
{
    return "\\";
}

const char *mmo_plat_last_sep(const char *path)
{
    const char *slash = strrchr(path, '/');
    const char *back = strrchr(path, '\\');

    if (back != NULL && (slash == NULL || back > slash))
        return back;
    return slash;
}

const char *mmo_plat_exe_suffix(void)
{
    return ".exe";
}

int mmo_plat_is_executable(const char *path)
{
    DWORD a = GetFileAttributesA(path);

    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

int mmo_plat_mkdir(const char *path)
{
    if (CreateDirectoryA(path, NULL))
        return 0;
    return GetLastError() == ERROR_ALREADY_EXISTS ? 0 : -1;
}

const char *mmo_plat_os_name(void)
{
    return "windows";
}

/*
 * The MachineGuid the Windows installer wrote: one value, per installation,
 * stable across reboots and reinstalls of everything but Windows itself. That
 * is what /etc/machine-id is, so it is what this hashes.
 *
 * KEY_WOW64_64KEY because this is a 32-bit program on a 64-bit Windows, where
 * the Cryptography key is redirected -- without it a 32-bit and a 64-bit build
 * on ONE machine would hash two different ids and look like two machines.
 */
size_t mmo_plat_machine_id(char *out, size_t cap)
{
    /*
     * advapi32 is opened by hand, for the same reason sockets.c opens ws2_32
     * that way: a named import is loaded before main(), and this archive is
     * linked into a game whose first act is claiming the console's
     * identity-mapped addresses. Loading a DLL before that brings up loader
     * threads whose 8 MB stacks land in the middle of them, and the game dies
     * on "VirtualAlloc failed for ITCM". Nothing here needs the registry until
     * a login is being written, which is long after it is safe.
     */
    typedef LONG (WINAPI *open_fn)(HKEY, LPCSTR, DWORD, REGSAM, PHKEY);
    typedef LONG (WINAPI *query_fn)(HKEY, LPCSTR, LPDWORD, LPDWORD, LPBYTE,
                                    LPDWORD);
    typedef LONG (WINAPI *close_fn)(HKEY);
    open_fn reg_open;
    query_fn reg_query;
    close_fn reg_close;
    HMODULE lib;
    HKEY key;
    DWORD type = 0, len = (DWORD)cap;
    LONG rc;

    if (out == NULL || cap == 0)
        return 0;
    lib = LoadLibraryA("advapi32.dll");
    if (lib == NULL)
        return 0;
    *(FARPROC *)&reg_open = GetProcAddress(lib, "RegOpenKeyExA");
    *(FARPROC *)&reg_query = GetProcAddress(lib, "RegQueryValueExA");
    *(FARPROC *)&reg_close = GetProcAddress(lib, "RegCloseKey");
    if (reg_open == NULL || reg_query == NULL || reg_close == NULL)
        return 0;

    rc = reg_open(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Cryptography", 0,
                  KEY_QUERY_VALUE | KEY_WOW64_64KEY, &key);
    if (rc != ERROR_SUCCESS)
        return 0;
    rc = reg_query(key, "MachineGuid", NULL, &type, (LPBYTE)out, &len);
    reg_close(key);
    if (rc != ERROR_SUCCESS || type != REG_SZ || len == 0)
        return 0;
    out[len < cap ? len : cap - 1] = '\0';
    while (len > 0 && (unsigned char)out[len - 1] <= ' ')
        out[--len] = '\0';
    return (size_t)len;
}

int mmo_plat_setenv(const char *name, const char *value, int overwrite)
{
    char buf[1024];

    if (!overwrite) {
        const char *had = getenv(name);

        if (had != NULL && had[0] != '\0')
            return 0;
    }
    /* SetEnvironmentVariable moves the process block that CreateProcess reads;
     * _putenv_s moves the CRT's copy that getenv reads. This client does both,
     * so a setting made here is seen by our own getenv and by a child. */
    if (!SetEnvironmentVariableA(name, value))
        return -1;
    snprintf(buf, sizeof buf, "%s=%s", name, value);
    return _putenv(buf) == 0 ? 0 : -1;
}

/*
 * RtlGenRandom, which advapi32 exports under its ordinal name
 * SystemFunction036. Reached by hand for the reason the whole of this file
 * reaches Windows libraries by hand -- an import is loaded before main(), and
 * this archive is linked into a game that must claim the console's addresses
 * first. BCryptGenRandom would do as well; this one is a single call with no
 * algorithm handle to keep.
 */
int mmo_plat_random(void *buf, size_t n)
{
    typedef BOOLEAN (WINAPI *rand_fn)(PVOID, ULONG);
    static rand_fn gen;
    static int tried;

    if (!tried) {
        HMODULE lib = LoadLibraryA("advapi32.dll");

        tried = 1;
        if (lib != NULL)
            *(FARPROC *)&gen = GetProcAddress(lib, "SystemFunction036");
    }
    if (gen == NULL)
        return -1;
    return gen(buf, (ULONG)n) ? 0 : -1;
}

void mmo_plat_sleep_us(unsigned us)
{
    Sleep(us < 1000u ? 1u : us / 1000u);
}

unsigned mmo_plat_pid(void)
{
    return (unsigned)GetCurrentProcessId();
}

int mmo_plat_backtrace(void **frames, int max)
{
    return (int)RtlCaptureStackBackTrace(1, (ULONG)max, frames, NULL);
}

int mmo_plat_pid_alive(unsigned pid)
{
    HANDLE h;
    DWORD st = 0;
    int alive;

    if (pid == 0)
        return 0;
    h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)pid);
    if (h == NULL)
        return 0;
    alive = GetExitCodeProcess(h, &st) && st == STILL_ACTIVE;
    CloseHandle(h);
    return alive;
}

#else /* !_WIN32 */

/* ================================================================== */
/* POSIX                                                               */
/* ================================================================== */

#include <errno.h>
#include <execinfo.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

static void fail(const char *what)
{
    snprintf(plat_err, sizeof plat_err, "%s: %s", what, strerror(errno));
}

size_t mmo_shm_object_size(const mmo_shm *m)
{
    struct stat st;

    if (m == NULL || m->fd < 0 || fstat(m->fd, &st) != 0)
        return 0;
    return (size_t)st.st_size;
}

int mmo_shm_size_matches(const mmo_shm *m, size_t want)
{
    size_t have = mmo_shm_object_size(m);

    return have == 0 || have == want;
}

int mmo_shm_create(mmo_shm *m, const char *name, size_t size)
{
    void *p;
    int fd;

    memset(m, 0, sizeof *m);
    m->fd = -1;

    fd = shm_open(name, O_CREAT | O_RDWR, 0600);
    if (fd < 0) {
        fail("shm_open");
        return -1;
    }
    if (ftruncate(fd, (off_t)size) != 0) {
        fail("ftruncate");
        close(fd);
        return -1;
    }
    p = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (p == MAP_FAILED) {
        fail("mmap");
        close(fd);
        return -1;
    }
    m->addr = p;
    m->size = size;
    m->fd = fd;
    put(m->name, sizeof m->name, name);
    return 0;
}

int mmo_shm_attach(mmo_shm *m, const char *name, size_t size, int writable)
{
    int prot = writable ? (PROT_READ | PROT_WRITE) : PROT_READ;
    void *p;
    int fd;

    memset(m, 0, sizeof *m);
    m->fd = -1;

    fd = shm_open(name, writable ? O_RDWR : O_RDONLY, 0600);
    if (fd < 0) {
        fail("shm_open");
        return -1;
    }
    p = mmap(NULL, size, prot, MAP_SHARED, fd, 0);
    if (p == MAP_FAILED) {
        fail("mmap");
        close(fd);
        return -1;
    }
    m->addr = p;
    m->size = size;
    m->fd = fd;
    put(m->name, sizeof m->name, name);
    return 0;
}

int mmo_shm_exists(const char *name)
{
    int fd = shm_open(name, O_RDONLY, 0600);

    if (fd < 0)
        return 0;
    close(fd);
    return 1;
}

int mmo_shm_orphaned(const mmo_shm *m)
{
    struct stat st;

    if (m == NULL || m->fd < 0 || fstat(m->fd, &st) != 0)
        return 0;
    return st.st_nlink == 0;
}

void mmo_shm_close(mmo_shm *m)
{
    if (m == NULL)
        return;
    if (m->addr != NULL)
        munmap(m->addr, m->size);
    if (m->fd >= 0)
        close(m->fd);
    memset(m, 0, sizeof *m);
    m->fd = -1;
}

void mmo_shm_unlink(const char *name)
{
    if (name != NULL && name[0] != '\0')
        shm_unlink(name);
}

/* ------------------------------------------------------------------ */
/* Child processes                                                     */
/* ------------------------------------------------------------------ */

struct mmo_proc {
    pid_t pid;
    int   code;
    int   done;
};

mmo_proc *mmo_proc_spawn(char *const argv[], char *const env[],
                         const char *logpath)
{
    mmo_proc *p = calloc(1, sizeof *p);
    pid_t pid;

    if (p == NULL) {
        snprintf(plat_err, sizeof plat_err, "out of memory");
        return NULL;
    }
    p->code = -1;

    pid = fork();
    if (pid < 0) {
        fail("fork");
        free(p);
        return NULL;
    }
    if (pid == 0) {
        int i;

        if (logpath != NULL) {
            int fd = open(logpath, O_WRONLY | O_CREAT | O_APPEND, 0644);

            if (fd >= 0) {
                time_t now = time(NULL);
                char head[96];
                struct tm tm;

                localtime_r(&now, &tm);
                snprintf(head, sizeof head,
                         "\n==== session %04d-%02d-%02d %02d:%02d:%02d ====\n",
                         tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
                         tm.tm_hour, tm.tm_min, tm.tm_sec);
                (void)!write(fd, head, strlen(head));
                dup2(fd, STDOUT_FILENO);
                dup2(fd, STDERR_FILENO);
                if (fd > STDERR_FILENO)
                    close(fd);
            }
        }
        for (i = 0; env != NULL && env[i] != NULL; i++) {
            char *eq = strchr(env[i], '=');

            if (eq == NULL)
                continue;
            *eq = '\0';
            setenv(env[i], eq + 1, 1);
            *eq = '=';
        }
        execv(argv[0], argv);
        fprintf(stderr, "platrevamp-launch: cannot run %s: %s\n", argv[0],
                strerror(errno));
        _exit(127);
    }
    p->pid = pid;
    return p;
}

int mmo_proc_exited(mmo_proc *p, int *code)
{
    int status = 0;

    if (p == NULL)
        return 0;
    if (!p->done) {
        if (waitpid(p->pid, &status, WNOHANG) != p->pid)
            return 0;
        p->done = 1;
        p->code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    }
    if (code != NULL)
        *code = p->code;
    return 1;
}

void mmo_proc_stop(mmo_proc *p)
{
    if (p == NULL || p->done || p->pid <= 0)
        return;
    kill(p->pid, SIGTERM);
}

void mmo_proc_wait(mmo_proc *p, int *code)
{
    int status = 0;

    if (p == NULL)
        return;
    if (!p->done) {
        if (waitpid(p->pid, &status, 0) == p->pid) {
            p->done = 1;
            p->code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
        }
    }
    if (code != NULL)
        *code = p->code;
}

void mmo_proc_free(mmo_proc *p)
{
    free(p);
}

void mmo_proc_bind_children(void)
{
    /* Nothing holds a POSIX child but its parent's own hand; the launcher's
     * signal handler is that hand. */
}

/* ------------------------------------------------------------------ */
/* Where things are                                                    */
/* ------------------------------------------------------------------ */

int mmo_plat_exe_path(char *out, size_t cap)
{
    ssize_t n = readlink("/proc/self/exe", out, cap - 1);

    if (n <= 0)
        return -1;
    out[n] = '\0';
    return 0;
}

int mmo_plat_home(char *out, size_t cap)
{
    return put(out, cap, getenv("HOME"));
}

int mmo_plat_config_home(char *out, size_t cap)
{
    const char *xdg = getenv("XDG_CONFIG_HOME");
    char home[512];
    int n;

    if (xdg != NULL && xdg[0] != '\0')
        return put(out, cap, xdg);
    if (mmo_plat_home(home, sizeof home) != 0)
        return -1;
    n = snprintf(out, cap, "%s/.config", home);
    return (n < 0 || (size_t)n >= cap) ? -1 : 0;
}

int mmo_plat_temp_dir(char *out, size_t cap)
{
    const char *tmp = getenv("TMPDIR");

    return put(out, cap, (tmp != NULL && tmp[0] != '\0') ? tmp : "/tmp");
}

const char *mmo_plat_sep(void)
{
    return "/";
}

const char *mmo_plat_last_sep(const char *path)
{
    return strrchr(path, '/');
}

const char *mmo_plat_exe_suffix(void)
{
    return "";
}

int mmo_plat_is_executable(const char *path)
{
    return access(path, X_OK) == 0;
}

int mmo_plat_mkdir(const char *path)
{
    if (mkdir(path, 0755) == 0 || errno == EEXIST)
        return 0;
    return -1;
}

const char *mmo_plat_os_name(void)
{
#if defined(__APPLE__)
    return "macos";
#elif defined(__linux__)
    return "linux";
#else
    return "";
#endif
}

/* A file, its trailing whitespace cut. dbus's copy is where systemd's is
 * absent. */
static size_t read_id_file(const char *path, char *out, size_t cap)
{
    FILE *f = fopen(path, "rb");
    size_t n;

    if (f == NULL)
        return 0;
    n = fread(out, 1, cap - 1, f);
    fclose(f);
    while (n > 0 && (unsigned char)out[n - 1] <= ' ')
        n--;
    out[n] = '\0';
    return n;
}

size_t mmo_plat_machine_id(char *out, size_t cap)
{
    size_t n;

    if (out == NULL || cap < 2)
        return 0;
    n = read_id_file("/etc/machine-id", out, cap);
    if (n == 0)
        n = read_id_file("/var/lib/dbus/machine-id", out, cap);
    return n;
}

int mmo_plat_setenv(const char *name, const char *value, int overwrite)
{
    return setenv(name, value, overwrite);
}

int mmo_plat_random(void *buf, size_t n)
{
    FILE *f = fopen("/dev/urandom", "rb");
    size_t got;

    if (f == NULL)
        return -1;
    got = fread(buf, 1, n, f);
    fclose(f);
    return got == n ? 0 : -1;
}

void mmo_plat_sleep_us(unsigned us)
{
    usleep(us);
}

unsigned mmo_plat_pid(void)
{
    return (unsigned)getpid();
}

/* One frame deeper than glibc reports, so both hosts agree that frame 0 is
 * whoever called this and not this function itself: RtlCaptureStackBackTrace
 * is asked to skip its own caller, and here the same frame is dropped. */
int mmo_plat_backtrace(void **frames, int max)
{
    void *raw[64];
    int n, i;

    if (max <= 0)
        return 0;
    if (max > (int)(sizeof raw / sizeof raw[0]) - 1)
        max = (int)(sizeof raw / sizeof raw[0]) - 1;
    n = backtrace(raw, max + 1);
    if (n <= 1)
        return 0;
    for (i = 1; i < n; i++)
        frames[i - 1] = raw[i];
    return n - 1;
}

int mmo_plat_pid_alive(unsigned pid)
{
    if (pid == 0)
        return 0;
    return kill((pid_t)pid, 0) == 0 || errno == EPERM;
}

#endif /* _WIN32 */

/* ------------------------------------------------------------------ */
/* The UI face, which is a list on both hosts                          */
/* ------------------------------------------------------------------ */

/*
 * Both windows draw their own text — the launcher through raylib, the game
 * window through freetype — and both used to name one Debian path. A player on
 * any other machine got the built-in fallback glyphs and no explanation.
 *
 * The list is tried in order, and the first that exists wins: beside the
 * program (so an install can carry a face without anything being configured),
 * then the distribution's DejaVu, then what Windows always has.
 */
int mmo_plat_ui_font(int bold, char *out, size_t cap)
{
    static const char *const posix_face[2] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
    };
    static const char *const win_face[2] = { "segoeui.ttf", "seguisb.ttf" };
    static const char *const win_alt[2] = { "arial.ttf", "arialbd.ttf" };
    const char *beside[2] = { "DejaVuSans.ttf", "DejaVuSans-Bold.ttf" };
    char path[1024];
    char exe[512];
    FILE *f;
    int i = bold ? 1 : 0;

    /* Beside the program. */
    if (mmo_plat_exe_path(exe, sizeof exe) == 0) {
        char *slash = (char *)mmo_plat_last_sep(exe);

        if (slash != NULL) {
            *slash = '\0';
            snprintf(path, sizeof path, "%s%s%s", exe, mmo_plat_sep(),
                     beside[i]);
            f = fopen(path, "rb");
            if (f != NULL) {
                fclose(f);
                return put(out, cap, path);
            }
        }
    }

    f = fopen(posix_face[i], "rb");
    if (f != NULL) {
        fclose(f);
        return put(out, cap, posix_face[i]);
    }

#if defined(_WIN32)
    {
        const char *root = getenv("SystemRoot");
        int k;

        if (root == NULL || root[0] == '\0')
            root = "C:\\Windows";
        for (k = 0; k < 2; k++) {
            snprintf(path, sizeof path, "%s\\Fonts\\%s", root,
                     k == 0 ? win_face[i] : win_alt[i]);
            f = fopen(path, "rb");
            if (f != NULL) {
                fclose(f);
                return put(out, cap, path);
            }
        }
    }
#else
    (void)win_face;
    (void)win_alt;
#endif
    return -1;
}
