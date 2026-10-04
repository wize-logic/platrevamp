/*
 * platrevamp_ferry.c -- the sea between Sinnoh and Johto.
 *
 * Canalave is Sinnoh's harbour and Olivine is Johto's, and the two regions
 * meet across the water between them: Eldritch's boat out of Canalave, which
 * the cartridge sends to Iron Island and the moon islands, also sails to
 * Olivine, and the S.S. Aqua's gangway at Olivine sails back.
 *
 * THIS HALF IS THE WAY OUT. Eldritch's menu (scripts_canalave_city.s,
 * CanalaveCity_SailorEldritch) gets one more row than the cartridge's, ahead
 * of EXIT, named by Olivine City's own map label. Picking it is answered as
 * the Iron Island row: the menu's resume turns the pick into 0, so the
 * script plays Eldritch's own boarding -- "Anchors aweigh!", the walk onto
 * the boat -- and its TakeShipFromCanalave, whose course is changed here to
 * the gangway at Olivine's port. The ship leaves Canalave southward, which is
 * where Johto lies. The tile is the one HeartGold's own arrival leaves a
 * passenger on: the S.S. Aqua's door at (27, 20), walked three south
 * (scr_seq_0153_P01R0102.s, scr_seq_P01R0102_002).
 *
 * The way back is the porter's: HeartGold's boarding at that gangway lowers
 * to Platinum's TakeShipToCanalave (tools/portscript.py, SHIP_BOARD). The
 * server knows both trips (server.game/.../world/SeaLanes.kt) and takes a
 * landing at either end from either harbour.
 *
 * Only where the far end is drawable: a working build (a release is a Sinnoh
 * client, mmo/Makefile DEV_FEATURES) with a package that carries the port.
 * The three hooks live in patches/src/scrcmd.c.patch: AddMenuEntryImm, the
 * menu's resume, and PlayBoatCutscene.
 */
#include <stdio.h>

#include "constants/heap.h"
#include "constants/narc.h"
#include "field/field_system.h"
#include "generated/text_banks.h"
#include "map_header.h"
#include "message.h"
#include "overlay005/field_menu.h"
#include "string_gf.h"
#include "res/text/bank/menu_entries.h"

#include "pc_modfs.h"

#include "../../../include/charcode.h"
#include "../../../include/endpoint.h"

/* A ported header is 594 + HeartGold's own (tools/portmap.py,
 * FIRST_FREE_HEADER): OLIVINE is 77 and SS_AQUA_OLIVINE_PORT_EXTERIOR 330. */
#define FERRY_OLIVINE_HEADER (594 + 77)
#define FERRY_PORT_HEADER    (594 + 330)
#define FERRY_PORT_X         27
#define FERRY_PORT_Z         23
#define FERRY_PORT_FACING    1 /* DIR_SOUTH */

/* The value the row answers with. Eldritch's script names 0..3 and sends
 * anything else to "tell me whenever you want to set sail", so a pick this
 * file somehow failed to turn into 0 is a harmless goodbye. */
#define FERRY_MENU_INDEX 9

static int s_row;   /* this menu carries the Olivine row */
static int s_bound; /* the pick was Olivine: the next ship out sails there */

static int ferry_available(const FieldSystem *fs)
{
    struct pc_modfs_map_header h;

    return platrevamp_dev_features() && fs != NULL && fs->location != NULL
        && fs->location->mapHeaderID == MAP_HEADER_CANALAVE_CITY
        && pc_modfs_map_header(FERRY_PORT_HEADER, &h)
        && pc_modfs_map_header(FERRY_OLIVINE_HEADER, &h);
}

/* Called from ScrCmd_AddMenuEntryImm ahead of every row. */
void platrevamp_ferry_menu_entry(void *fieldSystem, void *menuManager,
                              unsigned entryStringID)
{
    FieldMenuManager *man = menuManager;
    MessageLoader *names;
    String *label;

    if (entryStringID != MenuEntries_Text_CanalaveDock_Exit || man == NULL
        || man->optionsCount >= FIELD_MENU_ENTRIES_MAX
        || !ferry_available(fieldSystem)) {
        return;
    }
    /* A row off the bank the menu reads, then Olivine's own name over its
     * buffer: menuChoicesStrings[i].entry points at choicesStringsBuffers[i],
     * so the buffer is what the menu draws. */
    FieldMenuManager_AddMenuEntry(man, MenuEntries_Text_CanalaveDock_Exit, FERRY_MENU_INDEX);
    label = man->choicesStringsBuffers[man->optionsCount - 1];
    names = MessageLoader_Init(MSG_LOADER_LOAD_ON_DEMAND, NARC_INDEX_MSGDATA__PL_MSG,
                               TEXT_BANK_LOCATION_NAMES, HEAP_ID_FIELD2);
    if (names != NULL) {
        int i;

        MessageLoader_GetString(names, MapHeader_GetMapLabelTextID(FERRY_OLIVINE_HEADER),
                                label);
        MessageLoader_Free(names);
        /* The cartridge's own rows are capitals (IRON ISLAND, EXIT) and the
         * label is a place name in mixed case, as a town sign writes it. */
        for (i = 0; i < label->size; i++)
            String_UpperChar(label, i);
    } else {
        mmo_charcode name[16];

        mmo_utf8_to_charcode("OLIVINE CITY", name, sizeof name / sizeof name[0]);
        String_CopyChars(label, (const charcode_t *)name);
    }
    s_row = 1;
    s_bound = 0;
}

/* Called from the menu's resume with the answer, which this may rewrite. */
void platrevamp_ferry_menu_selected(unsigned short *selected)
{
    if (!s_row)
        return;
    s_row = 0;
    if (*selected == FERRY_MENU_INDEX) {
        *selected = 0;
        s_bound = 1;
        printf("platrevamp: ferry: Eldritch sails for Olivine\n");
    }
}

/* Called from ScrCmd_PlayBoatCutscene with the course the script asked for. */
void platrevamp_ferry_course(int *mapHeaderID, int *x, int *z, int *exitDir)
{
    if (!s_bound)
        return;
    s_bound = 0;
    if (*mapHeaderID != MAP_HEADER_IRON_ISLAND)
        return;
    *mapHeaderID = FERRY_PORT_HEADER;
    *x = FERRY_PORT_X;
    *z = FERRY_PORT_Z;
    *exitDir = FERRY_PORT_FACING;
}
