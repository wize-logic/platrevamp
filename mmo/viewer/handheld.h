/* handheld.h -- a Linux handheld's touch panel and its buttons, for the window
 * (view_input.c) and the front door (launch_hand.c). Include SDL first.
 *
 * THE PANEL IS READ FROM THE KERNEL, not from SDL, because a compositor decides which screen a touch is on and
 * says so to one window. Weston, which Anbernic's own system runs, gives a
 * panel it was told nothing about to the first screen, which on the RG DS
 * Plus is the top one: every touch of the bottom screen went to the window
 * that takes none (2026-12-25). The panel itself is in no doubt.
 *
 * PLATREVAMP_TOUCH names the panel, as the kernel does or by its path.
 */
#ifndef HANDHELD_H
#define HANDHELD_H

#if defined(__linux__) && !defined(__ANDROID__)

#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

enum { HAND_NONE = 0, HAND_DOWN, HAND_MOVE, HAND_UP };

struct hand_touch {
    int fd;             /* -1 while there is none */
    int retry;          /* asks until the next look, after it went */
    int lo[2], span[2]; /* each axis's first value, and how many it has */
    int slots;          /* the panel numbers its fingers (protocol B) */
    int slot;           /* the finger the kernel is telling of */
    int pen;            /* the finger that counts: the first to land */
    int at[16][2];      /* where each is, in the panel's units */
    int logged;         /* events said in the log so far */
    int touching;       /* that finger, as the events have it */
    int met;            /* protocol A: a finger was told of in this report */
    int told;           /* that report has had its first finger already */
    int down;           /* what the caller was last told */
};

static int hand_touch_open(struct hand_touch *t)
{
    const char *want = getenv("PLATREVAMP_TOUCH");
    struct input_absinfo a;
    int i;

    memset(t, 0, sizeof *t);
    t->fd = -1;
    t->retry = 120;
    if (want == NULL || want[0] == '\0')
        return 0;
    for (i = 0; i < 32 && t->fd < 0; i++) {
        char path[32], name[128] = "";

        if (want[0] == '/') {
            t->fd = open(want, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
            break;
        }
        snprintf(path, sizeof path, "/dev/input/event%d", i);
        t->fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (t->fd < 0)
            continue;
        ioctl(t->fd, EVIOCGNAME(sizeof name - 1), name);
        if (strcmp(name, want) != 0) {
            close(t->fd);
            t->fd = -1;
        }
    }
    if (t->fd < 0) {
        fprintf(stderr, "touch: no panel '%s' to read\n", want);
        return 0;
    }
    for (i = 0; i < 2; i++) {
        int code = i ? ABS_MT_POSITION_Y : ABS_MT_POSITION_X;
        /* The kernel tells of a change alone, so a finger that lands on the
         * last one's row or column is told of without it. */
        struct { unsigned code; int value[16]; } was = { (unsigned)code, { 0 } };

        t->span[i] = i ? 768 : 1024;
        if (ioctl(t->fd, EVIOCGABS(code), &a) >= 0 && a.maximum > a.minimum) {
            t->lo[i] = a.minimum;
            t->span[i] = a.maximum - a.minimum + 1;
        }
        if (ioctl(t->fd, EVIOCGMTSLOTS(sizeof was), &was) >= 0) {
            int f;

            for (f = 0; f < 16; f++)
                t->at[f][i] = was.value[f];
        }
    }
    t->slots = ioctl(t->fd, EVIOCGABS(ABS_MT_SLOT), &a) >= 0 && a.maximum > 0;
    if (t->slots && a.value >= 0 && a.value < 16)
        t->slot = t->pen = a.value;     /* said again only when it changes */
    fprintf(stderr, "touch: reading '%s', %d x %d, %s\n", want, t->span[0],
            t->span[1], t->slots ? "by slot" : "by report");
    return 1;
}

/*
 * What the first finger has done since the last call, with where it is in
 * *x and *y, 0 to 1 across the panel. One landing or lifting at a time and
 * the rest at the next call: both users look at the button once a frame, and
 * a tap that began and ended inside one would be no tap at all.
 */
static int hand_touch_next(struct hand_touch *t, float *x, float *y)
{
    struct input_event ev;
    int got = HAND_NONE;
    ssize_t n;

    if (t->fd < 0) {
        /* Sleep can take a panel away and bring it back. */
        if (getenv("PLATREVAMP_TOUCH") != NULL && --t->retry <= 0)
            hand_touch_open(t);
        return HAND_NONE;
    }
    while ((n = read(t->fd, &ev, sizeof ev)) == (ssize_t)sizeof ev) {
        if (t->logged < 40) {
            t->logged++;
            fprintf(stderr, "touch: %d/%x=%d\n", ev.type, ev.code, ev.value);
        }
        if (ev.type == EV_ABS) {
            int f = t->slots ? t->slot : 0;

            if (ev.code == ABS_MT_SLOT) {
                t->slots = 1;
                t->slot = ev.value;
            } else if (f < 0 || f > 15 || (!t->slots && t->told)) {
                /* another finger's */
            } else if (ev.code == ABS_MT_POSITION_X) {
                t->at[f][0] = ev.value;
                t->met = 1;
            } else if (ev.code == ABS_MT_POSITION_Y) {
                t->at[f][1] = ev.value;
                t->met = 1;
            } else if (ev.code == ABS_MT_TRACKING_ID && t->slots) {
                if (ev.value >= 0 && !t->touching) {
                    t->pen = f;
                    t->touching = 1;
                } else if (ev.value < 0 && f == t->pen) {
                    t->touching = 0;
                }
            }
            continue;
        }
        /* Some panels say this and never that a finger's number has ended. */
        if (ev.type == EV_KEY && ev.code == BTN_TOUCH && t->slots) {
            t->touching = ev.value != 0;
            continue;
        }
        if (ev.type != EV_SYN)
            continue;
        if (ev.code == SYN_MT_REPORT) {
            t->told = t->met;
            continue;
        }
        if (ev.code == SYN_DROPPED)
            t->touching = t->met = 0;
        else if (ev.code != SYN_REPORT)
            continue;
        if (!t->slots)
            t->touching = t->met;
        t->met = t->told = 0;
        *x = ((float)(t->at[t->pen][0] - t->lo[0]) + 0.5f) / (float)t->span[0];
        *y = ((float)(t->at[t->pen][1] - t->lo[1]) + 0.5f) / (float)t->span[1];
        if (t->touching != t->down) {
            t->down = t->touching;
            return t->down ? HAND_DOWN : HAND_UP;
        }
        if (t->down)
            got = HAND_MOVE;
    }
    if (n < 0 && errno != EAGAIN && errno != EINTR) {
        close(t->fd);
        t->fd = -1;
        t->retry = 120;
        if (t->down) {
            t->down = 0;
            return HAND_UP;
        }
    }
    return got;
}

/*
 * PLATREVAMP_PAD_MAP, a mapping without its first two fields, for every pad.
 * One in SDL_GAMECONTROLLERCONFIG outranks any a program adds, and the
 * firmware's goes by the letters where SDL goes by the places, so A came out
 * as B (2026-12-25): that one is put aside, before the pads are started here.
 */
static void hand_pads(const char *who)
{
    const char *map = getenv("PLATREVAMP_PAD_MAP");
    char guid[40], line[640];
    int i, n;

    if (map == NULL)
        return;
    SDL_SetHintWithPriority(SDL_HINT_GAMECONTROLLERCONFIG, "",
                            SDL_HINT_OVERRIDE);
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0)
        return;
    n = SDL_NumJoysticks();
    for (i = 0; i < n; i++) {
        SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(i), guid,
                                  sizeof guid);
        snprintf(line, sizeof line, "%s,Handheld,%s", guid, map);
        fprintf(stderr, "%s: pad %d: %s (%s)%s\n", who, i,
                SDL_JoystickNameForIndex(i), guid,
                SDL_GameControllerAddMapping(line) < 0 ? ": not mapped" : "");
    }
    if (n < 1)
        fprintf(stderr, "%s: no pad found\n", who);
}

#endif
#endif
