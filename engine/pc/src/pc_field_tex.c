/*
 * pc_field_tex.c -- the field's overworld texture pool, sized by the host.
 * See pc_field_tex.h for what each knob is and why the console's numbers
 * stay the defaults.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <nitro.h>
#include <nnsys/gfd.h>

#include "pc_field_tex.h"

#define SLOTS_DEFAULT  32
#define SLOTS_MIN      4
#define SLOTS_MAX      128
#define BANKS_DEFAULT  2
#define TABLE_BINDINGS 2

/* The knob's value as read, so the read itself is the literal getenv the
 * cli gate greps pc/src for. */
static int env_int(const char *name, const char *v, int fallback, int lo, int hi)
{
    char *end;
    long n;

    if (v == NULL || v[0] == '\0') {
        return fallback;
    }
    n = strtol(v, &end, 0);
    if (*end != '\0' || n < lo || n > hi) {
        fprintf(stderr, "pc-tex: %s=%s is not a count in [%d,%d]; using %d\n",
                name, v, lo, hi, fallback);
        return fallback;
    }
    return (int)n;
}

int pc_field_tex_slots(void)
{
    static int cached;

    if (cached == 0) {
        cached = env_int("PC_FIELD_TEX_SLOTS", getenv("PC_FIELD_TEX_SLOTS"),
                         SLOTS_DEFAULT, SLOTS_MIN, SLOTS_MAX);
    }
    return cached;
}

int pc_field_tex_banks(void)
{
    static int cached;

    if (cached == 0) {
        cached = env_int("PC_FIELD_TEX_BANKS", getenv("PC_FIELD_TEX_BANKS"), BANKS_DEFAULT, 2, 3);
    }
    return cached;
}

/*
 * The id table. The engine keeps it inline in its billboard manager as
 * `int unk_60[32]` (include/overlay005/struct_ov5_021ED0A4.h) and clears
 * exactly 32 of it in ov5_021ED7D0. Growing the array where it is would
 * change sizeof(MapObjectManager), which embeds the manager, and a header is
 * something pc/patches cannot reach anyway; so the table lives here, bound
 * to its manager by pointer, and the two accessors are pointed at it. A
 * manager is built once per map and torn down before the next, so one live
 * binding is the case; the second is for the run that proves otherwise.
 */
static const void *s_owner[TABLE_BINDINGS];
static int s_table[TABLE_BINDINGS][SLOTS_MAX];

static int table_slot(const void *owner)
{
    int i;

    for (i = 0; i < TABLE_BINDINGS; i++) {
        if (s_owner[i] == owner) {
            return i;
        }
    }
    return -1;
}

int *pc_field_tex_table_bind(const void *owner)
{
    static unsigned next;
    int i = table_slot(owner);
    int j;

    if (i < 0) {
        i = (int)(next++ % TABLE_BINDINGS);
        s_owner[i] = owner;
    }
    /* The whole table, not the pool's count: a search bounded by the map's
     * reserve must never read a stale or zero id as a resident one. */
    for (j = 0; j < SLOTS_MAX; j++) {
        s_table[i][j] = 0xffff;
    }
    return s_table[i];
}

int *pc_field_tex_table(const void *owner)
{
    int i = table_slot(owner);

    if (i < 0) {
        static int said;

        if (!said) {
            said = 1;
            fprintf(stderr, "pc-tex: the overworld texture table was asked for a map"
                            " object manager (%p) nobody bound -- more than %d alive"
                            " at once; raise TABLE_BINDINGS in pc/src/pc_field_tex.c\n",
                    owner, TABLE_BINDINGS);
        }
        return pc_field_tex_table_bind(owner);
    }
    return s_table[i];
}

static int s_easy3d_armed;

void pc_field_tex_arm_easy3d(void)
{
    s_easy3d_armed = 1;
}

int pc_field_tex_easy3d_size(int size_256k, int size_384k)
{
    int armed = s_easy3d_armed;

    s_easy3d_armed = 0;
    return (armed && pc_field_tex_banks() == 3) ? size_384k : size_256k;
}

/*
 * What the default texture VRAM allocator has left, when it is the linked
 * list manager the field installs (Easy3D_Init -> G3DPipeline_Init). Under
 * a frame manager the dump would read another manager's state, so the
 * caller is told instead.
 */
struct free_sum {
    unsigned bytes, blocks, largest;
};

static void free_block(u32 addr, u32 szByte, void *ud)
{
    struct free_sum *s = ud;

    (void)addr;
    s->bytes += szByte;
    s->blocks++;
    if (szByte > s->largest) {
        s->largest = szByte;
    }
}

static void free_block_4x4(u32 addr, u32 szByte, void *ud)
{
    (void)addr; (void)szByte; (void)ud; /* the field asks for no 4x4 region */
}

static int texture_free(struct free_sum *s)
{
    memset(s, 0, sizeof *s);
    if (NNS_GfdDefaultFuncAllocTexVram != NNS_GfdAllocLnkTexVram) {
        return 0;
    }
    NNS_GfdDumpLnkTexVramManagerEx(free_block, free_block_4x4, s);
    return 1;
}

void pc_field_tex_report(int id, unsigned tex_size, unsigned pltt_size,
                         int tex_ok, int pltt_ok)
{
    static int said[64];
    static int nsaid;
    static int trace = -1;
    struct free_sum left;
    int known, i;

    if (trace < 0) {
        const char *v = getenv("PC_TRACE_TEX");
        trace = (v != NULL && v[0] != '\0' && v[0] != '0');
    }
    if (!trace && tex_ok && pltt_ok) {
        return;
    }
    known = texture_free(&left);
    if (trace) {
        fprintf(stderr, "pc-tex: id %d: %u bytes%s, palette %u%s; ",
                id, tex_size, tex_ok ? "" : " NO ROOM", pltt_size, pltt_ok ? "" : " NO ROOM");
        if (known) {
            fprintf(stderr, "%u bytes left in %u blocks, largest %u\n",
                    left.bytes, left.blocks, left.largest);
        } else {
            fprintf(stderr, "(not the field's allocator)\n");
        }
    }
    if (tex_ok && pltt_ok) {
        return;
    }
    for (i = 0; i < nsaid; i++) {
        if (said[i] == id) {
            return;
        }
    }
    if (nsaid < (int)(sizeof said / sizeof said[0])) {
        said[nsaid++] = id;
    }
    fprintf(stderr, "pc-tex: no texture VRAM left for graphics id %d (%u bytes%s%s): it"
                    " is seated and walks, but draws as a shadow with no picture. The"
                    " field's 3D textures share %d banks (%d KB) with the map's own",
            id, tex_size, tex_ok ? "" : ", texture short", pltt_ok ? "" : ", palette short",
            pc_field_tex_banks(), pc_field_tex_banks() * 128);
    if (known) {
        fprintf(stderr, "; %u bytes left in %u blocks, largest %u", left.bytes, left.blocks,
                left.largest);
    }
    fprintf(stderr, ". PC_FIELD_TEX_BANKS=3 adds bank D; PC_TRACE_TEX=1 lists every load.\n");
}
