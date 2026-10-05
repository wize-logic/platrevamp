/*
 * platrevamp_quake_sound.h -- the Quake mode's sounds, by the name the QuakeC
 * gives each (platrevamp_quake_sound.c).
 */
#ifndef PLATREVAMP_QUAKE_SOUND_H
#define PLATREVAMP_QUAKE_SOUND_H

#include "platrevamp_fps.h"

enum {
    QS_AXE_SWING = 0,
    QS_AXE_WALL,
    QS_AXE_FLESH,
    QS_SHOTGUN,
    QS_SUPER_SHOTGUN,
    QS_NAILGUN,
    QS_SUPER_NAILGUN,
    QS_GRENADE,
    QS_BOUNCE,
    QS_ROCKET,
    QS_EXPLODE,
    QS_LSTART,
    QS_LHIT,
    QS_TINK,
    QS_RIC1,
    QS_RIC2,
    QS_RIC3,
    QS_WEAPON_PICKUP,
    QS_AMMO_PICKUP,
    QS_HEALTH,
    QS_MEGAHEALTH,
    QS_ARMOR,
    QS_RESPAWN,
    QS_PAIN1,
    QS_PAIN2,
    QS_PAIN3,
    QS_PAIN4,
    QS_PAIN5,
    QS_PAIN6,
    QS_DEATH1,
    QS_DEATH2,
    QS_DEATH3,
    QS_DEATH4,
    QS_DEATH5,
    QS_UDEATH,
    QS_GIB,
    QS_JUMP,
    QS_LAND,
    QS_COUNT
};

void platrevamp_qsound_open(void);
void platrevamp_qsound_close(void);
void platrevamp_qmusic_map(int mapHeader);
void platrevamp_qsound(int id, const fvec3 *origin, u16 fallback);

#endif
