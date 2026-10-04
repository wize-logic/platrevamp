/* Force-included ahead of every translation unit in the PC build.
 * Maps the CodeWarrior extensions the decompiled sources use onto GCC/Clang. */
#ifndef PC_PRELUDE_H
#define PC_PRELUDE_H

/* mwcc spells attributes __declspec(x); only "noreturn" is load-bearing here. */
#define __declspec(x) PC_DECLSPEC_##x
#define PC_DECLSPEC_noreturn __attribute__((noreturn))
#define PC_DECLSPEC_noinline __attribute__((noinline))
#define PC_DECLSPEC_force_export
#define PC_DECLSPEC_weak __attribute__((weak))
#define PC_DECLSPEC_thread __thread

/* The Windows cross build reads mingw's own headers through this macro too,
 * and they spell real declspecs; route the ones they use back to the
 * attributes GCC accepts on PE, so shadowing the keyword costs them nothing. */
#if defined(_WIN32)
#define PC_DECLSPEC_dllimport __attribute__((dllimport))
#define PC_DECLSPEC_dllexport __attribute__((dllexport))
#define PC_DECLSPEC_deprecated __attribute__((deprecated))
#endif

#endif /* PC_PRELUDE_H */
