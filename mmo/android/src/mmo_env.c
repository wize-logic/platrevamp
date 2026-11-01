/*
 * mmo_env.c -- the environment, safe to write while another thread reads it.
 *
 * The desktop's one program learned this first (launcher/onebin.c, "THE
 * ENVIRONMENT, SAFE TO WRITE WHILE ANOTHER THREAD READS IT"), and this
 * library is the same shape: the engine, the client, the window and the
 * front door are threads of one process. The engine's thread writes the
 * environment as it runs -- the crowd, the save and the boot all set and
 * clear variables (platrevamp_crowd.c, platrevamp_save.c, platrevamp_boot.c) -- while
 * the window's thread, the log pump, the GL driver and the activity's own
 * thread read it with getenv. bionic's setenv (OpenBSD's) grows the array
 * with reallocarray, which frees the old one whenever it moves, and its
 * getenv walks whatever array it found, with no lock. A reader one entry
 * into an array that was just freed is a crash, or a wrong answer, that
 * never reproduces.
 *
 * So this library supplies the three writers itself, with the desktop's
 * rules exactly: writers take one lock; an array is never changed in place
 * except to swap one entry's pointer, which a reader sees whole either way;
 * a grown or shrunk environment is a NEW array published with one store;
 * and nothing is ever freed -- an old array or an old string may still be
 * under a reader. The cost is what a long session's handful of variables
 * leaks, which is nothing.
 *
 * HOW THEY ARE REACHED IS THE ONE DIFFERENCE. The desktop's executable
 * defines setenv itself and every library binds to it. This is a shared
 * library dlopen()ed into a process whose C library is already loaded, so a
 * definition here would lose the lookup to bionic's; and the link exports
 * only ANativeActivity_onCreate besides (Makefile.android, EXPORTS). So the
 * link redirects instead: -Wl,--wrap=setenv,--wrap=unsetenv,--wrap=putenv
 * sends every call to them from an object in this library -- engine, mod,
 * client, window, shim -- to the definitions below, the way --wrap=exit
 * already sends exit to __wrap_exit (mmo_android_main.c). A system library
 * that calls bionic's setenv for itself is not covered; bionic, finding an
 * environ it did not allocate, copies it into an array of its own rather
 * than reallocating this one, so even that cannot free what a reader holds.
 * Readers need nothing: bionic's getenv reads `environ` once and walks it,
 * and every array it can find here stays whole for the life of the process.
 */
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

int __wrap_setenv(const char *name, const char *value, int overwrite);
int __wrap_putenv(char *string);
int __wrap_unsetenv(const char *name);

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

int __wrap_setenv(const char *name, const char *value, int overwrite)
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

int __wrap_putenv(char *string)
{
    const char *eq = string != NULL ? strchr(string, '=') : NULL;
    int rc;

    if (eq == NULL)
        return __wrap_unsetenv(string);
    pthread_mutex_lock(&env_lock);
    rc = env_put(string, (size_t)(eq - string));
    pthread_mutex_unlock(&env_lock);
    return rc;
}

int __wrap_unsetenv(const char *name)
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
