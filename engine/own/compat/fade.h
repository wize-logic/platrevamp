/*
 * fade.h -- one screen's fade, between screen_fade.c, which starts them and
 * says when they are over, and screen_fade_funcs.c, which shows them.
 */
#ifndef FADE_H
#define FADE_H

#include "screen_fade.h"

struct Fade {
    enum FadeType type;
    enum DSScreen screen;
    u16 color;
    int step, steps;
    int frame, framesPerStep; /* of this step */
};

/* The colour behind every layer (screen_fade.c). */
void SetScreenBackdrop(enum DSScreen screen, u16 color);

/* Whether a type ends covered, not clear. */
BOOL Fade_Closes(enum FadeType type);

/* Covers the screen, or readies it to be covered. */
void Fade_Begin(struct Fade *fade);

/* One tick. TRUE once there is nothing left to show. */
BOOL Fade_Run(struct Fade *fade);

/* Leaves the screen as it stands. */
void Fade_Stop(const struct Fade *fade);

/* Hides everything on a screen behind a colour. */
void Fade_Cover(enum DSScreen screen, u16 color);

/* Leaves the screen clear, or all of the fade's colour, with no fade running. */
void Fade_End(const struct Fade *fade);

#endif /* FADE_H */
