/* platrevamp_hud.c — publish the six apps onto "<channel>.hud" for the window.
 *
 * Headless runs never open the page. A window that finds none keeps presenting
 * guest pixels, which is every screenshot pin. The in-guest Poketch is
 * untouched. */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants/heap.h"
#include "field/field_system.h"
#include "field_system.h"
#include "field_task.h"
#include "message_util.h"
#include "party.h"
#include "pokedex.h"
#include "pokemon.h"
#include "savedata.h"
#include "string_gf.h"

#include "../../../include/charcode.h"
#include "../../../include/client.h"
#include "../../../include/hud_channel.h"
#include "../../../include/platform.h"
#include "../../../include/region.h"
#include "../../../include/status_channel.h"

extern FieldSystem *pc_lab_field_system(void);
extern int platrevamp_font_export(uint8_t *gfx, uint8_t *advance, unsigned max,
                               uint32_t *out_n);
extern int platrevamp_apps_busy(void); /* platrevamp_apps.c */
/* platrevamp_encounter.c: which engine party slot a server record sits in, and
 * whether the seated party is still the one the mirror describes. */
extern int platrevamp_party_engine_slot(s64 id);
extern int platrevamp_party_seat_is_current(const platrevamp_client *c);

static struct platrevamp_hud_shm *g_hud;
static uint32_t g_cmd_tail;
static int g_font_sent;

static void put_str(char *dst, size_t cap, const char *src)
{
    size_t n = 0;

    if (dst == NULL || cap == 0)
        return;
    if (src == NULL)
        src = "";
    while (src[n] != '\0' && n + 1 < cap) {
        dst[n] = src[n];
        n++;
    }
    dst[n] = '\0';
}

/* platrevamp_label.c: this frame's projected plates. */
extern int platrevamp_label_plate_count(void);
extern int platrevamp_label_plate_at(int i, int *x, int *y, const char **name);

int platrevamp_hud_windowed(void)
{
    return g_hud != NULL;
}

static mmo_shm g_hud_page = MMO_SHM_INIT;

void platrevamp_hud_open(void)
{
    const char *chan = getenv("PC_VIEW");
    char name[128];
    struct platrevamp_hud_shm *s;

    if (g_hud != NULL)
        return;
    if (chan == NULL || chan[0] == '\0')
        return;
    snprintf(name, sizeof name, "%s%s", chan, PLATREVAMP_HUD_SUFFIX);

    if (mmo_shm_create(&g_hud_page, name, sizeof *s) != 0) {
        fprintf(stderr, "platrevamp: no hud page '%s' (%s)\n", name,
                mmo_plat_error());
        return;
    }

    s = (struct platrevamp_hud_shm *)g_hud_page.addr;
    memset(s, 0, sizeof *s);
    s->version = PLATREVAMP_HUD_VERSION;
    s->writer = (uint32_t)mmo_plat_pid();
    __atomic_store_n(&s->magic, PLATREVAMP_HUD_MAGIC, __ATOMIC_RELEASE);
    g_hud = s;
    g_cmd_tail = s->cmd_head;
    printf("platrevamp: hud page '%s' published\n", name);
}

static void maybe_font(void)
{
    struct platrevamp_hud_font font;

    if (g_hud == NULL || g_font_sent)
        return;
    memset(&font, 0, sizeof font);
    font.cell = PLATREVAMP_HUD_CELL;
    if (!platrevamp_font_export(font.gfx[0], font.advance, PLATREVAMP_HUD_GLYPHS,
                             &font.glyph_n))
        return;
    platrevamp_hud_publish_font(g_hud, &font);
    g_font_sent = 1;
}

static uint32_t lower_now(FieldSystem *fs)
{
    if (fs == NULL)
        return PLATREVAMP_HUD_LOWER_GUEST;
    if (FieldSystem_HasChildProcess(fs))
        return PLATREVAMP_HUD_LOWER_GUEST;
    /* Every engine screen that owns the two DS screens rides
     * processManager->child (FieldSystem_StartChildProcess). A field that is
     * down with no child is a map reload or an app's fade frames, and retail
     * keeps the Poketch up through those -- reporting GUEST here made the
     * window flash the second screen for the length of a warp's reload. */
    if (!FieldSystem_IsRunningFieldMap(fs))
        return PLATREVAMP_HUD_LOWER_POKETCH;
    if (FieldSystem_GetPoketchSystem() == NULL)
        return PLATREVAMP_HUD_LOWER_GUEST;
    return PLATREVAMP_HUD_LOWER_POKETCH;
}

static void fill_chat(struct platrevamp_hud_snap *s, const platrevamp_client *c)
{
    platrevamp_event ev[PLATREVAMP_HUD_CHAT_N];
    int n, i;

    if (c == NULL)
        return;
    n = platrevamp_client_chat(c, ev, PLATREVAMP_HUD_CHAT_N);
    if (n < 0)
        n = 0;
    if (n > (int)PLATREVAMP_HUD_CHAT_N)
        n = (int)PLATREVAMP_HUD_CHAT_N;
    s->chat_n = (uint32_t)n;
    for (i = 0; i < n; i++) {
        s->chat[i].type = (uint32_t)ev[i].chat.type;
        put_str(s->chat[i].sender, sizeof s->chat[i].sender, ev[i].chat.sender);
        put_str(s->chat[i].text, sizeof s->chat[i].text, ev[i].chat.text);
    }
}

static void latin1_from_string(const String *src, char *dst, size_t cap)
{
    uint8_t utf16[96];
    mmo_charcode_result r;
    size_t i, n = 0;

    if (dst == NULL || cap == 0)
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

static void party_name(const platrevamp_party_mon *mon, char *dst, size_t cap)
{
    String *s;

    if (dst == NULL || cap == 0)
        return;
    dst[0] = '\0';
    if (mon == NULL)
        return;
    if (mon->nickname[0] != '\0') {
        put_str(dst, cap, mon->nickname);
        return;
    }
    if (mon->egg) {
        put_str(dst, cap, "Egg");
        return;
    }
    if (mon->species != 0) {
        s = MessageUtil_SpeciesName(mon->species, HEAP_ID_SYSTEM);
        if (s != NULL) {
            latin1_from_string(s, dst, cap);
            String_Free(s);
            if (dst[0] != '\0')
                return;
        }
    }
    if (mon->dex_id != 0) {
        char num[12];

        snprintf(num, sizeof num, "%u", (unsigned)mon->dex_id);
        put_str(dst, cap, num);
    }
}

/* What the party strip draws that the wire does not carry, and the current HP
 * when the engine is the half that knows it.
 *
 * WHY THE ENGINE AND NOT THE WIRE. A party record carries level, nature, IVs
 * and EVs and the current HP -- no maximum and no status byte. The engine's
 * own seated party has both, computed by Pokemon_CalcStats from the record's
 * own nature, IVs and EVs (platrevamp_encounter.c seat_build_mon) with arithmetic
 * identical to the server's, so this reads them back out of the Party the seat
 * already wrote rather than recomputing anything.
 *
 * AND WHY THE CURRENT HP TOO, SOMETIMES. The mirror only moves when the server
 * sends a container, and in a session where this client runs the fights
 * nothing about a fight reaches the server until it is over: the strip sat on
 * the pre-battle HP for the whole of a battle, through a potion, through a
 * level-up, and stepped once when the outcome report came back -- or never, if
 * the report could not be carried. The engine holds the live copy of every
 * monster it has been given, so while the seat is still the mirror's (nothing
 * has arrived that the engine has not been handed) the engine's HP is the
 * newer number and this publishes it. The moment the server does send a
 * container that stops being true, and the mirror's own HP -- a Centre heal,
 * a server-run battle -- shows immediately, without waiting for the reseat.
 *
 * PAIRED BY ID, NOT BY INDEX. The seat skips eggs and species this client
 * cannot draw, so engine slot i is not server slot i; one egg in the first
 * slot used to shift every card after it onto a neighbour's numbers. A slot
 * the engine is not holding publishes a zero maximum, which the window draws
 * as a full bar rather than an empty one. */
static void fill_party_engine(struct platrevamp_hud_snap *s, const platrevamp_client *c,
                              const platrevamp_party *p, const FieldSystem *fs)
{
    Party *party;
    int i, n, engine_live;

    if (fs == NULL || fs->saveData == NULL)
        return;
    party = SaveData_GetParty(fs->saveData);
    if (party == NULL)
        return;
    n = Party_GetCurrentCount(party);
    engine_live = platrevamp_party_seat_is_current(c);
    for (i = 0; i < (int)s->party_n; i++) {
        int slot = platrevamp_party_engine_slot(p->mon[i].id);
        Pokemon *mon;

        if (slot < 0 || slot >= n)
            continue;
        mon = Party_GetPokemonBySlotIndex(party, slot);
        if (mon == NULL)
            continue;
        s->party[i].max_hp = Pokemon_GetValue(mon, MON_DATA_MAX_HP, NULL);
        s->party[i].status = Pokemon_GetValue(mon, MON_DATA_STATUS, NULL);
        if (engine_live)
            s->party[i].hp = (uint32_t)Pokemon_GetValue(mon, MON_DATA_HP, NULL);
    }
}

static void fill_party(struct platrevamp_hud_snap *s, const platrevamp_client *c,
                       const FieldSystem *fs)
{
    const platrevamp_party *p;
    int i, n;

    if (c == NULL)
        return;
    p = platrevamp_client_party(c);
    if (p == NULL || !p->valid)
        return;
    n = p->count;
    if (n > (int)PLATREVAMP_HUD_PARTY_N)
        n = (int)PLATREVAMP_HUD_PARTY_N;
    s->party_n = (uint32_t)n;
    for (i = 0; i < n; i++) {
        party_name(&p->mon[i], s->party[i].name, sizeof s->party[i].name);
        s->party[i].species = p->mon[i].species;
        s->party[i].level = (uint32_t)p->mon[i].level;
        s->party[i].hp = (uint32_t)p->mon[i].hp;
        s->party[i].egg = p->mon[i].egg ? 1u : 0u;
    }
    fill_party_engine(s, c, p, fs);
}

/* Retail's instance window (s2c 0xD3 / 0xD4). The triples are all the wire
 * carries; the table that names them is not on it. */
static void fill_objectives(struct platrevamp_hud_snap *s, const platrevamp_client *c)
{
    const platrevamp_objectives *o;
    int i, n;

    if (c == NULL)
        return;
    o = platrevamp_client_objectives(c);
    if (o == NULL || !o->valid)
        return;
    n = o->count;
    if (n > (int)PLATREVAMP_HUD_OBJECTIVE_N)
        n = (int)PLATREVAMP_HUD_OBJECTIVE_N;
    s->objective_n = (uint32_t)n;
    for (i = 0; i < n; i++) {
        s->objective[i].id = (int32_t)o->entry[i].id;
        s->objective[i].value = (int32_t)o->entry[i].value;
        s->objective[i].count = (int32_t)o->entry[i].count;
    }
}

static void fill_friends(struct platrevamp_hud_snap *s, const platrevamp_client *c)
{
    const platrevamp_friends *f;
    int i, n;

    if (c == NULL)
        return;
    f = platrevamp_client_friends(c);
    if (f == NULL || !f->valid)
        return;
    n = f->count;
    if (n > (int)PLATREVAMP_HUD_FRIEND_N)
        n = (int)PLATREVAMP_HUD_FRIEND_N;
    s->friends_n = (uint32_t)n;
    for (i = 0; i < n; i++) {
        put_str(s->friends[i].name, sizeof s->friends[i].name, f->entry[i].name);
        s->friends[i].online = f->entry[i].online ? 1u : 0u;
    }
}

static void fill_guild(struct platrevamp_hud_snap *s, const platrevamp_client *c)
{
    const platrevamp_guild *g;
    int i, n;

    if (c == NULL)
        return;
    g = platrevamp_client_guild(c);
    if (g == NULL || !g->valid || !g->in_guild)
        return;
    put_str(s->guild.name, sizeof s->guild.name, g->profile.name);
    put_str(s->guild.tag, sizeof s->guild.tag, g->profile.tag);
    put_str(s->guild.motd, sizeof s->guild.motd, g->profile.message);
    n = g->member_count;
    if (n > (int)PLATREVAMP_HUD_MEMBER_N)
        n = (int)PLATREVAMP_HUD_MEMBER_N;
    s->guild.member_n = (uint32_t)n;
    for (i = 0; i < n; i++) {
        put_str(s->guild.member[i].name, sizeof s->guild.member[i].name,
                g->member[i].name);
        s->guild.member[i].online = g->member[i].online ? 1u : 0u;
    }
}

static void fill_map(struct platrevamp_hud_snap *s, const platrevamp_client *c)
{
    const platrevamp_world_state *ws;
    platrevamp_event live[PLATREVAMP_HUD_PEER_N];
    int n, i;
    char map[32];

    if (c == NULL)
        return;
    ws = platrevamp_client_world_state(c);
    if (ws != NULL && ws->valid) {
        put_str(s->map.region, sizeof s->map.region, mmo_region_name(ws->region));
        snprintf(map, sizeof map, "map %d", ws->map_id);
        put_str(s->map.name, sizeof s->map.name, map);
        s->map.x = (uint32_t)ws->x;
        s->map.y = (uint32_t)ws->y;
    }
    n = platrevamp_client_live_entities(c, live, PLATREVAMP_HUD_PEER_N);
    if (n < 0)
        n = 0;
    if (n > (int)PLATREVAMP_HUD_PEER_N)
        n = (int)PLATREVAMP_HUD_PEER_N;
    s->map.peer_n = (uint32_t)n;
    for (i = 0; i < n; i++)
        put_str(s->map.peer[i], sizeof s->map.peer[i], live[i].entity.name);
}

static void fill_net(struct platrevamp_hud_snap *s, const platrevamp_client *c,
                     uint32_t flags, const char *reason)
{
    platrevamp_status st;
    platrevamp_battle_state battle;

    s->net.latency_ms = -1;
    if (c == NULL)
        return;
    st = platrevamp_client_status(c);
    s->net.state = (uint32_t)st;
    if ((st == PLATREVAMP_FAILED || st == PLATREVAMP_DISCONNECTED) &&
        reason != NULL && reason[0] != '\0')
        put_str(s->net.reason, sizeof s->net.reason, reason);
    (void)flags;
    battle = platrevamp_client_battle_state(c);
    if (battle == PLATREVAMP_BATTLE_ENTERING)
        put_str(s->net.battle, sizeof s->net.battle, "BATTLE...");
    else if (battle == PLATREVAMP_BATTLE_ACTIVE)
        put_str(s->net.battle, sizeof s->net.battle, "IN BATTLE - B TO RUN");
}

/* The nameplates this frame's render projected, copied into the snapshot the
 * window reads. platrevamp_label.c says why the window draws them rather than the
 * game: at --hd3d 2 and above the port re-composes the panel and a plate
 * painted on the guest surface never reaches the screen. */
static void fill_plates(struct platrevamp_hud_snap *s)
{
    int i, n = platrevamp_label_plate_count();
    int x, y;
    const char *name;

    if (n > PLATREVAMP_HUD_PLATE_N)
        n = PLATREVAMP_HUD_PLATE_N;
    for (i = 0; i < n; i++) {
        if (!platrevamp_label_plate_at(i, &x, &y, &name))
            break;
        s->plate[i].x = (int32_t)x;
        s->plate[i].y = (int32_t)y;
        put_str(s->plate[i].name, sizeof s->plate[i].name, name);
    }
    s->plate_n = (uint32_t)i;
}

static struct platrevamp_hud_snap g_last;
static int g_have_last;

/* The plates alone, at the end of the frame that projected them.
 *
 * The rest of the snapshot is filled from the comms hook at the top of the
 * frame, which is a frame before the render that places a plate -- and a name
 * one frame behind the head it belongs to is a name that swims when its owner
 * walks. So this re-publishes the last snapshot with this frame's plates in it,
 * after the labels have been projected. */
void platrevamp_hud_publish_plates(void)
{
    if (g_hud == NULL || !g_have_last)
        return;
    fill_plates(&g_last);
    platrevamp_hud_publish(g_hud, &g_last);
}

void platrevamp_hud_publish_now(platrevamp_client *c, uint32_t flags,
                             const char *reason, const char *compose,
                             int composing, const char *compose_to)
{
    FieldSystem *fs = pc_lab_field_system();
    struct platrevamp_hud_snap snap;

    if (g_hud == NULL)
        return;
    maybe_font();
    memset(&snap, 0, sizeof snap);
    snap.lower = lower_now(fs);
    /* No app: the device is vanilla now, and the window's UI layer is the
     * home of every host screen. The field is kept for the page layout. */
    snap.app = PLATREVAMP_HUD_APP_CHAT;
    snap.composing = composing ? 1u : 0u;
    put_str(snap.compose, sizeof snap.compose, compose);
    put_str(snap.compose_to, sizeof snap.compose_to, compose_to);
    snap.font_ready = g_font_sent ? 1u : 0u;
    /* A screen this client asked the engine for counts too: while the bag is
     * up there is no field map at all, so the two conditions below are both
     * false and the window's own HUD would sit bright across it. */
    snap.guest_busy = ((fs != NULL && FieldSystem_IsRunningFieldMap(fs)
                        && (fs->task != NULL
                            || FieldSystem_HasChildProcess(fs)))
                       || platrevamp_apps_busy())
                      ? 1u : 0u;
    /* A fresh character has no dex; retail disables the button, and the
     * window needs the fact to draw the same refusal. */
    snap.has_dex = (fs != NULL && fs->saveData != NULL &&
                    Pokedex_IsObtained(SaveData_GetPokedex(fs->saveData)))
                       ? 1u : 0u;
    fill_chat(&snap, c);
    fill_party(&snap, c, fs);
    fill_friends(&snap, c);
    fill_guild(&snap, c);
    fill_map(&snap, c);
    fill_objectives(&snap, c);
    fill_net(&snap, c, flags, reason);
    fill_plates(&snap);
    if (g_have_last && memcmp(&g_last, &snap, sizeof snap) == 0)
        return;
    g_last = snap;
    g_have_last = 1;
    platrevamp_hud_publish(g_hud, &snap);
}

unsigned platrevamp_hud_take_cmds(uint32_t *dst, unsigned max)
{
    uint32_t dropped = 0;

    if (g_hud == NULL || dst == NULL || max == 0)
        return 0;
    return platrevamp_hud_read_cmds(g_hud, &g_cmd_tail, dst, max, &dropped);
}

/* The name a consumed CMD_PLAYER carried; "" with no page. The pointer is
 * into the page's own slot: copy it before the ring can wrap. */
const char *platrevamp_hud_cmd_name(int32_t arg)
{
    if (g_hud == NULL)
        return "";
    return platrevamp_hud_player_name(g_hud, arg);
}
