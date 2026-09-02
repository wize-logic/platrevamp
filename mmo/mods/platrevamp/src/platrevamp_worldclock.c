/*
 * platrevamp_worldclock.c -- the hour and the date everyone shares.
 *
 * A cartridge asks the console it is sitting in, which is right for one
 * player and wrong for a world: two people standing in the same grass would
 * be in different hours, and the server already rolls its night encounter
 * tables and its seasons off ONE clock (server.game's WorldClock). So the
 * server states the world's date and time in the join seat and this keeps it;
 * the engine's own RTC cache is filled from here instead of from the modeled
 * chip, so everything that ever asked the console -- the area lighting's
 * schedule above all -- answers with the world's hour rather than the host's.
 *
 * The port's modeled clock starts at a fixed epoch (2009-03-22 10:00) and
 * advances only with frames, so before this every session was that same
 * March morning forever: no dusk, no night, no month rolling into the next
 * season. Measured 2026-08-31 -- ported Johto rendered in permanent
 * mid-morning light, which reads as a pale wash over HeartGold's own
 * materials and was reported as the maps looking wrong.
 *
 * Only the seat sets it. Between seats the clock runs on the host's own
 * seconds (mmo_plat_seconds, never time() -- the DS network library defines a
 * time() of its own that answers 0 for the whole run in the fused build), so
 * an hour of play is an hour of world time and midnight arrives while the
 * player is standing there.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <nitro.h>

#include "field_system.h"
#include "unk_020559DC.h"

#include "../../../include/platform.h"

extern FieldSystem *pc_lab_field_system(void);

/* The seat's six bytes: years since 2000, month, day, hour, minute, second. */
#define WORLD_CLOCK_BYTES 6

static int s_have;
static int s_year, s_month, s_day, s_hour, s_min, s_sec;
static long s_at;      /* mmo_plat_seconds() when the seat arrived */

static const u8 kDaysInMonth[13] = {
    0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
};

static int days_in_month(int y, int m)
{
    /* 2000..2099, where every fourth year is a leap year. */
    if (m == 2 && (y % 4) == 0)
        return 29;
    return kDaysInMonth[m];
}

/* Day of week, 0 = Sunday, for a 20yy-mm-dd (Sakamoto). RTCWeek is that
 * same numbering, and the engine's date readers carry the field along. */
static int weekday(int y, int m, int d)
{
    static const int t[] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
    int yy = 2000 + y;

    if (m < 3)
        yy -= 1;
    return (yy + yy / 4 - yy / 100 + yy / 400 + t[m - 1] + d) % 7;
}

/* The server's statement of what time it is in the world. */
void platrevamp_world_clock_seat(const u8 *b, int len)
{
    if (b == NULL || len < WORLD_CLOCK_BYTES)
        return;
    if (b[0] > 99 || b[1] < 1 || b[1] > 12 || b[2] < 1 || b[2] > 31
        || b[3] > 23 || b[4] > 59 || b[5] > 59) {
        printf("platrevamp: the world clock arrived as %u-%u-%u %u:%u:%u,"
               " which is not a date -- kept the one we had\n",
               b[0], b[1], b[2], b[3], b[4], b[5]);
        return;
    }
    s_year = b[0];
    s_month = b[1];
    s_day = b[2];
    s_hour = b[3];
    s_min = b[4];
    s_sec = b[5];
    s_at = mmo_plat_seconds();
    s_have = 1;
    printf("platrevamp: the world says it is 20%02d-%02d-%02d %02d:%02d:%02d\n",
           s_year, s_month, s_day, s_hour, s_min, s_sec);
}

/* WHAT A SCRIPT IS ACTUALLY TOLD, which is not this. A script asking for the
 * hour is answered out of the save's GameTime, not out of the chip: the field
 * copies the one into the other on every frame it is not running a task
 * (sub_020559DC), and only once a whole minute has passed. So the reading
 * that decides the nurse's greeting is a minute behind at worst and frozen at
 * worst-worst, and this says which. PLATREVAMP_CLOCK_REPORT=1, and only when the
 * answer changes. */
static void report(int h, int mi)
{
    static int last = -2;
    static int on = -1;
    FieldSystem *fs;
    int now;

    if (on < 0)
        on = getenv("PLATREVAMP_CLOCK_REPORT") != NULL;
    if (!on)
        return;
    fs = pc_lab_field_system();
    if (fs == NULL)
        return;
    now = (int)FieldSystem_GetTimeOfDay(fs);
    if (now == last)
        return;
    last = now;
    printf("platrevamp: the world is at %02d:%02d and a script asking the hour"
           " is told %d\n", h, mi, now);
}

/* What time it is now: the seat plus the seconds since it arrived. Answers 0
 * before the server has said, and the engine keeps its own clock then. */
int platrevamp_world_clock(RTCDate *date, RTCTime *time)
{
    long elapsed;
    int y, mo, d, h, mi, s;

    if (!s_have)
        return 0;
    elapsed = mmo_plat_seconds() - s_at;
    if (elapsed < 0)
        elapsed = 0;

    y = s_year;
    mo = s_month;
    d = s_day;
    s = s_sec + (int)(elapsed % 60);
    elapsed /= 60;
    mi = s_min + (int)(elapsed % 60);
    elapsed /= 60;
    h = s_hour + (int)(elapsed % 24);
    elapsed /= 24;

    if (s >= 60) { s -= 60; mi++; }
    if (mi >= 60) { mi -= 60; h++; }
    if (h >= 24) { h -= 24; elapsed++; }
    while (elapsed > 0) {
        int dim = days_in_month(y, mo);
        long step = (long)(dim - d) + 1;

        if (elapsed < step) {
            d += (int)elapsed;
            break;
        }
        elapsed -= step;
        d = 1;
        if (++mo > 12) {
            mo = 1;
            y++;
        }
    }

    if (date != NULL) {
        date->year = (u32)y;
        date->month = (u32)mo;
        date->day = (u32)d;
        date->week = (RTCWeek)weekday(y, mo, d);
    }
    if (time != NULL) {
        time->hour = (u32)h;
        time->minute = (u32)mi;
        time->second = (u32)s;
    }
    report(h, mi);
    return 1;
}
