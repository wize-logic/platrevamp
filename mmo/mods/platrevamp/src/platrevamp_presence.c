/* platrevamp_presence.c — the two facts Discord is told, gathered where they are.
 *
 * presence.h holds the reasoning for why the game owns this and what the wire
 * looks like. This file is the half that can only be written here: the player's
 * name off the session and the place name out of the engine's own message bank.
 *
 * THE LOCATION IS THE ENGINE'S OWN WORD FOR IT. MapHeader_GetMapLabelTextID
 * over the field's header, then the location-names bank -- which is exactly
 * where retail's journal reads the same string (journal_printer.c), so a route
 * is called what the game calls it and nothing here maintains a second table of
 * names to drift out of step. The read costs a NARC lookup, so it happens when
 * the header CHANGES and not per frame; a map with no label of its own
 * (MysteryZone, which is what the ported HeartGold headers answer as well) has
 * no honest place name and sends none rather than inventing one.
 *
 * A FIELD BEING TORN DOWN KEEPS THE LAST PLACE. Between two maps, and inside a
 * battle or a screen, there is no field map to ask; the answer then is the
 * place the player was, not blank, because a card that empties every time
 * somebody opens their bag is worse than one that lags a warp by a second.
 *
 * THE CLOCK IS mmo_plat_seconds AND NOT time(). Inside this binary time() is
 * the DS network library's, not the C library's -- it answers 0 for the whole
 * run -- so a rate limit written against it would send one update and then
 * wait forever for a second that never arrives. That was measured here, not
 * guessed: the first card went out and no map change ever moved it.
 *
 * NOTHING RUNS WITHOUT PLATREVAMP_DISCORD=1. The launcher sets it from its own
 * setting, so a headless probe, the CLI and the suite never open a socket.
 * The log below tells the two silences apart: the launcher always STATES the
 * setting, so a 0 is a player who turned presence off and an unset name is
 * nobody having asked, and only the first is worth a line.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants/heap.h"

#include "field/field_system.h"
#include "field_system.h"
#include "generated/text_banks.h"
#include "map_header.h"
#include "message.h"
#include "string_gf.h"

#include "res/text/bank/location_names.h"

#include "../../../include/charcode.h"
#include "../../../include/client.h"
#include "../../../include/platform.h"
#include "../../../include/presence.h"

/* charcode.h mirrors the engine's charcode_t as a uint16_t; this is one of the
 * two places the two meet, so it says so out loud. */
typedef char platrevamp_presence_charcode_width_check
    [sizeof(mmo_charcode) == sizeof(charcode_t) ? 1 : -1];

/* Four times a second. The socket work is a poll and, at most once every
 * fifteen seconds, one small write; there is nothing here worth a frame. */
#define PRESENCE_EVERY 15

static mmo_presence g_pres;
static int g_started;
static unsigned g_frames;
static int g_header = -1; /* the header g_place was read from */
static int g_state = MMO_PRESENCE_OFF; /* the state the log last reported */
static unsigned long g_sent;           /* activities the log last reported */
static int g_told_missing;             /* the empty-sweep line is said once */
static char g_place[MMO_PRESENCE_LINE];

/*
 * The character name arrives as the wire carried it, which client.h records as
 * Latin-1; Discord takes JSON, which is UTF-8. Nothing else in this client has
 * had to bridge those two, because everything else that draws a name hands it
 * to the engine's own glyphs.
 */
static void latin1_utf8(const char *src, char *dst, size_t cap)
{
    size_t o = 0;

    if (cap == 0)
        return;
    for (const unsigned char *s = (const unsigned char *)src; *s != '\0'; s++) {
        if (*s < 0x80) {
            if (o + 2 > cap)
                break;
            dst[o++] = (char)*s;
        } else {
            if (o + 3 > cap)
                break;
            dst[o++] = (char)(0xC0u | (*s >> 6));
            dst[o++] = (char)(0x80u | (*s & 0x3Fu));
        }
    }
    dst[o] = '\0';
}

static void refresh_place(FieldSystem *fs)
{
    String *s;
    u32 textID;
    int header;

    if (fs == NULL || fs->location == NULL || !FieldSystem_IsRunningFieldMap(fs))
        return; /* nothing to ask right now; the last place stands */
    header = (int)fs->location->mapHeaderID;
    if (header == g_header)
        return;

    g_header = header;
    textID = MapHeader_GetMapLabelTextID((enum MapHeaderID)header);
    if (textID == LocationNames_Text_MysteryZone) {
        g_place[0] = '\0';
        return;
    }
    s = MessageBank_GetNewStringFromNARC(NARC_INDEX_MSGDATA__PL_MSG,
                                         TEXT_BANK_LOCATION_NAMES, textID,
                                         HEAP_ID_FIELD2);
    if (s == NULL) {
        g_header = -1; /* try again next map change rather than cache nothing */
        return;
    }
    mmo_charcode_to_utf8((const mmo_charcode *)String_GetData(s), g_place,
                         sizeof g_place);
    String_Free(s);
}

/*
 * WHAT THE LOG SAYS, AND WHY IT SAYS IT AT ALL.
 *
 * A card that never appears has four causes and only one of them is this
 * program: the front door's setting is off, no Discord is running to be found,
 * Discord is there and refusing us, or everything worked here and Discord is
 * not showing it to anybody else. From outside they look identical -- "I don't
 * see it" -- and the one place a player can be asked for evidence is the log
 * beside their install. So each of those four is a distinct line, printed on
 * the transition and never per frame, and between them the log answers which
 * half of the problem a report is about without asking anyone to open a
 * settings page. The fourth is the one to expect: what Discord does with an
 * activity after it has been handed one is Discord's business and nothing here
 * can see it.
 */
static const char *state_word(int state)
{
    switch (state) {
    case MMO_PRESENCE_IDLE:      return "is being looked for";
    case MMO_PRESENCE_HANDSHAKE: return "is open, waiting for its reply";
    case MMO_PRESENCE_READY:     return "is listening";
    }
    return "off";
}

static void start(void)
{
    const char *on = getenv("PLATREVAMP_DISCORD");

    g_started = 1;
    if (on == NULL || strcmp(on, "1") != 0) {
        mmo_presence_init(&g_pres, ""); /* OFF, and never asked again */
        /* Said out loud, but only when somebody said it: a log with no
         * presence line at all is a build too old to have this, which is a
         * different answer from a setting that is off, and a report cannot
         * tell them apart otherwise. An unset name is the headless side of
         * the house and prints nothing, because a suite that greps stdout
         * should not have to know this line exists. */
        if (on != NULL)
            printf("platrevamp: discord presence off (launcher setting)\n");
        return;
    }
    mmo_presence_init(&g_pres, mmo_presence_app_id());
    printf("platrevamp: discord presence on\n");
    g_state = g_pres.state;
}

/* One line per change of state, and one per card that leaves. Both are rare --
 * a connect, a handshake, and at most one activity every fifteen seconds -- so
 * neither can fill a log. */
static void log_progress(void)
{
    if (g_pres.state != g_state) {
        g_state = g_pres.state;
        if (g_state == MMO_PRESENCE_READY)
            g_told_missing = 0; /* a later loss is worth saying again */
        printf("platrevamp: discord %s\n", state_word(g_state));
    }
    /* The commonest answer of the four, and the only one whose evidence is
     * otherwise a SILENCE: every candidate was tried and none of them opened.
     * retry_at is the tell -- it is zero until a sweep has run out -- so this
     * needs no clock of its own. Said once, because the sweep repeats every
     * fifteen seconds for as long as the session lasts. */
    if (g_pres.state == MMO_PRESENCE_IDLE && g_pres.retry_at != 0
        && !g_told_missing) {
        g_told_missing = 1;
        printf("platrevamp: discord not found -- is the desktop app running? "
               "(the browser and phone apps have no pipe to talk to)\n");
    }
    if (g_pres.sent != g_sent) {
        g_sent = g_pres.sent;
        if (g_pres.location[0] == '\0' && g_pres.player[0] == '\0')
            printf("platrevamp: discord card cleared\n");
        else
            printf("platrevamp: discord card sent: %s / %s\n",
                   g_pres.location, g_pres.player);
    }
}

void platrevamp_presence_tick(FieldSystem *fs, platrevamp_client *c)
{
    const platrevamp_world_state *ws = NULL;
    char who[MMO_PRESENCE_LINE];

    if (!g_started)
        start();
    if (g_pres.state == MMO_PRESENCE_OFF)
        return;
    if (++g_frames % PRESENCE_EVERY != 0)
        return;

    if (c != NULL && platrevamp_client_status(c) == PLATREVAMP_IN_GAME)
        ws = platrevamp_client_world_state(c);

    if (ws == NULL || !ws->valid || ws->name[0] == '\0') {
        /* Not in a world: the title, the character list, a session that ended.
         * Two empty lines is a clear, and the card goes away. */
        mmo_presence_set(&g_pres, "", "");
        g_header = -1;
        g_place[0] = '\0';
    } else {
        latin1_utf8(ws->name, who, sizeof who);
        refresh_place(fs);
        /* Not until the first map has been asked. A session reaches IN_GAME a
         * second or two before its field is up, and a card sent in that gap
         * carries a name and no place -- then Discord's own rate limit holds
         * the real one back for fifteen seconds, which is the first thing
         * anybody would see. Measured, not guessed. */
        if (g_header != -1)
            mmo_presence_set(&g_pres, g_place, who);
    }

    mmo_presence_tick(&g_pres, mmo_plat_seconds());
    log_progress();
}

void platrevamp_presence_shutdown(void)
{
    if (g_started)
        mmo_presence_close(&g_pres);
}
