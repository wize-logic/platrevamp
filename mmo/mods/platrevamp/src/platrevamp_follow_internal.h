/*
 * platrevamp_follow_internal.h -- what the four follower files share.
 *
 * The follower is HeartGold's, ported: `FollowMon` and the save block beside
 * it (src/follow_mon.c, src/save_follow_mon.c), the three movement types it
 * runs on (src/map_object_follow.c), the overlay-1 helpers and script tasks
 * (src/field/field_follow_mon.c) and the ball effects (src/field/field_follow_mon_ball.c).
 * One file each, and this header is the one place their shared state and the
 * few cross-calls are declared, so the numbers below are written once.
 *
 * origin: decomp | pokeheartgold include/field_system.h (struct FollowMon),
 * include/follow_mon.h, src/save_follow_mon.c. See mmo/docs/ORIGINS.md.
 */
#ifndef PLATREVAMP_FOLLOW_INTERNAL_H
#define PLATREVAMP_FOLLOW_INTERNAL_H

#include "field/field_system.h"
#include "map_object.h"

/* HeartGold's `obj_partner_poke`: the object id every one of its scripts and
 * routines finds the follower by. This game keeps object ids in the local id
 * and reserves 0xF2 (LOCALID_FOLLOWER) and 0xFF (the player) for its own, so
 * 253 is free and a ported `ChangeObjectMovement 253, 56` lands on this object as it
 * did on the cartridge. */
#define PLATREVAMP_FOLLOW_ID 253

/* The three movement types the follower runs on, in the source's numbers.
 * 0x30 is this game's MOVEMENT_TYPE_FOLLOW_PLAYER slot, which is what the
 * object carries; the other two are modes of the same object here. */
#define FOLLOW_TYPE_DRIVEN   0x30   /* stepped by the player's own steps */
#define FOLLOW_TYPE_POLLED   0x37   /* watches the player's tile itself */
#define FOLLOW_TYPE_LOCKSTEP 0x38   /* hidden, mirrors the player's action */

/* MapObject data slots, as FollowMon_SetObjectParams lays them out. */
#define FOLLOW_PARAM_SPECIES 0
#define FOLLOW_PARAM_TP      1   /* (tp_param[1] << 8) | tp_param[2] */
#define FOLLOW_PARAM_BITS    2   /* the bit field below */

/* struct FollowMon (pokeheartgold include/field_system.h) plus the three
 * fields of SaveFollowMon. `arm_*` are unk4/unk8/unkC/unk1C: what
 * FollowMon_QueuePlayerStep writes and the driven movement type reads. */
typedef struct {
    int active;         /* followMon.active */
    int refuse_pending; /* followMon.unk15: the map turned the lead away */
    int species;
    int form;
    int gender;
    int shiny;
    u32 personality;    /* ours: a lead the server changed under us */
    int inhibit;        /* SaveFollowMon.inhibitFlag */
    int partner_away;   /* ours: put away because an npc is following instead */
    int saved_map;      /* SaveFollowMon.mapNo */
    int unused2;        /* SaveFollowMon's unused two bits, kept for the record */
    int arm_anim;       /* followMon.unk4 */
    int arm_x;          /* followMon.unk8 */
    int arm_z;          /* followMon.unkC */
    int arm_state;      /* followMon.unk1C */
} platrevamp_follow_mon;

platrevamp_follow_mon *platrevamp_follow_state(void);

/* follow_mon.c */
MapObject *platrevamp_follow_object(FieldSystem *fs);          /* FollowMon_GetMapObject */
int platrevamp_follow_is_active(FieldSystem *fs);              /* FollowMon_IsActive */
int platrevamp_follow_is_visible(FieldSystem *fs);             /* FollowMon_IsVisible */
int platrevamp_follow_permission(FieldSystem *fs);             /* FollowMon_GetPermission */
int platrevamp_follow_permission_for(int species, int header); /* FollowMon_GetPermissionBySpeciesAndMap */
int platrevamp_follow_species_of(MapObject *obj);              /* FollowMon_GetSpecies */
void platrevamp_follow_init_map_object(FieldSystem *fs);       /* FollowMon_InitMapObject */
void platrevamp_follow_change_mon(FieldSystem *fs);            /* FollowMon_ChangeMon */
void platrevamp_follow_hide(MapObject *obj, int on);           /* FollowMon_HideUntilStep */
void platrevamp_follow_set_hidden_flags(MapObject *obj, int on); /* FollowMon_SetVisibleFlag */
void platrevamp_follow_hide_quiet(FieldSystem *fs);            /* FollowMon_Hide */
void platrevamp_follow_bit1_set(MapObject *obj, int on);       /* FollowMon_SetHideUntilStepBit */
int platrevamp_follow_bit1_get(MapObject *obj);                /* FollowMon_IsHiddenUntilStep */
void platrevamp_follow_pending_set(MapObject *obj, int dir);   /* FollowMon_SetPendingHop */
int platrevamp_follow_pending_get(MapObject *obj);             /* FollowMon_GetPendingHop */
void platrevamp_follow_stored_anim_set(MapObject *obj, int a); /* FollowMon_SetHopMovement */
int platrevamp_follow_stored_anim_get(MapObject *obj);         /* FollowMon_GetHopMovement */
void platrevamp_follow_wants_ball_set(MapObject *obj, int on); /* FollowMon_SetReleaseBallPending */
int platrevamp_follow_wants_ball_get(MapObject *obj);          /* FollowMon_IsReleaseBallPending */
int platrevamp_follow_is_large(MapObject *obj);                /* FollowMonObject_IsLarge */
int platrevamp_follow_dip_class(MapObject *obj);               /* FollowMon_GetShapeParamLow */
int platrevamp_follow_no_dip(MapObject *obj);                  /* FollowMon_GetShapeParamHigh */

/* platrevamp_follow_move.c */
void platrevamp_follow_move_bind(MapObject *obj, int type);    /* the type's init, bound */
void platrevamp_follow_switch_type(FieldSystem *fs, int type); /* MapObject_ChangeMovement on the follower */
int platrevamp_follow_type(void);
void platrevamp_follow_arm(FieldSystem *fs, int anim, int x, int z); /* FollowMon_QueuePlayerStep */
void platrevamp_follow_place_on_player(FieldSystem *fs, int dir);   /* FollowMon_MoveToPlayer */
int platrevamp_follow_hidden(FieldSystem *fs);                       /* FollowMon_CheckVisibleFlag */
void platrevamp_follow_mark_left_behind(FieldSystem *fs);            /* FollowMon_SetNoBallEffect */
void platrevamp_follow_reset_movement(MapObject *obj);               /* FollowPlayerMovement_Reset */
void platrevamp_follow_face(FieldSystem *fs, int dir);               /* FollowMon_SetFacingDirection */
void platrevamp_follow_move_forget(void);

/* platrevamp_follow_fx.c */
void *platrevamp_follow_fx_ball(MapObject *obj, int kind);     /* FollowMonBall_Spawn */
int platrevamp_follow_fx_running(void *anim);                  /* FieldEffect_IsActive */
void platrevamp_follow_fx_forget(void);

#endif /* PLATREVAMP_FOLLOW_INTERNAL_H */
