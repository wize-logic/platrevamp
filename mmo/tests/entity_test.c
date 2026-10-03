/* entity_test.c — the remote-entity reconcile model.
 *
 * The oracle is the engine's own CommPlayer_MoveClient walk, hand-computed tile
 * by tile: given a rendered tile and a server-target tile, the model steps the
 * rendered one along the dominant-delta axis (ties to z), one tile per cadence
 * period, facing the step direction, and turns in place once it arrives. These
 * checks pin that walk, the {2,4,8,16,2}-frame cadence gating, the pace a peer
 * is stepped and drawn at when their tiles arrive faster than a walk crosses
 * them, the set-down a whole pose asks for, the slot
 * allocator and its loud cull at the 8-slot cap, the 0x100+slot local-id band
 * that keeps a remote avatar distinct from map NPCs, and the spawn/despawn
 * lifecycle with slot reuse. Nothing here needs the engine or a server. */
#include <stdio.h>
#include <string.h>

#include "entity.h"

static int failures;

#define CHECK(cond, msg)                                                        \
    do {                                                                        \
        if (cond) {                                                             \
            printf("  ok   %s\n", msg);                                         \
        } else {                                                                \
            printf("  FAIL %s\n", msg);                                         \
            failures++;                                                         \
        }                                                                       \
    } while (0)

static const platrevamp_entity_appearance kAp = { 0, 0 };

/* Run one tick; return the number of events and copy them into out. */
static int step(platrevamp_entity_mgr *m, platrevamp_entity_event *out)
{
    return platrevamp_entity_tick(m, out, PLATREVAMP_ENTITY_NETID_CEIL);
}

/* Tick until the next STEP/TURN event on a single-entity manager, or give up
 * after `limit` ticks. Returns the gap in ticks (0 = event on the first tick),
 * or -1 if none arrived. Fills *ev with the event. */
static int next_event(platrevamp_entity_mgr *m, platrevamp_entity_event *ev, int limit)
{
    platrevamp_entity_event out[PLATREVAMP_ENTITY_NETID_CEIL];
    for (int t = 0; t < limit; t++) {
        int n = step(m, out);
        if (n > 0) {
            *ev = out[0];
            return t;
        }
    }
    return -1;
}

int entity_tests_run(void)
{
    platrevamp_entity_mgr m;
    platrevamp_entity_event out[PLATREVAMP_ENTITY_NETID_CEIL];
    platrevamp_entity_event ev;
    int n;

    failures = 0;
    printf("remote-entity model:\n");

    printf("the model tracks everyone, rejects duplicates and draws up to the cap:\n");
    platrevamp_entity_mgr_init(&m, 4);
    CHECK(platrevamp_entity_count(&m) == 0, "an empty manager holds nobody");
    CHECK(platrevamp_entity_spawn(&m, 100, 5, 5, PLATREVAMP_DIR_SOUTH, kAp) == 0, "first id takes record 0");
    CHECK(platrevamp_entity_spawn(&m, 200, 1, 1, PLATREVAMP_DIR_SOUTH, kAp) == 1, "second id takes record 1");
    CHECK(platrevamp_entity_spawn(&m, 300, 2, 2, PLATREVAMP_DIR_SOUTH, kAp) == 2, "third id takes record 2");
    CHECK(platrevamp_entity_spawn(&m, 100, 9, 9, PLATREVAMP_DIR_SOUTH, kAp) == -1, "a duplicate id is rejected");
    CHECK(platrevamp_entity_slot_of(&m, 200) == -1, "nobody holds a draw slot before a tick");
    CHECK(step(&m, out) == 3, "the tick draws all three, one SPAWN each");
    CHECK(platrevamp_entity_slot_of(&m, 200) == 1, "slot_of finds a drawn id's draw slot");
    CHECK(platrevamp_entity_slot_of(&m, 999) == -1, "slot_of returns -1 for an absent id");
    CHECK(platrevamp_entity_count(&m) == 3, "three ids are tracked");
    CHECK(platrevamp_entity_spawn(&m, 400, 3, 3, PLATREVAMP_DIR_SOUTH, kAp) == 3, "a fourth is tracked");
    CHECK(platrevamp_entity_spawn(&m, 500, 4, 4, PLATREVAMP_DIR_SOUTH, kAp) == 4, "a fifth, past the cap, is tracked too");
    n = step(&m, out);
    CHECK(n == 1 && out[0].kind == PLATREVAMP_ENTITY_EV_SPAWN && out[0].slot == 3,
          "the fourth takes the last draw slot");
    CHECK(platrevamp_entity_slot_of(&m, 500) == -1, "the fifth is tracked but not drawn");
    CHECK(platrevamp_entity_count(&m) == 5 && platrevamp_entity_drawn(&m) == 4,
          "five tracked, four drawn");
    platrevamp_entity_despawn(&m, 300);
    n = step(&m, out);
    CHECK(n == 2 && out[0].kind == PLATREVAMP_ENTITY_EV_DESPAWN && out[0].slot == 2
              && out[1].kind == PLATREVAMP_ENTITY_EV_SPAWN && out[1].slot == 2
              && platrevamp_entity_slot_of(&m, 500) == 2,
          "one leaving hands its slot to the one waiting, in the same tick");
    platrevamp_entity_despawn(&m, 400);
    platrevamp_entity_despawn(&m, 100);
    platrevamp_entity_despawn(&m, 200);
    platrevamp_entity_despawn(&m, 500);
    step(&m, out);
    CHECK(platrevamp_entity_count(&m) == 0 && platrevamp_entity_drawn(&m) == 0,
          "and everyone leaving leaves nobody");

    printf("max_visible is clamped to the glue's slot space:\n");
    platrevamp_entity_mgr_init(&m, 100);
    CHECK(m.cap == PLATREVAMP_ENTITY_NETID_CEIL, "an over-budget request clamps to the slot space");
    platrevamp_entity_mgr_init(&m, 0);
    CHECK(m.cap == 1, "a zero request clamps up to 1");

    printf("past the cap the nearest are drawn, and the edge does not flicker:\n");
    platrevamp_entity_mgr_init(&m, 2);
    platrevamp_entity_set_viewer(&m, 0, 0);
    platrevamp_entity_spawn(&m, 1, 10, 0, PLATREVAMP_DIR_SOUTH, kAp);
    platrevamp_entity_spawn(&m, 2, 20, 0, PLATREVAMP_DIR_SOUTH, kAp);
    platrevamp_entity_spawn(&m, 3, 1, 0, PLATREVAMP_DIR_SOUTH, kAp);
    step(&m, out);
    CHECK(platrevamp_entity_slot_of(&m, 3) >= 0 && platrevamp_entity_slot_of(&m, 1) >= 0
              && platrevamp_entity_slot_of(&m, 2) == -1,
          "the two nearest are drawn and the farthest waits");
    {
        int hid = -1, shown = -1, slot3 = platrevamp_entity_slot_of(&m, 3);

        platrevamp_entity_set_viewer(&m, 20, 0);
        for (int t = 0; t < 40; t++) {
            n = step(&m, out);
            for (int i = 0; i < n; i++) {
                if (out[i].kind == PLATREVAMP_ENTITY_EV_DESPAWN)
                    hid = out[i].slot;
                if (out[i].kind == PLATREVAMP_ENTITY_EV_SPAWN)
                    shown = out[i].slot;
            }
        }
        CHECK(hid == slot3 && shown == slot3 && platrevamp_entity_slot_of(&m, 2) == slot3
                  && platrevamp_entity_slot_of(&m, 3) == -1 && platrevamp_entity_slot_of(&m, 1) >= 0,
              "walking to the far one draws it in the slot the farthest gives up");
        CHECK(platrevamp_entity_count(&m) == 3, "and the one given up is still tracked");
    }
    {
        int changed = 0;

        /* From x 9, id 3 (waiting) is 8 tiles off and id 2 (drawn, the
         * farthest) is 11: nearer by three, which is not more than the
         * hysteresis, so nothing trades. */
        platrevamp_entity_set_viewer(&m, 9, 0);
        for (int t = 0; t < 70; t++) {
            n = step(&m, out);
            for (int i = 0; i < n; i++)
                changed |= out[i].kind == PLATREVAMP_ENTITY_EV_SPAWN
                           || out[i].kind == PLATREVAMP_ENTITY_EV_DESPAWN;
        }
        CHECK(!changed, "one only a tile or two nearer than the farthest drawn does not trade places");
    }
    CHECK(platrevamp_entity_despawn(&m, 3) == 0 && step(&m, out) == 0
              && platrevamp_entity_count(&m) == 2,
          "one leaving who was never drawn leaves without an event");

    printf("spawn emits one SPAWN event in the 0x100+slot local-id band:\n");
    platrevamp_entity_mgr_init(&m, 2);
    platrevamp_entity_appearance ap = { 1, 0, "Wanderer" };
    platrevamp_entity_spawn(&m, 7, 5, 5, PLATREVAMP_DIR_EAST, ap);
    n = step(&m, out);
    CHECK(n == 1 && out[0].kind == PLATREVAMP_ENTITY_EV_SPAWN, "the first tick spawns the avatar");
    CHECK(out[0].x == 5 && out[0].z == 5 && out[0].dir == PLATREVAMP_DIR_EAST, "it spawns at the given tile and heading");
    CHECK(out[0].localid == PLATREVAMP_ENTITY_LOCALID_BASE + out[0].slot, "its local id is 0x100 + slot");
    CHECK(out[0].localid >= PLATREVAMP_ENTITY_LOCALID_BASE, "its local id sits above the map-object band");
    CHECK(out[0].appearance.gender == 1, "the spawn carries the appearance");
    /* The name is what the host draws over the avatar's head, so it has to
     * survive the slot the model packs the entity into. */
    CHECK(strcmp(out[0].appearance.name, "Wanderer") == 0,
          "the spawn carries the peer's name");
    CHECK(step(&m, out) == 0, "a settled entity emits nothing further");

    printf("a straight walk steps one tile at a time toward the target, facing it:\n");
    platrevamp_entity_mgr_init(&m, 1);
    platrevamp_entity_spawn(&m, 1, 5, 5, PLATREVAMP_DIR_EAST, kAp);
    step(&m, out); /* consume SPAWN */
    /* speed 0 -> 2-frame cadence: a step, then one idle tick, then a step. */
    platrevamp_entity_set_target(&m, 1, 8, 5, PLATREVAMP_DIR_EAST, 0);
    int walk_x[3];
    int gaps_ok = 1;
    for (int i = 0; i < 3; i++) {
        int gap = next_event(&m, &ev, 8);
        walk_x[i] = (gap >= 0) ? ev.x : -1;
        if (ev.kind != PLATREVAMP_ENTITY_EV_STEP || ev.dir != PLATREVAMP_DIR_EAST) {
            gaps_ok = 0;
        }
        if (i > 0 && gap != 1) {
            gaps_ok = 0; /* one idle tick between steps at speed 0 */
        }
    }
    CHECK(walk_x[0] == 6 && walk_x[1] == 7 && walk_x[2] == 8, "the rendered tile walks 6,7,8 toward x=8");
    CHECK(gaps_ok, "each step heads east and honours the cadence gap");
    CHECK(next_event(&m, &ev, 4) == -1, "no further events once the target is reached");

    printf("the cadence table gates by move speed (speed 2 -> 8 frames per tile):\n");
    platrevamp_entity_mgr_init(&m, 1);
    platrevamp_entity_spawn(&m, 1, 0, 0, PLATREVAMP_DIR_EAST, kAp);
    step(&m, out); /* consume SPAWN */
    /* One tile at a time, which is what a walking peer's steps look like as
     * they arrive: a target further out is the catching-up case below and is
     * deliberately not paced at a walk. */
    platrevamp_entity_set_target(&m, 1, 1, 0, PLATREVAMP_DIR_EAST, 2);
    next_event(&m, &ev, 16); /* first step */
    platrevamp_entity_set_target(&m, 1, 2, 0, PLATREVAMP_DIR_EAST, 2);
    int gap = next_event(&m, &ev, 16); /* second step */
    CHECK(gap == 7, "speed 2 leaves 7 idle ticks between steps (period 8)");

    printf("the dominant axis wins, ties go to z, and it turns on arrival:\n");
    platrevamp_entity_mgr_init(&m, 1);
    platrevamp_entity_spawn(&m, 1, 0, 0, PLATREVAMP_DIR_SOUTH, kAp);
    step(&m, out); /* consume SPAWN */
    platrevamp_entity_set_target(&m, 1, 2, 2, PLATREVAMP_DIR_NORTH, 0);
    int dirs[4];
    int last_x = -1, last_z = -1;
    for (int i = 0; i < 4; i++) {
        next_event(&m, &ev, 8);
        dirs[i] = ev.dir;
        last_x = ev.x;
        last_z = ev.z;
    }
    CHECK(dirs[0] == PLATREVAMP_DIR_SOUTH, "a tie steps the z axis first (south)");
    CHECK(dirs[1] == PLATREVAMP_DIR_EAST, "then the larger x delta (east)");
    CHECK(dirs[2] == PLATREVAMP_DIR_SOUTH, "then the tie again (south)");
    CHECK(dirs[3] == PLATREVAMP_DIR_EAST, "then the last x step (east)");
    CHECK(last_x == 2 && last_z == 2, "it arrives at the target tile");
    int gap2 = next_event(&m, &ev, 8);
    CHECK(gap2 >= 0 && ev.kind == PLATREVAMP_ENTITY_EV_TURN && ev.dir == PLATREVAMP_DIR_NORTH,
        "on arrival it turns to the server's facing");

    printf("a same-tile target turns in place without moving:\n");
    platrevamp_entity_mgr_init(&m, 1);
    platrevamp_entity_spawn(&m, 1, 5, 5, PLATREVAMP_DIR_NORTH, kAp);
    step(&m, out); /* consume SPAWN */
    platrevamp_entity_set_target(&m, 1, 5, 5, PLATREVAMP_DIR_WEST, 0);
    n = step(&m, out);
    CHECK(n == 1 && out[0].kind == PLATREVAMP_ENTITY_EV_TURN, "the settled entity turns");
    CHECK(out[0].x == 5 && out[0].z == 5 && out[0].dir == PLATREVAMP_DIR_WEST, "it stays put and faces west");

    printf("face_toward resolves the -1 turn against the player's tile:\n");
    platrevamp_entity_mgr_init(&m, 1);
    platrevamp_entity_spawn(&m, 1, 5, 5, PLATREVAMP_DIR_NORTH, kAp);
    step(&m, out); /* consume SPAWN */
    CHECK(platrevamp_entity_face_toward(&m, 1, 9, 5) == 0
              && step(&m, out) == 1 && out[0].dir == PLATREVAMP_DIR_EAST,
          "a player to the east is faced east");
    CHECK(platrevamp_entity_face_toward(&m, 1, 2, 5) == 0
              && step(&m, out) == 1 && out[0].dir == PLATREVAMP_DIR_WEST,
          "a player to the west is faced west");
    CHECK(platrevamp_entity_face_toward(&m, 1, 5, 9) == 0
              && step(&m, out) == 1 && out[0].dir == PLATREVAMP_DIR_SOUTH,
          "a player below on the same column is faced south");
    CHECK(platrevamp_entity_face_toward(&m, 1, 5, 1) == 0
              && step(&m, out) == 1 && out[0].dir == PLATREVAMP_DIR_NORTH,
          "a player above on the same column is faced north");
    CHECK(platrevamp_entity_face_toward(&m, 1, 5, 5) == 0
              && step(&m, out) == 1 && out[0].dir == PLATREVAMP_DIR_SOUTH,
          "a player on the same tile is faced south");
    CHECK(platrevamp_entity_face_toward(&m, 999, 0, 0) == -1,
          "a turn for an absent id is rejected");

    printf("despawn frees the slot and a later spawn reuses it:\n");
    platrevamp_entity_mgr_init(&m, 2);
    platrevamp_entity_spawn(&m, 1, 0, 0, PLATREVAMP_DIR_SOUTH, kAp);
    platrevamp_entity_spawn(&m, 2, 1, 1, PLATREVAMP_DIR_SOUTH, kAp);
    step(&m, out); /* consume the two SPAWNs */
    CHECK(platrevamp_entity_despawn(&m, 1) == 0, "despawn of a live id succeeds");
    n = step(&m, out);
    int saw_despawn = 0;
    for (int i = 0; i < n; i++) {
        if (out[i].kind == PLATREVAMP_ENTITY_EV_DESPAWN && out[i].slot == 0) {
            saw_despawn = 1;
        }
    }
    CHECK(saw_despawn, "the next tick emits a DESPAWN for the freed slot");
    CHECK(platrevamp_entity_count(&m) == 1, "the manager drops to one live entity");
    CHECK(platrevamp_entity_slot_of(&m, 1) == -1, "the despawned id is gone");
    CHECK(platrevamp_entity_spawn(&m, 3, 4, 4, PLATREVAMP_DIR_SOUTH, kAp) == 0, "a new id reuses slot 0");

    printf("moves and despawns for unknown ids fail rather than inventing state:\n");
    CHECK(platrevamp_entity_set_target(&m, 999, 1, 1, PLATREVAMP_DIR_SOUTH, 0) == -1, "a move for an absent id is rejected");
    CHECK(platrevamp_entity_despawn(&m, 999) == -1, "a despawn of an absent id is rejected");

    printf("a map crossing resets the model so the new map's ids spawn clean:\n");
    platrevamp_entity_mgr_init(&m, 4);
    platrevamp_entity_spawn(&m, 10, 0, 0, PLATREVAMP_DIR_SOUTH, kAp);
    platrevamp_entity_spawn(&m, 11, 1, 1, PLATREVAMP_DIR_SOUTH, kAp);
    step(&m, out); /* consume the two SPAWNs */
    CHECK(platrevamp_entity_count(&m) == 2, "two entities are live before the crossing");
    /* Without a reset the server's re-send of an id already in the model is
     * rejected as a duplicate — the very collision the map-change reset avoids. */
    CHECK(platrevamp_entity_spawn(&m, 10, 5, 5, PLATREVAMP_DIR_NORTH, kAp) == -1,
        "re-spawning a still-tracked id is rejected");
    platrevamp_entity_reset(&m);
    CHECK(platrevamp_entity_count(&m) == 0, "reset drops every entity at once");
    n = step(&m, out);
    CHECK(n == 0, "reset emits no events — the avatars left with the old table");
    CHECK(platrevamp_entity_slot_of(&m, 10) == -1 && platrevamp_entity_slot_of(&m, 11) == -1,
        "both old-map ids are gone after the reset");
    CHECK(platrevamp_entity_spawn(&m, 10, 5, 5, PLATREVAMP_DIR_NORTH, kAp) == 0,
        "the same id re-spawns cleanly on the new map");
    n = step(&m, out);
    CHECK(n == 1 && out[0].kind == PLATREVAMP_ENTITY_EV_SPAWN && out[0].x == 5 && out[0].z == 5,
        "and it spawns fresh at the new-map tile");

    printf("a snapshot names every live slot at its current tile:\n");
    {
        platrevamp_entity_appearance named = kAp;

        snprintf(named.name, sizeof named.name, "Dawn");
        named.has_body = 1;
        named.gfx = 20;
        platrevamp_entity_mgr_init(&m, 4);
        CHECK(platrevamp_entity_spawn(&m, 10, 4, 6, PLATREVAMP_DIR_WEST, named) == 0,
            "a named body lands in slot 0");
        CHECK(platrevamp_entity_spawn(&m, 11, 5, 7, PLATREVAMP_DIR_SOUTH, kAp) == 1,
            "a second id lands in slot 1");
        step(&m, out); /* consume the two SPAWNs so pending_spawn is clear */
        n = platrevamp_entity_snapshot(&m, out, PLATREVAMP_ENTITY_NETID_CEIL);
        CHECK(n == 2, "two live slots snapshot");
        CHECK(out[0].kind == PLATREVAMP_ENTITY_EV_SPAWN && out[0].x == 4 && out[0].z == 6
              && out[0].dir == PLATREVAMP_DIR_WEST,
            "slot 0 snapshots at the tile it was spawned on");
        CHECK(strcmp(out[0].appearance.name, "Dawn") == 0
              && out[0].appearance.has_body == 1 && out[0].appearance.gfx == 20,
            "the snapshot carries the name and the catalog body");
        CHECK(out[1].slot == 1 && out[1].x == 5 && out[1].z == 7,
            "slot 1 snapshots at its own tile");
        CHECK(platrevamp_entity_despawn(&m, 10) == 0, "mark slot 0 to leave");
        n = platrevamp_entity_snapshot(&m, out, PLATREVAMP_ENTITY_NETID_CEIL);
        CHECK(n == 1 && out[0].slot == 1,
            "a slot marked to leave is not in the snapshot");
    }

    printf("a peer whose tiles outrun a walk is stepped and drawn as running:\n");
    {
        int t, steps = 0, ran = 0, walked = 0;

        platrevamp_entity_mgr_init(&m, 4);
        platrevamp_entity_spawn(&m, 1, 0, 0, PLATREVAMP_DIR_EAST, kAp);
        step(&m, out); /* the SPAWN */

        /* One tile owed is a walking peer and stays a walk. */
        platrevamp_entity_set_target(&m, 1, 1, 0, PLATREVAMP_DIR_EAST, -1);
        CHECK(next_event(&m, &ev, 4) == 0
              && ev.kind == PLATREVAMP_ENTITY_EV_STEP
              && ev.speed == PLATREVAMP_ENTITY_SPEED_WALK,
            "one tile behind is a walk");
        CHECK(next_event(&m, &ev, 8) == -1,
            "and the walk's eight frames are still gated");

        /* Two tiles owed is a peer moving faster than a walk draws them: the
         * step is timed and reported at the run cadence, so the gap closes. */
        platrevamp_entity_set_target(&m, 1, 3, 0, PLATREVAMP_DIR_EAST, -1);
        CHECK(next_event(&m, &ev, 8) >= 0
              && ev.kind == PLATREVAMP_ENTITY_EV_STEP
              && ev.speed == PLATREVAMP_ENTITY_SPEED_RUN,
            "two tiles behind runs");
        CHECK(next_event(&m, &ev, 4) == 3,
            "a run leaves 3 idle ticks between steps (period 4)");

        /* A peer given a running pace at the wire's own word is not slowed to
         * a walk once it has caught up, and one given a faster pace than a run
         * keeps it. */
        platrevamp_entity_mgr_init(&m, 4);
        platrevamp_entity_spawn(&m, 2, 0, 0, PLATREVAMP_DIR_EAST, kAp);
        step(&m, out);
        platrevamp_entity_set_target(&m, 2, 4, 0, PLATREVAMP_DIR_EAST,
                                  PLATREVAMP_ENTITY_SPEED_FASTEST);
        for (t = 0; t < 40 && steps < 4; t++) {
            n = step(&m, out);
            if (n > 0 && out[0].kind == PLATREVAMP_ENTITY_EV_STEP) {
                steps++;
                if (out[0].speed == PLATREVAMP_ENTITY_SPEED_FASTEST) ran++;
                if (out[0].speed == PLATREVAMP_ENTITY_SPEED_WALK) walked++;
            }
        }
        CHECK(steps == 4 && ran == 4 && walked == 0,
            "a pace the wire called faster than a run is left alone");
    }

    printf("a whole pose is set down, not walked to:\n");
    {
        platrevamp_entity_mgr_init(&m, 4);
        platrevamp_entity_spawn(&m, 1, 2, 2, PLATREVAMP_DIR_SOUTH, kAp);
        step(&m, out);
        CHECK(platrevamp_entity_place(&m, 1, 20, 30, PLATREVAMP_DIR_WEST) == 0,
            "a pose lands on a live slot");
        n = step(&m, out);
        CHECK(n == 1 && out[0].kind == PLATREVAMP_ENTITY_EV_PLACE
              && out[0].x == 20 && out[0].z == 30
              && out[0].dir == PLATREVAMP_DIR_WEST,
            "the next tick places the peer on the tile, facing the pose");
        CHECK(step(&m, out) == 0, "and nothing follows it");

        /* A pose that beats the spawn out is simply where the spawn happens. */
        platrevamp_entity_mgr_init(&m, 4);
        platrevamp_entity_spawn(&m, 1, 2, 2, PLATREVAMP_DIR_SOUTH, kAp);
        platrevamp_entity_place(&m, 1, 9, 9, PLATREVAMP_DIR_NORTH);
        n = step(&m, out);
        CHECK(n == 1 && out[0].kind == PLATREVAMP_ENTITY_EV_SPAWN
              && out[0].x == 9 && out[0].z == 9,
            "a pose before the spawn moves the spawn");

        /* A step target further out than any burst of steps explains is set
         * down rather than paraded across the map. */
        platrevamp_entity_mgr_init(&m, 4);
        platrevamp_entity_spawn(&m, 1, 0, 0, PLATREVAMP_DIR_SOUTH, kAp);
        step(&m, out);
        platrevamp_entity_set_target(&m, 1, 40, 0, PLATREVAMP_DIR_EAST, -1);
        CHECK(next_event(&m, &ev, 4) == 0
              && ev.kind == PLATREVAMP_ENTITY_EV_PLACE && ev.x == 40,
            "a target forty tiles out is placed");

        /* ...and one a run of steps does explain is still walked. */
        platrevamp_entity_mgr_init(&m, 4);
        platrevamp_entity_spawn(&m, 1, 0, 0, PLATREVAMP_DIR_SOUTH, kAp);
        step(&m, out);
        platrevamp_entity_set_target(&m, 1, 6, 0, PLATREVAMP_DIR_EAST, -1);
        CHECK(next_event(&m, &ev, 4) == 0
              && ev.kind == PLATREVAMP_ENTITY_EV_STEP && ev.x == 1,
            "a target six tiles out is walked");
    }

    if (failures) {
        printf("entity: %d check(s) FAILED\n", failures);
    } else {
        printf("entity: all checks passed\n");
    }
    return failures;
}
