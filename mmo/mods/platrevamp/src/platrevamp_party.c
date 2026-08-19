/*
 * platrevamp_party.c -- the party monitor on the Poketch.
 *
 * The store is platrevamp_client_party (s2c 0x13 PARTY). This file
 * paints six rows of name, level and current HP on stock id 4
 * (PARTYSTATUS). The engine party is empty and stays that way: the
 * stock app reads SaveData_GetParty for icons, HP bars, held item
 * and status, and the record does not name held item or status, so
 * seating it would draw those as none. Max HP is not on the wire.
 */

#include <stdio.h>
#include <string.h>

#include "constants/heap.h"
#include "message_util.h"
#include "string_gf.h"

#include "../../../include/charcode.h"
#include "../../../include/client.h"
#include "../../../include/partywin.h"

#include "platrevamp_poketch_app.h"

typedef char platrevamp_party_rows_fit[
    (PLATREVAMP_PARTY_MAX <= MMO_PARTYWIN_ROWS) ? 1 : -1];
typedef char platrevamp_party_cols_match[
    (MMO_PARTYWIN_APP_COLS == PLATREVAMP_POKETCH_COLS) ? 1 : -1];
typedef char platrevamp_party_app_rows_match[
    (MMO_PARTYWIN_APP_ROWS == PLATREVAMP_POKETCH_ROWS) ? 1 : -1];

static int sCount;
static int sHaveLast;
static int sEgg[PLATREVAMP_PARTY_MAX];
static int sLevel[PLATREVAMP_PARTY_MAX];
static int sHp[PLATREVAMP_PARTY_MAX];
static u16 sSpecies[PLATREVAMP_PARTY_MAX];
static u16 sDex[PLATREVAMP_PARTY_MAX];
static char sName[PLATREVAMP_PARTY_MAX][32];
static char sLast[MMO_PARTYWIN_APP_ROWS][MMO_PARTYWIN_APP_COLS + 1];

static void copy_field(char *dst, size_t cap, const char *src)
{
    size_t k;

    if (dst == NULL || cap == 0)
        return;
    if (src == NULL)
        src = "";
    for (k = 0; src[k] != '\0' && k < cap - 1; k++)
        dst[k] = src[k];
    dst[k] = '\0';
}

static void put_uint_buf(char *dst, size_t cap, int v)
{
    char digits[10];
    int d = 0;
    unsigned u;
    size_t n = 0;

    if (dst == NULL || cap == 0)
        return;
    if (v < 0)
        v = 0;
    u = (unsigned)v;
    if (u == 0)
        digits[d++] = '0';
    while (u > 0 && d < 10) {
        digits[d++] = (char)('0' + (u % 10));
        u /= 10;
    }
    while (d > 0 && n + 1 < cap)
        dst[n++] = digits[--d];
    dst[n] = '\0';
}

static void latin1_from_string(const String *src, char *dst, size_t cap)
{
    uint8_t utf16[96];
    mmo_charcode_result r;
    size_t i, n = 0;

    if (cap == 0)
        return;
    dst[0] = '\0';
    if (src == NULL)
        return;
    r = mmo_charcode_to_utf16le(String_GetData(src), utf16, sizeof utf16);
    for (i = 0; i + 1 < r.written * 2 && n + 1 < cap; i += 2) {
        unsigned cp = (unsigned)utf16[i] | ((unsigned)utf16[i + 1] << 8);

        dst[n++] = (cp < 256) ? (char)cp : '?';
    }
    dst[n] = '\0';
}

static void fill_species_name(int i)
{
    String *s;

    if (sName[i][0] != '\0')
        return;
    if (sEgg[i]) {
        copy_field(sName[i], sizeof sName[i], "EGG");
        return;
    }
    if (sSpecies[i] != 0) {
        s = MessageUtil_SpeciesName(sSpecies[i], HEAP_ID_POKETCH_APP);
        if (s != NULL) {
            latin1_from_string(s, sName[i], sizeof sName[i]);
            String_Free(s);
            if (sName[i][0] != '\0')
                return;
        }
    }
    if (sDex[i] != 0)
        put_uint_buf(sName[i], sizeof sName[i], (int)sDex[i]);
}

static void log_rows(const mmo_partywin_app *layout)
{
    int i;

    if (layout == NULL)
        return;
    for (i = 0; i < MMO_PARTYWIN_APP_ROWS; i++)
        printf("platrevamp: poketch party row %d [%s]\n", i, layout->line[i]);
    memcpy(sLast, layout->line, sizeof sLast);
    sHaveLast = 1;
}

void platrevamp_party_bind(const platrevamp_party *p)
{
    int i, n;

    sCount = 0;
    memset(sName, 0, sizeof sName);
    memset(sEgg, 0, sizeof sEgg);
    memset(sLevel, 0, sizeof sLevel);
    memset(sHp, 0, sizeof sHp);
    memset(sSpecies, 0, sizeof sSpecies);
    memset(sDex, 0, sizeof sDex);
    if (p == NULL || !p->valid)
        return;
    n = p->count;
    if (n < 0)
        n = 0;
    if (n > PLATREVAMP_PARTY_MAX)
        n = PLATREVAMP_PARTY_MAX;
    for (i = 0; i < n; i++) {
        copy_field(sName[i], sizeof sName[i], p->mon[i].nickname);
        sEgg[i] = p->mon[i].egg;
        sLevel[i] = p->mon[i].level;
        sHp[i] = p->mon[i].hp;
        sSpecies[i] = p->mon[i].species;
        sDex[i] = p->mon[i].dex_id;
    }
    sCount = n;
}

static void fill_party(platrevamp_poketch_rows *rows, void *ctx)
{
    mmo_partywin_line list[PLATREVAMP_PARTY_MAX];
    mmo_partywin_app app;
    int i;

    (void)ctx;
    if (rows == NULL)
        return;
    memset(list, 0, sizeof list);
    for (i = 0; i < sCount; i++) {
        fill_species_name(i);
        list[i].name = sName[i];
        list[i].egg = sEgg[i];
        list[i].level = sLevel[i];
        list[i].hp = sHp[i];
    }
    mmo_partywin_render(list, sCount, &app);
    /* InitApp can run before the party container lands, so New() may
     * print PARTY / NONE; fill reprints when the bound rows move. */
    if (sHaveLast && memcmp(sLast, app.line, sizeof sLast) != 0)
        log_rows(&app);
    memset(rows, 0, sizeof(*rows));
    for (i = 0; i < PLATREVAMP_POKETCH_ROWS && i < MMO_PARTYWIN_APP_ROWS; i++) {
        size_t n = 0;

        while (app.line[i][n] != '\0' && n < PLATREVAMP_POKETCH_COLS) {
            rows->line[i][n] = app.line[i][n];
            n++;
        }
        rows->line[i][n] = '\0';
    }
}

BOOL platrevamp_party_poketch_new(void **app, PoketchSystem *poketchSys,
                               BgConfig *bgConfig, u32 appID)
{
    mmo_partywin_line list[PLATREVAMP_PARTY_MAX];
    mmo_partywin_app layout;
    BOOL ok;
    int i;

    sHaveLast = 0;
    ok = platrevamp_poketch_app_start(app, poketchSys, bgConfig, appID,
                                   fill_party, NULL, NULL);

    printf("platrevamp: poketch app %s (%u)\n", ok ? "started" : "failed", appID);
    if (!ok)
        return ok;
    printf("platrevamp: poketch party ready\n");
    memset(list, 0, sizeof list);
    for (i = 0; i < sCount; i++) {
        fill_species_name(i);
        list[i].name = sName[i];
        list[i].egg = sEgg[i];
        list[i].level = sLevel[i];
        list[i].hp = sHp[i];
    }
    mmo_partywin_render(list, sCount, &layout);
    log_rows(&layout);
    return ok;
}
