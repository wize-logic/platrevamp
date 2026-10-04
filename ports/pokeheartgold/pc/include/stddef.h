/*
 * PC port override for lib/include/stddef.h, for the reason pc/include's
 * stdarg.h exists: MSL's copy shadows the host compiler's, and glibc's own
 * headers ask this file for individual types through the __need_* protocol
 * (stdlib.h wants __need_size_t and __need_NULL, wchar.h __need_wchar_t),
 * which MSL never heard of. Everything here is the host compiler's builtin
 * answer, which is what both halves of the build must agree on anyway.
 */

#if defined(__need_ptrdiff_t) || defined(__need_size_t) \
    || defined(__need_wchar_t) || defined(__need_NULL)

#ifdef __need_ptrdiff_t
#ifndef PC_STDDEF_PTRDIFF_T
#define PC_STDDEF_PTRDIFF_T
typedef __PTRDIFF_TYPE__ ptrdiff_t;
#endif
#undef __need_ptrdiff_t
#endif

#ifdef __need_size_t
#ifndef PC_STDDEF_SIZE_T
#define PC_STDDEF_SIZE_T
typedef __SIZE_TYPE__ size_t;
#endif
#undef __need_size_t
#endif

#ifdef __need_wchar_t
#ifndef PC_STDDEF_WCHAR_T
#define PC_STDDEF_WCHAR_T
#ifndef __cplusplus
typedef __WCHAR_TYPE__ wchar_t;
#endif
#endif
#undef __need_wchar_t
#endif

#ifdef __need_NULL
#ifndef NULL
#ifdef __cplusplus
#define NULL 0
#else
#define NULL ((void *)0)
#endif
#endif
#undef __need_NULL
#endif

#else /* the whole header */

#ifndef PC_STDDEF_H
#define PC_STDDEF_H

#ifndef PC_STDDEF_PTRDIFF_T
#define PC_STDDEF_PTRDIFF_T
typedef __PTRDIFF_TYPE__ ptrdiff_t;
#endif
#ifndef PC_STDDEF_SIZE_T
#define PC_STDDEF_SIZE_T
typedef __SIZE_TYPE__ size_t;
#endif
#ifndef PC_STDDEF_WCHAR_T
#define PC_STDDEF_WCHAR_T
#ifndef __cplusplus
typedef __WCHAR_TYPE__ wchar_t;
#endif
#endif

#ifndef NULL
#ifdef __cplusplus
#define NULL 0
#else
#define NULL ((void *)0)
#endif
#endif

#define offsetof(type, member) __builtin_offsetof(type, member)

#endif /* PC_STDDEF_H */
#endif /* __need_* */
