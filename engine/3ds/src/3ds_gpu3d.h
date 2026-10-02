/*
 * 3ds/src/3ds_gpu3d.h -- the DS 3D engine, on the PICA. 11.9.
 *
 * pc/hw/pc_gpu3d.c is the geometry half in C -- matrices, lighting, clipping,
 * the viewport transform -- and pc/hw/pc_gpu3d_soft.c is the rasterizer that
 * turns its polygon list into 256x192 pixels on the CPU. On this console that
 * rasterizer is 201.9 ms of a 311.5 ms field frame (11.1, measured on
 * hardware), which is why the field is the scene this port cannot run and why
 * 11.9 exists: swap the rasterizer, keep the geometry.
 *
 * THE SURVEY IS FIRST IN THIS FILE AND IT IS FIRST IN THE TASK, which is the
 * rule 11.1 left and 11.4 followed: a renderer states its subset in numbers
 * before it writes a line of GPU code. The design sketch lists
 * eight features to port -- texture formats through a cache, toon through a
 * LUT, fog through C3D_FogLut, shadow volumes through the stencil, edge
 * marking with no clean PICA answer at all -- and it lists them as a design,
 * not as a measurement. Some of them this game never asks for. Which ones is
 * a count, and this file is the count.
 *
 * WHAT IT COUNTS AND WHY EACH ONE DECIDES SOMETHING.
 *
 *   the render registers, per frame -- toon or highlight, alpha test, alpha
 *   blending, anti-aliasing, edge marking, fog, the rear-plane bitmap. Each
 *   of these is a chunk of PICA work, and one that fires on no frame is a
 *   chunk that is not written. Edge marking is the one with no clean answer,
 *   so how often it is on is the difference between a design problem and a
 *   paragraph in the write-up.
 *
 *   the texture formats, per polygon -- the sketch names six this game "uses"
 *   and a converter is a day of work each. The list is a guess until this
 *   says so.
 *
 *   the polygon attribute, per polygon -- shadow volumes, wireframe, the
 *   depth-equal test, per-polygon fog, the 1-dot rule, the far-plane rule.
 *   Every one is a rasterizer rule the PICA does not have natively.
 *
 *   the distinct textures a frame samples, and what they weigh -- expanded to
 *   RGBA8 that is what a texture cache has to hold to serve a frame without
 *   thrashing, and it is the number that says whether the cache is a few
 *   hundred kilobytes or more than this console has.
 *
 * THE COUNTS ARE HOST-INDEPENDENT, so the emulator answers them exactly. What
 * the emulator gets wrong is time -- 11.2 priced a change at seventeen times
 * less than the console did -- and there is no time in this report. A cost
 * measured here would be worthless; a count is not.
 *
 * THE SURVEY READS THE PUBLISHED LIST, i.e. the frame the rasterizer has just
 * drawn, and it reads it through the same pc_gpu3d_render_polygons() the
 * rasterizer does. It changes no guest state, allocates nothing, and its cost
 * is inside PERF_GPU3D with the rasterizer's own.
 */

#ifndef POKEPLATINUM_3DS_GPU3D_H
#define POKEPLATINUM_3DS_GPU3D_H

#include <stdio.h>

/*
 * One frame of the 3D engine, after SWAP_BUFFERS published its list and the
 * rasterizer drew it. Called from 3ds/src/3ds_gpu3d_wrap.c, which is already
 * wrapped around exactly that event.
 *
 * A frame with no polygons on it is still a frame and is still counted: "the
 * 3D engine ran and had nothing to draw" and "the 3D engine did not run" are
 * different facts, and the second is most of this game.
 */
void gpu3d_survey(void);

/* The running totals, into the frame-time report beside 11.4's. */
void gpu3d_report(FILE *f);

/*
 * Frames the survey has seen with at least one polygon on them, since the run
 * began. The frame-time report samples it per window for the reason 11.4's
 * eligible count is sampled per window: it says whether a window is over a
 * scene with 3D on it at all, so two runs can be compared over the same one.
 */
unsigned long gpu3d_poly_frames(void);

/* Self-test, the same shape every model in this port carries. */
int gpu3d_selftest(int *ranOut);

#endif /* POKEPLATINUM_3DS_GPU3D_H */
