/*
 * own_room.h -- places in a row of numbered slots, a byte for each: zero when
 * it is free.
 */
#ifndef OWN_ROOM_H
#define OWN_ROOM_H

#include <stdbool.h>
#include <stdint.h>

#define OWN_NO_ROOM -1

/* The first run of `count` free slots, or OWN_NO_ROOM. */
int own_room_find(const uint8_t *slots, int size, int count);
/* Takes or frees a run, as much of it as there are slots for. */
void own_room_mark(uint8_t *slots, int size, int first, int count, bool taken);

#endif /* OWN_ROOM_H */
