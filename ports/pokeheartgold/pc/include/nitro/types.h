/*
 * PC port override for lib/include/nitro/types.h.
 *
 * pc/include sits ahead of lib/include on the search path, so this file
 * shadows the SDK one. The only real change is the width of the 32-bit
 * types.
 *
 * The DS build targets ARM32, where long is 32 bits, so the original header
 * writes u32 as "unsigned long". On an LP64 host that silently becomes 64
 * bits, and everything that relies on 32-bit wraparound quietly changes
 * behaviour. Spelling these through stdint keeps them 32 bits whatever the
 * host ABI -- and the build is -m32 besides, because the tree's struct
 * layouts describe guest memory (see the ABI comment in pc/Makefile).
 */

#ifndef NITRO_TYPES_H_
#define NITRO_TYPES_H_

#ifndef SDK_ASM
#include <stdint.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;

typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;

typedef uint64_t u64;
typedef int64_t s64;

typedef volatile u8 vu8;
typedef volatile u16 vu16;
typedef volatile u32 vu32;
typedef volatile u64 vu64;

typedef volatile s8 vs8;
typedef volatile s16 vs16;
typedef volatile s32 vs32;
typedef volatile s64 vs64;

typedef float f32;
typedef volatile f32 vf32;

typedef u8 REGType8;
typedef u16 REGType16;
typedef u32 REGType32;
typedef u64 REGType64;

typedef vu8 REGType8v;
typedef vu16 REGType16v;
typedef vu32 REGType32v;
typedef vu64 REGType64v;

typedef int BOOL;
#endif

#define TRUE 1
#define FALSE 0

#ifndef SDK_ASM
#ifndef NULL
#ifdef  __cplusplus
#define NULL 0
#else  // __cplusplus
#define NULL ((void *)0)
#endif // __cplusplus
#endif

#define SDK_FORCE_EXPORT __declspec(force_export)
#endif //SDK_ASM
#endif //NITRO_TYPES_H_
