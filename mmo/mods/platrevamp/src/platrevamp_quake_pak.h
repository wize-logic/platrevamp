/*
 * platrevamp_quake_pak.h -- files out of the tester's own Quake install
 * (platrevamp_quake_pak.c).
 */
#ifndef PLATREVAMP_QUAKE_PAK_H
#define PLATREVAMP_QUAKE_PAK_H

#include <stdint.h>

/* Whether any pack was found. */
int platrevamp_pak_available(void);

/* The install folder (the one holding id1/), or "" with no pack. */
const char *platrevamp_pak_install_dir(void);

/* A file by its pack name ("progs/v_rock2.mdl"), malloc'd; NULL if absent. */
uint8_t *platrevamp_pak_load(const char *name, uint32_t *len);

#endif
