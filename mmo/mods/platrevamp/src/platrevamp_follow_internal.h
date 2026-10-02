/*
 * platrevamp_follow_internal.h -- what the four follower files share.
 *
 * The follower is HeartGold's, ported: `FollowMon` and the save block beside
 * it (src/follow_mon.c, src/save_follow_mon.c), the three movement types it
 * runs on (asm/unk_020658D4.s), the overlay-1 helpers and script tasks
 * (asm/overlay_01_022053EC.s) and the ball effects (asm/overlay_01_022031C0.s).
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
 * 253 is free and a ported `ScrCmd_109 253, 56` lands on this object as it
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
 * ov01_02205990 writes and the driven movement type reads. */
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
void platrevamp_follow_hide(MapObject *obj, int on);           /* sub_02069DC8 */
void platrevamp_follow_set_hidden_flags(MapObject *obj, int on); /* sub_0206A040 */
void platrevamp_follow_hide_quiet(FieldSystem *fs);            /* sub_0206A054 */
void platrevamp_follow_bit1_set(MapObject *obj, int on);       /* sub_02069DEC */
int platrevamp_follow_bit1_get(MapObject *obj);                /* sub_02069E14 */
void platrevamp_follow_pending_set(MapObject *obj, int dir);   /* sub_02069E28 */
int platrevamp_follow_pending_get(MapObject *obj);             /* sub_02069EC0 */
void platrevamp_follow_stored_anim_set(MapObject *obj, int a); /* sub_02069E50 */
int platrevamp_follow_stored_anim_get(MapObject *obj);         /* sub_02069ED4 */
void platrevamp_follow_wants_ball_set(MapObject *obj, int on); /* sub_02069E84 */
int platrevamp_follow_wants_ball_get(MapObject *obj);          /* sub_02069EAC */
int platrevamp_follow_is_large(MapObject *obj);                /* ov01_022055DC */
int platrevamp_follow_dip_class(MapObject *obj);               /* ov01_022055B0 */
int platrevamp_follow_no_dip(MapObject *obj);                  /* ov01_02205584 */

/* platrevamp_follow_move.c */
void platrevamp_follow_move_bind(MapObject *obj, int type);    /* the type's init, bound */
void platrevamp_follow_switch_type(FieldSystem *fs, int type); /* sub_0205FC94 on the follower */
int platrevamp_follow_type(void);
void platrevamp_follow_arm(FieldSystem *fs, int anim, int x, int z); /* ov01_02205990 */
void platrevamp_follow_place_on_player(FieldSystem *fs, int dir);   /* ov01_02205790 */
int platrevamp_follow_hidden(FieldSystem *fs);                       /* ov01_022057C4 */
void platrevamp_follow_mark_left_behind(FieldSystem *fs);            /* ov01_022057D0 */
void platrevamp_follow_reset_movement(MapObject *obj);               /* sub_020659CC */
void platrevamp_follow_face(FieldSystem *fs, int dir);               /* ov01_0220609C */
void platrevamp_follow_move_forget(void);

/* platrevamp_follow_fx.c */
void *platrevamp_follow_fx_ball(MapObject *obj, int kind);     /* ov01_0220329C */
int platrevamp_follow_fx_running(void *anim);                  /* sub_02068CCC */
void platrevamp_follow_fx_forget(void);

#endif /* PLATREVAMP_FOLLOW_INTERNAL_H */
