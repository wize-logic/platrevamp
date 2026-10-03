/*
 * pc/include/pc_gpu3d_gl_tex.h -- DS textures in the form a GL texture
 * holds (PERF_3D.md 5.3, the first of the 3DS pilot's settled answers).
 *
 * THE CONVERTER IS texture_lookup() WITH THE WRAPPING TAKEN OUT AND THE
 * EXPANSION PUT IN -- the same sentence 3ds/src/3ds_tex3d.h opens with,
 * because this file is that converter re-aimed: the 3DS wanted PICA
 * swizzle order and 0xRRGGBBAA words, a GL upload wants linear rows of
 * RGBA8 bytes, and everything between the guest bytes and the pixel is
 * identical arithmetic with an exact oracle. The oracle is the software
 * renderer's own texture unit -- render_pixel() with a white vertex and an
 * opaque polygon is the identity over both DS combining steps -- and the
 * `gltex` vector suite (--selftest) compares every texel of every format
 * against it, 114,752 texels, the count the 3DS proof established.
 *
 * WHAT IS STORED IS THE UNMODULATED TEXEL, eight bits a channel through
 * the DS's own five-to-six (v*2, +1 if nonzero) then six-to-eight (top
 * two bits replicated) expansions. A texture's white is 0xFF where a 2D
 * background's is 0xFB -- the 3DS pilot's colour finding, kept by taking
 * the expansion from render_pixel() and not from the tile pipeline.
 * Modulation by the vertex colour stays in the fragment stage where the
 * DS's own blend does it; it is a property of shading, not of the image.
 *
 * WRAPPING IS SAMPLER STATE AND NOT PART OF THE IMAGE: the DS's clamp,
 * repeat and repeat-with-flip are GL_CLAMP_TO_EDGE, GL_REPEAT and
 * GL_MIRRORED_REPEAT, exact on the DS's power-of-two sides. That decides
 * the cache key when the cache lands with the renderer: two polygons
 * sampling one image with different wrap bits share one converted copy
 * (PC_GLTEX_KEY_MASK strips them, the transform mode with them).
 *
 * READS GO THROUGH THE RASTERIZER'S OWN LATCHED SLOTS
 * (pc_gpu3d_soft_tex_read8 and friends), so the two producers cannot
 * disagree about where texture memory is: everything here is valid from
 * the frame's latch (render_frame_now) to its end, the same coherency
 * window the software renderer reads in.
 */

#ifndef POKEPLATINUM_PC_GPU3D_GL_TEX_H
#define POKEPLATINUM_PC_GPU3D_GL_TEX_H

#include <stdint.h>

/*
 * The largest image accepted, in texels. A TexParam can name 1024x1024 --
 * four megabytes of RGBA8 on one polygon -- while the 3DS survey measured
 * this game's largest real image at 32,768 texels and a frame's whole
 * working set at 28 images / 815 KB. Twice the largest observed image;
 * past it the converter refuses rather than expands.
 */
#define PC_GLTEX_MAX_TEXELS 65536u

/* The image a cache key names, which is not all of TexParam: wrap and flip
 * (bits 16-19) and the coordinate-transform mode (30-31) change how an
 * image is sampled, not what is in it. */
#define PC_GLTEX_KEY_MASK 0x3FF0FFFFu

unsigned pc_gltex_width(uint32_t texparam);
unsigned pc_gltex_height(uint32_t texparam);
unsigned pc_gltex_texels(uint32_t texparam);

/* The sampler state the image does not carry. */
enum {
    PC_GLTEX_WRAP_CLAMP = 0,    /* GL_CLAMP_TO_EDGE    */
    PC_GLTEX_WRAP_REPEAT,       /* GL_REPEAT           */
    PC_GLTEX_WRAP_MIRROR        /* GL_MIRRORED_REPEAT  */
};

int pc_gltex_wrap_s(uint32_t texparam);
int pc_gltex_wrap_t(uint32_t texparam);

/*
 * One texel: bytes R, G, B, A in memory order (the little-endian word is
 * A<<24 | B<<16 | G<<8 | R), which is what GL_RGBA + GL_UNSIGNED_BYTE
 * uploads. `si` and `ti` are inside the image; wrapping is the sampler's.
 */
uint32_t pc_gltex_texel(uint32_t texparam, uint32_t texpal, int si, int ti);

/*
 * The whole image into `out`, which must hold pc_gltex_texels() words, in
 * linear row order -- row 0 of the output is row 0 of the DS texture, the
 * top of the picture; whether the sampler's v runs the other way is the
 * renderer's coordinate business, not the image's.
 *
 * Returns 0, or -1 for an image past PC_GLTEX_MAX_TEXELS.
 */
int pc_gltex_convert(uint32_t *out, uint32_t texparam, uint32_t texpal);

/*
 * Give every fully transparent texel of a converted image the colour of the
 * nearest opaque one, alpha left at zero. Nothing a DS draws changes -- an
 * alpha-zero texel is never drawn -- but a texture sampled BILINEARLY reads
 * the transparent texels' colour into the edge of every cutout, and the
 * converter leaves them black or the palette's key colour: the halo every
 * emulator that turns on filtering is known for. Spreads up to `reach`
 * texels from the opaque edge; past that a transparent texel is too far
 * from anything to be sampled beside it.
 */
void pc_gltex_dilate(uint32_t *rgba, unsigned w, unsigned h, int reach);

#endif /* POKEPLATINUM_PC_GPU3D_GL_TEX_H */
