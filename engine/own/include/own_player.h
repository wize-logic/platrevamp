/*
 * own_player.h -- where an animation is, and where it goes next.
 */
#ifndef OWN_PLAYER_H
#define OWN_PLAYER_H

#include <stdbool.h>
#include <stdint.h>

/* 4096 is one tick, or a speed of one. */
#define OWN_TICK 4096

enum own_play_mode {
    OWN_PLAY_ONCE,         /* and stay on the last step */
    OWN_PLAY_LOOP,         /* from the first step, then over and over from `again` */
    OWN_PLAY_ROUND_ONCE,   /* to the last step and back, and stay there */
    OWN_PLAY_ROUND_LOOP,   /* to and fro */
};

/* Steps one after another, each shown for some ticks. One of none is passed
 * through and never shown. */
struct own_timeline {
    enum own_play_mode mode;
    int steps, again;
    int (*ticks)(const void *of, int step);
    const void *of;
};

struct own_player {
    int step;
    int shown;     /* the step, or the one before it that has a length */
    int32_t time;  /* how long the step has been shown */
    int32_t speed; /* below zero plays the other way */
    bool playing, backwards;
};

/* Plays from the start, or the end if it plays the other way. */
void own_player_start(struct own_player *p, const struct own_timeline *line);
/* Goes back there and no more: what has stopped stays stopped, and what is on
 * its way back starts from the end. */
void own_player_rewind(struct own_player *p, const struct own_timeline *line);
/* Puts it on a step. One of no length is left at the next advance, and what was
 * shown before stays till then. */
void own_player_go_to(struct own_player *p, const struct own_timeline *line, int step);
/* `time` later. Returns whether the step may have changed. */
bool own_player_advance(struct own_player *p, const struct own_timeline *line, int32_t time);

#endif /* OWN_PLAYER_H */
