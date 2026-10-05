/*
 * platrevamp_quake_assets.h -- Quake's models, sprites, item boxes and status bar
 * pictures, out of the tester's own install (platrevamp_quake_assets.c). Every
 * draw returns 0 when the asset is not there, and the caller draws its own
 * stand-in.
 */
#ifndef PLATREVAMP_QUAKE_ASSETS_H
#define PLATREVAMP_QUAKE_ASSETS_H

enum {
    QM_V_AXE = 0,
    QM_V_SHOT,
    QM_V_SHOT2,
    QM_V_NAIL,
    QM_V_NAIL2,
    QM_V_ROCK,
    QM_V_ROCK2,
    QM_V_LIGHT,
    QM_G_SHOT,
    QM_G_NAIL,
    QM_G_NAIL2,
    QM_G_ROCK,
    QM_G_ROCK2,
    QM_G_LIGHT,
    QM_ARMOR,
    QM_MISSILE,
    QM_GRENADE,
    QM_SPIKE,
    QM_S_SPIKE,
    QM_BOLT2,
    QM_GIB1,
    QM_GIB2,
    QM_GIB3,
    QM_COUNT
};

enum {
    QB_HEALTH = 0,
    QB_MEGAHEALTH,
    QB_SHELLS,
    QB_NAILS,
    QB_ROCKETS,
    QB_CELLS,
    QB_COUNT
};

enum {
    QP_NUM_0 = 0,
    QP_ANUM_0 = 10,
    QP_SBAR = 20,
    QP_IBAR,
    QP_FACE1,
    QP_FACE_P1 = QP_FACE1 + 5,
    QP_SB_SHELLS = QP_FACE_P1 + 5,
    QP_SB_NAILS,
    QP_SB_ROCKET,
    QP_SB_CELLS,
    QP_SB_ARMOR1,
    QP_INV_SHOTGUN = QP_SB_ARMOR1 + 3,
    QP_INV2_SHOTGUN = QP_INV_SHOTGUN + 7,
    QP_COUNT = QP_INV2_SHOTGUN + 7
};

int platrevamp_qassets_available(void);
void platrevamp_qassets_frame(void);
void platrevamp_qassets_release(void);

int platrevamp_qmdl_ready(int id);
int platrevamp_qmdl_frames(int id);
int platrevamp_qmdl_draw_world(int id, int frame, int skin, float x, float y, float z,
                            float yaw, float pitch, float scale, float light, int alpha);
int platrevamp_qmdl_draw_view(int id, int frame, float fovTan, float up, float ahead);

int platrevamp_qspr_explosion_frames(void);
int platrevamp_qspr_draw_explosion(int frame, float x, float y, float z, float camYaw);

int platrevamp_qbox_ready(int id);
int platrevamp_qbox_draw(int id, float x, float y, float z);

void platrevamp_qchars_draw(const char *text, int x, int y);
void platrevamp_qchars_glyph(int glyph, int x, int y);

int platrevamp_qpic_ready(int id);
void platrevamp_qpic_draw(int id, int x, int y);

#endif
