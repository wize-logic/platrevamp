/*
 * pc_mi.h -- told when a memory call has written the palettes or video memory.
 *
 * Those are plain memory here, and a few of the game's files fill or clear them
 * by address. engine/own keeps its own copy of what they hold (display.c).
 */
#ifndef POKEPLATINUM_PC_MI_H
#define POKEPLATINUM_PC_MI_H

#include <stdint.h>

extern void (*pc_mi_on_display_write)(uint32_t at, uint32_t size);

#endif /* POKEPLATINUM_PC_MI_H */
