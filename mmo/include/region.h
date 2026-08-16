/* region.h — which of the wire's regions a character may be made in, and which
 * of them this client can draw.
 *
 * The region id on the wire is a small integer that names a world: 0 Kanto,
 * 1 Hoenn, 2 Unova, 3 Sinnoh, 4 Johto, and 10 a content region belonging to no
 * cartridge at all. Every screen that offers a choice of world, and every code
 * path that has to explain why a map did not appear, reads that choice from the
 * one table here rather than deciding for itself — the roster is a product
 * answer ("what is this game today"), not a per-caller detail.
 *
 * Today exactly one region is playable. The engine under this client is
 * Platinum's, so Sinnoh is the world it can draw; the others are listed anyway,
 * greyed rather than hidden, each carrying the sentence that says what is
 * missing. Hiding them would say this game has one region. Greying them says it
 * has one region *so far*, which is the true statement.
 *
 * origin: retail | mmo_region_at — the roster's membership and its order
 * (Kanto, Johto, Hoenn, Sinnoh, Unova, then the cartridge-free region 10), read
 * out of the 31914 client's own `f/xq1.java`: `CH0` is the five it offers and
 * `kR` is those plus 10. Which of them are selectable, and every reason string,
 * are ours.
 */
#ifndef PLATREVAMP_REGION_H
#define PLATREVAMP_REGION_H

#include <stddef.h>

/* Region ids as they appear on the wire. */
enum {
    MMO_REGION_KANTO  = 0,
    MMO_REGION_HOENN  = 1,
    MMO_REGION_UNOVA  = 2,
    MMO_REGION_SINNOH = 3,
    MMO_REGION_JOHTO  = 4,
    /* The one region with no cartridge behind it: retail serves it from map
     * files of its own. Nothing is built for it here yet, so it is listed for
     * completeness and never offered at creation — retail does not offer it
     * either. */
    MMO_REGION_CUSTOM = 10
};

typedef struct {
    int         id;         /* the region id as it appears on the wire */
    const char *name;       /* what a player is shown */
    int         offered;    /* appears on a create-a-character region list */
    int         selectable; /* a character may actually be created here */
    int         drawable;   /* this client can render a map in this region */
    /* Why the row is greyed, as a sentence a player can read. NULL exactly when
     * the region is both selectable and drawable. */
    const char *reason;
} mmo_region;

/* The roster, in the order a region list draws it. */
int               mmo_region_count(void);
const mmo_region *mmo_region_at(int index);

/* NULL for an id no roster row claims — an unknown region is not an error here,
 * it is a thing to report. */
const mmo_region *mmo_region_by_id(int id);

const char *mmo_region_name(int id);     /* "region 7" for an unknown id */
int         mmo_region_is_selectable(int id);
int         mmo_region_is_drawable(int id);

/* The region a fresh character is made in when nothing else is chosen: the one
 * selectable row. Traps at build time if that stops being exactly one. */
int mmo_region_default(void);

/* Why this client cannot draw `id`, or NULL if it can. */
const char *mmo_region_undrawable_reason(int id);

/* The whole explanation a player is shown when their character is somewhere
 * this build has no maps for: the reason, then which region can be played. The
 * length it would have written (snprintf's answer), or -1 when `id` is drawable
 * after all and there is nothing to explain. */
int mmo_region_explain_undrawable(int id, char *buf, size_t n);

#endif /* PLATREVAMP_REGION_H */
