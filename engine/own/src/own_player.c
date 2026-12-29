#include "own_player.h"

static int first_step(const struct own_timeline *line)
{
    return line->again < line->steps ? line->again : 0;
}

static bool forwards(const struct own_player *p)
{
    return (p->speed > 0) != p->backwards;
}

static void enter(struct own_player *p, const struct own_timeline *line, int step)
{
    p->step = step;
    if (line->ticks(line->of, step) > 0) {
        p->shown = step;
    }
}

void own_player_go_to(struct own_player *p, const struct own_timeline *line, int step)
{
    p->time = 0;
    enter(p, line, step);
}

void own_player_start(struct own_player *p, const struct own_timeline *line)
{
    p->backwards = false;
    p->playing = true;
    p->shown = 0;
    own_player_rewind(p, line);
    own_player_advance(p, line, 0); /* past a first step of no length */
}

void own_player_rewind(struct own_player *p, const struct own_timeline *line)
{
    own_player_go_to(p, line, forwards(p) ? first_step(line) : line->steps - 1);
}

/* Past the last step, or before the first. One that stops there goes on to the
 * step before the first, if there is one. */
static void turn_round(struct own_player *p, const struct own_timeline *line, bool past_last)
{
    const int first = first_step(line), last = line->steps - 1;

    switch (line->mode) {
    case OWN_PLAY_LOOP:
        p->step = past_last ? first : last;
        p->time = 0;
        break;
    case OWN_PLAY_ROUND_LOOP:
        p->step = past_last ? last : first;
        p->backwards = !p->backwards;
        if (!past_last) {
            p->time = 0;
        }
        break;
    case OWN_PLAY_ROUND_ONCE:
        p->step = past_last ? last : first > 0 ? first - 1 : 0;
        p->backwards = !p->backwards;
        p->playing = past_last;
        break;
    case OWN_PLAY_ONCE:
        p->step = past_last ? last : first > 0 ? first - 1 : 0;
        p->playing = false;
        break;
    }
}

bool own_player_advance(struct own_player *p, const struct own_timeline *line, int32_t time)
{
    bool moved = false;

    if (!p->playing) {
        return false;
    }
    time = (int32_t)(((int64_t)p->speed * time + OWN_TICK / 2) >> 12);
    p->time += time < 0 ? -time : time;
    while (p->playing) {
        const int32_t shown = line->ticks(line->of, p->step) * OWN_TICK;
        bool forward = forwards(p);

        if (p->time < shown) {
            break;
        }
        p->time -= shown;
        moved = true;
        p->step += forward ? 1 : -1;
        if (p->step >= line->steps || p->step < first_step(line)) {
            turn_round(p, line, forward);
        }
        enter(p, line, p->step);
    }
    return moved;
}
