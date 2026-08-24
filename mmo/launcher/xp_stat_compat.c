/*
 * _stat64i32 for the prebuilt raylib, on the C library Windows XP ships.
 *
 * raylib's release archive is compiled against the UCRT's headers, where
 * stat() expands to _stat64i32 -- a name the UCRT exports and msvcrt.dll
 * never has. This build links msvcrt.dll on purpose (Makefile.win says
 * why: the UCRT does not exist on XP), so the one UCRT name raylib baked
 * in is supplied here instead of rebuilding raylib: _stat64 has been in
 * msvcrt.dll since the VC7 functions were folded into it, and the struct
 * both sides use is the same 64-bit-time, 32-bit-size layout mingw's
 * headers declare.
 *
 * Empty on every other platform, where raylib and the C library agree.
 */

#if defined(_WIN32)

#include <sys/stat.h>

int stat64i32(const char *path, struct _stat64i32 *out)
{
    struct _stat64 s;

    if (_stat64(path, &s) != 0) {
        return -1;
    }
    out->st_dev   = s.st_dev;
    out->st_ino   = s.st_ino;
    out->st_mode  = s.st_mode;
    out->st_nlink = s.st_nlink;
    out->st_uid   = s.st_uid;
    out->st_gid   = s.st_gid;
    out->st_rdev  = s.st_rdev;
    out->st_size  = (_off_t)s.st_size;
    out->st_atime = s.st_atime;
    out->st_mtime = s.st_mtime;
    out->st_ctime = s.st_ctime;
    return 0;
}

#else

typedef int platrevamp_xp_stat_compat_is_windows_only;

#endif
