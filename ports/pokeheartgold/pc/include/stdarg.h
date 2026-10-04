/*
 * PC port override for lib/include/stdarg.h.
 *
 * This tree vendors MSL's libc headers at the top of lib/include, and that
 * directory is on the include path for everything -- so without this shadow,
 * the *host's* stdio.h reaches MSL's stdarg.h and finds va_list spelled as
 * whatever _MSL_VA_LIST_TYPE fell back to under a compiler mwcc never met.
 * Variadic arguments have to be the host compiler's own on both sides of
 * every call anyway (the build is i386 cdecl throughout), so route the whole
 * header to the builtins.
 *
 * The __need___va_list half is not decoration: glibc's stdio.h asks for
 * *only* __gnuc_va_list by defining that macro first, exactly as it would of
 * GCC's own stdarg.h, and a shadow that ignores the protocol leaves stdio.h
 * typedef'ing va_list from a name nothing defined.
 */

#ifndef PC_STDARG_GNUC_DEFINED
#define PC_STDARG_GNUC_DEFINED
typedef __builtin_va_list __gnuc_va_list;
#define __GNUC_VA_LIST 1
#endif

#ifdef __need___va_list
#undef __need___va_list
#else

#ifndef PC_STDARG_H
#define PC_STDARG_H

typedef __gnuc_va_list va_list;

#define va_start(ap, last) __builtin_va_start(ap, last)
#define va_arg(ap, type)   __builtin_va_arg(ap, type)
#define va_end(ap)         __builtin_va_end(ap)
#define va_copy(dst, src)  __builtin_va_copy(dst, src)
#define __va_copy(dst, src) __builtin_va_copy(dst, src)

#endif /* PC_STDARG_H */
#endif /* __need___va_list */
