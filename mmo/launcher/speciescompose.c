/* speciescompose.c -- see the header.
 *
 * Mirrors, function by function:
 *   entry       portspecies.synthesise
 *   machines    portspecies.machine_mask
 *   evolution   portspecies.evolution_member
 *   engine_id   portspecies.engine_species
 *   tables      the personal/learnset/evolution third of portspecies.fill
 */
#include <errno.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "speciescompose.h"

#include "../src/dexfont.gen.h"

#include "launch_plan.h"
#include "soundcompose.h"   /* the cartridge slots, asked the same way */

#include "charcode.h"
#include "nitrorom.h"
#include "platform.h"
/* species_port.h BEFORE blackcompose.h: it pulls in mmo/include/mmo.h, which
 * spells u8..s32 off <stdint.h>, and blackcompose.h stands down when it has.
 * The other way round the app build warns five times over a typedef that says
 * the same thing twice. */
#include "species_port.h"       /* mmo/include: the four ids the engine spends */
#include "blackcompose.h"
#include "move_port.gen.h"      /* the frozen donor table, same */
#include "species_port.gen.h"   /* mmo/src, on the launcher include path */

/* u8, u16 and u32 come from blackcompose.h above (or from mmo.h where the app
 * build has already declared them); this file used to spell its own. */

/* THE SHARED READER, UNDER THIS FILE'S OWN NAMES -- see nitrorom.h. */
typedef MmoBlob blob;
typedef MmoMembers members;
#define die         mmo_nitro_die
#define xmalloc     mmo_nitro_alloc
#define rd16        mmo_nitro_rd16
#define wr16        mmo_nitro_wr16
#define read_file   mmo_nitro_read_file
#define narc_members mmo_nitro_narc

/* ------------------------------------------------------------------ source */
/* The archives a Gen 5 image keeps these in. Names are stripped in a retail
 * image, so each is an id; gen5_tables.py proved every one of them. */
#define SRC_PERSONAL   "a/0/1/6"
#define SRC_EVOLUTION  "a/0/1/9"
#define SRC_ICON       "a/0/0/7"
#define SRC_TEXT       "a/0/0/2"
#define SRC_TEXT_NAMES 70      /* the member holding species names */

/* Where they land, by this game's own paths. */
#define DST_PERSONAL   "poketool/personal/pl_personal.narc"
#define DST_LEARNSET   "poketool/personal/wotbl.narc"
#define DST_EVOLUTION  "poketool/personal/evo.narc"
#define DST_ICON       "poketool/icongra/pl_poke_icon.narc"
#define DST_MESSAGE    "msgdata/pl_msg.narc"
/* TEXT_BANK_SPECIES_NAME in the engine's generated/text_banks.h, and the
 * bank beside it: the same names with an article and a formatting tag. */
#define BANK_NAMES     412
#define BANK_ARTICLES  413

/*
 * THE ICONS ARE COPIED, one header byte aside.
 *
 * Where a species' icon sits is arithmetic in both images and not a table:
 * Black leaves an empty member between icons and this game does not, so
 * species N is at 7 + 2N there and 7 + N here. The byte that changes is the
 * RLCN header's flag, 0x20 on a Gen 5 image and 0x00 on this one; everything
 * under it is the same picture in the same format, which is why 493 of the 494
 * shared icons come back byte-identical through the same rewrite.
 *
 * The PALETTE each is drawn with is not arithmetic and never will be, so it
 * rides the frozen header a byte per species (MMO_PORTED_ICON_PALETTE).
 */
#define ICON_FIRST         7
#define ICON_BLACK_STRIDE  2
#define ICON_BYTES         1072
#define ICON_FLAG_OFFSET   34
#define ICON_FLAG_PLATINUM 0x00

/* ------------------------------------------------------------------ shapes */
/* Gen 5's personal entry, by the offsets gen5_tables.py proved. */
#define G5_TYPE1   6
#define G5_TYPE2   7
#define G5_CATCH   8
#define G5_EV      10
#define G5_ITEM1   12
#define G5_ITEM2   14
#define G5_ITEM3   16
#define G5_GENDER  18
#define G5_HATCH   19
#define G5_FRIEND  20
#define G5_RATE    21
#define G5_EGG1    22
#define G5_EGG2    23
#define G5_ABILITY1 24
#define G5_ABILITY2 25
#define G5_COLOR   33
#define G5_BASE_EXP 34
#define G5_MACHINES 0x28
#define G5_SIZE    60

/* Gen 4's SpeciesData, from the engine's include/struct_defs/species.h. The
 * colour byte carries the flip in bit 7 where Gen 5 carries it in bit 6. */
#define G4_SIZE     44
#define G4_MACHINES 0x1C
#define G4_MARSH    0x18   /* the Great Marsh flee rate, not carried */
#define G4_FLIP_BIT 0x80
#define G5_FLIP_BIT 0x40
#define G5_COLOR_MASK 0x3F

/* The EV yield word is six two-bit fields and nothing else. Gen 5 sets a bit
 * above them on two species (Diglett and Dugtrio); it is not an EV yield and
 * is masked off rather than carried into a field Gen 4 does not have. */
#define EV_MASK 0x0FFF
#define MAX_G4_BASE_EXP 255

/* Gen 5 deleted Gen 4's ??? type at 9, so everything from there moved down. */
#define GEN4_MYSTERY_TYPE 9
/* And inserted trade-for-a-species at 7, which this game has no number for. */
#define GEN5_TRADE_WITH_SPECIES 7

/* Seven rows of u16 method, u16 parameter, u16 target. Gen 5 stores the same
 * seven in 42 bytes and this game pads the member to 44; the two spare bytes
 * are zero in every one of this game's 508, which the Python's rebuild proves
 * rather than assumes. */
#define EVOLUTION_ROWS     7
#define EVOLUTION_ROW_SIZE 6
#define G4_EVO_SIZE        44
#define G5_EVO_SIZE        42

/* The learnset archive pokemon.c indexes by species is written empty, and it is
 * the only member here that is. A Gen 5 learnset cannot be spelled in it at any
 * index: this game packs an entry as `u16 move : 9; u16 level : 7`, and nine
 * bits stop at move 511 where Black's table reaches 559. The member is still
 * written, because pokemon.c reads it on every seat and an id past its end is a
 * read off the end rather than a missing feature. The real pairs are compiled
 * into the client, unpacked (mmo/include/learnset_port.h), and the three engine
 * walks that read a learnset ask that table first. */
static const u8 EMPTY_LEARNSET[4] = { 0xFF, 0xFF, 0xFF, 0xFF };

/* ------------------------------------------------------------------ fields */
static int server_type(int gen5_type)
{
    return gen5_type < GEN4_MYSTERY_TYPE ? gen5_type : gen5_type + 1;
}

/* -1 for the one Gen 5 inserted: the server has no such method, and inventing
 * an id for it would be inventing the mechanic behind it too. */
static int server_method(int gen5_method)
{
    if (gen5_method < GEN5_TRADE_WITH_SPECIES)
        return gen5_method;
    if (gen5_method == GEN5_TRADE_WITH_SPECIES)
        return -1;
    return gen5_method - 1;
}

/*
 * A wire species as the ENGINE numbers it. Two of the ids a fill appends are
 * spent already -- SPECIES_EGG is 494 and SPECIES_BAD_EGG is 495, where Black
 * puts Victini and Snivy -- so inside the engine those two live past Genesect.
 * An evolution TARGET is written straight into MON_DATA_SPECIES, so it has to
 * be the engine's number and not the wire's.
 */
static int engine_species(int species)
{
    if (species == MMO_PORTED_EGG_ID)
        return MMO_PORTED_VICTINI_ENGINE_ID;
    if (species == MMO_PORTED_BAD_EGG_ID)
        return MMO_PORTED_SNIVY_ENGINE_ID;
    return species;
}

static int bit_of(const u8 *entry, int base, int index)
{
    return (entry[base + index / 8] >> (index % 8)) & 1;
}

/*
 * This game's 16 machine bytes for one Gen 5 entry.
 *
 * The pairing is the frozen one and not arithmetic: which machine is which bit
 * is a question about both games, matched by the move each teaches because the
 * numbers moved. A -1 is one of ours the cartridge has no machine for at all,
 * and its bit stays zero -- there is nothing on the image to read it from, and
 * guessing would be a Pokemon that learns a move it cannot.
 */
static void machine_mask(const u8 *gen5, u8 *out)
{
    int mine;

    memset(out, 0, G4_SIZE - G4_MACHINES);
    for (mine = 0; mine < MMO_PORTED_MACHINES; mine++) {
        int theirs = MMO_PORTED_MACHINE_BIT[mine];

        if (theirs >= 0 && bit_of(gen5, G5_MACHINES, theirs))
            out[mine / 8] |= (u8)(1 << (mine % 8));
    }
}

void mmo_speciescompose_entry(const u8 *gen5, u8 *out, int machines)
{
    u16 rare;

    memset(out, 0, G4_SIZE);
    memcpy(out, gen5, 6);                       /* the six base stats */
    out[6] = (u8)server_type(gen5[G5_TYPE1]);
    out[7] = (u8)server_type(gen5[G5_TYPE2]);
    out[8] = gen5[G5_CATCH];
    {
        u16 exp = rd16(gen5 + G5_BASE_EXP);

        out[9] = (u8)(exp > MAX_G4_BASE_EXP ? MAX_G4_BASE_EXP : exp);
    }
    wr16(out + 10, (u16)(rd16(gen5 + G5_EV) & EV_MASK));
    wr16(out + 12, rd16(gen5 + G5_ITEM1));
    rare = rd16(gen5 + G5_ITEM2);
    if (rare == 0)
        rare = rd16(gen5 + G5_ITEM3);
    wr16(out + 14, rare);
    out[16] = gen5[G5_GENDER];
    out[17] = gen5[G5_HATCH];
    out[18] = gen5[G5_FRIEND];
    out[19] = gen5[G5_RATE];
    out[20] = gen5[G5_EGG1];
    out[21] = gen5[G5_EGG2];
    out[22] = gen5[G5_ABILITY1];
    out[23] = gen5[G5_ABILITY2];
    /* 0x18, the Great Marsh flee rate, stays zero: a ported species is not in
     * the Great Marsh and a rate there would be a claim about where it lives. */
    out[25] = (u8)((gen5[G5_COLOR] & G5_COLOR_MASK)
                   | ((gen5[G5_COLOR] & G5_FLIP_BIT) ? G4_FLIP_BIT : 0));
    if (machines)
        machine_mask(gen5, out + G4_MACHINES);
}

/*
 * Rows keep their order and their parameter. The method is Gen 5's mapped back
 * through the trade-for-a-species it inserted at 7; a row whose method has no
 * Gen 4 number is DROPPED rather than bent onto one that would fire on the
 * wrong thing, which is Karrablast and Shelmet and nothing else. The parameter
 * needs no translation: it is a level or an item id, and the shared range
 * witnesses that Gen 5 numbers both the way this game does.
 */
void mmo_speciescompose_evolution(const u8 *gen5, u8 *out)
{
    int i, written = 0;

    memset(out, 0, G4_EVO_SIZE);
    for (i = 0; i < EVOLUTION_ROWS; i++) {
        const u8 *row = gen5 + i * EVOLUTION_ROW_SIZE;
        int method = rd16(row);
        int mapped;

        if (method == 0)
            continue;
        mapped = server_method(method);
        if (mapped < 0)
            continue;
        wr16(out + written * EVOLUTION_ROW_SIZE, (u16)mapped);
        wr16(out + written * EVOLUTION_ROW_SIZE + 2, rd16(row + 2));
        wr16(out + written * EVOLUTION_ROW_SIZE + 4,
             (u16)engine_species(rd16(row + 4)));
        written++;
    }
}

/* -------------------------------------------------------------- name bank */
/*
 * TWO MESSAGE FORMATS, one read and one written.
 *
 * This game's bank is an XORed entry table plus per-entry text under a key
 * that steps by a constant; the cartridge's is a block file whose every string
 * is XORed under a key that rotates one bit left per character. Neither needs
 * a seed to be known in advance: this game's is in its own header, and the
 * cartridge's is recovered from the terminator every string ends on, which is
 * also what makes reading one safe when its contents are not known -- a string
 * that does not end in the terminator after decryption was read wrong and says
 * so instead of yielding letters.
 */
#define MSG_TABLE_KEY   0x2FD
#define MSG_STRING_KEY  0x91BD3
#define MSG_STRING_STEP 0x493D
#define MSG_TERMINATOR  0xFFFF
#define MSG_TAG         0xFFFE   /* Gen 5's newline; this game's format tag */

typedef struct { u16 *c; u32 n; } msg;          /* one entry, terminator kept */
typedef struct { msg *e; u32 n; u16 seed; } bank;

/* THREE bits a character, not one. The key rotates left three per character
 * as a Gen 5 string is read, so recovering it from the terminator rotates
 * right three per character back to the first. */
static u16 ror16(u16 v) { return (u16)((v >> 3) | (v << 13)); }
static u16 rol16(u16 v) { return (u16)((v << 3) | (v >> 13)); }

/* This game's bank, decoded. */
static bank msg_read(blob b, const char *what)
{
    bank out;
    u32 i;

    if (b.len < 4)
        die("%s is too small to be a message file", what);
    out.n = rd16(b.p);
    out.seed = rd16(b.p + 2);
    if (out.n == 0 || (u64)4 + (u64)out.n * 8 > b.len)
        die("%s says it holds %u entries and is %u bytes", what, out.n, b.len);
    out.e = xmalloc((size_t)out.n * sizeof *out.e);
    for (i = 0; i < out.n; i++) {
        u16 key = (u16)(MSG_TABLE_KEY * out.seed);
        u16 pair = (u16)(key * (i + 1));
        u32 mask = (u32)pair | ((u32)pair << 16);
        u32 off = mmo_nitro_rd32(b.p + 4 + i * 8) ^ mask;
        u32 len = mmo_nitro_rd32(b.p + 4 + i * 8 + 4) ^ mask;
        u16 ck = (u16)(MSG_STRING_KEY * (i + 1));
        u32 j;

        if (len == 0 || (u64)off + (u64)len * 2 > b.len)
            die("message %u of %s runs past its end", i, what);
        out.e[i].n = len;
        out.e[i].c = xmalloc((size_t)len * sizeof *out.e[i].c);
        for (j = 0; j < len; j++) {
            out.e[i].c[j] = (u16)(rd16(b.p + off + j * 2) ^ ck);
            ck = (u16)(ck + MSG_STRING_STEP);
        }
    }
    return out;
}

/* And back. Held by rewriting one unchanged and requiring the same bytes,
 * which is the whole licence to write a longer one. */
static blob msg_write(const bank *bk)
{
    blob out;
    u32 total = 4 + bk->n * 8, i, at;

    for (i = 0; i < bk->n; i++)
        total += bk->e[i].n * 2;
    out.p = xmalloc(total);
    out.len = total;
    wr16(out.p, (u16)bk->n);
    wr16(out.p + 2, bk->seed);
    at = 4 + bk->n * 8;
    for (i = 0; i < bk->n; i++) {
        u16 key = (u16)(MSG_TABLE_KEY * bk->seed);
        u16 pair = (u16)(key * (i + 1));
        u32 mask = (u32)pair | ((u32)pair << 16);
        u16 ck = (u16)(MSG_STRING_KEY * (i + 1));
        u32 j;

        mmo_nitro_wr32(out.p + 4 + i * 8, at ^ mask);
        mmo_nitro_wr32(out.p + 4 + i * 8 + 4, bk->e[i].n ^ mask);
        for (j = 0; j < bk->e[i].n; j++) {
            wr16(out.p + at, (u16)(bk->e[i].c[j] ^ ck));
            ck = (u16)(ck + MSG_STRING_STEP);
            at += 2;
        }
    }
    return out;
}

/*
 * The cartridge's first text block, decrypted. Header is u16 blocks, u16
 * entries, u32 size, u32 spare, then a u32 offset per block; a block is a u32
 * size, an entry table of u32 offset, u16 length, u16 flags, then characters.
 */
static bank g5_text(blob m, const char *what)
{
    bank out;
    u32 base, size, i;
    u16 blocks;

    if (m.len < 16)
        die("%s is not a message file", what);
    blocks = rd16(m.p);
    out.n = rd16(m.p + 2);
    out.seed = 0;
    size = mmo_nitro_rd32(m.p + 4);
    if (blocks == 0 || blocks > 64 || out.n == 0 || out.n > 30000)
        die("%s is not a message file", what);
    if (size != m.len && size != m.len - 16)
        die("%s is not a message file", what);
    base = mmo_nitro_rd32(m.p + 12);
    out.e = xmalloc((size_t)out.n * sizeof *out.e);
    for (i = 0; i < out.n; i++) {
        u32 head = base + 4 + i * 8, off, start;
        u16 count, key;
        u32 j;

        if ((u64)head + 8 > m.len)
            die("%s: entry %u is past the end", what, i);
        off = mmo_nitro_rd32(m.p + head);
        count = rd16(m.p + head + 4);
        start = base + off;
        if (count == 0 || (u64)start + (u64)count * 2 > m.len)
            die("%s: entry %u is past the end", what, i);
        /* The key at the last character is the terminator XOR what is there,
         * rotated back once per character to reach the first. */
        key = (u16)(rd16(m.p + start + (count - 1) * 2) ^ MSG_TERMINATOR);
        for (j = 0; j + 1 < count; j++)
            key = ror16(key);
        out.e[i].n = count;
        out.e[i].c = xmalloc((size_t)count * sizeof *out.e[i].c);
        for (j = 0; j < count; j++) {
            out.e[i].c[j] = (u16)(rd16(m.p + start + j * 2) ^ key);
            key = rol16(key);
        }
        if (out.e[i].c[count - 1] != MSG_TERMINATOR)
            die("%s: entry %u does not end where a string ends, so it was read "
                "wrong", what, i);
    }
    return out;
}

static void bank_free(bank *bk)
{
    u32 i;

    for (i = 0; i < bk->n; i++)
        free(bk->e[i].c);
    free(bk->e);
    bk->e = NULL;
    bk->n = 0;
}

/* ------------------------------------------------------------------- write */
static void mkdir_p(const char *path)
{
    char tmp[1024];
    size_t i;

    snprintf(tmp, sizeof tmp, "%s", path);
    for (i = 1; tmp[i] != '\0'; i++) {
        if (tmp[i] == '/') {
            tmp[i] = '\0';
            mmo_plat_mkdir(tmp);
            tmp[i] = '/';
        }
    }
    mmo_plat_mkdir(tmp);
}

/* <pkg>/narc/<archive>/, made once and handed back, the way the porter lays a
 * package out (write_member in portspecies.py). */
static void narc_dir(char *out, size_t cap, const char *pkg,
                     const char *archive)
{
    snprintf(out, cap, "%s/narc/%s", pkg, archive);
    mkdir_p(out);
}

static void write_member(const char *dir, int index, const u8 *p, u32 n)
{
    char path[1088];
    FILE *f;

    snprintf(path, sizeof path, "%s/%d", dir, index);
    f = fopen(path, "wb");
    if (f == NULL)
        die("cannot write %s", path);
    if (n > 0 && fwrite(p, 1, n, f) != n) {
        fclose(f);
        die("cannot write %s", path);
    }
    fclose(f);
}

/* --------------------------------------------------------------- the loop */
/*
 * Black's sprite block: twenty members a species, the front half at +0 and the
 * back at +9, the two palettes last. Within a half, +2 is the character map,
 * +3 the female one, +4 the cells, +5 the cell animations, +6 the multi-cells
 * and +7 the multi-cell animations.
 */
#define SRC_SPRITE     "a/0/0/4"
#define BLK_SIZE       20
#define BLK_FRONT      0
#define BLK_BACK       9
#define BLK_CHARMAP    2
#define BLK_FEMALE_MAP 3
#define BLK_CELLS      4
#define BLK_CELL_ANIM  5
#define BLK_MULTI      6
#define BLK_MULTI_ANIM 7

#define DST_ANIM       "poketool/pokegra/mmo_anim.narc"
#define ANIM_STRIDE    12

/* The engine reads these species' sprites out of pl_otherpoke instead, and
 * paints Spinda's spots at Platinum's own coordinates, so they keep Platinum's
 * art and get an empty loop rather than one that would never be drawn. */
static const int KEEP_PLATINUM[] = {
    201, 327, 351, 386, 412, 413, 421, 422, 423, 479, 487, 492, 493
};

static int keeps_platinum(int species)
{
    size_t i;

    for (i = 0; i < sizeof KEEP_PLATINUM / sizeof KEEP_PLATINUM[0]; i++) {
        if (KEEP_PLATINUM[i] == species)
            return 1;
    }
    return 0;
}

/*
 * The extended LZ the engine port calls MI_UncompressLZ8 (pc/src/pc_mi.c):
 * header byte 0x11, the size in the next three, then flag-led runs whose
 * length field widens with its top nibble. A member that does not start 0x11
 * is not compressed and is returned as it stands, which is how the cells and
 * multi-cells come through untouched.
 */
static blob lz11(blob in, int species)
{
    blob out;
    u32 size, pos = 4, at = 0;

    if (in.len == 0 || in.p[0] != 0x11)
        return mmo_nitro_dup(in.p, in.len);
    if (in.len < 4)
        die("species %d has a compressed member too short to have a header",
            species);
    size = (mmo_nitro_rd32(in.p) >> 8);
    out.p = xmalloc(size ? size : 1);
    out.len = size;
    while (at < size) {
        u8 flags;
        int i;

        if (pos >= in.len)
            die("species %d's compressed member ends mid-run", species);
        flags = in.p[pos++];
        for (i = 0; i < 8 && at < size; i++) {
            u32 length, back, k;

            if (!(flags & (0x80 >> i))) {
                if (pos >= in.len)
                    die("species %d's compressed member ends mid-literal",
                        species);
                out.p[at++] = in.p[pos++];
                continue;
            }
            if (pos + 1 >= in.len)
                die("species %d's compressed member ends mid-reference",
                    species);
            {
                u8 top = (u8)(in.p[pos] >> 4);

                if (top == 1) {
                    if (pos + 3 >= in.len)
                        die("species %d: a long run runs past the member",
                            species);
                    length = ((u32)(in.p[pos] & 0xF) << 12
                              | (u32)in.p[pos + 1] << 4
                              | (u32)(in.p[pos + 2] >> 4)) + 0x111;
                    back = ((u32)(in.p[pos + 2] & 0xF) << 8
                            | in.p[pos + 3]) + 1;
                    pos += 4;
                } else if (top == 0) {
                    if (pos + 2 >= in.len)
                        die("species %d: a run runs past the member", species);
                    length = ((u32)(in.p[pos] & 0xF) << 4
                              | (u32)(in.p[pos + 1] >> 4)) + 0x11;
                    back = ((u32)(in.p[pos + 1] & 0xF) << 8
                            | in.p[pos + 2]) + 1;
                    pos += 3;
                } else {
                    length = (u32)top + 1;
                    back = ((u32)(in.p[pos] & 0xF) << 8 | in.p[pos + 1]) + 1;
                    pos += 2;
                }
            }
            if (back > at)
                die("species %d: a run reaches before the start of the member",
                    species);
            for (k = 0; k < length && at < size; k++) {
                out.p[at] = out.p[at - back];
                at++;
            }
        }
    }
    if (at != size)
        die("species %d: a compressed member declares %u bytes and yields %u",
            species, size, at);
    return out;
}

int mmo_speciescompose_anim(const char *bw_rom, const char *pkg,
                            void (*note)(void *ud, const char *line),
                            void *ud, char *err, size_t errcap)
{
    blob rom, sprite_arc;
    members sprites;
    char dir[1088];
    int species;
    jmp_buf jb;

    if (err != NULL && errcap > 0)
        err[0] = '\0';
    if (setjmp(jb) != 0)
        return -1;
    mmo_nitro_catch(&jb, err, errcap);

    if (bw_rom == NULL || bw_rom[0] == '\0')
        die("that fill needs a Black or White cartridge");
    if (note != NULL)
        note(ud, "Carrying the animation loops out of your cartridge...");
    rom = read_file(bw_rom);
    sprite_arc = mmo_nitro_file(rom, SRC_SPRITE, "that file",
                                "it is not a Black or White cartridge");
    sprites = narc_members(sprite_arc, SRC_SPRITE);
    if (sprites.n < (u32)(BLK_SIZE * (MMO_PORTED_LAST + 1)))
        die("that cartridge's sprite archive holds %u members, and this fill "
            "needs %d", sprites.n, BLK_SIZE * (MMO_PORTED_LAST + 1));

    narc_dir(dir, sizeof dir, pkg, DST_ANIM);

    for (species = 1; species <= MMO_PORTED_LAST; species++) {
        int engine = engine_species(species);
        int half, k;

        /*
         * NO HOLE IN THE ARCHIVE. The eggs, the species that keep Platinum's
         * art and species 0 get empty members, which the plugin reads as "no
         * loop here" -- an absent member would be a read off the end instead.
         */
        if (keeps_platinum(species)) {
            for (k = 0; k < ANIM_STRIDE; k++)
                write_member(dir, species * ANIM_STRIDE + k, NULL, 0);
            continue;
        }
        for (half = 0; half < 2; half++) {
            int base = half == 0 ? BLK_FRONT : BLK_BACK;
            int at = half == 0 ? 0 : 6;
            const blob *b = &sprites.m[BLK_SIZE * species];
            blob female = b[base + BLK_FEMALE_MAP];
            blob got[6];
            int j;

            got[0] = lz11(b[base + BLK_CHARMAP], species);
            got[1] = female.len > 0 ? lz11(female, species)
                                    : mmo_nitro_dup(NULL, 0);
            got[2] = mmo_nitro_dup(b[base + BLK_CELLS].p,
                                   b[base + BLK_CELLS].len);
            got[3] = lz11(b[base + BLK_CELL_ANIM], species);
            got[4] = mmo_nitro_dup(b[base + BLK_MULTI].p,
                                   b[base + BLK_MULTI].len);
            got[5] = lz11(b[base + BLK_MULTI_ANIM], species);
            for (j = 0; j < 6; j++) {
                write_member(dir, engine * ANIM_STRIDE + at + j,
                             got[j].p, got[j].len);
                free(got[j].p);
            }
        }
    }
    /* And the two ids the engine spends on eggs, plus species 0. */
    {
        int empties[3];
        int i;

        empties[0] = MMO_PORTED_EGG_ID;
        empties[1] = MMO_PORTED_BAD_EGG_ID;
        empties[2] = 0;
        for (i = 0; i < 3; i++) {
            int k;

            for (k = 0; k < ANIM_STRIDE; k++)
                write_member(dir, empties[i] * ANIM_STRIDE + k, NULL, 0);
        }
    }

    free(rom.p);
    free(sprite_arc.p);
    free(sprites.m);
    mmo_nitro_catch(NULL, NULL, 0);
    return 0;
}


/* ------------------------------------------------------------------ sheets */
/*
 * THE BATTLE ART, assembled rather than carried.
 *
 * `mmo_speciescompose_anim` above copies Black's own banks so the plugin can
 * run a species' loop live. This writes the other half: the sheet every OTHER
 * reader of a species sees -- the summary screen, the box, a battle on a build
 * without the plugin -- which in this game is `pl_pokegra`, two 80x80 frames
 * side by side, plus one byte of `height.narc` saying how much of the frame
 * lies under the sprite's feet.
 *
 * A Gen 5 sprite is not a picture, so there is nothing to copy. It is a
 * character map, a bank of cells, a cell animation per moving part and a
 * multi-cell saying where each part sits, and the console composes those every
 * frame. blackcompose.c does that arithmetic; this chooses WHICH moments of a
 * loop to keep, lays them out and encodes them.
 *
 * EIGHT MOMENTS OF ONE PERIOD, not two. Platinum stores two frames and plays
 * them once because re-uploading a page cost something on the hardware; Black
 * never stops animating. So this bakes the picture at every tick the loop can
 * change, drops a tick that draws what the one before it drew, and keeps at
 * most eight -- the first always, the rest nearest to even eighths of the
 * period -- each holding until the next. The first pair IS a Platinum sheet,
 * so every reader that knows nothing of this shows the resting pose; a trailer
 * after the pixel data says how many frames there are and how long each holds,
 * and the plugin steps through them (platrevamp_sprite.c).
 *
 * BOTH ARCHIVES OR NEITHER. A package with sheets and no heights seats every
 * ported sprite at the top of its slot, so the plugin refuses the overlay
 * unless both have grown in step -- and this writes them together, member by
 * member, for exactly that reason.
 *
 * Mirrors tools/portsprites.py: face_loop, fit, pairs_of, ncgr_member and
 * check, in that file's own order.
 */
#define PT_POKEGRA      "poketool/pokegra/pl_pokegra.narc"
#define PT_HEIGHT       "poketool/pokegra/height.narc"
#define DST_POKEGRA     PT_POKEGRA
#define DST_HEIGHT      PT_HEIGHT
#define BLK_PAL_NORMAL  18
#define BLK_PAL_SHINY   19
#define BLK_FEMALE_STILL 1
#define POKEGRA_MEMBERS 2964     /* this game's own, and both archives end at 494 */
#define HEIGHT_MEMBERS  1976
#define POKEGRA_STRIDE  6
#define HEIGHT_STRIDE   4
#define SHEET_FRAME     80       /* BC_FRAME, said again where the bytes are laid out */
#define SHEET_W         160
#define SHEET_H         80
#define SHEET_BYTES     6400     /* SHEET_W * SHEET_H / 2 */
#define NCGR_HEADER     0x30
#define PALETTE_BYTES   72
#define MAX_FRAMES      8        /* retail bakes about six a face */
#define MAX_CANDIDATES  48       /* keyframes composed before the eight are chosen */
#define SCRAMBLE_A      1103515245u
#define SCRAMBLE_C      24691u
#define SCRAMBLE_SEED   0x1234
#define STRIP_MAGIC     "MMOA"

/* One composed keyframe, kept only to notice the next one drawing the same
 * thing. The canvas is 320x320 and a species covers a hundredth of it, so this
 * holds the box compose() reported and nothing outside it. */
typedef struct {
    int minx, miny, maxx, maxy;
    u8 *px;                      /* (maxx-minx+1) * (maxy-miny+1), row-major */
} picture;

static int picture_same(const picture *a, const picture *b)
{
    u32 n;

    if (a->px == NULL || b->px == NULL)
        return 0;
    if (a->minx != b->minx || a->miny != b->miny
        || a->maxx != b->maxx || a->maxy != b->maxy)
        return 0;
    n = (u32)(a->maxx - a->minx + 1) * (u32)(a->maxy - a->miny + 1);
    return memcmp(a->px, b->px, n) == 0;
}

/* What compose() just drew, out of the shared canvas and into `out`. */
static void picture_take(picture *out)
{
    int y;

    free(out->px);
    out->px = NULL;
    out->minx = mmo_black_minx;
    out->miny = mmo_black_miny;
    out->maxx = mmo_black_maxx;
    out->maxy = mmo_black_maxy;
    if (out->maxx < out->minx || out->maxy < out->miny) {
        out->minx = out->miny = 0;
        out->maxx = out->maxy = -1;
        return;
    }
    {
        u32 w = (u32)(out->maxx - out->minx + 1);
        u32 h = (u32)(out->maxy - out->miny + 1);

        out->px = xmalloc((size_t)w * h);
        for (y = 0; y < (int)h; y++)
            memcpy(out->px + (size_t)y * w,
                   mmo_black_canvas + (size_t)(out->miny + y) * CANVAS + out->minx,
                   w);
    }
}

/*
 * THE SCRAMBLE, which is the engine's own build tool's (tools/nitrogfx/gfx.c
 * Encode, and tools/rescramble.py which measured which direction this game
 * uses). Mode 2: the first ciphertext word IS the seed, so the first plaintext
 * word must be background -- which it is, because the engine could never show
 * those four pixels and fit() clears them.
 */
static void scramble(u8 *p, u32 len, u16 seed)
{
    u32 words = len / 2, i;
    u32 s = seed;

    if (words == 0)
        return;
    wr16(p, (u16)s);
    for (i = 1; i < words; i++) {
        s = (s * SCRAMBLE_A + SCRAMBLE_C) & 0xFFFFFFFFu;
        wr16(p + i * 2, (u16)(rd16(p + i * 2) ^ (u16)s));
    }
}

static void unscramble(u8 *p, u32 len)
{
    u32 words = len / 2, i;
    u32 s;

    if (words == 0)
        return;
    s = rd16(p);
    for (i = 0; i < words; i++) {
        wr16(p + i * 2, (u16)(rd16(p + i * 2) ^ (u16)s));
        s = (s * SCRAMBLE_A + SCRAMBLE_C) & 0xFFFFFFFFu;
    }
}

/* Platinum's own sheet container, `pairs` pairs deep with `extra` trailer
 * bytes counted into both sizes. Held against a member the cartridge ships
 * before anything is written. */
static void ncgr_header(u8 *h, int pairs, u32 extra)
{
    u32 data = (u32)SHEET_BYTES * pairs;

    memcpy(h, "RGCN", 4);
    wr16(h + 4, 0xFEFF);
    wr16(h + 6, 0x0100);
    mmo_nitro_wr32(h + 8, NCGR_HEADER + data + extra);
    wr16(h + 12, 0x10);
    wr16(h + 14, 1);
    memcpy(h + 16, "RAHC", 4);
    mmo_nitro_wr32(h + 20, 0x20 + data + extra);
    wr16(h + 24, (u16)(SHEET_H / 8 * pairs));
    wr16(h + 26, SHEET_W / 8);
    mmo_nitro_wr32(h + 28, 3);          /* 4bpp */
    mmo_nitro_wr32(h + 32, 0);
    mmo_nitro_wr32(h + 36, 1);          /* linear, not tiled */
    mmo_nitro_wr32(h + 40, data);
    mmo_nitro_wr32(h + 44, 0x18);
}

/* Blank rows under one frame of a decoded sheet -- the height byte's rule,
 * which is how this game's own bytes were measured. */
static int blank_below(const u8 *plain, int frame)
{
    int row, x;

    for (row = SHEET_FRAME - 1; row >= 0; row--) {
        u32 base = (u32)row * (SHEET_W / 2);

        for (x = frame * SHEET_FRAME; x < frame * SHEET_FRAME + SHEET_FRAME; x++) {
            u8 b = plain[base + x / 2];

            if ((x % 2) == 0 ? (b & 0xF) : (b >> 4))
                return SHEET_FRAME - 1 - row;
        }
    }
    return SHEET_FRAME;
}

/*
 * THE LICENCE TO WRITE A SHEET is that this game's own come back through the
 * same reader and writer unchanged, and that their height bytes are the blank
 * rows under them. Both are proven on the player's own Platinum before a byte
 * of theirs is composed -- the same shape of oracle as the name bank's.
 */
static void check_sheets(members *pokegra, members *height)
{
    int species, k, agree = 0;
    u8 want[NCGR_HEADER];

    if (pokegra->n != POKEGRA_MEMBERS || height->n != HEIGHT_MEMBERS)
        die("your Platinum holds %u sprite members and %u height bytes, and "
            "this fill is built on %d and %d", pokegra->n, height->n,
            POKEGRA_MEMBERS, HEIGHT_MEMBERS);
    ncgr_header(want, 1, 0);
    if (pokegra->m[3].len < NCGR_HEADER
        || memcmp(pokegra->m[3].p, want, NCGR_HEADER) != 0)
        die("the sheet container this writes is not the one your Platinum "
            "ships");
    for (species = 1; species < MMO_PORTED_FIRST; species++) {
        for (k = 1; k <= 3; k += 2) {
            blob m = pokegra->m[species * POKEGRA_STRIDE + k];
            blob b = height->m[species * HEIGHT_STRIDE + k];
            u8 *plain;
            u16 seed;

            if (m.len != NCGR_HEADER + SHEET_BYTES)
                continue;
            plain = xmalloc(SHEET_BYTES);
            memcpy(plain, m.p + NCGR_HEADER, SHEET_BYTES);
            seed = rd16(plain);
            unscramble(plain, SHEET_BYTES);
            {
                u8 *again = xmalloc(SHEET_BYTES);

                memcpy(again, plain, SHEET_BYTES);
                scramble(again, SHEET_BYTES, seed);
                if (memcmp(again, m.p + NCGR_HEADER, SHEET_BYTES) != 0)
                    die("species %d's sheet does not re-encode to itself, so "
                        "this cannot be trusted to write one", species);
                free(again);
            }
            if (b.len < 1 || b.p[0] != (u8)blank_below(plain, 0))
                die("species %d's height byte is %u and its sheet has %d blank "
                    "rows under it, so the byte this writes would be wrong",
                    species, b.len ? b.p[0] : 0, blank_below(plain, 0));
            agree++;
            free(plain);
        }
    }
    if (agree < 900)
        die("only %d of your Platinum's own sheets could be held to their "
            "height bytes", agree);
}

/* One face's banks out of a species' block, ready to compose. */
static void face_load(struct face *f, const blob *blk, int half, int female,
                      int species)
{
    blob map, cells, canim, multi, manim;
    const u8 *pal;
    int i;

    memset(f, 0, sizeof *f);
    f->character = -1;
    map = lz11(blk[half + (female ? BLK_FEMALE_MAP : BLK_CHARMAP)], species);
    cells = mmo_nitro_dup(blk[half + BLK_CELLS].p, blk[half + BLK_CELLS].len);
    canim = lz11(blk[half + BLK_CELL_ANIM], species);
    multi = mmo_nitro_dup(blk[half + BLK_MULTI].p, blk[half + BLK_MULTI].len);
    manim = lz11(blk[half + BLK_MULTI_ANIM], species);
    if (!mmo_black_read_charmap(f, map.p, map.len)
        || !mmo_black_read_cells(f, cells.p, cells.len)
        || !mmo_black_read_anims(canim.p, canim.len, &f->cseqs, &f->ncseqs,
                                 &f->cframes, &f->ncframes)
        || !mmo_black_read_multicells(f, multi.p, multi.len)
        || !mmo_black_read_anims(manim.p, manim.len, &f->mseqs, &f->nmseqs,
                                 &f->mframes, &f->nmframes))
        die("species %d's %s sprite is not one this fill can read",
            species, half == BLK_FRONT ? "front" : "back");
    free(map.p);
    free(cells.p);
    free(canim.p);
    free(multi.p);
    free(manim.p);
    if (blk[BLK_PAL_NORMAL].len < PALETTE_BYTES)
        die("species %d has no palette on that cartridge", species);
    pal = blk[BLK_PAL_NORMAL].p;
    for (i = 0; i < 16; i++)
        f->pal[i] = (u16)(rd16(pal + 40 + i * 2) & 0x7FFF);
    f->back = half == BLK_BACK;
    mmo_black_marks(f);
}

static void face_free(struct face *f)
{
    free(f->map);
    free(f->oams);
    free(f->cells);
    free(f->cframes);
    free(f->cseqs);
    free(f->nodes);
    free(f->mcs);
    free(f->mframes);
    free(f->mseqs);
    free(f->change);
    memset(f, 0, sizeof *f);
}

/*
 * WHICH MOMENTS OF THE LOOP TO KEEP.
 *
 * Every tick the picture can change is a candidate, and composing them is the
 * whole cost of the bake, so a long period is thinned to MAX_CANDIDATES evenly
 * first. A candidate that draws exactly what the one before it drew is not a
 * frame -- it is the same frame held longer -- so it is dropped and the
 * duration of the one before it covers it. What is left, if it is still more
 * than eight, is the first (the resting pose, which every reader that knows
 * nothing of the trailer will show) plus the seven nearest to even eighths of
 * the period.
 *
 * Writes the chosen ticks in order into `out`, which holds MAX_CANDIDATES, and
 * returns how many. Mirrors tools/portsprites.py face_loop.
 */
static u32 choose_ticks(struct face *f, u32 *out)
{
    u32 *cand, ncand = 0, n = 0, t, i;
    picture prev, cur;

    memset(&prev, 0, sizeof prev);
    memset(&cur, 0, sizeof cur);
    prev.maxx = cur.maxx = -1;

    for (t = 0; t < f->period; t++)
        ncand += f->change ? f->change[t] : t == 0;
    if (ncand == 0) {
        out[0] = 0;
        return 1;
    }
    cand = xmalloc((size_t)ncand * sizeof *cand);
    ncand = 0;
    for (t = 0; t < f->period; t++) {
        if (f->change ? f->change[t] : t == 0)
            cand[ncand++] = t;
    }
    if (ncand > MAX_CANDIDATES) {
        u32 *thin = xmalloc((size_t)MAX_CANDIDATES * sizeof *thin);
        double step = (double)ncand / MAX_CANDIDATES;
        u32 k = 1;

        thin[0] = cand[0];
        for (i = 1; i < MAX_CANDIDATES; i++) {
            u32 at = cand[(u32)(i * step)];

            if (at != thin[k - 1])          /* sorted already, so this is the set */
                thin[k++] = at;
        }
        free(cand);
        cand = thin;
        ncand = k;
    }
    for (i = 0; i < ncand; i++) {
        mmo_black_compose(f, cand[i]);
        picture_take(&cur);
        if (n > 0 && picture_same(&prev, &cur))
            continue;
        out[n++] = cand[i];
        free(prev.px);
        prev = cur;
        memset(&cur, 0, sizeof cur);
        cur.maxx = -1;
    }
    free(prev.px);
    free(cur.px);
    free(cand);
    if (n == 0) {
        out[0] = 0;
        return 1;
    }
    if (n > MAX_FRAMES) {
        u32 keep[MAX_FRAMES];
        u8 taken[MAX_CANDIDATES];
        u32 k, kept = 1;

        memset(taken, 0, sizeof taken);
        keep[0] = out[0];
        taken[0] = 1;
        for (k = 1; k < MAX_FRAMES; k++) {
            double target = (double)f->period * k / MAX_FRAMES, bd = 0.0;
            u32 best = 0;
            int have = 0;

            for (i = 1; i < n; i++) {
                double d = (double)out[i] - target;

                if (taken[i])
                    continue;
                if (d < 0.0)
                    d = -d;
                if (!have || d < bd) {      /* the first minimum wins, as Python's min does */
                    have = 1;
                    bd = d;
                    best = i;
                }
            }
            if (!have)
                break;
            taken[best] = 1;
            keep[kept++] = out[best];
        }
        for (i = 0; i + 1 < kept; i++) {    /* back into tick order */
            u32 j, at = i;

            for (j = i + 1; j < kept; j++) {
                if (keep[j] < keep[at])
                    at = j;
            }
            if (at != i) {
                u32 swap = keep[i];

                keep[i] = keep[at];
                keep[at] = swap;
            }
        }
        for (i = 0; i < kept; i++)
            out[i] = keep[i];
        n = kept;
    }
    return n;
}

/*
 * THE PLACEMENT, and then the frames in it.
 *
 * The box is measured over exactly the frames about to be written, because
 * those are the only ones a reader of this sheet will ever see; the height
 * byte is the resting pose's dip at the scale the WIDE frame gives it, so the
 * strip and the live loop -- which is fitted to that same byte out of
 * height.narc -- seat their feet in the same place. Both are blackcompose.c's
 * own arithmetic, the live compositor's included.
 */
static int bake_face(struct face *f, const u32 *ticks, u32 n, u8 *frames)
{
    u32 i;

    mmo_black_box(f, ticks, n);
    f->hasByte = 0;
    f->byte = mmo_black_height_byte(f);
    f->hasByte = 1;
    mmo_black_fit(f, SHEET_FRAME, SHEET_FRAME);
    for (i = 0; i < n; i++) {
        mmo_black_compose(f, ticks[i]);
        mmo_black_frame(f, frames + (size_t)i * SHEET_FRAME * SHEET_FRAME);
    }
    /* Front to back, the first word of a sheet IS the seed and decodes to
     * background whatever it held: the engine could never show those four
     * pixels and this game's own sheets never use them. */
    memset(frames, 0, 4);
    return f->byte;
}

/* The frames as one member: pairs of 80x80 stacked, this game's own container
 * around them, its scramble over that, and the trailer the plugin reads. */
static blob sheet_member(const u8 *frames, u32 n, const u8 *durations, u16 seed)
{
    u32 pairs = (n + 1) / 2, data = SHEET_BYTES * pairs, tail = 0;
    blob out;
    u32 k, y, x;
    u8 *px;

    if (n > 1)
        tail = (6 + n + 3) & ~3u;
    out.len = NCGR_HEADER + data + tail;
    out.p = xmalloc(out.len);
    memset(out.p, 0, out.len);
    ncgr_header(out.p, (int)pairs, tail);
    px = out.p + NCGR_HEADER;
    for (k = 0; k < n; k++) {
        u32 left = (k % 2) * SHEET_FRAME, top = (k / 2) * SHEET_FRAME;
        const u8 *frame = frames + (size_t)k * SHEET_FRAME * SHEET_FRAME;

        for (y = 0; y < SHEET_FRAME; y++) {
            for (x = 0; x < SHEET_FRAME; x++) {
                u8 v = frame[y * SHEET_FRAME + x];
                u32 X = left + x;
                u32 at = (top + y) * (SHEET_W / 2) + X / 2;

                px[at] |= (u8)((X % 2) == 0 ? (v & 0xF) : (v << 4));
            }
        }
    }
    if (n % 2) {
        /* An odd last frame repeats itself on the right, so the engine's own
         * frame flip shows the same picture rather than an empty one. */
        u32 top = ((n - 1) / 2) * SHEET_FRAME;
        const u8 *frame = frames + (size_t)(n - 1) * SHEET_FRAME * SHEET_FRAME;

        for (y = 0; y < SHEET_FRAME; y++) {
            for (x = 0; x < SHEET_FRAME; x++) {
                u8 v = frame[y * SHEET_FRAME + x];
                u32 X = SHEET_FRAME + x;
                u32 at = (top + y) * (SHEET_W / 2) + X / 2;

                px[at] |= (u8)((X % 2) == 0 ? (v & 0xF) : (v << 4));
            }
        }
    }
    scramble(px, data, seed);
    if (tail > 0) {
        u8 *t = px + data;

        memcpy(t, STRIP_MAGIC, 4);
        wr16(t + 4, (u16)n);
        memcpy(t + 6, durations, n);
    }
    return out;
}

int mmo_speciescompose_sheets(const char *bw_rom, const char *pt_rom,
                              const char *pkg,
                              void (*note)(void *ud, const char *line),
                              void *ud, char *err, size_t errcap)
{
    blob rom, pt, sprite_arc, pokegra_arc, height_arc;
    members sprites, pokegra, height;
    char dgra[1088], dhgt[1088], line[192];
    int species, baked = 0, scaled = 0;
    jmp_buf jb;

    if (err != NULL && errcap > 0)
        err[0] = '\0';
    if (setjmp(jb) != 0)
        return -1;
    mmo_nitro_catch(&jb, err, errcap);

    if (bw_rom == NULL || bw_rom[0] == '\0')
        die("that fill needs a Black or White cartridge");
    if (pt_rom == NULL || pt_rom[0] == '\0')
        die("that fill needs your own Platinum cartridge too: the sheet it "
            "writes is this game's own, and its writer is proven on yours");
    if (pkg == NULL || pkg[0] == '\0')
        die("that fill has no package to write into");

    if (note != NULL)
        note(ud, "Reading the battle sprites off your cartridge...");
    rom = read_file(bw_rom);
    sprite_arc = mmo_nitro_file(rom, SRC_SPRITE, "that file",
                                "it is not a Black or White cartridge");
    sprites = narc_members(sprite_arc, SRC_SPRITE);
    if (sprites.n < (u32)(BLK_SIZE * (MMO_PORTED_LAST + 1)))
        die("that cartridge's sprite archive holds %u members, and this fill "
            "needs %d", sprites.n, BLK_SIZE * (MMO_PORTED_LAST + 1));

    pt = read_file(pt_rom);
    pokegra_arc = mmo_nitro_file(pt, PT_POKEGRA, "that Platinum file",
                                 "it is not a Platinum cartridge");
    height_arc = mmo_nitro_file(pt, PT_HEIGHT, "that Platinum file",
                                "it is not a Platinum cartridge");
    pokegra = narc_members(pokegra_arc, PT_POKEGRA);
    height = narc_members(height_arc, PT_HEIGHT);
    check_sheets(&pokegra, &height);

    narc_dir(dgra, sizeof dgra, pkg, DST_POKEGRA);
    narc_dir(dhgt, sizeof dhgt, pkg, DST_HEIGHT);

    /*
     * EVERY SPECIES, not only the 156 a fill appends: Black redrew all 649 and
     * the owner chose Black's look for this client (2026-08-30), as retail
     * did. The thirteen this engine draws out of pl_otherpoke and Spinda, whose
     * spots it paints at Platinum's own coordinates, keep Platinum's art -- so
     * nothing is written for them at all and the base image answers.
     */
    for (species = 1; species <= MMO_PORTED_LAST; species++) {
        const blob *blk = &sprites.m[BLK_SIZE * species];
        int engine = engine_species(species);
        int has_female = blk[BLK_FEMALE_MAP].len > 0;
        int half, pass;

        if (keeps_platinum(species))
            continue;
        for (half = 0; half < 2; half++) {
            int base = half == 0 ? BLK_BACK : BLK_FRONT;
            int face = half == 0 ? 0 : 2;

            for (pass = 0; pass < 2; pass++) {
                int female = pass == 1, gender = female ? 0 : 1;
                struct face f;
                u32 ticks[MAX_CANDIDATES], n, i;
                u8 *frames, durations[MAX_FRAMES];
                blob member;
                int byte, g;

                if (female && !has_female)
                    continue;
                face_load(&f, blk, base, female, species);
                n = choose_ticks(&f, ticks);
                frames = xmalloc((size_t)n * SHEET_FRAME * SHEET_FRAME);
                byte = bake_face(&f, ticks, n, frames);
                for (i = 0; i < n; i++) {
                    u32 next = i + 1 < n ? ticks[i + 1] : f.period;
                    u32 held = next > ticks[i] ? next - ticks[i] : 1;

                    durations[i] = (u8)(held > 255 ? 255 : held);
                }
                if (f.factor < 1.0f)
                    scaled++;
                member = sheet_member(frames, n, durations,
                                      (u16)(SCRAMBLE_SEED + species * 4 + face
                                            + gender));
                /* A species with no female sprite holds the default picture in
                 * both gender slots, as Platinum does. */
                for (g = female ? 0 : 1; g >= 0; g--) {
                    write_member(dgra, engine * POKEGRA_STRIDE + face + g,
                                 member.p, member.len);
                    {
                        u8 one = (u8)byte;

                        write_member(dhgt, engine * HEIGHT_STRIDE + face + g,
                                     &one, 1);
                    }
                    if (female || has_female)
                        break;
                }
                free(member.p);
                free(frames);
                face_free(&f);
                baked++;
            }
        }
        write_member(dgra, engine * POKEGRA_STRIDE + 4,
                     blk[BLK_PAL_NORMAL].p, blk[BLK_PAL_NORMAL].len);
        write_member(dgra, engine * POKEGRA_STRIDE + 5,
                     blk[BLK_PAL_SHINY].p, blk[BLK_PAL_SHINY].len);
        if (note != NULL && species % 64 == 0) {
            snprintf(line, sizeof line, "Composing the battle sprites: %d of "
                     "%d species...", species, MMO_PORTED_LAST);
            note(ud, line);
        }
    }

    /*
     * NO HOLE UNDER THE TWO IDS THE ENGINE SPENDS ON EGGS. Victini and Snivy
     * live past Genesect inside the engine, so 494 and 495 address nothing --
     * and an absent member is a read off the end rather than an empty picture.
     */
    {
        int eggs[2], i, k;

        eggs[0] = MMO_PORTED_EGG_ID;
        eggs[1] = MMO_PORTED_BAD_EGG_ID;
        for (i = 0; i < 2; i++) {
            u8 zero = 0;

            for (k = 0; k < POKEGRA_STRIDE; k++)
                write_member(dgra, eggs[i] * POKEGRA_STRIDE + k, NULL, 0);
            for (k = 0; k < HEIGHT_STRIDE; k++)
                write_member(dhgt, eggs[i] * HEIGHT_STRIDE + k, &zero, 1);
        }
    }

    if (note != NULL) {
        snprintf(line, sizeof line, "%d battle sprites composed, %d scaled to "
                 "fit the frame", baked, scaled);
        note(ud, line);
    }

    free(rom.p);
    free(pt.p);
    free(sprite_arc.p);
    free(pokegra_arc.p);
    free(height_arc.p);
    free(sprites.m);
    free(pokegra.m);
    free(height.m);
    mmo_nitro_catch(NULL, NULL, 0);
    return 0;
}


/* ------------------------------------------------------------------- moves */
/*
 * THE 92 MOVES A GEN 5 CARTRIDGE ADDS.
 *
 * The server's move table reached Black's 559 in August and the client stopped
 * at Shadow Force, 467, because a move id is an index into six things this game
 * ships and every one of them ends there: the 16-byte table entry, three
 * message banks, the animation script and the battle stub. This writes all six,
 * and like the rest of the fill it is all of them or none.
 *
 * WHAT COMES FROM WHERE. The entry is synthesised from Black's own 36-byte row.
 * Three fields in it are not readable off a Gen 5 move at all, and none of them
 * is invented here: king's rock is per-move data in Gen 4, so a ported move
 * takes the majority answer of the moves this game gives its (fallen back)
 * effect; the two presentation bits describe the ANIMATION, so they follow the
 * donor whose script the move borrows; contest data has no Gen 5 source and
 * takes the majority pair for the move's type and class. All three are measured
 * off the player's OWN Platinum at fill time rather than carried, so a build of
 * this game with a different table answers for itself. The server reads none of
 * the three.
 *
 * THE EFFECT FALLS BACK WHERE THE ENGINE HAS NOTHING: 64 of the 92 use effects
 * Gen 5 invented and the client's battle scripts stop at 276, so a damaging one
 * becomes plain HIT and a status one Splash's do-nothing -- which is what the
 * server already does with them (mmo/data/TABLES).
 *
 * THE ANIMATION IS BORROWED. A Gen 5 move has no script in this game and its
 * own cannot be carried, so a Gen 4 move's script bytes are written under the
 * Gen 5 id -- one cartridge's member under another id, the same act as every
 * recipe line. Which donor is mmo/data/MOVE_ANIMS, a repository file a player does
 * not have, frozen into src/move_port.gen.h the way the machine pairing is.
 *
 * Mirrors tools/portmoves.py: entry, Rules, rewrap, grow_used_in_battle, fill.
 */
#define SRC_MOVES          "a/0/2/1"
#define SRC_TEXT_MOVE_NAMES 203
#define SRC_TEXT_MOVE_DESCS 202
#define DST_MOVE_TABLE     "poketool/waza/pl_waza_tbl.narc"
#define DST_MOVE_ANIM      "wazaeffect/we.arc"
#define DST_MOVE_SEQ       "battle/skill/waza_seq.narc"
#define BANK_MOVE_DESCS    646
#define BANK_MOVE_NAMES    647
#define BANK_MOVE_UPPER    648
#define BANK_USED_IN_BATTLE  0   /* "{nickname} used\nMOVE!" and its two other forms */
#define USED_FORMS         3

/* This game's own counts. 471 and 501 are not 468: the table carries three
 * dummies past Shadow Force and the script archives thirty-three placeholders,
 * and the engine's MAX_MOVES is 468 either way. The fill writes over them. */
#define MOVE_TABLE_ROM_MEMBERS 471
#define MOVE_ANIM_ROM_MEMBERS  501
#define MOVE_SEQ_ROM_MEMBERS   501
#define MOVE_BANK_ENTRIES      468
#define MOVE_ENTRY_BYTES       16
#define MOVE_CLASS_STATUS      2
#define MOVE_EFFECTS           512   /* this game's stop at 276; the arrays are its ceiling */
#define EFFECT_HIT             0
#define EFFECT_SPLASH          85
#define LAST_GEN4_EFFECT       276
#define KINGS_ROCK             0x20
#define PRESENTATION           0xC0  /* hides HP gauges, hides shadows */
#define MOVE_TYPES             18
#define MOVE_CLASSES           3
#define GEN5_ALWAYS_HITS       101
#define LINE_CHARS             23    /* the longest line in this game's own 467 descriptions */
#define LINE_CHARS_LOOSE       25    /* allowed only when it saves a sixth line */
#define BOX_LINES              5
#define MOVE_NAME_CHARS        12    /* the longest name this game holds */
#define MSG_NEWLINE            0xE000
#define G5_APOSTROPHE          0x2019 /* the typographic one this game's banks use */

/* Gen 5's move row, by the offsets gen5_tables.py proved. A secondary effect's
 * chance is written in one of three places depending on what it does to the
 * target and never in more than one, so the chance is the largest of them. */
#define G5M_TYPE      0
#define G5M_CATEGORY  2
#define G5M_POWER     3
#define G5M_ACCURACY  4
#define G5M_PP        5
#define G5M_PRIORITY  6
#define G5M_CHANCE_A  10
#define G5M_CHANCE_B  15
#define G5M_CHANCE_C  27
#define G5M_EFFECT    16
#define G5M_RANGE     20
#define G5M_FLAGS     32
#define G5M_SIZE      36

/* Gen 5 physical/special/status, in this game's numbering. */
static const int GEN5_CLASS[3] = { 2, 0, 1 };
/* Gen 5's range byte to this game's RANGE_* bit, the majority over the shared
 * 467; the ten that disagree are gen5_tables.RANGE_CHANGED. */
static const int GEN5_RANGE[14] = {
    0, 512, 256, 1024, 8, 4, 32, 16, 64, 2, 64, 128, 32, 1
};
/* (Gen 5 bit, this game's bit): contact, protect, magic coat, snatch, mirror. */
static const int FLAG_BITS[5][2] = { { 0, 0 }, { 3, 1 }, { 4, 2 }, { 5, 3 }, { 6, 4 } };

typedef struct {
    int effect, cls, power, type, accuracy, pp, chance, range, priority, flags;
    int c_effect, c_type;
} move;

static void move_unpack(const u8 *m, move *out)
{
    out->effect = rd16(m);
    out->cls = m[2];
    out->power = m[3];
    out->type = m[4];
    out->accuracy = m[5];
    out->pp = m[6];
    out->chance = m[7];
    out->range = rd16(m + 8);
    out->priority = (signed char)m[10];
    out->flags = m[11];
    out->c_effect = m[12];
    out->c_type = m[13];
}

static void move_pack(const move *in, u8 *out)
{
    memset(out, 0, MOVE_ENTRY_BYTES);
    wr16(out, (u16)in->effect);
    out[2] = (u8)in->cls;
    out[3] = (u8)in->power;
    out[4] = (u8)in->type;
    out[5] = (u8)in->accuracy;
    out[6] = (u8)in->pp;
    out[7] = (u8)in->chance;
    wr16(out + 8, (u16)in->range);
    out[10] = (u8)in->priority;
    out[11] = (u8)in->flags;
    out[12] = (u8)in->c_effect;
    out[13] = (u8)in->c_type;
}

/* One Gen 5 row, decoded. */
static void move_gen5(const u8 *m, move *out)
{
    int chance = m[G5M_CHANCE_A];

    if (m[G5M_CHANCE_B] > chance)
        chance = m[G5M_CHANCE_B];
    if (m[G5M_CHANCE_C] > chance)
        chance = m[G5M_CHANCE_C];
    out->type = server_type(m[G5M_TYPE]);
    out->cls = GEN5_CLASS[m[G5M_CATEGORY] < 3 ? m[G5M_CATEGORY] : 0];
    out->power = m[G5M_POWER];
    out->accuracy = m[G5M_ACCURACY] == GEN5_ALWAYS_HITS ? 0 : m[G5M_ACCURACY];
    out->pp = m[G5M_PP];
    out->priority = (signed char)m[G5M_PRIORITY];
    out->chance = chance;
    out->effect = rd16(m + G5M_EFFECT);
    out->range = m[G5M_RANGE];
    out->flags = rd16(m + G5M_FLAGS);
    out->c_effect = 0;
    out->c_type = 0;
}

/*
 * THE THREE ANSWERS NO GEN 5 ROW CAN GIVE, measured off this game's own table
 * on the player's own cartridge: king's rock by effect, contest data by type
 * and class, and the battle stub by effect. Each is the majority answer of the
 * moves that already share the thing being asked about, and a tie keeps the
 * lowest move id -- which is what the tool's Counter does with one.
 */
typedef struct {
    move own[MOVE_BANK_ENTRIES];
    u8 kings[MOVE_EFFECTS];
    int contest[MOVE_TYPES][MOVE_CLASSES][2];
    int has_contest[MOVE_TYPES][MOVE_CLASSES];
    int contest_class[MOVE_CLASSES][2];
    int stub[MOVE_EFFECTS];          /* the move whose waza_seq member is that effect's */
    int stub_groups, stub_unanimous;
} rules;

static void rules_build(rules *r, members *table, members *seq)
{
    int m, e, t, c;

    memset(r, 0, sizeof *r);
    for (m = 1; m <= MMO_PORTED_MOVE_SHARED; m++)
        move_unpack(table->m[m].p, &r->own[m]);

    /* King's rock: the majority over the moves this game gives that effect. */
    for (e = 0; e < MOVE_EFFECTS; e++) {
        int yes = 0, all = 0;

        for (m = 1; m <= MMO_PORTED_MOVE_SHARED; m++) {
            if (r->own[m].effect != e)
                continue;
            all++;
            yes += (r->own[m].flags & KINGS_ROCK) != 0;
        }
        r->kings[e] = (u8)(all > 0 ? (yes * 2 > all) : 2);   /* 2 = nothing to go on */
    }

    /* Contest data: the commonest pair for a type and class, and for a class
     * alone where this game has no move of that type and class at all. */
    for (t = 0; t < MOVE_TYPES; t++) {
        for (c = 0; c < MOVE_CLASSES; c++) {
            int best = -1, bestn = 0;

            for (m = 1; m <= MMO_PORTED_MOVE_SHARED; m++) {
                int n = 0, k;

                if (r->own[m].type != t || r->own[m].cls != c)
                    continue;
                for (k = 1; k <= MMO_PORTED_MOVE_SHARED; k++) {
                    if (r->own[k].type == t && r->own[k].cls == c
                        && r->own[k].c_effect == r->own[m].c_effect
                        && r->own[k].c_type == r->own[m].c_type)
                        n++;
                }
                if (n > bestn) {
                    bestn = n;
                    best = m;
                }
            }
            if (best >= 0) {
                r->contest[t][c][0] = r->own[best].c_effect;
                r->contest[t][c][1] = r->own[best].c_type;
                r->has_contest[t][c] = 1;
            }
        }
    }
    for (c = 0; c < MOVE_CLASSES; c++) {
        int best = -1, bestn = 0;

        for (m = 1; m <= MMO_PORTED_MOVE_SHARED; m++) {
            int n = 0, k;

            if (r->own[m].cls != c)
                continue;
            for (k = 1; k <= MMO_PORTED_MOVE_SHARED; k++) {
                if (r->own[k].cls == c
                    && r->own[k].c_effect == r->own[m].c_effect
                    && r->own[k].c_type == r->own[m].c_type)
                    n++;
            }
            if (n > bestn) {
                bestn = n;
                best = m;
            }
        }
        if (best >= 0) {
            r->contest_class[c][0] = r->own[best].c_effect;
            r->contest_class[c][1] = r->own[best].c_type;
        }
    }

    /* The battle stub: the commonest waza_seq member among the moves sharing
     * an effect. 61 of the 64 effects two or more moves share have one stub. */
    for (e = 0; e < MOVE_EFFECTS; e++) {
        int best = -1, bestn = 0, all = 0, distinct = 0;

        r->stub[e] = -1;
        for (m = 1; m <= MMO_PORTED_MOVE_SHARED; m++) {
            int n = 0, k, first = 1;

            if (r->own[m].effect != e)
                continue;
            all++;
            for (k = 1; k <= MMO_PORTED_MOVE_SHARED; k++) {
                if (r->own[k].effect != e)
                    continue;
                if (seq->m[k].len == seq->m[m].len
                    && memcmp(seq->m[k].p, seq->m[m].p, seq->m[m].len) == 0) {
                    n++;
                    if (k < m)
                        first = 0;
                }
            }
            distinct += first;
            if (n > bestn) {
                bestn = n;
                best = m;
            }
        }
        r->stub[e] = best;
        if (all > 1) {
            r->stub_groups++;
            r->stub_unanimous += distinct == 1;
        }
    }
}

static int rules_kings(const rules *r, int effect, int cls)
{
    if (effect >= 0 && effect < MOVE_EFFECTS && r->kings[effect] != 2)
        return r->kings[effect];
    return cls != MOVE_CLASS_STATUS;
}

/* This game's 16-byte entry out of a Gen 5 row, with the three answers above. */
static void move_entry(const rules *r, const move *g5, int donor_flags, u8 *out)
{
    move e = *g5;
    int i;

    if (e.effect > LAST_GEN4_EFFECT)
        e.effect = e.cls != MOVE_CLASS_STATUS ? EFFECT_HIT : EFFECT_SPLASH;
    if (g5->range < 0 || g5->range >= (int)(sizeof GEN5_RANGE / sizeof GEN5_RANGE[0]))
        die("a move on that cartridge has range byte %d, which this fill has no "
            "row for", g5->range);
    e.range = GEN5_RANGE[g5->range];
    e.flags = 0;
    for (i = 0; i < 5; i++) {
        if (g5->flags & (1 << FLAG_BITS[i][0]))
            e.flags |= 1 << FLAG_BITS[i][1];
    }
    if (rules_kings(r, e.effect, e.cls))
        e.flags |= KINGS_ROCK;
    e.flags |= donor_flags & PRESENTATION;
    if (e.type >= 0 && e.type < MOVE_TYPES && e.cls >= 0 && e.cls < MOVE_CLASSES
        && r->has_contest[e.type][e.cls]) {
        e.c_effect = r->contest[e.type][e.cls][0];
        e.c_type = r->contest[e.type][e.cls][1];
    } else if (e.cls >= 0 && e.cls < MOVE_CLASSES) {
        e.c_effect = r->contest_class[e.cls][0];
        e.c_type = r->contest_class[e.cls][1];
    }
    move_pack(&e, out);
}

/*
 * A GEN 5 STRING, WRAPPED FOR THIS GAME'S BOX.
 *
 * Gen 5 wraps a description to two or three lines of 44 and this game's box
 * takes five of 23, so the cartridge's own line breaks are dropped and the
 * words re-flowed. A description that still needs a sixth line is tried at 25
 * -- wider than any line this game ships, narrower than the box -- and if it
 * still does not fit it is written at 23 anyway and counted, because a
 * description one line too long is readable and a missing one is not.
 *
 * The copy is where the cartridge's spelling becomes this game's: its own
 * newline is a space, and the plain apostrophe is folded to the typographic
 * one its banks use.
 */
static u32 g5_text_copy(const msg *from, u16 *text, u32 cap)
{
    u32 n = 0, i;

    for (i = 0; i + 1 < from->n && n < cap; i++) {
        u16 ch = from->c[i];

        if (ch == 0)
            continue;
        if (ch == MSG_TAG)              /* Gen 5's own newline */
            ch = ' ';
        if (ch == '\'')
            ch = G5_APOSTROPHE;
        text[n++] = ch;
    }
    return n;
}

/* Greedy, on words: the first word starts a line and a word that would take
 * the line past `width` starts the next one. `breaks` take the first character
 * of each line after the first; the count of lines comes back. */
static u32 g5_wrap(const u16 *text, u32 n, int width, u32 *breaks, u32 bcap)
{
    u32 lines = 1, at = 0, i, word_start = 0;
    int in_word = 0;

    for (i = 0; i <= n; i++) {
        int space = i == n || text[i] == ' ';

        if (!space) {
            if (!in_word) {
                in_word = 1;
                word_start = i;
            }
            continue;
        }
        if (!in_word)
            continue;
        in_word = 0;
        if (at == 0) {
            at = i - word_start;
        } else if (at + 1 + (i - word_start) <= (u32)width) {
            at += 1 + (i - word_start);
        } else {
            if (lines - 1 < bcap)
                breaks[lines - 1] = word_start;
            lines++;
            at = i - word_start;
        }
    }
    return lines;
}

/* The wrapped text as one bank entry: each line through the client's own
 * charmap, this game's newline between them, its terminator at the end. */
static void g5_encode_lines(const u16 *text, u32 n, const u32 *breaks,
                            u32 lines, msg *out, int move_id, int upper)
{
    mmo_charcode codes[512];
    u32 at = 0, line, i;
    u32 written = 0;
    u8 utf16[512 * 2];

    out->c = xmalloc((size_t)(n + lines + 1) * sizeof *out->c);
    for (line = 0; line < lines; line++) {
        u32 from = line == 0 ? 0 : breaks[line - 1];
        u32 to = line + 1 < lines ? breaks[line] : n;
        u32 len = 0;
        mmo_charcode_result r;

        while (to > from && text[to - 1] == ' ')
            to--;
        for (i = from; i < to && len < 511; i++) {
            u16 ch = text[i];

            if (upper && ch >= 'a' && ch <= 'z')
                ch = (u16)(ch - 'a' + 'A');
            utf16[len * 2] = (u8)ch;
            utf16[len * 2 + 1] = (u8)(ch >> 8);
            len++;
        }
        r = mmo_utf16le_to_charcode(utf16, len * 2, codes,
                                    sizeof codes / sizeof codes[0]);
        if (r.unmapped != 0)
            die("move %d uses %zu character(s) this game has no glyph for",
                move_id, r.unmapped);
        if (r.truncated)
            die("move %d's text does not fit this game's bank", move_id);
        for (i = 0; i < (u32)r.written; i++)
            out->c[at++] = codes[i];
        written += (u32)r.written;
        if (line + 1 < lines)
            out->c[at++] = MSG_NEWLINE;
    }
    out->c[at++] = MSG_TERMINATOR;
    out->n = at;
    (void)written;
}

/* The bank a battle reads at move * 3, whose entries carry the move's NAME
 * inline. Not growing it printed a blank box for every ported move (seen
 * 2026-08-31). Each new triple is the last shared move's triple with its name
 * swapped, so nothing here has an opinion about how this game words it. */
static void grow_used_in_battle(bank *used, const bank *names)
{
    u32 last = (u32)MMO_PORTED_MOVE_SHARED, k, m;
    u32 head_len[USED_FORMS], tail_at[USED_FORMS];
    u32 have;
    msg *grown;

    if (names->n <= last || used->n < (last + 1) * USED_FORMS)
        die("the attack-message bank holds %u entries and this fill is built on "
            "at least %u", used->n, (last + 1) * USED_FORMS);
    have = names->e[last].n > 0 ? names->e[last].n - 1 : 0;
    for (k = 0; k < USED_FORMS; k++) {
        const msg *e = &used->e[last * USED_FORMS + k];
        u32 i, at = 0;

        for (i = 0; i < e->n && e->c[i] != MSG_NEWLINE; i++)
            ;
        if (i >= e->n)
            die("attack message %u carries no line break, so this cannot find "
                "the move's name in it", last * USED_FORMS + k);
        at = i + 1;
        if (at + have > e->n
            || memcmp(e->c + at, names->e[last].c, have * sizeof *e->c) != 0)
            die("attack message %u does not carry the name of move %u where "
                "this fill expects it", last * USED_FORMS + k, last);
        head_len[k] = at;
        tail_at[k] = at + have;
    }
    grown = xmalloc((size_t)names->n * USED_FORMS * sizeof *grown);
    for (m = 0; m < (last + 1) * USED_FORMS; m++)
        grown[m] = used->e[m];
    for (m = last + 1; m < names->n; m++) {
        u32 name_len = names->e[m].n > 0 ? names->e[m].n - 1 : 0;

        for (k = 0; k < USED_FORMS; k++) {
            const msg *e = &used->e[last * USED_FORMS + k];
            u32 tail = e->n - tail_at[k];
            msg *to = &grown[m * USED_FORMS + k];
            u32 at = 0;

            to->n = head_len[k] + name_len + tail;
            to->c = xmalloc((size_t)to->n * sizeof *to->c);
            memcpy(to->c, e->c, head_len[k] * sizeof *to->c);
            at = head_len[k];
            memcpy(to->c + at, names->e[m].c, name_len * sizeof *to->c);
            at += name_len;
            memcpy(to->c + at, e->c + tail_at[k], tail * sizeof *to->c);
        }
    }
    free(used->e);
    used->e = grown;
    used->n = names->n * USED_FORMS;
}

/* A bank rewritten unchanged has to give the same bytes back: the licence to
 * write a longer one, the same one the species name bank is held to. */
static void bank_holds(const bank *bk, blob was, int which)
{
    blob back = msg_write(bk);

    if (back.len != was.len || memcmp(back.p, was.p, back.len) != 0)
        die("rewriting your message bank %d unchanged does not give the same "
            "bytes, so this cannot be trusted to write a longer one", which);
    free(back.p);
}

int mmo_speciescompose_moves(const char *bw_rom, const char *pt_rom,
                             const char *pkg,
                             void (*note)(void *ud, const char *line),
                             void *ud, char *err, size_t errcap)
{
    blob rom, pt, moves_arc, text_arc, tbl_arc, anim_arc, seq_arc, msg_arc;
    members g5moves, text, table, anims, seqs, msgs;
    bank g5names, g5descs, descs, names, upper, used;
    rules *r;
    char dtbl[1088], danim[1088], dseq[1088], dmsg[1088], line[192];
    int m, six = 0;
    jmp_buf jb;

    if (err != NULL && errcap > 0)
        err[0] = '\0';
    if (setjmp(jb) != 0)
        return -1;
    mmo_nitro_catch(&jb, err, errcap);

    if (bw_rom == NULL || bw_rom[0] == '\0')
        die("that fill needs a Black or White cartridge");
    if (pt_rom == NULL || pt_rom[0] == '\0')
        die("that fill needs your own Platinum cartridge too: the move table it "
            "grows, and the three answers no Gen 5 row can give, are read off "
            "yours");
    if (pkg == NULL || pkg[0] == '\0')
        die("that fill has no package to write into");

    if (note != NULL)
        note(ud, "Reading the moves off your cartridge...");
    rom = read_file(bw_rom);
    moves_arc = mmo_nitro_file(rom, SRC_MOVES, "that file",
                               "it is not a Black or White cartridge");
    g5moves = narc_members(moves_arc, SRC_MOVES);
    if ((int)g5moves.n <= MMO_PORTED_MOVE_LAST)
        die("that cartridge's move table holds %u entries and this fill needs "
            "%d", g5moves.n, MMO_PORTED_MOVE_LAST + 1);
    text_arc = mmo_nitro_file(rom, SRC_TEXT, "that file",
                              "it is not a Black or White cartridge");
    text = narc_members(text_arc, SRC_TEXT);
    if (text.n <= SRC_TEXT_MOVE_NAMES)
        die("that cartridge's text archive has no member %d",
            SRC_TEXT_MOVE_NAMES);
    g5names = g5_text(text.m[SRC_TEXT_MOVE_NAMES], "that cartridge's move names");
    g5descs = g5_text(text.m[SRC_TEXT_MOVE_DESCS],
                      "that cartridge's move descriptions");
    if ((int)g5names.n <= MMO_PORTED_MOVE_LAST
        || (int)g5descs.n <= MMO_PORTED_MOVE_LAST)
        die("that cartridge names %u moves and describes %u, and this fill "
            "needs %d of each", g5names.n, g5descs.n, MMO_PORTED_MOVE_LAST + 1);

    pt = read_file(pt_rom);
    tbl_arc = mmo_nitro_file(pt, DST_MOVE_TABLE, "that Platinum file",
                             "it is not a Platinum cartridge");
    anim_arc = mmo_nitro_file(pt, DST_MOVE_ANIM, "that Platinum file",
                              "it is not a Platinum cartridge");
    seq_arc = mmo_nitro_file(pt, DST_MOVE_SEQ, "that Platinum file",
                             "it is not a Platinum cartridge");
    msg_arc = mmo_nitro_file(pt, DST_MESSAGE, "that Platinum file",
                             "it is not a Platinum cartridge");
    table = narc_members(tbl_arc, DST_MOVE_TABLE);
    anims = narc_members(anim_arc, DST_MOVE_ANIM);
    seqs = narc_members(seq_arc, DST_MOVE_SEQ);
    msgs = narc_members(msg_arc, DST_MESSAGE);
    if (table.n != MOVE_TABLE_ROM_MEMBERS || anims.n != MOVE_ANIM_ROM_MEMBERS
        || seqs.n != MOVE_SEQ_ROM_MEMBERS)
        die("your Platinum holds %u move entries, %u animations and %u battle "
            "stubs, and this fill is built on %d, %d and %d", table.n, anims.n,
            seqs.n, MOVE_TABLE_ROM_MEMBERS, MOVE_ANIM_ROM_MEMBERS,
            MOVE_SEQ_ROM_MEMBERS);
    for (m = 0; m < (int)table.n; m++) {
        if (table.m[m].len != MOVE_ENTRY_BYTES)
            die("move %d is %u bytes in your Platinum's table, not %d", m,
                table.m[m].len, MOVE_ENTRY_BYTES);
    }
    if (msgs.n <= BANK_MOVE_UPPER)
        die("your Platinum's message archive has no bank %d", BANK_MOVE_UPPER);

    r = xmalloc(sizeof *r);
    rules_build(r, &table, &seqs);

    /*
     * THE SHARED RANGE IS THE ORACLE, as it is for the species tables: the 467
     * moves both games have are rebuilt out of Black and held against this
     * game's own entries, and the fill refuses whole unless they disagree in
     * exactly the ways Gen 5 is known to have changed them. A count that moves
     * in either direction is a decode that moved, not a game that did.
     */
    {
        static const struct { const char *name; int want; } expect[] = {
            { "power", MMO_PORTED_MOVE_DIFF_POWER },
            { "accuracy", MMO_PORTED_MOVE_DIFF_ACCURACY },
            { "pp", MMO_PORTED_MOVE_DIFF_PP },
            { "chance", MMO_PORTED_MOVE_DIFF_CHANCE },
            { "priority", MMO_PORTED_MOVE_DIFF_PRIORITY },
            { "effect", MMO_PORTED_MOVE_DIFF_EFFECT },
            { "range", MMO_PORTED_MOVE_DIFF_RANGE },
            { "type", MMO_PORTED_MOVE_DIFF_TYPE },
            { "class", MMO_PORTED_MOVE_DIFF_CLASS },
            { "contact", MMO_PORTED_MOVE_DIFF_FLAG_CONTACT },
            { "protect", MMO_PORTED_MOVE_DIFF_FLAG_PROTECT },
            { "magic coat", MMO_PORTED_MOVE_DIFF_FLAG_MAGIC_COAT },
            { "snatch", MMO_PORTED_MOVE_DIFF_FLAG_SNATCH },
            { "mirror move", MMO_PORTED_MOVE_DIFF_FLAG_MIRROR_MOVE }
        };
        int got[14];
        size_t k;

        memset(got, 0, sizeof got);
        for (m = 1; m <= MMO_PORTED_MOVE_SHARED; m++) {
            move g5, mine;
            u8 built[MOVE_ENTRY_BYTES];
            int i;

            move_gen5(g5moves.m[m].p, &g5);
            move_entry(r, &g5, r->own[m].flags, built);
            move_unpack(built, &mine);
            got[0] += mine.power != r->own[m].power;
            got[1] += mine.accuracy != r->own[m].accuracy;
            got[2] += mine.pp != r->own[m].pp;
            got[3] += mine.chance != r->own[m].chance;
            got[4] += mine.priority != r->own[m].priority;
            got[5] += mine.effect != r->own[m].effect;
            got[6] += mine.range != r->own[m].range;
            got[7] += mine.type != r->own[m].type;
            got[8] += mine.cls != r->own[m].cls;
            for (i = 0; i < 5; i++)
                got[9 + i] += ((mine.flags ^ r->own[m].flags)
                               >> FLAG_BITS[i][1]) & 1;
        }
        for (k = 0; k < sizeof expect / sizeof expect[0]; k++) {
            if (got[k] != expect[k].want)
                die("%s: %d of the moves both games have disagree with your "
                    "Platinum's table and %d were measured, so this decode has "
                    "moved; nothing written", expect[k].name, got[k],
                    expect[k].want);
        }
    }

    descs = msg_read(msgs.m[BANK_MOVE_DESCS], "the move description bank");
    names = msg_read(msgs.m[BANK_MOVE_NAMES], "the move name bank");
    upper = msg_read(msgs.m[BANK_MOVE_UPPER], "the upper-case move name bank");
    used = msg_read(msgs.m[BANK_USED_IN_BATTLE], "the attack message bank");
    if ((int)descs.n != MOVE_BANK_ENTRIES || (int)names.n != MOVE_BANK_ENTRIES
        || (int)upper.n != MOVE_BANK_ENTRIES)
        die("your Platinum's move banks hold %u, %u and %u entries and this "
            "fill is built on %d", descs.n, names.n, upper.n,
            MOVE_BANK_ENTRIES);
    bank_holds(&descs, msgs.m[BANK_MOVE_DESCS], BANK_MOVE_DESCS);
    bank_holds(&names, msgs.m[BANK_MOVE_NAMES], BANK_MOVE_NAMES);
    bank_holds(&upper, msgs.m[BANK_MOVE_UPPER], BANK_MOVE_UPPER);
    bank_holds(&used, msgs.m[BANK_USED_IN_BATTLE], BANK_USED_IN_BATTLE);

    snprintf(line, sizeof line, "Writing the %d moves your cartridge adds...",
             MMO_PORTED_MOVE_LAST + 1 - MMO_PORTED_MOVE_FIRST);
    if (note != NULL)
        note(ud, line);

    narc_dir(dtbl, sizeof dtbl, pkg, DST_MOVE_TABLE);
    narc_dir(danim, sizeof danim, pkg, DST_MOVE_ANIM);
    narc_dir(dseq, sizeof dseq, pkg, DST_MOVE_SEQ);
    narc_dir(dmsg, sizeof dmsg, pkg, DST_MESSAGE);

    /* The three banks grow together with the table, so a name and the entry it
     * names cannot be written by two different runs. */
    {
        msg *gdesc = xmalloc((size_t)(MMO_PORTED_MOVE_LAST + 1) * sizeof *gdesc);
        msg *gname = xmalloc((size_t)(MMO_PORTED_MOVE_LAST + 1) * sizeof *gname);
        msg *gupper = xmalloc((size_t)(MMO_PORTED_MOVE_LAST + 1) * sizeof *gupper);
        blob out;
        u32 i;

        for (i = 0; i < descs.n; i++) {
            gdesc[i] = descs.e[i];
            gname[i] = names.e[i];
            gupper[i] = upper.e[i];
        }
        for (m = MMO_PORTED_MOVE_FIRST; m <= MMO_PORTED_MOVE_LAST; m++) {
            int donor = MMO_PORTED_MOVE_ANIM[m - MMO_PORTED_MOVE_FIRST];
            u16 buf[512];
            u32 breaks[64], lines;
            move g5;
            u8 built[MOVE_ENTRY_BYTES];

            if (donor < 1 || donor > MMO_PORTED_MOVE_SHARED)
                die("move %d borrows animation %d, which is not one of this "
                    "game's own moves", m, donor);
            move_gen5(g5moves.m[m].p, &g5);
            move_entry(r, &g5, r->own[donor].flags, built);
            write_member(dtbl, m, built, MOVE_ENTRY_BYTES);
            write_member(danim, m, anims.m[donor].p, anims.m[donor].len);
            {
                move e;
                int stub;

                move_unpack(built, &e);
                stub = r->stub[e.effect];
                if (stub < 0)
                    stub = r->stub[EFFECT_HIT];
                if (stub < 0)
                    die("this game has no battle stub for effect %d and none "
                        "for a plain hit either", e.effect);
                write_member(dseq, m, seqs.m[stub].p, seqs.m[stub].len);
            }

            {
                u32 n = g5_text_copy(&g5descs.e[m], buf,
                                     sizeof buf / sizeof buf[0]);
                u32 loose_breaks[64], loose;

                lines = g5_wrap(buf, n, LINE_CHARS, breaks,
                                sizeof breaks / sizeof breaks[0]);
                if (lines > BOX_LINES) {
                    loose = g5_wrap(buf, n, LINE_CHARS_LOOSE, loose_breaks,
                                    sizeof loose_breaks / sizeof loose_breaks[0]);
                    if (loose <= BOX_LINES) {
                        memcpy(breaks, loose_breaks, sizeof breaks);
                        lines = loose;
                    } else {
                        six++;
                    }
                }
                g5_encode_lines(buf, n, breaks, lines, &gdesc[m], m, 0);
            }
            {
                u16 nbuf[64];
                u32 n = g5_text_copy(&g5names.e[m], nbuf,
                                     sizeof nbuf / sizeof nbuf[0]);

                if (n > (u32)MOVE_NAME_CHARS)
                    die("move %d is named with %u characters on that cartridge, "
                        "more than any name this game holds", m, n);
                g5_encode_lines(nbuf, n, NULL, 1, &gname[m], m, 0);
                g5_encode_lines(nbuf, n, NULL, 1, &gupper[m], m, 1);
            }
        }
        free(descs.e);
        free(names.e);
        free(upper.e);
        descs.e = gdesc;
        names.e = gname;
        upper.e = gupper;
        descs.n = names.n = upper.n = (u32)MMO_PORTED_MOVE_LAST + 1;

        out = msg_write(&descs);
        write_member(dmsg, BANK_MOVE_DESCS, out.p, out.len);
        free(out.p);
        out = msg_write(&names);
        write_member(dmsg, BANK_MOVE_NAMES, out.p, out.len);
        free(out.p);
        out = msg_write(&upper);
        write_member(dmsg, BANK_MOVE_UPPER, out.p, out.len);
        free(out.p);
        grow_used_in_battle(&used, &names);
        out = msg_write(&used);
        write_member(dmsg, BANK_USED_IN_BATTLE, out.p, out.len);
        free(out.p);
    }

    if (note != NULL) {
        snprintf(line, sizeof line, "%d moves written; %d descriptions needed a "
                 "sixth line", MMO_PORTED_MOVE_LAST + 1 - MMO_PORTED_MOVE_FIRST,
                 six);
        note(ud, line);
    }

    bank_free(&descs);
    bank_free(&names);
    bank_free(&upper);
    bank_free(&used);
    bank_free(&g5names);
    bank_free(&g5descs);
    free(r);
    free(rom.p);
    free(pt.p);
    free(moves_arc.p);
    free(text_arc.p);
    free(tbl_arc.p);
    free(anim_arc.p);
    free(seq_arc.p);
    free(msg_arc.p);
    free(g5moves.m);
    free(text.m);
    free(table.m);
    free(anims.m);
    free(seqs.m);
    free(msgs.m);
    mmo_nitro_catch(NULL, NULL, 0);
    return 0;
}


/* --------------------------------------------------------------- abilities */
/*
 * THE 41 ABILITIES the same cartridge adds, which are three message banks.
 *
 * The tables above have written a Gen 5 ability id into every synthesised
 * species entry since the species port landed, and an ability id is an index
 * into three banks that end at Bad Dreams, 123 -- so every summary screen, box
 * panel and battle line that named one was reading past the end of them.
 *
 * GEN 5 APPENDED RATHER THAN RENUMBERING, and the 123 abilities both games name
 * are the whole proof: every one of them comes off the cartridge spelling this
 * game's own entry character for character. A shift of one slot would break all
 * 123 at once, which makes this a stronger oracle than a handful of spot checks
 * -- and it is measured on the player's own two cartridges rather than carried.
 *
 * THE UPPER CASE BANK IS A RULE, MEASURED. This game keeps names twice, title
 * case and upper, and Black keeps the same pair; over the shared range this
 * game's upper entry is its title one upper-cased, so the fill carries Black's
 * own upper bank rather than deriving one and hoping.
 *
 * Mirrors tools/portabilities.py.
 */
#define SRC_TEXT_ABILITY_NAMES  182
#define SRC_TEXT_ABILITY_DESCS  183
#define SRC_TEXT_ABILITY_UPPER  285
#define BANK_ABILITY_NAMES      610
#define BANK_ABILITY_UPPER      611
#define BANK_ABILITY_DESCS      612
#define ABILITY_BANK_ENTRIES    124
#define ABILITY_FIRST           124
#define ABILITY_LAST            164
#define ABILITY_LINE_CHARS      26   /* this game's box, over its own 124 */
#define ABILITY_BOX_LINES       2
#define ABILITY_NAME_CHARS      12

int mmo_speciescompose_abilities(const char *bw_rom, const char *pt_rom,
                                 const char *pkg,
                                 void (*note)(void *ud, const char *line),
                                 void *ud, char *err, size_t errcap)
{
    blob rom, pt, text_arc, msg_arc;
    members text, msgs;
    bank g5names, g5uppers, g5descs, names, upper, descs;
    char dmsg[1088], line[192];
    int a, wide = 0;
    jmp_buf jb;

    if (err != NULL && errcap > 0)
        err[0] = '\0';
    if (setjmp(jb) != 0)
        return -1;
    mmo_nitro_catch(&jb, err, errcap);

    if (bw_rom == NULL || bw_rom[0] == '\0')
        die("that fill needs a Black or White cartridge");
    if (pt_rom == NULL || pt_rom[0] == '\0')
        die("that fill needs your own Platinum cartridge too: the ability banks "
            "it grows are this game's own");
    if (pkg == NULL || pkg[0] == '\0')
        die("that fill has no package to write into");

    rom = read_file(bw_rom);
    text_arc = mmo_nitro_file(rom, SRC_TEXT, "that file",
                              "it is not a Black or White cartridge");
    text = narc_members(text_arc, SRC_TEXT);
    if (text.n <= SRC_TEXT_ABILITY_UPPER)
        die("that cartridge's text archive has no member %d",
            SRC_TEXT_ABILITY_UPPER);
    g5names = g5_text(text.m[SRC_TEXT_ABILITY_NAMES],
                      "that cartridge's ability names");
    g5uppers = g5_text(text.m[SRC_TEXT_ABILITY_UPPER],
                       "that cartridge's upper case ability names");
    g5descs = g5_text(text.m[SRC_TEXT_ABILITY_DESCS],
                      "that cartridge's ability descriptions");
    if ((int)g5names.n <= ABILITY_LAST || (int)g5uppers.n <= ABILITY_LAST
        || (int)g5descs.n <= ABILITY_LAST)
        die("that cartridge names %u abilities and this fill needs %d",
            g5names.n, ABILITY_LAST + 1);

    pt = read_file(pt_rom);
    msg_arc = mmo_nitro_file(pt, DST_MESSAGE, "that Platinum file",
                             "it is not a Platinum cartridge");
    msgs = narc_members(msg_arc, DST_MESSAGE);
    if (msgs.n <= BANK_ABILITY_DESCS)
        die("your Platinum's message archive has no bank %d",
            BANK_ABILITY_DESCS);
    names = msg_read(msgs.m[BANK_ABILITY_NAMES], "the ability name bank");
    upper = msg_read(msgs.m[BANK_ABILITY_UPPER],
                     "the upper case ability name bank");
    descs = msg_read(msgs.m[BANK_ABILITY_DESCS], "the ability description bank");
    if ((int)names.n != ABILITY_BANK_ENTRIES
        || (int)upper.n != ABILITY_BANK_ENTRIES
        || (int)descs.n != ABILITY_BANK_ENTRIES)
        die("your Platinum's ability banks hold %u, %u and %u entries and this "
            "fill is built on %d", names.n, upper.n, descs.n,
            ABILITY_BANK_ENTRIES);
    bank_holds(&names, msgs.m[BANK_ABILITY_NAMES], BANK_ABILITY_NAMES);
    bank_holds(&upper, msgs.m[BANK_ABILITY_UPPER], BANK_ABILITY_UPPER);
    bank_holds(&descs, msgs.m[BANK_ABILITY_DESCS], BANK_ABILITY_DESCS);

    /*
     * THE NUMBERING, on every id both games have. Black's name is encoded
     * through this client's own charmap and held against the entry already in
     * the bank, so one comparison answers two questions: that the two games
     * number their abilities the same way, and that the charmap this fill will
     * write the other 41 through is the one this game was written with.
     */
    for (a = 1; a < ABILITY_FIRST; a++) {
        u16 buf[64];
        u32 n = g5_text_copy(&g5names.e[a], buf, sizeof buf / sizeof buf[0]);
        msg mine, theirs;

        g5_encode_lines(buf, n, NULL, 1, &mine, a, 0);
        n = g5_text_copy(&g5uppers.e[a], buf, sizeof buf / sizeof buf[0]);
        g5_encode_lines(buf, n, NULL, 1, &theirs, a, 0);
        if (mine.n != names.e[a].n
            || memcmp(mine.c, names.e[a].c, mine.n * sizeof *mine.c) != 0)
            die("ability %d is not spelled the same on your two cartridges, so "
                "they do not number abilities the same way; nothing written", a);
        /* And this game's upper case entry is that name upper-cased, which is
         * the rule that lets the fill carry Black's own upper bank. */
        if (theirs.n != upper.e[a].n
            || memcmp(theirs.c, upper.e[a].c, theirs.n * sizeof *theirs.c) != 0)
            die("ability %d's upper case name is not the rule this fill "
                "carries; nothing written", a);
        free(mine.c);
        free(theirs.c);
    }

    if (note != NULL)
        note(ud, "Writing the abilities your cartridge adds...");
    narc_dir(dmsg, sizeof dmsg, pkg, DST_MESSAGE);
    {
        u32 count = (u32)(ABILITY_LAST + 1 - ABILITY_FIRST);
        msg *gname = xmalloc((size_t)(ABILITY_LAST + 1) * sizeof *gname);
        msg *gupper = xmalloc((size_t)(ABILITY_LAST + 1) * sizeof *gupper);
        msg *gdesc = xmalloc((size_t)(ABILITY_LAST + 1) * sizeof *gdesc);
        blob out;
        u32 i;

        for (i = 0; i < names.n; i++) {
            gname[i] = names.e[i];
            gupper[i] = upper.e[i];
            gdesc[i] = descs.e[i];
        }
        for (a = ABILITY_FIRST; a <= ABILITY_LAST; a++) {
            u16 buf[512];
            u32 breaks[8], lines, n;

            n = g5_text_copy(&g5names.e[a], buf, sizeof buf / sizeof buf[0]);
            if (n > (u32)ABILITY_NAME_CHARS)
                die("ability %d is named with %u characters on that cartridge, "
                    "more than any name this game holds", a, n);
            g5_encode_lines(buf, n, NULL, 1, &gname[a], a, 0);
            n = g5_text_copy(&g5uppers.e[a], buf, sizeof buf / sizeof buf[0]);
            g5_encode_lines(buf, n, NULL, 1, &gupper[a], a, 0);
            n = g5_text_copy(&g5descs.e[a], buf, sizeof buf / sizeof buf[0]);
            lines = g5_wrap(buf, n, ABILITY_LINE_CHARS, breaks,
                            sizeof breaks / sizeof breaks[0]);
            if (lines > ABILITY_BOX_LINES)
                wide++;
            g5_encode_lines(buf, n, breaks, lines, &gdesc[a], a, 0);
        }
        free(names.e);
        free(upper.e);
        free(descs.e);
        names.e = gname;
        upper.e = gupper;
        descs.e = gdesc;
        names.n = upper.n = descs.n = (u32)ABILITY_LAST + 1;

        out = msg_write(&names);
        write_member(dmsg, BANK_ABILITY_NAMES, out.p, out.len);
        free(out.p);
        out = msg_write(&upper);
        write_member(dmsg, BANK_ABILITY_UPPER, out.p, out.len);
        free(out.p);
        out = msg_write(&descs);
        write_member(dmsg, BANK_ABILITY_DESCS, out.p, out.len);
        free(out.p);
        if (note != NULL) {
            snprintf(line, sizeof line, "%u abilities written; %d descriptions "
                     "needed a third line", count, wide);
            note(ud, line);
        }
    }

    bank_free(&names);
    bank_free(&upper);
    bank_free(&descs);
    bank_free(&g5names);
    bank_free(&g5uppers);
    bank_free(&g5descs);
    free(rom.p);
    free(pt.p);
    free(text_arc.p);
    free(msg_arc.p);
    free(text.m);
    free(msgs.m);
    mmo_nitro_catch(NULL, NULL, 0);
    return 0;
}

/* --------------------------------------------------------------- the pokedex
 *
 * The six things a dex page is drawn from, and tools/portdex.py is where every
 * one of them is argued for. This is the same fill in C, because a player has
 * no Python and no checkout: the two are held byte for byte against each other
 * by tests/import_test.sh, which is the only thing that keeps them one fill.
 */
#define SRC_TEXT_DEX_HEIGHT    245
#define SRC_TEXT_DEX_WEIGHT    268
#define SRC_TEXT_DEX_CATEGORY  260
#define SRC_TEXT_DEX_ENTRY     235
#define DST_ZUKAN  "application/zukanlist/zkn_data/zukan_data.narc"
#define ZUKAN_HEIGHT_MEMBER 0
#define ZUKAN_WEIGHT_MEMBER 1
/* NUMSTATFILES + PDSI_NATIONAL in pokedex_sort.c: the order the dex screen
 * walks. PokedexFromNARC takes the length from the member's own size, so
 * growing the member is the whole of growing the list. */
#define ZUKAN_NATIONAL_MEMBER 11
#define ZUKAN_NATIONAL_ROWS   493
#define BANK_DEX_ENTRY     706
#define BANK_DEX_WEIGHT    707
#define BANK_DEX_HEIGHT    709
#define BANK_DEX_CATEGORY  711
#define DEX_BANK_ENTRIES   494
#define DEX_ZUKAN_ROWS     494
#define DEX_HEIGHT_AT      36     /* on Black's 60-byte personal row */
#define DEX_WEIGHT_AT      38
#define DEX_HEIGHT_FIELD   7      /* this game's own field widths, in glyphs */
#define DEX_WEIGHT_FIELD   11
#define DEX_ENTRY_WIDTH_PX 240    /* RenderDexEntry centres below this */
#define DEX_ENTRY_LINES    3
#define DEX_THIN_SPACE     0x2009
#define DEX_RIGHT_QUOTE    0x201D

/* The inverse of engine_species over the run this fill writes: the species to
 * read on Black for an engine id, or -1 for an id the fill does not serve.
 * 494 and 495 are this game's own eggs and get nothing; Victini and Snivy are
 * read at Black's 494 and 495 and written at 650 and 651. */
static int mmo_dex_source_species(int engine_id)
{
    if (engine_id == MMO_PORTED_VICTINI_ENGINE_ID)
        return MMO_PORTED_EGG_ID;
    if (engine_id == MMO_PORTED_SNIVY_ENGINE_ID)
        return MMO_PORTED_BAD_EGG_ID;
    if (engine_id > MMO_PORTED_BAD_EGG_ID && engine_id <= MMO_PORTED_LAST)
        return engine_id;
    return -1;
}

/* g5_text_copy, with runs of spaces collapsed and the ends trimmed.
 *
 * Gen 5's own line break becomes a space, and where the cartridge put a space
 * in front of one that leaves two. The wrap below fills greedily on WORDS, so
 * two spaces between two words is a word gap that measures one glyph wider than
 * the same gap elsewhere, and one entry in 156 broke a line a word early
 * because of it. tools/portdex.py never sees this: Python's split() collapses
 * the run before it measures anything. Only the dex text goes through here, so
 * the move and ability fills keep the bytes they were proven on.
 */
static u32 dex_text_copy(const msg *from, u16 *text, u32 cap)
{
    u16 raw[512];
    u32 n = g5_text_copy(from, raw, sizeof raw / sizeof raw[0]);
    u32 at = 0, i;

    for (i = 0; i < n && at < cap; i++) {
        if (raw[i] == ' ' && (at == 0 || text[at - 1] == ' '))
            continue;
        text[at++] = raw[i];
    }
    while (at > 0 && text[at - 1] == ' ')
        at--;
    return at;
}

/* How wide this run is in the font the entry is drawn with. The widths are
 * indexed by charcode, so the run is converted first; a character this game has
 * no glyph for is refused by the encoder later and counted as nothing here. */
static u32 dex_px(const u16 *text, u32 from, u32 to)
{
    mmo_charcode codes[512];
    u8 utf16[512 * 2];
    mmo_charcode_result r;
    u32 len = 0, i, px = 0;

    while (to > from && text[to - 1] == ' ')
        to--;
    for (i = from; i < to && len < 511; i++) {
        utf16[len * 2] = (u8)text[i];
        utf16[len * 2 + 1] = (u8)(text[i] >> 8);
        len++;
    }
    r = mmo_utf16le_to_charcode(utf16, len * 2, codes,
                                sizeof codes / sizeof codes[0]);
    for (i = 0; i < (u32)r.written; i++) {
        if (codes[i] < MMO_DEXFONT_GLYPHS)
            px += MMO_DEXFONT_WIDTH[codes[i]];
    }
    return px;
}

/* g5_wrap, measured in pixels instead of characters. Same greedy rule on the
 * same words, so the only difference between the two is what "too long" means,
 * and for a variable width font in a 240 px box it is this one. */
static u32 dex_wrap(const u16 *text, u32 n, u32 *breaks, u32 bcap)
{
    u32 lines = 1, i, line_from = 0, word_start = 0;
    int in_word = 0;

    for (i = 0; i <= n; i++) {
        int space = i == n || text[i] == ' ';

        if (!space) {
            if (!in_word) {
                in_word = 1;
                word_start = i;
            }
            continue;
        }
        if (!in_word)
            continue;
        in_word = 0;
        if (word_start == line_from)
            continue;                    /* the line's first word always fits */
        if (dex_px(text, line_from, i) > DEX_ENTRY_WIDTH_PX) {
            if (lines - 1 < bcap)
                breaks[lines - 1] = word_start;
            lines++;
            line_from = word_start;
        }
    }
    return lines;
}

/* Black's height or weight string as this game writes the same value: the
 * ASCII quotes swapped for the typographic pair the charmap draws, and thin
 * spaces in front of it until the field is full. */
static void dex_restyle(const u16 *text, u32 n, int field, msg *out, int species)
{
    u16 buf[64];
    u32 at = 0, i;

    if (n > (u32)field)
        die("species %d's height or weight is %u glyphs on that cartridge and "
            "this game's field is %d", species, n, field);
    for (i = n; i < (u32)field; i++)
        buf[at++] = DEX_THIN_SPACE;
    for (i = 0; i < n; i++) {
        u16 ch = text[i];

        if (ch == '"')
            ch = DEX_RIGHT_QUOTE;
        buf[at++] = ch;
    }
    g5_encode_lines(buf, at, NULL, 1, out, species, 0);
}

/* One int array of the Pokedex data archive, grown and filled. */
static blob dex_numbers(const u8 *member, const members *personal, int at_off,
                        int last)
{
    blob out;
    int i;

    out.len = (u32)(last + 1) * 4;
    out.p = xmalloc(out.len);
    memset(out.p, 0, out.len);
    memcpy(out.p, member, (size_t)DEX_ZUKAN_ROWS * 4);
    for (i = 0; i <= last; i++) {
        int species = mmo_dex_source_species(i);

        if (species < 0)
            continue;
        if ((u32)species >= personal->n)
            die("that cartridge's personal archive has no row %d", species);
        {
            const u8 *row = personal->m[species].p;
            u16 v = (u16)(row[at_off] | (row[at_off + 1] << 8));

            out.p[i * 4 + 0] = (u8)v;
            out.p[i * 4 + 1] = (u8)(v >> 8);
            out.p[i * 4 + 2] = 0;
            out.p[i * 4 + 3] = 0;
        }
    }
    return out;
}

/* ------------------------------------------------------- the 45 sort lists
 *
 * The dex search screen's own lists: alphabetical, the four stat orders, nine
 * letter groups, seventeen types and fourteen body shapes, at NUMSTATFILES plus
 * the PDSI index. Every one is rebuilt WHOLE rather than appended to, because a
 * sorted list with rows stuck on the end is not sorted; tools/portdex.py holds
 * each rule to the member this game ships by rebuilding it from this game's own
 * 493 alone.
 *
 * The rules, all measured rather than assumed: the name sort is on the DECODED
 * text and not on charcodes (the hyphen in HO-OH sorts before a letter, which it
 * does not in charcode order, so the names are compared as UTF-8); a stat sort
 * breaks ties by species number; a letter group is filtered then sorted by name;
 * a type or shape list is in species order. The type buttons skip the unused ???
 * this game numbers 9, so everything from Fire up is one higher on its side.
 */
#define SORT_ALPHABETICAL 13
#define SORT_HEAVIEST     14
#define SORT_LIGHTEST     15
#define SORT_TALLEST      16
#define SORT_SMALLEST     17
#define SORT_LETTER_FIRST 18
#define LETTER_GROUPS     9
#define SORT_TYPE_FIRST   27
#define TYPE_LISTS        17
#define TYPE_MYSTERY      9
#define SORT_SHAPE_FIRST  44
#define SHAPE_LISTS       14
/* A ported species has no body shape anywhere: not in Black's personal entry
 * (no byte in the 60 reproduces this game's partition, swept) and in no Gen 5
 * table this fill can read. The owner's call is the engine's default for a value
 * that does not exist, which is 0. A default, marked as one. */
#define SHAPE_DEFAULT     0
/* The size comparison screen's eight arrays, one short a species: where the
 * trainer and the animal stand and how big each is drawn, for a male and a
 * female trainer. Gen 5 has no such screen and none of the eight is a function
 * of the height (measured), so a ported species borrows the row of the species
 * this game already draws at the nearest height, ties to the lower id. Leaving
 * them zero draws nothing at all, on a screen the list now reaches. */
#define COMPARISON_FIRST  3
#define COMPARISON_LISTS  8
#define DEX_TYPE1_AT      6
#define DEX_TYPE2_AT      7
#define DEX_NAME_CHARS    16

static const char *const DEX_LETTER_GROUPS[LETTER_GROUPS] = {
    "ABC", "DEF", "GHI", "JKL", "MNO", "PQR", "STU", "VWX", "YZ"
};

typedef struct {
    int species;
    /* The number this species is shown under, which is what every list orders
     * by: the species itself for all but Victini and Snivy, who are national
     * 494 and 495 and carry 650 and 651 in here. */
    int national;
    char name[DEX_NAME_CHARS * 4];
    int height;
    int weight;
    int type1;
    int type2;
    int shape;
} dex_fact;

/* Defined with the name-bank fill further down; the sort key is the entry that
 * fill produces, so this reaches forward to it rather than spelling the rule
 * out a second time. */
static void encode_name(const msg *from, msg *out, int species);

static u16 struct_u16(const u8 *p, int at)
{
    return (u16)(p[at] | (p[at + 1] << 8));
}

static int dex_cmp_name(const void *a, const void *b)
{
    const dex_fact *x = a, *y = b;
    int c = strcmp(x->name, y->name);

    return c != 0 ? c : x->national - y->national;
}

static int dex_cmp_species(const void *a, const void *b)
{
    return ((const dex_fact *)a)->national - ((const dex_fact *)b)->national;
}

static int dex_cmp_heavy(const void *a, const void *b)
{
    const dex_fact *x = a, *y = b;

    return x->weight != y->weight ? y->weight - x->weight : x->national - y->national;
}

static int dex_cmp_light(const void *a, const void *b)
{
    const dex_fact *x = a, *y = b;

    return x->weight != y->weight ? x->weight - y->weight : x->national - y->national;
}

static int dex_cmp_tall(const void *a, const void *b)
{
    const dex_fact *x = a, *y = b;

    return x->height != y->height ? y->height - x->height : x->national - y->national;
}

static int dex_cmp_small(const void *a, const void *b)
{
    const dex_fact *x = a, *y = b;

    return x->height != y->height ? x->height - y->height : x->national - y->national;
}

/* One list out of the facts, filtered and ordered, written as u16. */
static void dex_write_list(const char *dir, int member, const dex_fact *facts,
                           int n, int (*keep)(const dex_fact *, int), int arg,
                           int (*order)(const void *, const void *))
{
    dex_fact *pool = xmalloc((size_t)n * sizeof *pool);
    u8 *out;
    int i, k = 0;

    for (i = 0; i < n; i++) {
        if (keep == NULL || keep(&facts[i], arg))
            pool[k++] = facts[i];
    }
    qsort(pool, (size_t)k, sizeof *pool, order);
    out = xmalloc((size_t)k * 2);
    for (i = 0; i < k; i++) {
        out[i * 2] = (u8)pool[i].species;
        out[i * 2 + 1] = (u8)(pool[i].species >> 8);
    }
    write_member(dir, member, out, (u32)k * 2);
    free(out);
    free(pool);
}

static int dex_keep_all(const dex_fact *f, int arg)
{
    (void)f;
    (void)arg;
    return 1;
}

static int dex_keep_letter(const dex_fact *f, int group)
{
    return f->name[0] != '\0'
        && strchr(DEX_LETTER_GROUPS[group], f->name[0]) != NULL;
}

static int dex_keep_type(const dex_fact *f, int want)
{
    return f->type1 == want || f->type2 == want;
}

static int dex_keep_shape(const dex_fact *f, int shape)
{
    return f->shape == shape;
}

/* One species' name as UTF-8, which is what the sort compares. */
static void dex_name_utf8(const msg *entry, char *out, size_t cap)
{
    mmo_charcode codes[DEX_NAME_CHARS * 2];
    u32 n = 0, i;

    out[0] = '\0';
    for (i = 0; i + 1 < entry->n && n < (u32)(DEX_NAME_CHARS * 2 - 1); i++) {
        if (entry->c[i] != 0)
            codes[n++] = entry->c[i];
    }
    codes[n] = MMO_CHAR_EOS;
    mmo_charcode_to_utf8(codes, out, cap);
}

int mmo_speciescompose_pokedex(const char *bw_rom, const char *pt_rom,
                               const char *pkg,
                               void (*note)(void *ud, const char *line),
                               void *ud, char *err, size_t errcap)
{
    blob rom, pt, text_arc, msg_arc, zukan_arc, out;
    members text, msgs, zukan, personal, pers_arc_members;
    blob pers_arc;
    bank g5h, g5w, g5c, g5e, height, weight, category, entry;
    char dmsg[1088], dzk[1088], line[192];
    int i, last = MMO_PORTED_SNIVY_ENGINE_ID;
    jmp_buf jb;

    if (err != NULL && errcap > 0)
        err[0] = '\0';
    if (setjmp(jb) != 0)
        return -1;
    mmo_nitro_catch(&jb, err, errcap);

    if (bw_rom == NULL || bw_rom[0] == '\0')
        die("that fill needs a Black or White cartridge");
    if (pt_rom == NULL || pt_rom[0] == '\0')
        die("that fill needs your own Platinum cartridge too: the Pokedex banks "
            "it grows are this game's own");
    if (pkg == NULL || pkg[0] == '\0')
        die("that fill has no package to write into");

    rom = read_file(bw_rom);
    text_arc = mmo_nitro_file(rom, SRC_TEXT, "that file",
                              "it is not a Black or White cartridge");
    text = narc_members(text_arc, SRC_TEXT);
    if (text.n <= SRC_TEXT_DEX_WEIGHT)
        die("that cartridge's text archive has no member %d",
            SRC_TEXT_DEX_WEIGHT);
    g5h = g5_text(text.m[SRC_TEXT_DEX_HEIGHT], "that cartridge's heights");
    g5w = g5_text(text.m[SRC_TEXT_DEX_WEIGHT], "that cartridge's weights");
    g5c = g5_text(text.m[SRC_TEXT_DEX_CATEGORY], "that cartridge's categories");
    g5e = g5_text(text.m[SRC_TEXT_DEX_ENTRY], "that cartridge's dex entries");
    pers_arc = mmo_nitro_file(rom, SRC_PERSONAL, "that file",
                              "it is not a Black or White cartridge");
    pers_arc_members = narc_members(pers_arc, SRC_PERSONAL);
    personal = pers_arc_members;

    pt = read_file(pt_rom);
    msg_arc = mmo_nitro_file(pt, DST_MESSAGE, "that Platinum file",
                             "it is not a Platinum cartridge");
    zukan_arc = mmo_nitro_file(pt, DST_ZUKAN, "that Platinum file",
                               "it is not a Platinum cartridge");
    msgs = narc_members(msg_arc, DST_MESSAGE);
    zukan = narc_members(zukan_arc, DST_ZUKAN);
    if (msgs.n <= BANK_DEX_CATEGORY)
        die("your Platinum's message archive has no bank %d", BANK_DEX_CATEGORY);
    if (zukan.n <= ZUKAN_WEIGHT_MEMBER
        || zukan.m[ZUKAN_HEIGHT_MEMBER].len != DEX_ZUKAN_ROWS * 4
        || zukan.m[ZUKAN_WEIGHT_MEMBER].len != DEX_ZUKAN_ROWS * 4)
        die("your Platinum's Pokedex data archive is not the shape this fill is "
            "built on");
    height = msg_read(msgs.m[BANK_DEX_HEIGHT], "the height bank");
    weight = msg_read(msgs.m[BANK_DEX_WEIGHT], "the weight bank");
    category = msg_read(msgs.m[BANK_DEX_CATEGORY], "the category bank");
    entry = msg_read(msgs.m[BANK_DEX_ENTRY], "the dex entry bank");
    if ((int)height.n != DEX_BANK_ENTRIES || (int)weight.n != DEX_BANK_ENTRIES
        || (int)category.n != DEX_BANK_ENTRIES || (int)entry.n != DEX_BANK_ENTRIES)
        die("your Platinum's Pokedex banks hold %u, %u, %u and %u entries and "
            "this fill is built on %d", height.n, weight.n, category.n, entry.n,
            DEX_BANK_ENTRIES);
    bank_holds(&height, msgs.m[BANK_DEX_HEIGHT], BANK_DEX_HEIGHT);
    bank_holds(&weight, msgs.m[BANK_DEX_WEIGHT], BANK_DEX_WEIGHT);
    bank_holds(&category, msgs.m[BANK_DEX_CATEGORY], BANK_DEX_CATEGORY);
    bank_holds(&entry, msgs.m[BANK_DEX_ENTRY], BANK_DEX_ENTRY);

    if (note != NULL)
        note(ud, "Writing the Pokedex entries your cartridge adds...");
    narc_dir(dmsg, sizeof dmsg, pkg, DST_MESSAGE);
    narc_dir(dzk, sizeof dzk, pkg, DST_ZUKAN);

    out = dex_numbers(zukan.m[ZUKAN_HEIGHT_MEMBER].p, &personal, DEX_HEIGHT_AT, last);
    write_member(dzk, ZUKAN_HEIGHT_MEMBER, out.p, out.len);
    free(out.p);
    out = dex_numbers(zukan.m[ZUKAN_WEIGHT_MEMBER].p, &personal, DEX_WEIGHT_AT, last);
    write_member(dzk, ZUKAN_WEIGHT_MEMBER, out.p, out.len);
    free(out.p);

    /* And the order the screen walks. The ported species go on in NATIONAL
     * order, which is not the order they are stored in: Victini and Snivy are
     * national 494 and 495 and come straight after this game's own 493, even
     * though the ids they carry in here are past Genesect. */
    if (zukan.n <= ZUKAN_NATIONAL_MEMBER
        || zukan.m[ZUKAN_NATIONAL_MEMBER].len != ZUKAN_NATIONAL_ROWS * 2)
        die("your Platinum's national dex list is %u bytes and this fill is "
            "built on %d", zukan.m[ZUKAN_NATIONAL_MEMBER].len,
            ZUKAN_NATIONAL_ROWS * 2);
    {
        int ported = 0, k;
        u32 n;

        for (k = 0; k <= last; k++) {
            if (mmo_dex_source_species(k) >= 0)
                ported++;
        }
        n = (u32)(ZUKAN_NATIONAL_ROWS + ported);
        out.len = n * 2;
        out.p = xmalloc(out.len);
        memcpy(out.p, zukan.m[ZUKAN_NATIONAL_MEMBER].p, ZUKAN_NATIONAL_ROWS * 2);
        n = ZUKAN_NATIONAL_ROWS;
        out.p[n * 2] = (u8)MMO_PORTED_VICTINI_ENGINE_ID;
        out.p[n * 2 + 1] = (u8)(MMO_PORTED_VICTINI_ENGINE_ID >> 8);
        n++;
        out.p[n * 2] = (u8)MMO_PORTED_SNIVY_ENGINE_ID;
        out.p[n * 2 + 1] = (u8)(MMO_PORTED_SNIVY_ENGINE_ID >> 8);
        n++;
        for (k = MMO_PORTED_BAD_EGG_ID + 1; k <= MMO_PORTED_LAST; k++) {
            out.p[n * 2] = (u8)k;
            out.p[n * 2 + 1] = (u8)(k >> 8);
            n++;
        }
        write_member(dzk, ZUKAN_NATIONAL_MEMBER, out.p, out.len);
        free(out.p);
    }

    /* The size comparison rows, borrowed from the nearest height. */
    {
        int index, k, sp;

        for (index = 0; index < COMPARISON_LISTS; index++) {
            const blob *src = &zukan.m[COMPARISON_FIRST + index];
            u32 n = (u32)(last + 1);

            if (src->len != (u32)DEX_ZUKAN_ROWS * 2)
                die("your Platinum's comparison member %d is %u bytes and this "
                    "fill is built on %d", COMPARISON_FIRST + index, src->len,
                    DEX_ZUKAN_ROWS * 2);
            out.len = n * 2;
            out.p = xmalloc(out.len);
            memset(out.p, 0, out.len);
            memcpy(out.p, src->p, src->len);
            for (sp = 0; sp <= last; sp++) {
                int species = mmo_dex_source_species(sp);
                int want, best = 1, bestd = -1;

                if (species < 0)
                    continue;
                want = (int)struct_u16(personal.m[species].p, DEX_HEIGHT_AT);
                for (k = 1; k < DEX_ZUKAN_ROWS; k++) {
                    int mine = (int)(zukan.m[ZUKAN_HEIGHT_MEMBER].p[k * 4]
                        | (zukan.m[ZUKAN_HEIGHT_MEMBER].p[k * 4 + 1] << 8));
                    int d = mine > want ? mine - want : want - mine;

                    if (bestd < 0 || d < bestd) {
                        bestd = d;
                        best = k;
                    }
                }
                out.p[sp * 2] = src->p[best * 2];
                out.p[sp * 2 + 1] = src->p[best * 2 + 1];
            }
            write_member(dzk, COMPARISON_FIRST + index, out.p, out.len);
            free(out.p);
        }
    }

    /* And the 45 sort and filter lists over exactly the species that list now
     * names, rebuilt whole. */
    {
        blob pt_pers_arc = mmo_nitro_file(pt, DST_PERSONAL, "that Platinum file",
                                          "it is not a Platinum cartridge");
        members pt_pers = narc_members(pt_pers_arc, DST_PERSONAL);
        bank ptnames = msg_read(msgs.m[BANK_NAMES], "the species name bank");
        bank g5names = g5_text(text.m[SRC_TEXT_NAMES], "that cartridge's names");
        dex_fact *facts = xmalloc((size_t)(ZUKAN_NATIONAL_ROWS + 256) * sizeof *facts);
        int n = 0, k, sp;

        for (sp = 1; sp <= ZUKAN_NATIONAL_ROWS; sp++) {
            dex_fact *f = &facts[n++];

            f->species = sp;
            f->national = sp;
            dex_name_utf8(&ptnames.e[sp], f->name, sizeof f->name);
            f->height = (int)(zukan.m[ZUKAN_HEIGHT_MEMBER].p[sp * 4]
                | (zukan.m[ZUKAN_HEIGHT_MEMBER].p[sp * 4 + 1] << 8));
            f->weight = (int)(zukan.m[ZUKAN_WEIGHT_MEMBER].p[sp * 4]
                | (zukan.m[ZUKAN_WEIGHT_MEMBER].p[sp * 4 + 1] << 8));
            f->type1 = pt_pers.m[sp].p[DEX_TYPE1_AT];
            f->type2 = pt_pers.m[sp].p[DEX_TYPE2_AT];
            f->shape = SHAPE_DEFAULT;
        }
        /* This game's own shapes, read back off the lists that are the only
         * place it states them. */
        for (k = 0; k < SHAPE_LISTS; k++) {
            const blob *m = &zukan.m[SORT_SHAPE_FIRST + k];
            u32 q;

            for (q = 0; q + 1 < m->len; q += 2) {
                int id = m->p[q] | (m->p[q + 1] << 8);

                if (id >= 1 && id <= ZUKAN_NATIONAL_ROWS)
                    facts[id - 1].shape = k;
            }
        }
        for (sp = 0; sp <= last; sp++) {
            int species = mmo_dex_source_species(sp);
            dex_fact *f;

            if (species < 0)
                continue;
            f = &facts[n++];
            f->species = sp;
            /* mmo_dex_source_species already IS this translation: the
             * species to read on Black for an engine id is that species'
             * national number. The launcher does not link species_port.c. */
            f->national = species;
            /* Through encode_name, so the sort key is the entry the name bank
             * will actually hold: uppercased, and in this game's charcodes
             * rather than the cartridge's. Black spells them Accelgor and this
             * game spells every species ACCELGOR. */
            {
                msg named;

                encode_name(&g5names.e[species], &named, species);
                dex_name_utf8(&named, f->name, sizeof f->name);
                free(named.c);
            }
            f->height = (int)struct_u16(personal.m[species].p, DEX_HEIGHT_AT);
            f->weight = (int)struct_u16(personal.m[species].p, DEX_WEIGHT_AT);
            f->type1 = server_type(personal.m[species].p[DEX_TYPE1_AT]);
            f->type2 = server_type(personal.m[species].p[DEX_TYPE2_AT]);
            f->shape = SHAPE_DEFAULT;
        }

        dex_write_list(dzk, SORT_ALPHABETICAL, facts, n, NULL, 0, dex_cmp_name);
        dex_write_list(dzk, SORT_HEAVIEST, facts, n, NULL, 0, dex_cmp_heavy);
        dex_write_list(dzk, SORT_LIGHTEST, facts, n, NULL, 0, dex_cmp_light);
        dex_write_list(dzk, SORT_TALLEST, facts, n, NULL, 0, dex_cmp_tall);
        dex_write_list(dzk, SORT_SMALLEST, facts, n, NULL, 0, dex_cmp_small);
        for (k = 0; k < LETTER_GROUPS; k++)
            dex_write_list(dzk, SORT_LETTER_FIRST + k, facts, n, dex_keep_letter,
                           k, dex_cmp_name);
        for (k = 0; k < TYPE_LISTS; k++)
            dex_write_list(dzk, SORT_TYPE_FIRST + k, facts, n, dex_keep_type,
                           k < TYPE_MYSTERY ? k : k + 1, dex_cmp_species);
        for (k = 0; k < SHAPE_LISTS; k++)
            dex_write_list(dzk, SORT_SHAPE_FIRST + k, facts, n, dex_keep_shape,
                           k, dex_cmp_species);

        free(facts);
        bank_free(&ptnames);
        bank_free(&g5names);
        free(pt_pers.m);
        free(pt_pers_arc.p);
        (void)dex_keep_all;
    }

    {
        msg *gh = xmalloc((size_t)(last + 1) * sizeof *gh);
        msg *gw = xmalloc((size_t)(last + 1) * sizeof *gw);
        msg *gc = xmalloc((size_t)(last + 1) * sizeof *gc);
        msg *ge = xmalloc((size_t)(last + 1) * sizeof *ge);
        u16 blankbuf[1];
        u32 written = 0;

        for (i = 0; i < (int)height.n; i++) {
            gh[i] = height.e[i];
            gw[i] = weight.e[i];
            gc[i] = category.e[i];
            ge[i] = entry.e[i];
        }
        for (i = (int)height.n; i <= last; i++) {
            g5_encode_lines(blankbuf, 0, NULL, 1, &gh[i], i, 0);
            g5_encode_lines(blankbuf, 0, NULL, 1, &gw[i], i, 0);
            g5_encode_lines(blankbuf, 0, NULL, 1, &gc[i], i, 0);
            g5_encode_lines(blankbuf, 0, NULL, 1, &ge[i], i, 0);
        }
        for (i = 0; i <= last; i++) {
            int species = mmo_dex_source_species(i);
            u16 buf[512];
            u32 breaks[8], lines, n;

            if (species < 0)
                continue;
            if ((u32)species >= g5h.n || (u32)species >= g5w.n
                || (u32)species >= g5c.n || (u32)species >= g5e.n)
                die("that cartridge says nothing about species %d", species);

            n = dex_text_copy(&g5h.e[species], buf, sizeof buf / sizeof buf[0]);
            free(gh[i].c);
            dex_restyle(buf, n, DEX_HEIGHT_FIELD, &gh[i], i);
            n = dex_text_copy(&g5w.e[species], buf, sizeof buf / sizeof buf[0]);
            free(gw[i].c);
            dex_restyle(buf, n, DEX_WEIGHT_FIELD, &gw[i], i);

            n = dex_text_copy(&g5c.e[species], buf, sizeof buf / sizeof buf[0]);
            free(gc[i].c);
            g5_encode_lines(buf, n, NULL, 1, &gc[i], i, 0);

            n = dex_text_copy(&g5e.e[species], buf, sizeof buf / sizeof buf[0]);
            lines = dex_wrap(buf, n, breaks, sizeof breaks / sizeof breaks[0]);
            if (lines > DEX_ENTRY_LINES)
                die("species %d's dex entry needs %u lines and this game's box "
                    "holds %d", i, lines, DEX_ENTRY_LINES);
            free(ge[i].c);
            g5_encode_lines(buf, n, breaks, lines, &ge[i], i, 0);
            written++;
        }
        free(height.e);
        free(weight.e);
        free(category.e);
        free(entry.e);
        height.e = gh;
        weight.e = gw;
        category.e = gc;
        entry.e = ge;
        height.n = weight.n = category.n = entry.n = (u32)last + 1;

        out = msg_write(&height);
        write_member(dmsg, BANK_DEX_HEIGHT, out.p, out.len);
        free(out.p);
        out = msg_write(&weight);
        write_member(dmsg, BANK_DEX_WEIGHT, out.p, out.len);
        free(out.p);
        out = msg_write(&category);
        write_member(dmsg, BANK_DEX_CATEGORY, out.p, out.len);
        free(out.p);
        out = msg_write(&entry);
        write_member(dmsg, BANK_DEX_ENTRY, out.p, out.len);
        free(out.p);
        if (note != NULL) {
            snprintf(line, sizeof line, "%u Pokedex entries written, and the national list", written);
            note(ud, line);
        }
    }

    bank_free(&height);
    bank_free(&weight);
    bank_free(&category);
    bank_free(&entry);
    bank_free(&g5h);
    bank_free(&g5w);
    bank_free(&g5c);
    bank_free(&g5e);
    free(rom.p);
    free(pt.p);
    free(text_arc.p);
    free(pers_arc.p);
    free(msg_arc.p);
    free(zukan_arc.p);
    free(text.m);
    free(pers_arc_members.m);
    free(msgs.m);
    free(zukan.m);
    mmo_nitro_catch(NULL, NULL, 0);
    return 0;
}

/* ------------------------------------------------------------------ oracle */
/* This game's own species archive, by the path its image keeps it at. */
#define PT_PERSONAL "poketool/personal/pl_personal.narc"

int mmo_speciescompose_check(const char *bw_rom, const char *pt_rom,
                             int *diff, char *err, size_t errcap)
{
    blob bw, pt, bw_arc, pt_arc;
    members g5, g4;
    int species, last, compared = 0, i;
    jmp_buf jb;

    if (err != NULL && errcap > 0)
        err[0] = '\0';
    if (setjmp(jb) != 0)
        return -1;
    mmo_nitro_catch(&jb, err, errcap);

    if (diff == NULL)
        die("that check has nowhere to put its counts");
    for (i = 0; i < MMO_SPECIESCOMPOSE_ENTRY; i++)
        diff[i] = 0;

    bw = read_file(bw_rom);
    pt = read_file(pt_rom);
    bw_arc = mmo_nitro_file(bw, SRC_PERSONAL, "that Gen 5 file",
                            "it is not a Black or White cartridge");
    pt_arc = mmo_nitro_file(pt, PT_PERSONAL, "that Platinum file",
                            "it is not a Platinum cartridge");
    g5 = narc_members(bw_arc, SRC_PERSONAL);
    g4 = narc_members(pt_arc, PT_PERSONAL);

    /*
     * The shared range is every species this game numbers, less the two ids it
     * spends on the egg and the bad egg -- Black puts Victini and Snivy there,
     * so those two members are not the same creature in the two images and
     * comparing them would be comparing a Pokemon against an egg.
     */
    last = MMO_PORTED_FIRST - 1;
    if ((int)g4.n <= last || (int)g5.n <= last)
        die("one of those images holds fewer species than the other numbers");
    for (species = 1; species <= last; species++) {
        u8 built[G4_SIZE];

        if (g5.m[species].len < G5_SIZE || g4.m[species].len < G4_SIZE)
            continue;
        /* Machines OFF: Gen 5 genuinely changed what some species learn, so
         * the bits are a different question with an oracle of their own, and
         * counting them here would drown the mapping this is about. */
        mmo_speciescompose_entry(g5.m[species].p, built, 0);
        for (i = 0; i < G4_SIZE; i++) {
            /*
             * The bytes this fill does not carry are not compared, because
             * comparing them would only be checking that a constant is a
             * constant: 0x18 is the Great Marsh flee rate and 0x1C.. are the
             * machine flags, and both are written as zero. Left in, 0x18
             * alone reports 33 species differing and reads exactly like a
             * mapping fault.
             */
            if (i == G4_MARSH || i >= G4_MACHINES)
                continue;
            if (built[i] != g4.m[species].p[i])
                diff[i]++;
        }
        compared++;
    }

    free(bw.p);
    free(pt.p);
    free(bw_arc.p);
    free(pt_arc.p);
    free(g5.m);
    free(g4.m);
    mmo_nitro_catch(NULL, NULL, 0);
    return compared;
}

/* ------------------------------------------------------------------- names */
/*
 * A cartridge name as this game spells it: uppercase, then through the
 * client's own charmap.
 *
 * UPPERCASE because the 494 names the bank already holds are: Gen 4 wrote them
 * that way and Gen 5 switched to title case, and one bank gets one convention
 * -- the one the entries already in it are in. Only ASCII is folded; anything
 * else is handed to the charmap as it stands, and the charmap refuses a
 * character this game has no glyph for rather than drawing another letter.
 *
 * The charmap is the client's own (charcode.c, pinned to the engine's
 * tools/msgenc/charmap.txt and re-derived by tests/charmap_test.sh), so
 * nothing here carries a second copy of which letter is which code.
 */
static void encode_name(const msg *from, msg *out, int species)
{
    u8 utf16[128 * 2];
    mmo_charcode codes[128];
    mmo_charcode_result r;
    u32 n = 0, i;

    for (i = 0; i + 1 < from->n && n < 128; i++) {
        u16 ch = from->c[i];

        if (ch == 0 || ch == MSG_TAG)
            continue;                   /* padding, and Gen 5's own newline */
        if (ch >= 'a' && ch <= 'z')
            ch = (u16)(ch - 'a' + 'A');
        utf16[n * 2] = (u8)ch;
        utf16[n * 2 + 1] = (u8)(ch >> 8);
        n++;
    }
    if (n == 0)
        die("species %d has no name on that cartridge", species);
    r = mmo_utf16le_to_charcode(utf16, n * 2, codes,
                                sizeof codes / sizeof codes[0]);
    /* Refused rather than drawn as the fallback glyph: a name with a question
     * mark in it is a Pokemon nobody can look up, and it would be written into
     * the bank once and read for ever. */
    if (r.unmapped != 0)
        die("species %d's name uses %zu character(s) this game has no glyph "
            "for", species, r.unmapped);
    if (r.truncated)
        die("species %d's name does not fit this game's bank", species);
    /* The converter terminates for us, and its EOS is this format's. */
    out->n = (u32)r.written + 1;
    out->c = xmalloc((size_t)out->n * sizeof *out->c);
    for (i = 0; i < (u32)r.written; i++)
        out->c[i] = codes[i];
    out->c[r.written] = MSG_TERMINATOR;
}

/* How much of an articles entry is the article itself: everything before its
 * opening tag. */
static u32 art_len(const msg *e)
{
    u32 i;

    for (i = 0; i < e->n && e->c[i] != MSG_TAG; i++)
        ;
    return i;
}

/*
 * The articles bank beside the names: "a " or "an ", an opening tag, the name,
 * a closing tag. Both articles and both tags are READ off entries the bank
 * already holds rather than written down here -- entry 1 for "a ", entry 23
 * (EKANS) for "an " -- so nothing in this file has an opinion about how this
 * game spells either, and a bank whose shape moved refuses instead of
 * inventing one.
 */
static void grow_articles(bank *bk, const bank *names, mmo_charcode vowels[5])
{
    const msg *a, *an;
    u32 open_at, close_at, i;
    const msg *sample;

    if (bk->n >= names->n)
        return;
    if (bk->n <= 23)
        die("the articles bank holds %u entries, too few to read its own shape "
            "from", bk->n);
    sample = &bk->e[1];
    for (open_at = 0; open_at < sample->n && sample->c[open_at] != MSG_TAG;
         open_at++)
        ;
    if (open_at + 4 > sample->n)
        die("the articles bank's first entry carries no opening tag");
    for (close_at = sample->n; close_at > 0; close_at--) {
        if (sample->c[close_at - 1] == MSG_TAG)
            break;
    }
    if (close_at == 0)
        die("the articles bank's first entry carries no closing tag");
    /* The loop leaves close_at one PAST the last tag, and the closing tag
     * starts AT it -- the four units from the tag itself. */
    close_at -= 1;
    if (close_at + 4 > sample->n)
        die("the articles bank's first entry ends inside its closing tag");
    a = &bk->e[1];
    an = &bk->e[23];
    {
        msg *grown = xmalloc((size_t)names->n * sizeof *grown);

        for (i = 0; i < bk->n; i++)
            grown[i] = bk->e[i];
        for (i = bk->n; i < names->n; i++) {
            const msg *name = &names->e[i];
            u32 body = name->n > 0 ? name->n - 1 : 0;   /* less the terminator */
            const msg *art = a;
            u32 at = 0, k;
            int v;

            for (v = 0; v < 5; v++) {
                if (body > 0 && name->c[0] == vowels[v]) {
                    art = an;
                    break;
                }
            }
            grown[i].n = open_at + 4 + body + 4 + 1;
            /* the article's own run is everything before its opening tag */
            grown[i].n = art_len(art) + 4 + body + 4 + 1;
            grown[i].c = xmalloc((size_t)grown[i].n * sizeof *grown[i].c);
            for (k = 0; k < art_len(art); k++)
                grown[i].c[at++] = art->c[k];
            for (k = 0; k < 4; k++)
                grown[i].c[at++] = sample->c[open_at + k];
            for (k = 0; k < body; k++)
                grown[i].c[at++] = name->c[k];
            for (k = 0; k < 4; k++)
                grown[i].c[at++] = sample->c[close_at + k];
            grown[i].c[at++] = MSG_TERMINATOR;
            grown[i].n = at;
        }
        free(bk->e);
        bk->e = grown;
        bk->n = names->n;
    }
}

/* ------------------------------------------------------------------ tables */
int mmo_speciescompose_tables(const char *bw_rom, const char *pt_rom,
                              const char *pkg,
                              void (*note)(void *ud, const char *line),
                              void *ud, char *err, size_t errcap)
{
    blob rom, pt, personal_arc, evo_arc, icon_arc, text_arc, msg_arc;
    members personal, evo, icons, text, msgs;
    bank names, g5names, articles;
    mmo_charcode vowels[5];
    char dper[1088], dlrn[1088], devo[1088], dico[1088], dmsg[1088];
    char line[192];
    int species, count;
    jmp_buf jb;

    if (err != NULL && errcap > 0)
        err[0] = '\0';
    if (setjmp(jb) != 0)
        return -1;
    mmo_nitro_catch(&jb, err, errcap);

    if (bw_rom == NULL || bw_rom[0] == '\0')
        die("that fill needs a Black or White cartridge");
    if (pt_rom == NULL || pt_rom[0] == '\0')
        die("that fill needs your own Platinum cartridge too: the name bank it "
            "grows is this game's own");
    if (pkg == NULL || pkg[0] == '\0')
        die("that fill has no package to write into");

    if (note != NULL)
        note(ud, "Reading your Black cartridge...");
    rom = read_file(bw_rom);

    /*
     * EVERYTHING IS READ AND CHECKED BEFORE A BYTE IS WRITTEN, so a cartridge
     * that cannot answer for itself costs the package nothing. A half-filled
     * package is a Pokemon that exists in a box and cannot be looked at, which
     * is a bug report rather than a missing feature.
     */
    personal_arc = mmo_nitro_file(rom, SRC_PERSONAL, "that file",
                                  "it is not a Black or White cartridge");
    evo_arc = mmo_nitro_file(rom, SRC_EVOLUTION, "that file",
                             "it is not a Black or White cartridge");
    icon_arc = mmo_nitro_file(rom, SRC_ICON, "that file",
                              "it is not a Black or White cartridge");
    personal = narc_members(personal_arc, SRC_PERSONAL);
    evo = narc_members(evo_arc, SRC_EVOLUTION);
    icons = narc_members(icon_arc, SRC_ICON);
    text_arc = mmo_nitro_file(rom, SRC_TEXT, "that file",
                              "it is not a Black or White cartridge");
    text = narc_members(text_arc, SRC_TEXT);
    if (text.n <= SRC_TEXT_NAMES)
        die("that cartridge's text archive has no member %d", SRC_TEXT_NAMES);
    g5names = g5_text(text.m[SRC_TEXT_NAMES], "that cartridge's species names");
    if ((int)g5names.n <= MMO_PORTED_LAST)
        die("that cartridge names %u species and this fill needs %d",
            g5names.n, MMO_PORTED_LAST + 1);

    pt = read_file(pt_rom);
    msg_arc = mmo_nitro_file(pt, DST_MESSAGE, "that Platinum file",
                             "it is not a Platinum cartridge");
    msgs = narc_members(msg_arc, DST_MESSAGE);
    if (msgs.n <= BANK_ARTICLES)
        die("your Platinum's message archive has no bank %d", BANK_ARTICLES);
    names = msg_read(msgs.m[BANK_NAMES], "the species name bank");
    articles = msg_read(msgs.m[BANK_ARTICLES], "the species article bank");
    if ((int)names.n != MMO_PORTED_NAME_BASE)
        die("the species name bank holds %u entries and this fill is built on "
            "%d", names.n, MMO_PORTED_NAME_BASE);
    /*
     * THE LICENCE TO WRITE A LONGER BANK is that writing this one back
     * unchanged gives the same bytes. Without it a fill that grows the bank is
     * asserting it understands a format it has only read, and the cost of
     * being wrong is every name in the game.
     */
    {
        blob back = msg_write(&names);

        if (back.len != msgs.m[BANK_NAMES].len
            || memcmp(back.p, msgs.m[BANK_NAMES].p, back.len) != 0)
            die("rewriting your name bank unchanged does not give the same "
                "bytes, so this cannot be trusted to write a longer one");
        free(back.p);
    }
    {
        static const char *const V[5] = { "A", "E", "I", "O", "U" };
        int v;

        for (v = 0; v < 5; v++) {
            mmo_charcode one[2];

            mmo_utf8_to_charcode(V[v], one, 2);
            vowels[v] = one[0];
        }
    }

    count = MMO_PORTED_LAST - MMO_PORTED_FIRST + 1;
    /* The archives are indexed by species, so the last one this fill carries
     * has to be IN them -- said as a count rather than discovered as a read
     * off the end halfway through writing. */
    if ((int)personal.n <= MMO_PORTED_LAST)
        die("that cartridge's species table holds %u entries, and this fill "
            "needs %d", personal.n, MMO_PORTED_LAST + 1);
    if ((int)evo.n <= MMO_PORTED_LAST)
        die("that cartridge's evolution table holds %u entries, and this fill "
            "needs %d", evo.n, MMO_PORTED_LAST + 1);
    for (species = MMO_PORTED_FIRST; species <= MMO_PORTED_LAST; species++) {
        if (personal.m[species].len < G5_SIZE)
            die("species %d is %u bytes on that cartridge, not %d",
                species, personal.m[species].len, G5_SIZE);
        if (evo.m[species].len < G5_EVO_SIZE)
            die("species %d's evolutions are %u bytes on that cartridge, "
                "not %d", species, evo.m[species].len, G5_EVO_SIZE);
        {
            u32 at = (u32)(ICON_FIRST + ICON_BLACK_STRIDE * species);

            if (at >= icons.n || icons.m[at].len != ICON_BYTES)
                die("species %d has no icon in that cartridge's %s",
                    species, SRC_ICON);
        }
    }

    snprintf(line, sizeof line, "Reading %d species out of your cartridge...",
             count);
    if (note != NULL)
        note(ud, line);

    narc_dir(dper, sizeof dper, pkg, DST_PERSONAL);
    narc_dir(dlrn, sizeof dlrn, pkg, DST_LEARNSET);
    narc_dir(devo, sizeof devo, pkg, DST_EVOLUTION);
    narc_dir(dico, sizeof dico, pkg, DST_ICON);
    narc_dir(dmsg, sizeof dmsg, pkg, DST_MESSAGE);

    for (species = MMO_PORTED_FIRST; species <= MMO_PORTED_LAST; species++) {
        int at = MMO_PORTED_SPECIES_BASE + species - MMO_PORTED_FIRST;
        u8 entry[G4_SIZE], evolution[G4_EVO_SIZE];

        mmo_speciescompose_entry(personal.m[species].p, entry, 1);
        mmo_speciescompose_evolution(evo.m[species].p, evolution);
        write_member(dper, at, entry, G4_SIZE);
        write_member(dlrn, at, EMPTY_LEARNSET, sizeof EMPTY_LEARNSET);
        write_member(devo, at, evolution, G4_EVO_SIZE);

        {
            u32 from = (u32)(ICON_FIRST + ICON_BLACK_STRIDE * species);
            int icon_at = MMO_PORTED_ICON_BASE + species - MMO_PORTED_FIRST;
            u8 *icon = xmalloc(ICON_BYTES);

            memcpy(icon, icons.m[from].p, ICON_BYTES);
            icon[ICON_FLAG_OFFSET] = ICON_FLAG_PLATINUM;
            write_member(dico, icon_at, icon, ICON_BYTES);
            free(icon);
        }
    }

    /* The two banks last, because the articles are grown from the names and
     * the names have to be complete first. */
    {
        msg *grown = xmalloc((size_t)(names.n + count) * sizeof *grown);
        blob out;
        u32 i;

        for (i = 0; i < names.n; i++)
            grown[i] = names.e[i];
        for (species = MMO_PORTED_FIRST; species <= MMO_PORTED_LAST; species++)
            encode_name(&g5names.e[species],
                        &grown[names.n + species - MMO_PORTED_FIRST], species);
        free(names.e);
        names.e = grown;
        names.n += (u32)count;

        out = msg_write(&names);
        write_member(dmsg, BANK_NAMES, out.p, out.len);
        free(out.p);

        grow_articles(&articles, &names, vowels);
        out = msg_write(&articles);
        write_member(dmsg, BANK_ARTICLES, out.p, out.len);
        free(out.p);
    }

    bank_free(&names);
    bank_free(&articles);
    bank_free(&g5names);
    free(pt.p);
    free(msg_arc.p);
    free(text_arc.p);
    free(msgs.m);
    free(text.m);
    free(rom.p);
    free(personal_arc.p);
    free(evo_arc.p);
    free(icon_arc.p);
    free(personal.m);
    free(evo.m);
    free(icons.m);
    mmo_nitro_catch(NULL, NULL, 0);
    return 0;
}

/* -------------------------------------------------------------- the seam */
/*
 * THE PLAY-TIME HALF.
 *
 * Everything above is a fill that has to be CALLED, and until this landed
 * nothing called any of it: the seven archives a species is looked up in are
 * all of them or none, and a package holding some of them is a Pokemon that
 * exists in a box and cannot be looked at. With the sheets and the moves in
 * place the set is closed, so this is the seam -- the same shape as the
 * soundtrack's and the follower's, and for the same reason. Before it, the
 * content existed on exactly one machine in the world and every other install
 * drew Platinum's own art and refused every species past 493.
 *
 * IT IS ASKED EVERY PRESS, not only when the folder is empty. The stamp is what
 * decides, and it names the build that wrote the package: a client whose tables
 * have moved refills rather than reading a package built against the old ones.
 * A stamp that matches costs a stat and a short read.
 *
 * A REFUSAL IS NOT A REFUSAL TO PLAY, the follower's rule rather than the
 * soundtrack's. A missing soundtrack is a file the engine will fail to open; a
 * missing `imports` is Platinum's own art and the species past 493 declined by
 * name, which the client already does on its own (platrevamp_species.c, and the
 * offline save that refuses a species it cannot draw). So a player with no
 * Black cartridge row gets one line saying why and their game.
 *
 * THE ORDER IS THE FILL'S OWN. Tables first, because they are what makes a
 * species EXIST; then the animation banks, the sheets, the moves and the
 * abilities. The package is named `imports` and is found by
 * mmo_launch_mods_list the way it always was -- what has changed is that there
 * is now something to find.
 */
/* v2: the height byte is the blank rows under a centred resting pose again
 * (blackcompose.c's mmo_black_height_byte), so a package filled by an older
 * build -- whose bytes seat every menu sprite twenty pixels low -- is refilled
 * rather than trusted. */
#define SPECIESCOMPOSE_STAMP "v2 508 3828 92 41"

static int sc_pkg_dir(const char *path)
{
    char probe[MMO_LAUNCH_PATH + 64];
    FILE *f;

    snprintf(probe, sizeof probe, "%s/mod.toml", path);
    f = fopen(probe, "rb");
    if (f == NULL)
        return 0;
    fclose(f);
    return 1;
}

int mmo_speciescompose_ensure(const mmo_launch_settings *s,
                              const char *port_exe,
                              void (*note)(void *ud, const char *line),
                              void *ud, char *err, size_t errcap)
{
    char root[MMO_LAUNCH_PATH];
    char pkg[MMO_LAUNCH_PATH + 32];
    char stamp[MMO_LAUNCH_PATH + 64];
    char bw_file[MMO_LAUNCH_PATH];
    char pt_file[MMO_LAUNCH_PATH];
    char mark[MMO_LAUNCH_PATH + 64];
    char have[128] = "";
    char why[160];
    FILE *f;

    if (err != NULL && errcap > 0)
        err[0] = '\0';
    mmo_launch_mods_root(s, port_exe, root, sizeof root);
    snprintf(pkg, sizeof pkg, "%s%s%s", root, mmo_plat_sep(), "imports");
    snprintf(stamp, sizeof stamp, "%s%s%s", pkg, mmo_plat_sep(),
             "composed.txt");

    f = fopen(stamp, "rb");
    if (f != NULL) {
        size_t n = fread(have, 1, sizeof have - 1, f);

        have[n] = '\0';
        fclose(f);
        if (strcmp(have, SPECIESCOMPOSE_STAMP "\n") == 0 && sc_pkg_dir(pkg))
            return 1;           /* filled by this build */
    }

    /*
     * A PACKAGE SOMEBODY ELSE PUT THERE IS LEFT ALONE. `imports` staged by
     * hand out of a checkout is what every install had until this landed, and
     * it is byte for byte what this writes -- so a directory with no stamp of
     * ours in it is somebody's staged copy, not a half-filled one, and
     * composing over it would spend ten seconds arriving where it already is.
     *
     * WHICH IS WHY A FILL LEAVES A MARK WHILE IT RUNS. Without one, a machine
     * that died between the `mod.toml` and the stamp would come back to a
     * directory that looks exactly like a staged copy and is half a package;
     * the marker is removed only after the stamp is down, so an interrupted
     * fill is always told apart from somebody else's.
     */
    snprintf(mark, sizeof mark, "%s%s%s", pkg, mmo_plat_sep(), "composing.txt");
    f = fopen(mark, "rb");
    if (f != NULL) {
        fclose(f);
    } else if (have[0] == '\0' && sc_pkg_dir(pkg)) {
        return 1;
    }

    if (!mmo_sound_slot_status(s, MMO_LAUNCH_CART_BLACK, bw_file,
                               sizeof bw_file, why, sizeof why)) {
        snprintf(err, errcap, "the Pokemon a Black or White cartridge adds are "
                 "read from your own copy of it (%s): choose one on the "
                 "settings face and they fill themselves next time", why);
        return 0;
    }
    snprintf(pt_file, sizeof pt_file, "%s", s->rom);
    if (pt_file[0] == '\0') {
        snprintf(err, errcap, "the species a Black cartridge adds are appended "
                 "to your own Platinum's tables, and no Platinum is chosen");
        return 0;
    }

    /*
     * SAID AS COMPOSING, and said before the first read rather than after it.
     * The whole fill reads two cartridges and writes forty megabytes; a face
     * that goes quiet for that long has been shown something indistinguishable
     * from an update installing itself, which is exactly the report this
     * project got about the follower fill on 2026-09-08.
     */
    if (note != NULL)
        note(ud, "composing the Pokemon your other cartridges add, out of your "
                 "own copies; this happens once...");
    mkdir_p(pkg);
    f = fopen(mark, "wb");
    if (f != NULL) {
        fputs(SPECIESCOMPOSE_STAMP "\n", f);
        fclose(f);
    }
    if (mmo_speciescompose_tables(bw_file, pt_file, pkg, note, ud, err,
                                  errcap) != 0
        || mmo_speciescompose_anim(bw_file, pkg, note, ud, err, errcap) != 0
        || mmo_speciescompose_sheets(bw_file, pt_file, pkg, note, ud, err,
                                     errcap) != 0
        || mmo_speciescompose_moves(bw_file, pt_file, pkg, note, ud, err,
                                    errcap) != 0
        || mmo_speciescompose_abilities(bw_file, pt_file, pkg, note, ud, err,
                                        errcap) != 0
        || mmo_speciescompose_pokedex(bw_file, pt_file, pkg, note, ud, err,
                                      errcap) != 0)
        return -1;
    /* And the cries, which are the same cartridge through the sound archive
     * rather than the sprite one -- one file beside the members rather than a
     * member, because the engine plays a ported cry as a raw wave and the SDAT
     * is a claim two other packages already fight over. */
    {
        char cries[MMO_LAUNCH_PATH + 64];

        snprintf(cries, sizeof cries, "%s%s%s", pkg, mmo_plat_sep(),
                 "cries.bin");
        if (mmo_soundcompose_cries(bw_file, cries, err, errcap) != 0)
            return -1;
    }

    /* The package says what it is, and the stamp goes LAST: a machine that
     * dies mid-fill comes back with no stamp and fills again, rather than with
     * a stamp over half a package. */
    {
        char path[MMO_LAUNCH_PATH + 64];

        snprintf(path, sizeof path, "%s%s%s", pkg, mmo_plat_sep(), "mod.toml");
        f = fopen(path, "wb");
        if (f != NULL) {
            fputs("id = \"imports\"\n"
                  "name = \"Imported Cartridge Content\"\n"
                  "version = \"1.0.0\"\n"
                  "authors = [\"platrevamp\"]\n"
                  "requires = []\n"
                  "load_after = []\n", f);
            fclose(f);
        }
        f = fopen(stamp, "wb");
        if (f != NULL) {
            fputs(SPECIESCOMPOSE_STAMP "\n", f);
            fclose(f);
        }
        remove(mark);
    }
    if (note != NULL)
        note(ud, "the Pokemon your cartridges add are ready; they are kept for "
                 "next time");
    return 1;
}

/* --------------------------------------------------- a package staged by hand */

static void sc_imports_path(const mmo_launch_settings *s, const char *port_exe,
                            char *pkg, size_t cap)
{
    char root[MMO_LAUNCH_PATH];

    mmo_launch_mods_root(s, port_exe, root, sizeof root);
    snprintf(pkg, cap, "%s%s%s", root, mmo_plat_sep(), "imports");
}

static int sc_has_file(const char *pkg, const char *name)
{
    char path[MMO_LAUNCH_PATH + 64];
    FILE *f;

    snprintf(path, sizeof path, "%s%s%s", pkg, mmo_plat_sep(), name);
    f = fopen(path, "rb");
    if (f == NULL)
        return 0;
    fclose(f);
    return 1;
}

static void sc_copy_name(const char *b, const char *e, char *out, size_t cap)
{
    size_t n = 0;

    for (; b < e && n + 1 < cap; b++)
        out[n++] = *b == '_' ? ' ' : *b;
    out[n] = '\0';
}

/* One side of a port.log line, as the name a player knows it by. The kinds
 * write it two ways: the parenthesised word when it is a word
 * ("a/0/5/8/330..334 (leader_falkner)"), else the word in front of a
 * parenthesised number ("chikorita (152)"). */
static void sc_side_name(const char *b, const char *e, char *out, size_t cap)
{
    const char *tok[16][2];
    int n = 0;
    int i;

    out[0] = '\0';
    while (b < e && n < 16) {
        while (b < e && *b == ' ')
            b++;
        if (b >= e)
            break;
        tok[n][0] = b;
        while (b < e && *b != ' ')
            b++;
        tok[n][1] = b;
        n++;
    }
    for (i = 0; i < n; i++) {
        const char *tb = tok[i][0], *te = tok[i][1], *q;
        int word = 0;

        if (te - tb < 3 || tb[0] != '(' || te[-1] != ')')
            continue;
        for (q = tb + 1; q < te - 1; q++)
            if (*q < '0' || *q > '9')
                word = 1;
        if (word) {
            sc_copy_name(tb + 1, te - 1, out, cap);
            return;
        }
        if (i > 0) {
            sc_copy_name(tok[i - 1][0], tok[i - 1][1], out, cap);
            return;
        }
    }
    if (n > 0)
        sc_copy_name(tok[0][0], tok[0][1], out, cap);
}

int mmo_speciescompose_staged(const mmo_launch_settings *s,
                              const char *port_exe, char *out, size_t cap)
{
    char pkg[MMO_LAUNCH_PATH + 32];
    char path[MMO_LAUNCH_PATH + 64];
    char line[512];
    /* modport appends to port.log on every run, so the same swap is written
     * once per run; it is one change to a player */
    char pairs[32][96];
    int npairs = 0;
    size_t at;
    int i;
    FILE *f;

    if (out != NULL && cap > 0)
        out[0] = '\0';
    sc_imports_path(s, port_exe, pkg, sizeof pkg);
    if (!sc_has_file(pkg, "mod.toml") || sc_has_file(pkg, "composed.txt")
        || sc_has_file(pkg, "composing.txt"))
        return 0;
    if (out == NULL || cap == 0)
        return 1;

    snprintf(path, sizeof path, "%s%s%s", pkg, mmo_plat_sep(), "port.log");
    f = fopen(path, "rb");
    if (f == NULL) {
        snprintf(out, cap, "no port.log says what it changes");
        return 1;
    }
    while (fgets(line, sizeof line, f) != NULL) {
        char *arrow = strstr(line, " -> ");
        char *first = strchr(line, ' ');
        char *end = line + strlen(line);
        char from[40], to[40], pair[96];

        if (arrow == NULL || first == NULL || first >= arrow)
            continue;
        while (end > arrow && (end[-1] == '\n' || end[-1] == '\r'))
            end--;
        sc_side_name(first, arrow, from, sizeof from);
        sc_side_name(arrow + 4, end, to, sizeof to);
        if (from[0] == '\0' || to[0] == '\0')
            continue;
        snprintf(pair, sizeof pair, "%s -> %s", from, to);
        for (i = 0; i < npairs; i++)
            if (strcmp(pairs[i], pair) == 0)
                break;
        if (i == npairs && npairs < 32)
            snprintf(pairs[npairs++], sizeof pairs[0], "%s", pair);
    }
    fclose(f);

    if (npairs == 0) {
        snprintf(out, cap, "its port.log names no changes");
        return 1;
    }
    snprintf(out, cap, "%d change%s: ", npairs, npairs == 1 ? "" : "s");
    at = strlen(out);
    for (i = 0; i < npairs; i++) {
        const char *sep = i == 0 ? "" : ", ";
        size_t want = strlen(sep) + strlen(pairs[i]);

        /* room kept for the ", ..." that says the list goes on */
        if (at + want + 6 > cap) {
            snprintf(out + at, cap - at, ", ...");
            break;
        }
        snprintf(out + at, cap - at, "%s%s", sep, pairs[i]);
        at += want;
    }
    return 1;
}

int mmo_speciescompose_rebuild(const mmo_launch_settings *s,
                               const char *port_exe,
                               void (*note)(void *ud, const char *line),
                               void *ud, char *out, size_t cap)
{
    char pkg[MMO_LAUNCH_PATH + 32];
    char aside[MMO_LAUNCH_PATH + 64];
    char bw_file[MMO_LAUNCH_PATH];
    char why[160];
    char stamp[32];
    char err[256] = "";
    const char *name;
    struct stat st;
    int n;

    out[0] = '\0';
    if (!mmo_speciescompose_staged(s, port_exe, NULL, 0)) {
        snprintf(out, cap, "imports is already the one your cartridges make");
        return 0;
    }
    /* Asked before anything moves: the load list still names `imports`, so
     * moving it away with no fill to follow would leave the next Play
     * without one. */
    if (!mmo_sound_slot_status(s, MMO_LAUNCH_CART_BLACK, bw_file,
                               sizeof bw_file, why, sizeof why)) {
        snprintf(out, cap, "the fresh package is made from your Black or White "
                 "(%s): choose it above first", why);
        return 0;
    }
    if (s->rom[0] == '\0') {
        snprintf(out, cap, "the fresh package is made against your Platinum, "
                 "and none is chosen");
        return 0;
    }
    {
        FILE *pt = fopen(s->rom, "rb");
        FILE *bw = fopen(bw_file, "rb");
        int ok = pt != NULL && bw != NULL;

        if (pt != NULL)
            fclose(pt);
        if (bw != NULL)
            fclose(bw);
        if (!ok) {
            snprintf(out, cap, "cannot open your %s cartridge, so nothing "
                     "was moved", pt == NULL ? "Platinum" : "Black or White");
            return 0;
        }
    }

    sc_imports_path(s, port_exe, pkg, sizeof pkg);
    mmo_plat_stamp(stamp, sizeof stamp);     /* YYYY-MM-DD HH:MM:SS */
    snprintf(aside, sizeof aside, "%s.mine-%.4s%.2s%.2s", pkg, stamp,
             stamp + 5, stamp + 8);
    for (n = 2; stat(aside, &st) == 0 && n < 100; n++)
        snprintf(aside, sizeof aside, "%s.mine-%.4s%.2s%.2s-%d", pkg, stamp,
                 stamp + 5, stamp + 8, n);
    if (rename(pkg, aside) != 0) {
        snprintf(out, cap, "could not move your imports aside: %s",
                 strerror(errno));
        return 0;
    }
    name = mmo_plat_last_sep(aside);
    name = name != NULL ? name + 1 : aside;

    if (mmo_speciescompose_ensure(s, port_exe, note, ud, err, sizeof err) < 1) {
        /* Put the player's own back where the load list looks, and the half
         * fill beside it rather than deleted: the next Play then loads what
         * it loaded before, not a directory with no mod.toml. */
        char failed[MMO_LAUNCH_PATH + 64];

        snprintf(failed, sizeof failed, "%s.unfilled", pkg);
        for (n = 2; stat(failed, &st) == 0 && n < 100; n++)
            snprintf(failed, sizeof failed, "%s.unfilled-%d", pkg, n);
        if (stat(pkg, &st) == 0 && rename(pkg, failed) != 0) {
            snprintf(out, cap, "the fresh package did not fill (%s), and your "
                     "own is kept as %s", err[0] != '\0' ? err : "no reason given",
                     name);
            return -1;
        }
        if (rename(aside, pkg) != 0) {
            snprintf(out, cap, "the fresh package did not fill (%s), and your "
                     "own is kept as %s", err[0] != '\0' ? err : "no reason given",
                     name);
            return -1;
        }
        snprintf(out, cap, "the fresh package did not fill (%s); your own "
                 "imports is back in place", err[0] != '\0' ? err : "no reason given");
        return -1;
    }
    snprintf(out, cap, "imports is filled from your cartridges; your own "
             "package is kept as %s", name);
    return 1;
}
