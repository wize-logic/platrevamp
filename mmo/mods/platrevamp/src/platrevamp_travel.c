/*
 * platrevamp_travel.c -- travel between PCs.
 *
 * Every PC menu the engine builds gets one more row than the cartridge's,
 * TRAVEL, ahead of SWITCH OFF. Picking it is answered by the server: the
 * script logs the PC off as it would for any row it does not name, and once
 * the field has settled this sends `/pc`, whose reply is a list of the places
 * this character has logged into a PC, drawn by platrevamp_dialog.c as the
 * game's own list menu with each row named through the map's label. The pick
 * is a warp the server makes.
 *
 * A place gets onto that list by being used: opening any PC menu sends
 * `/pc here` before the menu shows, and the server keeps the tile.
 *
 * The two hooks live in patches/src/scrcmd.c.patch, in the two script
 * commands the PC menu is built from -- AddMenuEntryImm, where the row is
 * added, and the menu's resume, where the pick is read.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "field/field_system.h"
#include "field_system.h"
#include "overlay005/field_menu.h"
#include "string_gf.h"
#include "res/text/bank/menu_entries.h"
#include "../../../include/charcode.h"
#include "../../../include/client.h"
#include "../../../include/endpoint.h"

/* The menu value TRAVEL answers with. The PC scripts name 0..4 and send
 * everything else to SWITCH OFF (scripts_common.s, CommonScript_PCMenu and
 * CommonScript_PCMenuHallOfFame), which is exactly the exit wanted. */
#define TRAVEL_MENU_INDEX 9

static platrevamp_client *s_client;
static int s_seated;
static int s_requested; /* TRAVEL was picked; /pc goes when the field settles */
static int s_off;       /* a release: no row, no /pc, no debug door */

void platrevamp_travel_attach(platrevamp_client *c)
{
    s_client = c;
    s_seated = 0;
    s_requested = 0;
    /* A release is a Sinnoh client (endpoint.h, platrevamp_dev_features): the
     * ported regions are reached from a working build and nowhere else, and
     * the server answers /pc only to a developer account, so a row here
     * would be a row nothing answers. */
    s_off = !platrevamp_dev_features();
    if (s_off) {
        printf("platrevamp: travel between PCs is not in this build\n");
        return;
    }
    /* The debug door the other server prompts have (PLATREVAMP_DIALOG and
     * friends, platrevamp_boot.c): ask for the travel list once the field
     * settles, so a headless run reaches the list without a PC. */
    if (platrevamp_dev_env("PLATREVAMP_TRAVEL") != NULL) {
        s_requested = 1;
        printf("platrevamp: will ask the server for the PC travel list after join\n");
    }
}

/* Called from ScrCmd_AddMenuEntryImm ahead of every row: the row before
 * SWITCH OFF is where TRAVEL goes, and the first PC row of a menu is how
 * this learns the PC is being used at all. Only with a server seated: a
 * menu with a TRAVEL row nothing answers is worse than none. */
void platrevamp_travel_menu_entry(void *menuManager, unsigned entryStringID)
{
    FieldMenuManager *man = menuManager;
    mmo_charcode label[16];

    if (s_off || man == NULL || s_client == NULL || !s_seated)
        return;
    if (entryStringID != MenuEntries_Text_PC_SwitchOff)
        return;
    if (man->optionsCount >= FIELD_MENU_ENTRIES_MAX)
        return;
    if (platrevamp_client_send_chat(s_client, "/pc here") != 0)
        return;
    /* Add a row off the bank the menu reads, then write TRAVEL over its
     * buffer: menuChoicesStrings[i].entry points at choicesStringsBuffers[i],
     * so the buffer is what the menu draws. */
    FieldMenuManager_AddMenuEntry(man, MenuEntries_Text_PC_SwitchOff, TRAVEL_MENU_INDEX);
    mmo_utf8_to_charcode("TRAVEL", label, sizeof label / sizeof label[0]);
    String_CopyChars(man->choicesStringsBuffers[man->optionsCount - 1],
                     (const charcode_t *)label);
}

/* Called from the menu's resume with what was picked. */
void platrevamp_travel_menu_selected(unsigned selected)
{
    if (!s_off && selected == TRAVEL_MENU_INDEX && s_client != NULL && s_seated) {
        s_requested = 1;
        printf("platrevamp: travel: picked; /pc once the PC is off\n");
    }
}

void platrevamp_travel_tick(FieldSystem *fs, int seated)
{
    s_seated = seated;
    if (s_off || !s_requested || fs == NULL || s_client == NULL)
        return;
    /* The debug door does not wait for the seat: PLATREVAMP_BOOT_WORLD's path
     * never raises it, and the probe's whole point is a session with nobody
     * at a PC. A real pick still waits. */
    if (!seated && platrevamp_dev_env("PLATREVAMP_TRAVEL") == NULL)
        return;
    /* The PC's own script is still logging off while fs->task is set; a
     * list opened under it would be a box inside a box. */
    if (fs->task != NULL || !FieldSystem_IsRunningFieldMap(fs)
        || FieldSystem_HasChildProcess(fs)) {
        return;
    }
    if (platrevamp_client_send_chat(s_client, "/pc") != 0)
        return;
    s_requested = 0;
    printf("platrevamp: travel: sending /pc\n");
}
