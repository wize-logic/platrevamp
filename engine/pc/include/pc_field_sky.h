/*
 * pc/include/pc_field_sky.h -- which maps are under the sky.
 *
 * The map TYPE says outdoors for towns and routes only. A third of Sinnoh's
 * open sky is typed CAVE all the same -- the three lakes, Eterna Forest,
 * Floaroma Meadow, Sendoff Spring, Spear Pillar, Newmoon and Fullmoon -- and
 * the header's battle background is what tells them from a real cave: grass,
 * water, forest, mountain, city or snow is the sky, a cave background is
 * rock. One table, read by the field (the sun, its shadows and the clouds,
 * pc_gpu3d_scene) and by the platrevamp mod's grade.
 */

#ifndef POKEPLATINUM_PC_FIELD_SKY_H
#define POKEPLATINUM_PC_FIELD_SKY_H

enum pc_field_place {
    PC_FIELD_INDOORS = 0,       /* a building, or nothing the table knows */
    PC_FIELD_OPEN,              /* under the sky */
    PC_FIELD_SNOW,              /* under the sky, in the snow */
    PC_FIELD_CAVE,              /* under rock: a cave, the Underground */
};

/* The place a map header is, by its battle background (see above). */
enum pc_field_place pc_field_place(int mapHeaderID);

/* 1 when the sun reaches the map: a town or route by its type, or a map
 * typed CAVE whose battle background is under the sky. */
int pc_field_sunlit(int mapHeaderID);

#endif /* POKEPLATINUM_PC_FIELD_SKY_H */
