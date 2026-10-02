/*
 * platrevamp_billboard.c -- what an appended overworld graphics id is allowed to
 * look like, when "a person" is the wrong answer.
 *
 * The engine reaches an overworld body's renderer through four sentinel-scanned
 * tables keyed by graphics id, none of which is sized by the enum. The port's
 * content door already answers an id none of them has, and its answer is always
 * the same one: clone `OBJ_EVENT_GFX_YOUNGSTER` and read the NSBTX named in
 * `.cooked/generated/billboard_gfx.txt`. For a ported PERSON that is right --
 * the two games draw a person the same way, sixteen 32x32 frames and one
 * palette, and `tests/import_test.sh` has walked one for months.
 *
 * A follower Pokemon is not drawn that way, and it is wrong on every axis at
 * once (measured against IPGE, written up in mmo/docs/ASSETS.md):
 *
 *      frames      8, not 16
 *      palettes    2 -- a normal coat and a shiny one -- not 1
 *      size        32x32 for 535 of them and 64x64 for the other 31
 *
 * So the youngster's row draws a follower with half its frames read out of the
 * wrong half of a texture page, and draws the big ones at a quarter size. What
 * this file supplies is the row those need. It supplies ONLY that row: the walk
 * controller (`sub_02063244`) and the per-gfx info (`ov5_021ECD10`) stay the
 * youngster's on purpose, because a follower walks exactly like a person and
 * those two tables are about walking.
 *
 * WHAT THE ENGINE ASKS FOR, AND WHERE EACH PIECE COMES FROM:
 *
 *   the billboard model   an engine constant, cooked into the row.
 *                         BILLBOARD_MODEL_GENERIC_32x32 or _64x64, both of
 *                         which the engine's own table already carries --
 *                         `OBJ_EVENT_GFX_REGIGIGAS` is a 64x64 billboard that
 *                         walks, so nothing new is needed to draw a Steelix.
 *   the frame sequence    an id past the engine's own 0..22, whose blob is an
 *                         appended mmodel member. `pc_modfs` plants it; this
 *                         file never sees the bytes.
 *   the facings           a `BillboardAnim[]`, which is code and not data, so
 *                         it is built here -- from numbers the cook measured
 *                         off the sequence rather than from a constant.
 *
 * WHY THE FACINGS ARE COMPUTED AND NOT A TABLE. A gfx sequence is a flat
 * timeline and the `BillboardAnim` list is how it gets carved into one
 * animation per facing; the engine's own `generic_walk` is four equal quarters
 * of a 64-frame timeline. A follower's is four equal quarters of a 96-frame
 * one. Rather than hard-code either, the cook writes the two numbers it can
 * read straight off the sequence -- how many facings, how many frames each --
 * and this file turns them into the array. A second cooked sequence then needs
 * no code at all.
 *
 * That the two games agree on WHICH quarter is which facing is not assumed:
 * HeartGold's mmodel member 280 is Platinum's own `generic_walk.bin` byte for
 * byte, 68 bytes of it, so the sequence format and the facing convention are
 * literally the same shipped bytes on both cartridges.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "billboard.h"

#include "pc_modfs.h"

/* How many distinct cooked sequences one run may draw with. Every follower on
 * screen shares one (the walk), so this is headroom for a second and a third
 * rather than a number anything approaches. A cooked sequence past this draws
 * as the youngster would, which is visibly wrong rather than silently wrong,
 * and says so once. */
#define PLATREVAMP_BILLBOARD_SEQS 8

/* The most facings a cooked sequence may carve its timeline into. Four is what
 * a walking body is (north, south, west, east) and what every sequence in
 * either game's archive uses; the slack is so a stationary or a two-facing one
 * would fit without a rebuild. */
#define PLATREVAMP_BILLBOARD_FACINGS 8

struct seq_anims {
    int seq;
    BillboardAnim anims[PLATREVAMP_BILLBOARD_FACINGS + 1]; /* + TABLE_END */
};

static struct seq_anims sSeqs[PLATREVAMP_BILLBOARD_SEQS];
static int sNSeqs;

/* Build (or find) the facing list for one cooked sequence.
 *
 * The engine holds the pointer it is handed for as long as the billboard
 * lives, so these are built once into a static pool and never rebuilt: handing
 * back a stack array would be a dangling read one frame later. */
static const BillboardAnim *anims_for(int seq, int facings, int frames)
{
    struct seq_anims *slot;
    int i;

    for (i = 0; i < sNSeqs; i++) {
        if (sSeqs[i].seq == seq) {
            return sSeqs[i].anims;
        }
    }

    if (facings < 1 || facings > PLATREVAMP_BILLBOARD_FACINGS || frames < 1) {
        static int said;
        if (!said) {
            said = 1;
            printf("platrevamp: cooked billboard sequence %d says %d facing(s) of"
                   " %d frame(s), which is not a timeline this can carve\n",
                   seq, facings, frames);
            fflush(stdout);
        }
        return NULL;
    }

    if (sNSeqs >= PLATREVAMP_BILLBOARD_SEQS) {
        static int said;
        if (!said) {
            said = 1;
            printf("platrevamp: more than %d cooked billboard sequences in one"
                   " run; %d and any after it draw as a person\n",
                   PLATREVAMP_BILLBOARD_SEQS, seq);
            fflush(stdout);
        }
        return NULL;
    }

    slot = &sSeqs[sNSeqs++];
    slot->seq = seq;
    for (i = 0; i < facings; i++) {
        slot->anims[i].startFrame = i * frames;
        slot->anims[i].endFrame = (i + 1) * frames - 1;
        slot->anims[i].animType = BILLBOARD_ANIM_TYPE_LOOP;
    }
    /* The engine scans to the terminator rather than being told a count. */
    slot->anims[facings].startFrame = 0;
    slot->anims[facings].endFrame = 0;
    slot->anims[facings].animType = BILLBOARD_ANIM_TYPE_TABLE_END;

    printf("platrevamp: cooked billboard sequence %d -> %d facing(s) of %d frames"
           " (0..%d)\n", seq, facings, frames, facings * frames - 1);
    fflush(stdout);
    return slot->anims;
}

/*
 * The row for a cooked graphics id, or 0 to let the engine clone the
 * youngster's as it always has.
 *
 * A cooked id with no model and no sequence in its row IS a ported person, and
 * answering 0 for it is what keeps every package written before this file
 * drawing exactly as it did.
 */
int platrevamp_billboard_row(int gfx_id, int *model, int *seq,
                          const BillboardAnim **anims)
{
    struct pc_modfs_billboard row;
    struct pc_modfs_billboard_seq shape;
    const BillboardAnim *list;

    if (!pc_modfs_billboard(gfx_id, &row)) {
        return 0;
    }
    if (row.model < 0 || row.seq < 0) {
        return 0;
    }
    if (!pc_modfs_billboard_seq(row.seq, &shape)) {
        static int said;
        if (!said) {
            said = 1;
            printf("platrevamp: gfx %d asks for billboard sequence %d and no"
                   " package planted one\n", gfx_id, row.seq);
            fflush(stdout);
        }
        return 0;
    }

    list = anims_for(row.seq, shape.facings, shape.frames);
    if (list == NULL) {
        return 0;
    }

    *model = row.model;
    *seq = row.seq;
    *anims = list;
    return 1;
}

/*
 * The engine graphics id whose rows a cooked id wears -- renderer row, walk
 * controller, per-body info -- with only the texture its own, or -1. A
 * composed player look is one: a HeartGold hero sheet laid out frame for
 * frame like Platinum's player, so it is "like OBJ_EVENT_GFX_PLAYER_M" and
 * walks, runs, rides and casts with the player's own controllers. Asked by
 * three engine lookups (ov5_021ECE40.c, ov5_021ECC20.c, map_object.c) before
 * they clone the youngster.
 */
int platrevamp_billboard_like(int gfx_id)
{
    struct pc_modfs_billboard row;

    if (!pc_modfs_billboard(gfx_id, &row))
        return -1;
    return row.like;
}

/*
 * The mmodel member holding a cooked frame sequence, or -1.
 *
 * The engine's own sequence table stops at 22 and is sentinel-scanned, so an
 * id past it finds nothing and the caller asserts on the NULL. This is the
 * other half of that lookup, and it is deliberately the only thing this file
 * says about a sequence's BYTES: the blob is a member like any other and the
 * engine's own resource heap loads it.
 */
int platrevamp_billboard_seq_member(int seq_id)
{
    struct pc_modfs_billboard_seq shape;

    if (!pc_modfs_billboard_seq(seq_id, &shape)) {
        return -1;
    }
    return shape.member;
}
