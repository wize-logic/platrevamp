/* platrevamp_move.c — play a server movement sequence on a map object.
 *
 * The store lives in platrevamp_client_script_move(). This file is the
 * screen half: one engine movement action at a time, the way
 * LocalMapObj_SetAnimationCode plays applymovement. A byte this
 * client does not map is skipped. */

#include <stdio.h>

#include "field/field_system.h"
#include "generated/movement_actions.h"
#include "map_object.h"
#include "unk_020655F4.h"

#include "../../../include/client.h"
#include "../../../include/game.h"

static platrevamp_client *s_client;
static int s_pending;
static int s_playing;
static int s_index;

void platrevamp_script_move_attach(platrevamp_client *c)
{
    s_client = c;
    s_pending = 0;
    s_playing = 0;
    s_index = 0;
}

void platrevamp_script_move_mark_pending(void)
{
    s_pending = 1;
    s_playing = 0;
    s_index = 0;
}

int platrevamp_script_move_try_play(FieldSystem *fs, MapObject *obj)
{
    const platrevamp_script_move *seq;
    int act;

    (void)fs;
    if (s_client == NULL)
        return 0;
    seq = platrevamp_client_script_move(s_client);
    if (seq == NULL || !seq->valid)
        return 0;
    if (!s_pending && !s_playing)
        return 0;

    if (obj == NULL) {
        if (s_pending) {
            printf("platrevamp: script move entity %lld has no map object"
                   " (%d byte(s), %d mapped)\n",
                   (long long)seq->entity_id, (int)seq->count, seq->mapped);
            s_pending = 0;
        }
        s_playing = 0;
        return 0;
    }

    if (s_playing) {
        if (LocalMapObj_CheckAnimationFinished(obj) != TRUE)
            return 0;
        s_index++;
    }

    if (s_pending) {
        s_index = 0;
        s_pending = 0;
        s_playing = 1;
        printf("platrevamp: script move entity %lld flag %u %d byte(s)"
               " (%d mapped%s)\n",
               (long long)seq->entity_id, (unsigned)seq->flag,
               (int)seq->count, seq->mapped,
               seq->is_self ? ", self" : "");
    }

    while (s_index < seq->count) {
        act = mmo_game_script_action(seq->flag, seq->actions[s_index]);
        if (act < 0) {
            printf("platrevamp: script move skipped byte 0x%02x (flag %u)\n",
                   (unsigned)seq->actions[s_index], (unsigned)seq->flag);
            s_index++;
            continue;
        }
        LocalMapObj_SetAnimationCode(obj, (enum MovementAction)act);
        return 1;
    }

    s_playing = 0;
    printf("platrevamp: script move finished on entity %lld\n",
           (long long)seq->entity_id);
    return 1;
}
