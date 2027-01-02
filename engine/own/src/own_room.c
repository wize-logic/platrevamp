#include "own_room.h"

int own_room_find(const uint8_t *slots, int size, int count)
{
    int run = 0;

    for (int i = 0; i < size; i++) {
        run = slots[i] ? 0 : run + 1;
        if (run >= count) {
            return i + 1 - count;
        }
    }
    return OWN_NO_ROOM;
}

void own_room_mark(uint8_t *slots, int size, int first, int count, bool taken)
{
    const int end = first + count < size ? first + count : size;

    for (int i = first < 0 ? 0 : first; i < end; i++) {
        slots[i] = taken;
    }
}
