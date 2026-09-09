/*
 * nitrorom.h -- reading a Nintendo DS cartridge image, once.
 *
 * Three composers now fill a package from an image the player already owns:
 * soundcompose.c (the sound tools), followcompose.c (portfollow.py) and the
 * species fill. Each began by carrying its own copy of the porter's
 * NitroRom -- the FNT/FAT walk that turns a NitroFS path into bytes, the
 * BTAF/GMIF split that turns an archive into members, and the little-endian
 * readers under both -- and a third copy is where the three start to
 * disagree about what a broken image is. This is that reader, kept in one
 * place.
 *
 * IT REFUSES BY LONGJMP, because the callers do. A composer reads a hundred
 * fields off an image and every one of them can be wrong on a bad dump; a
 * return code per read would bury the port's own logic in error handling. So
 * a caller arms mmo_nitro_catch() with its own jmp_buf and error buffer, and
 * any refusal below lands there with the sentence already written. One
 * composer runs at a time (the launcher calls them in order at Play), so the
 * armed buffer is a single global rather than a handle passed down.
 *
 * The names are short inside a composer: each of them defines `blob`, `die`,
 * `nds_file` and the rest onto these, so the ported bodies still read like
 * the Python they mirror.
 */
#ifndef MMO_NITROROM_H
#define MMO_NITROROM_H

#include <setjmp.h>
#include <stddef.h>
#include <stdint.h>

/* A run of bytes and its length. Owned by whoever allocated it; the members
 * of an archive point INTO the archive's own blob and are not freed. */
typedef struct {
    uint8_t *p;
    uint32_t len;
} MmoBlob;

typedef struct {
    MmoBlob *m;
    uint32_t n;
} MmoMembers;

/* Arm the failure path: where a refusal jumps and where its sentence is
 * written. Call it after setjmp(jb) and before the first read. `err` may be
 * NULL, in which case a refusal still jumps and says nothing. */
void mmo_nitro_catch(jmp_buf *jb, char *err, size_t cap);

/* Refuse, with the sentence a player reads. Never returns. */
void mmo_nitro_die(const char *fmt, ...);

/* malloc and realloc that refuse rather than return NULL. */
void *mmo_nitro_alloc(size_t n);
void *mmo_nitro_grow(void *p, size_t n);

/* Little-endian, the only order a DS image is written in. */
uint16_t mmo_nitro_rd16(const uint8_t *p);
uint32_t mmo_nitro_rd32(const uint8_t *p);
void mmo_nitro_wr16(uint8_t *p, uint16_t v);
void mmo_nitro_wr32(uint8_t *p, uint32_t v);

/* A copy of `len` bytes, owned by the caller. */
MmoBlob mmo_nitro_dup(const uint8_t *p, uint32_t len);

/* A whole file, owned by the caller. */
MmoBlob mmo_nitro_read_file(const char *path);

/*
 * The bytes of one file inside an image, by its NitroFS path -- the porter's
 * NitroRom.file_bytes. A retail image has its archive names stripped, so a
 * path is usually an id like "a/0/8/1" and the walk builds exactly that.
 *
 * `label` names the image in every refusal ("that file", "the Black
 * cartridge"), and `hint` is appended to the not-found one when the caller
 * knows what a miss means ("it is not a Heart Gold or Soul Silver
 * cartridge"); pass NULL for none.
 */
MmoBlob mmo_nitro_file(MmoBlob rom, const char *want, const char *label,
                       const char *hint);

/*
 * An archive's members -- NitroRom.narc_members. The members point INTO
 * `arc`, so the caller keeps it alive for as long as it reads them. `what`
 * names the archive in a refusal.
 */
MmoMembers mmo_nitro_narc(MmoBlob arc, const char *what);

#endif
