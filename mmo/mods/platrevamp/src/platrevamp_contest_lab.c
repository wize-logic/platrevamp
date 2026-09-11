/* platrevamp_contest_lab.c — a link Super Contest with nobody at the keyboard.
 *
 * WHAT WAS MISSING. The engine's own contest station (`PC_LAB_CONTEST`, in
 * pc/src/pc_lab.c) enters an OFFICIAL contest: it builds the DTO, calls
 * Contest_Init and runs the rounds, skipping the Contest Hall lobby's four
 * screens. It cannot enter a LINK one, and could not be taught to: a link
 * contest's group is this client's server and its queue, which the port knows
 * nothing about. So the only door to the one mode that needs a wire was the
 * Hearthome lobby's bytecode -- a walk, a receptionist, three text menus and a
 * party menu -- and none of that drives from a script. A link contest was
 * therefore untestable except by four people at four windows, which is what
 * this file is for: the same skipping of the lobby, on this side of the fence,
 * where the queue is.
 *
 * WHAT IT SKIPS AND WHAT IT DOES NOT. Only the lobby. The queue request is the
 * one `platrevamp_contest_club_take` sends when a player answers the receptionist,
 * the seat that comes back is the server's, the pipe it opens is
 * platrevamp_contest_link.c's, and everything from Contest_Init onwards is the
 * engine's own contest -- Contest_SetUpLinkContest, the opening exchange, the
 * three rounds out of overlays 17 and 22, the scoring and Contest_EndContest.
 * Nothing about the contest is simulated here and nothing is faked when the
 * group is short: `npcCount = 4 - connectionCount` is the engine's, so two or
 * three players is two or three players and the rest are its own rivals.
 *
 * AND IT HOLDS THE PEN, BECAUSE THE ACTING ROUND IS PEN-ONLY. Overlay 22 reads
 * PAD_BUTTON_A in exactly two places and neither is the move menu; the four
 * move boxes are a `TouchScreen_IsTouchInHitTable`. A keypad-only run sits on
 * "Which move is your choice?" for ever -- measured twice on 2026-09-04, at
 * 140,000 frames each. A frame-addressed PC_INPUT script can tap them, and that
 * is how the official contest was first driven, but it cannot be used here: a
 * link contest starts on the frame the SERVER seats it, which is a different
 * frame on every client and is not known when the script is written. So the
 * taps are made from here instead, gated on the contest actually running, and
 * the cadence is the one that worked: a box, a release, an A for the judge
 * screen behind it, and on to the next box, four boxes round.
 *
 * The seam is pc_input_live(), the port's own live-input funnel -- the same one
 * the viewer's keys and pen go through. It is written from platrevamp_mod_frame,
 * which the main loop runs after OS_WaitIrq (where a PC_INPUT script would have
 * been applied) and before RunApplication (where the game reads the pad), so a
 * drive from here overrides a script rather than fighting it.
 *
 * Environment:
 *   PLATREVAMP_LAB_CONTEST_LINK="<rank> <type> <slot>"  ask for one and run it
 *   PLATREVAMP_LAB_CONTEST_AT=<frame>                   the frame it asks on
 *   PLATREVAMP_LAB_CONTEST_PEN=0                        leave the pen alone
 *   PLATREVAMP_LAB_CONTEST_PERIOD=<frames>              taps further apart
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "field/field_system.h"
#include "field_system.h"

#include "../../../include/client.h"
#include "../../../include/endpoint.h"

/* platrevamp_contest.c: the run itself, the same entry the debug menu uses, with
 * the link flag that makes it a group's contest rather than a solo one. */
extern int platrevamp_contest_start(FieldSystem *fs, FieldTask *caller, int rank,
                                 int type, int competition, int slot, int link);

/* platrevamp_contest_link.c: the pipe the seat opens, and whether it is up. The
 * pipe going down is also how this file hears that the contest is over --
 * platrevamp_contest_link_ended closes it from the run's own teardown. */
extern int platrevamp_contest_link_open(void);
extern int platrevamp_contest_pipe_up(void);

/* pc/src/pc_input.c: the live keypad and pen. `keys` is the PAD_Read-positive
 * mask; the pen coordinates are lower-screen pixels. */
extern void pc_input_live(unsigned keys, int touch_on, unsigned x, unsigned y);

/* CONTEST_COMPETITION_LINK_OR_OFFICIAL: all three rounds, in order. Restated
 * rather than pulling constants/contests.h in for one name. */
#define LAB_COMPETITION 2

#define PAD_A 0x0001u

enum {
    LAB_OFF = 0,
    LAB_WAIT_FIELD,   /* parsed, waiting for the frame and a settled field */
    LAB_ASKED,        /* the queue request is out */
    LAB_SEATED,       /* the pipe is up and the run has been started */
    LAB_DONE,
};

/* Every button the three rounds put under the pen, as the centre of the rect the
 * round tests against. Taken out of the tables rather than off a screenshot,
 * because a contest has THREE of these layouts and a driver written against one
 * sits for ever on the other two -- which is exactly what happened: a run tuned
 * on the acting round's four move boxes reached the dance round, tapped where
 * nothing was, and both seats waited on each other for 100,000 frames with the
 * dance buttons drawn and untouched.
 *
 * `TouchScreenRect` is {top, bottom, left, right}, so a centre is
 * ((left+right)/2, (top+bottom)/2).
 *
 *   the acting round's 2x2 move grid   ov17_0223F7E4.c, Unk_ov17_022532D0
 *   the dance round's LEFT/JUMP/RIGHT  ov17_0223F7E4.c, Unk_ov17_022532A8
 *     with FRONT along the bottom
 *   the four-way diamond               ov17_022492DC.c, Unk_ov17_02254564
 *
 * A tap that lands where the round in front of it has no button does nothing,
 * so sweeping all twelve costs only the time to walk them. */
static const struct { unsigned x, y; } PEN_POINT[] = {
    {  64,  52 }, { 192,  52 }, {  64, 148 }, { 192, 148 },
    {  40,  68 }, { 128,  68 }, { 215,  68 }, { 127, 164 },
    { 128,  40 }, { 128, 136 }, {  48,  80 }, { 208,  80 },
};

/* One tap and the A behind it, in frames from the top of a cycle.
 *
 * Short, and far shorter than the drive that first worked, for a reason worth
 * writing down: the dance round is not a menu, it is a rhythm, and a press has
 * to arrive while it is being asked for. Twelve points at the old 45 frames is
 * a full sweep every nine seconds of played time, and a seat that is COPYING a
 * routine rather than setting one then sits with its four buttons drawn and
 * never answers -- which stops every other seat, because a barrier waits for
 * everyone. Measured deterministically: seat 3 of a four-player contest,
 * 4182/2326/2326/2325 commands, twice, the last seat one short.
 *
 * TWO WAYS OF TAPPING MORE OFTEN WERE MEASURED AND BOTH WERE WORSE, which is
 * why this is the shape it is. Halving the cycle to 8 frames stopped a
 * four-seat contest that settles at these gaps; interleaving the dance buttons
 * with the rest (a sweep of 16 points instead of 12) stopped it too. The round
 * is a rhythm rather than a menu and it is answered by a pen at a human's pace,
 * so the numbers below are the ones an official contest was first driven with,
 * left alone. What they do NOT do is make a copying seat certain -- roughly one
 * run in four stops with a seat that never answered its dance -- and what would
 * is reading the step the round is asking for, which is in overlay 17's state,
 * and pressing that instead of sweeping. */
#define PEN_TOUCH   0
#define PEN_RELEASE 7
#define PEN_PRESS   10
#define PEN_CLEAR   13
#define PEN_PERIOD  16

static platrevamp_client *s_client;
static int s_state;
static int s_rank, s_type, s_slot;
static unsigned long s_at = 3000;
static unsigned long s_frame;
static unsigned long s_asked_at;
static unsigned long s_seated_at;
static int s_pen = 1;
static unsigned long s_period = PEN_PERIOD;
static int s_box;
static int s_last_have = -1;
static int s_start_tries;

/* How long a seated seat waits for a settled frame to start its contest on.
 * Ten seconds of played time, which is far longer than anything the field does
 * on its own and short enough that the seats still waiting are told. */
#define CONTEST_START_FRAMES 600

void platrevamp_contest_lab_attach(platrevamp_client *c)
{
    s_client = c;
}

static void lab_parse(void)
{
    /* Doors, not reports: they make the game enter a contest it was never
     * asked to enter and hold the pen through it, so a release reads them as
     * unset (include/endpoint.h). */
    const char *s = platrevamp_dev_env("PLATREVAMP_LAB_CONTEST_LINK");
    const char *at = platrevamp_dev_env("PLATREVAMP_LAB_CONTEST_AT");
    const char *pen = platrevamp_dev_env("PLATREVAMP_LAB_CONTEST_PEN");
    const char *period = platrevamp_dev_env("PLATREVAMP_LAB_CONTEST_PERIOD");

    if (s == NULL || s[0] == '\0')
        return;
    if (sscanf(s, "%d %d %d", &s_rank, &s_type, &s_slot) != 3) {
        printf("platrevamp: contest lab — PLATREVAMP_LAB_CONTEST_LINK wants"
               " '<rank> <type> <party slot>', got '%s'\n", s);
        return;
    }
    if (at != NULL && at[0] != '\0')
        s_at = strtoul(at, NULL, 0);
    if (pen != NULL && pen[0] == '0')
        s_pen = 0;
    if (period != NULL && period[0] != '\0') {
        s_period = strtoul(period, NULL, 0);
        if (s_period < PEN_CLEAR + 2)
            s_period = PEN_CLEAR + 2;
    }
    s_state = LAB_WAIT_FIELD;
    printf("platrevamp: contest lab — will ask for a rank %d type %d link contest"
           " with party slot %d at frame %lu\n", s_rank, s_type, s_slot + 1,
           s_at);
}

/* The pen, while a contest is up. Runs on the cycle above and nothing else
 * touches the pad, so a run that reaches a round that wants one answers it. */
static void lab_pen(void)
{
    unsigned long t;

    if (!s_pen)
        return;
    t = (s_frame - s_seated_at) % s_period;
    if (t == PEN_TOUCH) {
        pc_input_live(0, 1, PEN_POINT[s_box].x, PEN_POINT[s_box].y);
        s_box = (s_box + 1) % (int)(sizeof PEN_POINT / sizeof *PEN_POINT);
    } else if (t == PEN_RELEASE) {
        pc_input_live(0, 0, 0, 0);
    } else if (t == PEN_PRESS) {
        /* The move menu has a second screen behind it that the menu gives no
         * hint of: which judge should rate the performance. A is what answers
         * it, and it is also what clears the standings between rounds. */
        pc_input_live(PAD_A, 0, 0, 0);
    } else if (t == PEN_CLEAR) {
        pc_input_live(0, 0, 0, 0);
    }
}

/* Called once a frame from platrevamp_mod_frame, with the field and whether it is
 * settled. `settled` is what the contest needs: FieldSystem_CreateTask asserts
 * against a task already running, and Contest_Init wants a save and a map. */
void platrevamp_contest_lab_frame(FieldSystem *fs, int settled)
{
    static int parsed;
    const platrevamp_contest *ct;

    if (!parsed) {
        parsed = 1;
        lab_parse();
    }
    if (s_state == LAB_OFF || s_state == LAB_DONE)
        return;

    s_frame++;
    if (s_client == NULL)
        return;

    switch (s_state) {
    case LAB_WAIT_FIELD:
        if (s_frame < s_at || !settled)
            return;
        if (platrevamp_client_contest_queue(s_client, s_rank, s_type, s_slot) != 0) {
            printf("platrevamp: contest lab — the queue request would not send\n");
            s_state = LAB_DONE;
            return;
        }
        s_asked_at = s_frame;
        s_state = LAB_ASKED;
        printf("platrevamp: contest lab — asked at frame %lu\n", s_frame);
        return;

    case LAB_ASKED:
        ct = platrevamp_client_contest(s_client);
        if (ct == NULL)
            return;
        if (ct->valid) {
            /* The seat can arrive on a frame the field is not idle on -- twenty
             * seconds pass between the ask and the answer, and a peer arriving
             * or a script starting is enough. So this waits for a settled frame
             * rather than giving up on the first busy one: every OTHER seat is
             * already in this contest and each barrier waits for this one, so
             * abandoning here would hang all of them. */
            if (!settled) {
                if (++s_start_tries > CONTEST_START_FRAMES) {
                    printf("platrevamp: contest lab — the field would not settle"
                           " in %d frames, so this seat leaves rather than"
                           " holding the others\n", CONTEST_START_FRAMES);
                    platrevamp_client_contest_leave(s_client);
                    s_state = LAB_DONE;
                }
                return;
            }
            if (!platrevamp_contest_link_open()) {
                printf("platrevamp: contest lab — the seat arrived but the pipe"
                       " would not open\n");
                platrevamp_client_contest_leave(s_client);
                s_state = LAB_DONE;
                return;
            }
            if (!platrevamp_contest_start(fs, NULL, ct->rank, ct->type,
                                       LAB_COMPETITION, s_slot, 1)) {
                printf("platrevamp: contest lab — the contest would not start\n");
                platrevamp_client_contest_leave(s_client);
                s_state = LAB_DONE;
                return;
            }
            s_seated_at = s_frame;
            s_box = 0;
            s_state = LAB_SEATED;
            return;
        }
        if (!ct->queued) {
            printf("platrevamp: contest lab — the queue request was refused\n");
            s_state = LAB_DONE;
            return;
        }
        if (ct->queued_want > 0 && ct->queued_have != s_last_have) {
            s_last_have = ct->queued_have;
            printf("platrevamp: contest lab — queued (%d of %d waiting)\n",
                   ct->queued_have, ct->queued_want);
        }
        /* Nothing here gives up: the lobby holds a short group for twenty
         * seconds and a headless run passes that in a few thousand frames, so
         * a wait that goes on is a finding rather than a timeout to swallow.
         * Say so every ten thousand frames instead. */
        if ((s_frame - s_asked_at) % 10000 == 0)
            printf("platrevamp: contest lab — still queued after %lu frames\n",
                   s_frame - s_asked_at);
        return;

    case LAB_SEATED:
        if (!platrevamp_contest_pipe_up()) {
            /* platrevamp_contest_link_ended closed it from the run's teardown,
             * which is the contest being over and reported. */
            printf("platrevamp: contest lab — done at frame %lu (%lu frames of"
                   " contest)\n", s_frame, s_frame - s_seated_at);
            pc_input_live(0, 0, 0, 0);
            s_state = LAB_DONE;
            return;
        }
        lab_pen();
        if ((s_frame - s_seated_at) % 20000 == 0)
            printf("platrevamp: contest lab — %lu frames in, still running\n",
                   s_frame - s_seated_at);
        return;
    }
}
