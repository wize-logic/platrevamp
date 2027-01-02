#include "own_room.h"

#include <stdio.h>
#include <string.h>

static int failures;

/* `#` is taken and `.` is free. */
static void finds(const char *map, int count, int want)
{
    uint8_t slots[32];
    const int size = (int)strlen(map);
    int got;

    for (int i = 0; i < size; i++) {
        slots[i] = map[i] == '#';
    }
    got = own_room_find(slots, size, count);
    if (got != want) {
        printf("  FAIL %d in %s: wanted %d, got %d\n", count, map, want, got);
        failures++;
    }
}

static void marks(const char *before, int first, int count, bool taken, const char *want)
{
    uint8_t slots[32];
    char got[33] = { 0 };
    const int size = (int)strlen(before);

    for (int i = 0; i < size; i++) {
        slots[i] = before[i] == '#';
    }
    own_room_mark(slots, size, first, count, taken);
    for (int i = 0; i < size; i++) {
        got[i] = slots[i] ? '#' : '.';
    }
    if (strcmp(got, want) != 0) {
        printf("  FAIL %d+%d in %s: wanted %s, got %s\n", first, count, before, want, got);
        failures++;
    }
}

int main(void)
{
    finds("........", 3, 0);
    finds("........", 8, 0);
    finds("........", 9, OWN_NO_ROOM);
    finds("##......", 2, 2);
    finds("#.#..#...", 2, 3);
    finds("#.#..#...", 3, 6); /* past two gaps that are too short */
    finds("#.#.#.#", 2, OWN_NO_ROOM);
    finds("########", 1, OWN_NO_ROOM);
    finds("", 1, OWN_NO_ROOM);

    marks("......", 1, 3, true, ".###..");
    marks("######", 4, 1, false, "####.#");
    marks("......", 4, 9, true, "....##"); /* over either end */
    marks("......", -2, 3, true, "#.....");
    marks("......", 9, 3, true, "......");

    printf("own_room: %s\n", failures ? "FAILED" : "all checks passed");
    return failures != 0;
}
