/*
 * view_hd3d.h -- one frame's kept 3D layer, as the viewer hands it to a
 * presenter that combines it on the GPU (the Android shim; see the engine's
 * pc_gpu3d_gl.h keep mode and page 1008's hd3d_* block in view_channel.h).
 *
 * The viewer copies the block out of the page under the seqlock, exactly as
 * it copies the pixels, and passes pointers to those copies; the presenter
 * uploads them and draws the engine's own combine shader. `tex` is the
 * texture the native composite was uploaded into (engine A's screen), and
 * the presenter's next draw of that texture shows the combined picture
 * instead. A build without such a presenter never calls this.
 */
#ifndef PLATREVAMP_VIEW_HD3D_H
#define PLATREVAMP_VIEW_HD3D_H

#include <stdint.h>

struct SDL_Texture;

struct view_hd3d_frame {
    struct SDL_Texture *tex;     /* holds the native composite, pw x 192 */
    unsigned pw;                 /* the page's columns this frame        */
    unsigned slot, w, h, serial; /* the kept slot and the grid it holds  */
    unsigned mb;                 /* engine A's master brightness         */
    const uint32_t *u1, *u2;     /* 192*256 words each                   */
    const uint8_t *st;           /* 192*256 bytes                        */
    const uint32_t *bl;          /* 192*4 words                          */
    const uint32_t *ofs;         /* 192 words                            */
};

#endif
