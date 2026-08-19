/*
 * platrevamp_chat_entry.c -- a chat line typed on the engine's own keyboard.
 *
 * The client used to type chat on a key grid of its own (src/osk.c), drawn
 * into the host framebuffer and driven by the pad and the pen. It worked, and
 * next to the keyboard the lobby has been launching for a character name all
 * along it read as a placeholder. So a chat line now goes through
 * applications/naming_screen.c, the same overlay, on the same path the field
 * already uses to nickname a Pokemon.
 *
 * THE PATH IS THE FIELD'S OWN, not a second one. sub_0203DE98 (unk_0203D1B8.c)
 * is the engine's naming-screen task and it is four states: finish the map,
 * run the overlay as a child application, start the map again, read the string
 * back. This is that task with our last state, because there is no cheaper
 * route -- an application cannot be run over a live field map (the field's own
 * process loop runs the parent or the child and never both,
 * field_system.c:212), so the map comes down and goes back up around every
 * line. That is what a nickname costs on this engine too.
 *
 * WHAT IT COSTS. Nineteen glyphs. NamingScreenArgs::nameInputRaw is twenty
 * charcodes including the terminator, in a struct every caller of the overlay
 * allocates, and CharCode_Copy fills it from the entry buffer whether a caller
 * reads it or not -- so nineteen is a bound on what may be typed, not on what
 * we choose to read. The row those glyphs are drawn in was the tighter of the
 * two limits, at twelve, and that one is ours to move:
 * patches/src/applications/naming_screen.c.patch slides the row left over the
 * icon's columns when a caller asks for more than it fits.
 *
 * WHAT IT DOES NOT DO is take the host keyboard. The overlay reads the pad and
 * the pen itself; the .text page the viewer publishes goes nowhere while it is
 * up. entry.h holds that table.
 */

#include <nitro.h>
#include <stdio.h>
#include <string.h>

#include "constants/heap.h"

#include "applications/naming_screen.h"
#include "field_system.h"
#include "field_task.h"
#include "field_transition.h"
#include "game_options.h"
#include "heap.h"
#include "savedata.h"
#include "string_gf.h"

#include "../../../include/charcode.h"
#include "../../../include/entry.h"

/* pc/src/pc_lab.c, via the same extern platrevamp_boot.c uses. */
extern FieldSystem *pc_lab_field_system(void);

/* Longer than the nineteen the overlay can hold, so a line is never cut here
 * as well as there. */
#define CHAT_ENTRY_MAX 64

typedef struct {
    int state;
    NamingScreenArgs *args;
} ChatEntryEnv;

/* Nothing is read off the task: it runs on the field's own stack and finishes
 * a frame this file is not called on, so the answer is left here. */
static int  sRunning;
static int  sHaveLine;
static char sLine[CHAT_ENTRY_MAX + 1];

/* The overlay's String is charcode; the wire is Latin-1. The bridge is the
 * client's own, the same one the lobby uses to read a typed character name. */
static void ChatEntry_Latin1FromString(const String *src, char *dst, size_t cap)
{
    uint8_t utf16[CHAT_ENTRY_MAX * 2];
    mmo_charcode_result r;
    size_t i, n = 0;

    if (cap == 0) {
        return;
    }
    dst[0] = '\0';
    if (src == NULL) {
        return;
    }

    r = mmo_charcode_to_utf16le(String_GetData(src), utf16, sizeof utf16);
    for (i = 0; i + 1 < r.written * 2 && n + 1 < cap; i += 2) {
        unsigned cp = (unsigned)utf16[i] | ((unsigned)utf16[i + 1] << 8);

        /* A code point the wire cannot carry as Latin-1 is dropped rather than
         * turned into a '?', because a chat line is prose: a missing letter
         * reads as a typo and a row of question marks reads as corruption. */
        if (cp != 0 && cp < 256) {
            dst[n++] = (char)cp;
        }
    }
    dst[n] = '\0';
}

static BOOL ChatEntry_Task(FieldTask *task)
{
    ChatEntryEnv *env = FieldTask_GetEnv(task);

    switch (env->state) {
    case 0:
        FieldTransition_FinishMap(task);
        env->state++;
        break;

    case 1:
        FieldTask_RunApplication(task, &gNamingScreenAppTemplate, env->args);
        env->state++;
        break;

    case 2:
        /* StartMap and not StartMap alone: the overlay leaves the screen faded
         * to black on its way out (its own exit fade), and nothing else on this
         * path fades it back. Measured -- with a plain StartMap the map really
         * is running afterwards and every pixel the engine draws is black,
         * while the chat log, which is painted onto the host surface after the
         * renderer, is not. */
        FieldTransition_StartMapAndFadeIn(task);
        env->state++;
        break;

    default:
        /* NO_INPUT is the overlay's answer to a cancel and to an empty line
         * alike, and both mean the same thing here: nothing to send. Only the
         * player types (NAMING_SCREEN_TYPE_PLAYER) and the rival get a random
         * name substituted for an empty entry, which is why this is not one
         * of those two. */
        if (env->args->returnCode == NAMING_SCREEN_CODE_OK) {
            ChatEntry_Latin1FromString(env->args->textInputStr, sLine,
                                       sizeof sLine);
            sHaveLine = sLine[0] != '\0';
        }
        NamingScreenArgs_Free(env->args);
        Heap_Free(env);
        sRunning = 0;
        return TRUE;
    }

    return FALSE;
}

/* Open the keyboard over the field. Returns 1 once it is on its way.
 *
 * Refused rather than queued when the field is busy: a task is already running
 * (a warp, a script, a battle hand-off), the map is not up, or a line from the
 * last one has not been collected. START pressed during any of those does
 * nothing, which is the same answer the field gives its own menus. */
int platrevamp_chat_entry_start(void)
{
    FieldSystem *fs = pc_lab_field_system();
    ChatEntryEnv *env;

    if (sRunning || sHaveLine) {
        return 0;
    }
    if (fs == NULL || !FieldSystem_IsRunningFieldMap(fs)
        || FieldSystem_IsRunningTask(fs)) {
        return 0;
    }

    env = Heap_AllocAtEnd(HEAP_ID_FIELD2, sizeof(ChatEntryEnv));
    if (env == NULL) {
        return 0;
    }
    env->state = 0;
    env->args = NamingScreenArgs_Init(HEAP_ID_FIELD2,
                                      NAMING_SCREEN_TYPE_BOX,
                                      0,
                                      MMO_ENTRY_NAMING_MAX,
                                      SaveData_GetOptions(FieldSystem_GetSaveData(fs)));
    if (env->args == NULL) {
        Heap_Free(env);
        return 0;
    }

    sRunning = 1;
    sHaveLine = 0;
    sLine[0] = '\0';
    FieldSystem_CreateTask(fs, ChatEntry_Task, env);
    printf("platrevamp: chat keyboard open\n");
    return 1;
}

int platrevamp_chat_entry_running(void)
{
    return sRunning;
}

/* The line the keyboard committed, once. Returns 1 and copies it out; 0 when
 * there is nothing waiting -- which is also what a cancel leaves behind. */
int platrevamp_chat_entry_take(char *dst, size_t cap)
{
    if (dst == NULL || cap == 0 || !sHaveLine) {
        return 0;
    }
    snprintf(dst, cap, "%s", sLine);
    sHaveLine = 0;
    sLine[0] = '\0';
    return 1;
}
