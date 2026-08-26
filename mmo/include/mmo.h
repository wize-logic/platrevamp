/* mmo.h — shared types and constants for the native client.
 *
 * The client is built 32-bit so its struct layouts match the base engine it
 * links with; the fixed-width types here are chosen to stay stable under -m32. */
#ifndef MMO_H
#define MMO_H

#include <stddef.h>
#include <stdint.h>

/*
 * A 64-BIT INTEGER IS FOUR-ALIGNED HERE, AND ON ARM THAT HAS TO BE SAID.
 *
 * i386 aligns `long long` to 4 and AAPCS aligns it to 8, so on ARM the two
 * halves of one binary stop agreeing about every struct that holds one. The
 * engine already answers this on its own typedefs (pc/include/nitro/types.h,
 * PC_ALIGN64) because the cartridge's structs are 4-aligned; these are the
 * SAME typedefs seen from our side, and a mod translation unit -- compiled by
 * the engine's build, with the engine's prelude force-included -- sees both
 * declarations. Whichever it keeps, the layout has to come out the same.
 *
 * Measured on armhf before this was here: mmo_screen was 3708 bytes as the
 * mod saw it and 3968 as the library saw it, so the mod put one on the stack
 * and the library's own mmo_screen_clear() memset 260 bytes past the end of
 * it. The stack protector caught that as `*** stack smashing detected ***`
 * in the widget kit; nothing caught the rest, because every other shared
 * struct holding an s64 was simply being read at the wrong offsets. x86-32
 * cannot show any of it -- both sides 4-align there whatever anyone writes.
 *
 * NOT -fpack-struct=4, which would also repack bitfields, and not a flag at
 * all: a flag has to be remembered by every future toolchain, and this is a
 * property of the type. Every 64-bit member in these headers goes through
 * these two names -- there is no raw long long, int64_t or double in any of
 * them -- so aligning the typedefs is the whole of it.
 */
#if defined(__arm__)
#define MMO_ALIGN64 __attribute__((aligned(4)))
#else
#define MMO_ALIGN64
#endif

typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t MMO_ALIGN64 u64;
typedef int8_t   s8;
typedef int16_t  s16;
typedef int32_t  s32;
typedef int64_t  MMO_ALIGN64 s64;

#define MMO_CLIENT_NAME    "platrevamp-client"
#define MMO_CLIENT_VERSION "0.1.0"

#endif /* MMO_H */
