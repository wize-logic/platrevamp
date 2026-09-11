/* appearance.h — what a person can look like: six trainers, two a game.
 *
 * The wire carries twelve cosmetic slots (type + colour). This engine draws
 * whole object-event sprites, not garments, so those slots do not name a
 * picture. What a player picks instead is a LOOK: the boy or the girl of
 * one of three games -- Platinum's own pair, which the engine ships, and
 * HeartGold's and Black's, which the launcher composes out of the player's
 * own cartridges at Play (mmo/launcher/lookcompose.c) as overworld sheets,
 * battle fronts and backs, and the trainer card face.
 *
 * A look is one row here, and it is named on the wire by a SkinSet type at
 * or above MMO_APPEAR_BODY_TYPE_BASE written into the forehead slot. Types
 * below that are retail cosmetics, kept verbatim and not drawn. The catalog
 * used to hold every object-event body the engine could seat on a walker
 * (113 rows, indexed by position); those types are stale now and resolve to
 * the gender's own trainer, which is what an undrawable body always did.
 *
 * origin: engine | the two Platinum graphics ids. Everything else is ours.
 */
#ifndef PLATREVAMP_APPEARANCE_H
#define PLATREVAMP_APPEARANCE_H

#include "game.h"

/* Engine graphics ids for the two walking trainer models PlayerAvatar_New
 * builds from gender when the version bit is off. Measured: state 0, gender
 * 0 → 0; state 0, gender 1 → 97. */
#define MMO_APPEAR_GFX_PLAYER_M 0
#define MMO_APPEAR_GFX_PLAYER_F 97

/* A SkinSet type at or above this names a look. The two Platinum rows keep
 * the types they have had since the first catalog (512 and 513, its first
 * two indices); the composed looks sit in a band of their own past every
 * index that catalog ever handed out, so an old character wearing, say, its
 * hiker (514) does not wake up as Ethan. */
#define MMO_APPEAR_BODY_TYPE_BASE 512
#define MMO_APPEAR_LOOK_TYPE_BASE 640

/* The composed looks' overworld graphics ids. Each look owns a band of
 * MMO_APPEAR_LOOK_STRIDE ids, one per player state (MMO_APPEAR_STATE_*),
 * and its walking sheet is the first. Fixed rather than allocated: a
 * graphics id is a key the packages write rows for, not an archive member,
 * so there is no append hole to allocate around -- and the same number has
 * to mean the same look on every machine, because it crosses no wire but
 * the catalog does. Above every id the engine (277) and a world package
 * (hgss: 276..462) use, below the follower band (1024). */
#define MMO_APPEAR_LOOK_GFX_BASE 768
#define MMO_APPEAR_LOOK_STRIDE   16
#define MMO_APPEAR_LOOK_COUNT    4

/* Which sheet of a look a graphics id in its band is. The order is ours;
 * the composer and the client read the same list. A state a game never
 * drew (Platinum's Poketch on Ethan) has no sheet, and the client answers
 * the look's walk for it, which is the standing pose. */
enum {
    MMO_APPEAR_STATE_WALK = 0,   /* walk and run, 32 frames */
    MMO_APPEAR_STATE_BIKE,       /* 24 frames */
    MMO_APPEAR_STATE_SURF,       /* the rider alone, 4 frames */
    MMO_APPEAR_STATE_FIELD_MOVE, /* holding a ball out, 4 frames */
    MMO_APPEAR_STATE_FISHING,    /* 16 frames */
    MMO_APPEAR_STATE_SAVE,       /* 2 frames */
    MMO_APPEAR_STATE_HEAL,       /* the Pokemon Center bow, 12 frames */
    MMO_APPEAR_STATE_POKETCH,    /* looking at the wrist, 12 frames */
    MMO_APPEAR_STATE_SPRAYDUCK,  /* watering, 7 frames */
    MMO_APPEAR_STATE_COUNT
};

typedef enum {
    MMO_APPEAR_GAME_PLATINUM = 0,
    MMO_APPEAR_GAME_HEARTGOLD,
    MMO_APPEAR_GAME_BLACKWHITE
} mmo_appear_game;

typedef struct {
    int         gfx;       /* walking graphics id */
    const char *name;      /* what --body accepts */
    const char *label;     /* what the creator prints for the row */
    int         game;      /* mmo_appear_game */
    int         gender;    /* 0 boy, 1 girl */
    int         look;      /* 0..MMO_APPEAR_LOOK_COUNT-1 for a composed look, -1 for Platinum's */
    int         type;      /* the SkinSet type that names this row */
    int         offered;   /* the creator may pick this */
    int         drawable;  /* a remote PlayerAvatar can wear it and walk */
    /* Why the row is greyed. NULL exactly when the row is offered. */
    const char *reason;
} mmo_appearance;

int                   mmo_appearance_count(void);
const mmo_appearance *mmo_appearance_at(int index);
const mmo_appearance *mmo_appearance_by_name(const char *name);
const mmo_appearance *mmo_appearance_by_gfx(int gfx);

/* The walking trainer model for this gender (0 or 97). */
int mmo_appearance_gender_gfx(int gender);

/* True when `gfx` is a row a remote body can be seated on. */
int mmo_appearance_is_drawable(int gfx);
int mmo_appearance_is_offered(int gfx);

/* Pack / unpack a catalog row as a SkinSet type. Types below BASE are not
 * ours and these helpers refuse them; a type in our range that names no
 * row today (an index of the old catalog) answers -1 the same way. */
int mmo_appearance_body_type(int index);
int mmo_appearance_index_from_type(int type);

/* Gender's trainer model, unless a kept SkinSet names a drawable row via a
 * type in our range. Unknown cosmetics stay on the SkinSet and do not
 * change the body. */
int mmo_appearance_resolve(int gender, const mmo_skin_set *skins);

/* Write a catalog row into slot 0 (forehead) as its type, colour 0. That
 * slot is unused in the committed retail creates. Returns 0, or -1 if the
 * index is not an offered row. */
int mmo_appearance_apply_body(mmo_skin_set *skins, int index);

/* Which composed look a graphics id belongs to (any sheet of its band), or
 * -1 for an id outside the bands -- Platinum's own, or a person's. */
int mmo_appearance_look_of_gfx(int gfx);

/* The graphics id of one sheet of a composed look. */
int mmo_appearance_look_gfx(int look, int state);

/* The row whose walking sheet is this look's. */
const mmo_appearance *mmo_appearance_by_look(int look);

#endif /* PLATREVAMP_APPEARANCE_H */
