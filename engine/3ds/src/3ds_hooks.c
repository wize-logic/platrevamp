/*
 * 3ds/src/3ds_hooks.c -- the frame hooks pc/src calls into the labs, answered
 * by a console that does not host them.
 *
 * WHY THIS FILE EXISTS AT ALL. pc/src's per-frame path calls eleven functions
 * that belong to the PC port's build-machine workflow: nine lab entry points
 * out of pc_video_frame_end() and the differential checkpoint out of
 * OS_Halt(). Every one of those calls is unconditional -- the lab decides for
 * itself, from an environment variable, that it has nothing to do -- so as
 * long as the calls are there the labs are reachable, and `--gc-sections`
 * keeps 43,718 bytes of text and 292,168 bytes of .bss in the image for code
 * that cannot run here.
 *
 * THE TWELFTH IS NOT A FRAME HOOK, and it was missed until 7.10 measured the
 * link with the metric `--gc-sections` cannot hide. pc/patches/src/main.c.patch
 * puts a pc_lab_boot() call in the game's own boot path, so it is not reached
 * through pc_video.c at all and was not in the frame-hook sweep 7.2 did. It is
 * a strong undefined reference in src/main.o today; the linker does not
 * complain only because nothing calls NitroMain yet (5.3), so the whole game
 * is collected. That would have surfaced as a link failure at 5.3 instead of
 * as a name here.
 *
 * WHAT THE LABS ARE, and why "cannot run here" is not a guess. They mint a
 * save by driving the game, sweep every species through the sprite path,
 * decode every message bank, and play every sequence -- each one driven by a
 * PC_LAB* variable, each one writing files into a build directory, and three
 * of them calling exit() from inside a frame. A console has no environment to
 * set, no build directory, and nothing that survives exit() mid-frame. 9.2's
 * answer for saves is to copy one the PC port made.
 *
 * WHY NO-OPS AND NOT #ifdef IN pc/src. The alternative was a __3DS__ branch
 * around the call sites in pc_video.c and pc_os_lite.c. That edits a file
 * both ports compile, which brings pc/tests/run_tests.py into this port's
 * gate for a change that buys nothing: the call sites are correct, they are
 * simply calling something this host does not have. A no-op here is the same
 * shape as every other symbol 3ds/src supplies in pc/src's name -- the caller
 * asks and does not learn which host it is on.
 *
 * WHY NOT WEAK. A weak definition would let a lab that came back later win by
 * linking, which sounds like a courtesy and is really a way for one of these
 * files to return without anybody deciding it should. Strong definitions mean
 * putting a lab back is a multiple-definition error and therefore a decision.
 *
 * The eleventh is pc_diff_frame(): the port's half of the melonDS
 * differential runner, which needs an oracle trace and a machine to compare
 * against. pc_lab_key_item_frame() is the newest, and it arrived here the
 * way the next one will: as a link failure naming it.
 *
 * The classification these eleven come out of is 3ds/tests/pc_src_class.py.
 */

#include "3ds_hooks.h"

/* pc_video.c declares these at its call site rather than in a header, so
 * there is no header to include; the signature is the one it declares. */

void pc_lab_frame(unsigned long long frame)
{
    (void)frame;
}

/*
 * 0 is "no lab mode", which is the answer that makes main.c take the game's
 * own intro. The PC file returns 1 or 2 to mean "a lab has already put a save
 * in place, skip to it", and neither can happen here.
 */
int pc_lab_boot(void *saveData)
{
    (void)saveData;
    return 0;
}

void pc_lab_battle_frame(unsigned long long frame)
{
    (void)frame;
}

void pc_lab_save_frame(unsigned long long frame)
{
    (void)frame;
}

void pc_lab_grow_frame(unsigned long long frame)
{
    (void)frame;
}

void pc_lab_contest_frame(unsigned long long frame)
{
    (void)frame;
}

void pc_lab_underground_frame(unsigned long long frame)
{
    (void)frame;
}

void pc_lab_key_item_frame(unsigned long long frame)
{
    (void)frame;
}

void pc_lab_sprite_frame(unsigned long long frame)
{
    (void)frame;
}

void pc_lab_text_frame(unsigned long long frame)
{
    (void)frame;
}

void pc_lab_audio_frame(unsigned long long frame)
{
    (void)frame;
}

void pc_diff_frame(unsigned long long frame)
{
    (void)frame;
}
