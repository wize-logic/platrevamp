/*
 * inproc.c -- the game's half of running inside the front door's process.
 * include/inproc.h says what the arrangement is.
 */
#include <stdio.h>
#include <string.h>

#include "inproc.h"
#include "platform.h"

int mmo_inproc_front_door(void)
{
#if defined(__ANDROID__)
    return 0;
#else
    static int known = -1;
    char exe[1024];
    const char *base;
    int i;

    if (known >= 0)
        return known;
    known = 0;
    if (mmo_plat_exe_path(exe, sizeof exe) != 0)
        return known;
    base = mmo_plat_last_sep(exe);
    base = base != NULL ? base + 1 : exe;
    /* By hand rather than strncasecmp, which msvcrt spells differently: the
     * Windows file system does not care about case and neither may this. */
    for (i = 0; i < 12; i++) {
        char c = base[i];

        if (c >= 'A' && c <= 'Z')
            c = (char)(c - 'A' + 'a');
        if (c != "pokeplatinum"[i]) {
            known = 1;
            break;
        }
    }
    return known;
#endif
}

static volatile int park_asked;
static volatile int park_done;
static volatile int framed;

int mmo_inproc_game_framed(void)
{
    return framed;
}

void mmo_inproc_park_request(void)
{
    park_asked = 1;
}

int mmo_inproc_parked(void)
{
    return park_done;
}

void mmo_inproc_checkpoint(void)
{
    framed = 1;
    if (!park_asked)
        return;
    /* What the frame printed so far is the end of this session's log. */
    fflush(NULL);
    park_done = 1;
    for (;;)
        mmo_plat_sleep_us(1000 * 1000);
}
