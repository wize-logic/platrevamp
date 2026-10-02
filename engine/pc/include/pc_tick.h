/*
 * pc_tick.h -- the overworld at one vblank per tick (PC_FIELD_HZ).
 * See pc_tick.c for the mechanism and the two answers a tick hands out.
 */
#ifndef PC_TICK_H
#define PC_TICK_H

/* 30 or 60; the console's 30 unless PC_FIELD_HZ says otherwise. */
int pc_tick_field_hz(void);

/* Called at the top of every field application tick with whether the map
 * is running; at 60 a running map makes this tick a single-vblank one. */
void pc_tick_field_begin(int fieldRunning);

/* A scene whose every task counts ticks (the encounter effect) asks for the
 * console's two waits while it runs; cleared when the map stops running. */
void pc_tick_hold(int on);

/* 2 on a single-vblank tick, else 1: divide a per-tick distance by it and
 * multiply a tick count by it. */
int pc_tick_scale(void);

/* Non-zero when something that merely counts ticks may advance: every
 * tick at 30, every second one at 60. Valid through the loop's tail after
 * the tick's own vblank wait. */
int pc_tick_counts(void);

#endif
