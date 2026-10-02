#ifndef PC_MAP_LAMPS_H
#define PC_MAP_LAMPS_H

/*
 * The map's lamps, named by their materials, for a producer's night.
 *
 * A town's street lamps are polygons of the map chunk's own model under a
 * material named for what it is -- Jubilife's c1_lamp01 and c1_lamp02,
 * Oreburgh's c2_light_a, a cave's dun_light, the Center's door light_a in
 * its prop -- and the model says the name as it draws. The field sets the
 * watch here on every map and prop render object it initialises (patches
 * on land_data.c and map_prop.c); the watch is an NNS G3D material
 * callback, after the material's own commands, that tells the geometry
 * engine (pc_gpu3d_lamp_material) which kind of light the polygons that
 * follow are, by a short table of name tokens (pc_map_lamps.c): 1 a lamp
 * on a post, lit by night (a pool on the ground); 2 a cave's light, lit at
 * every hour; 3 a lit window or door (a smaller glow on its own wall); 4
 * water (the sea, a lake, a puddle, a waterfall: a glint and a shore). A
 * town's street lamp is under the name of the object it was modelled as,
 * and pc/lamps_survey.py found the rest by the picture: the game itself
 * draws a lit thing as bright by night as by day. The producer clusters
 * the tagged polygons into lights itself, in view space, so nothing here
 * needs a world position.
 *
 * PC_LAMPS=path appends name tokens for a package (pc_map_lamps.c);
 * PC_LAMPS_TRACE=1 prints each matched material name once, 2 every name.
 */

struct NNSG3dRenderObj_;
struct NNSG3dResMdl_;

void pc_map_lamps_watch(struct NNSG3dRenderObj_ *renderObj);

/* The prop path that draws material by material with no callback
 * (MapPropManager_RenderUsing1Mat1Shp): the kind of this material, held
 * over the draw; NULL clears the hold. */
void pc_map_lamps_material(const struct NNSG3dResMdl_ *model, int matID);

#endif
