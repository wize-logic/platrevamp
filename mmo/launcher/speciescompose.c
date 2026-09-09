/* speciescompose.c -- see the header.
 *
 * Mirrors, function by function:
 *   entry       portspecies.synthesise
 *   machines    portspecies.machine_mask
 *   evolution   portspecies.evolution_member
 *   engine_id   portspecies.engine_species
 *   tables      the personal/learnset/evolution third of portspecies.fill
 */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "speciescompose.h"

#include "charcode.h"
#include "nitrorom.h"
#include "platform.h"
#include "species_port.h"       /* mmo/include: the four ids the engine spends */
#include "species_port.gen.h"   /* mmo/src, on the launcher include path */

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;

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

/* The learnset archive pokemon.c indexes by species carries nothing a ported
 * species needs -- the server owns a monster's moveset -- but it is READ on
 * every seat, so an id past its end is a read off the end rather than a
 * missing feature. An empty learnset is the true answer as well as the safe
 * one, and a Gen 5 one could not be carried anyway: this game packs an entry
 * as `u16 move : 9; u16 level : 7`, and nine bits stop at move 511 where
 * Black's table reaches 559. */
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
