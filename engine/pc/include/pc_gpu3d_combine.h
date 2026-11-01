/*
 * pc/include/pc_gpu3d_combine.h -- the DS blend unit as a fragment shader,
 * for a presenter that combines the kept 3D layer itself (pc_gpu3d_gl.h
 * keep mode).
 *
 * ONE SOURCE, TWO CONSUMERS. The engine's own check (PC_GPU3D_KEEP_CHECK,
 * pc_gpu3d_gl.c) draws this shader at the render grid and compares the
 * result with the CPU compose of the same frame, byte for byte; the app's
 * presenter draws the same shader at the panel. What it computes is
 * pc/hw/pc_gpu2d.c's hd3d_sub() -- color_composite_at() and
 * pc_gpu2d_present_px() -- ported line for line into unsigned integer
 * arithmetic, so the two have no reason to differ.
 *
 * INPUTS, per fragment at native pixel (nx, ny) of a page `pw` columns
 * wide and grid pixel (gx, gy) of the producer's RW x RH texture:
 *
 *   u_pix   sampler2D   the native composite (pix[0]), 0x00RRGGBB as RGBA8
 *   u_u1    usampler2D  the layer under the 3D per native pixel (RGBA8UI:
 *                       bytes r, g, b at six bits, the flag byte)
 *   u_u2    usampler2D  the layer under that, likewise
 *   u_st    usampler2D  the status byte (R8UI): bit 0 the 3D layer is on
 *                       top here, bit 1 the window admits colour effects
 *   u_bl    usampler2D  per line (RGBA32UI, 192 x 1): blendcnt, eva, evb,
 *                       evy
 *   u_ofs   usampler2D  per line (R32UI, 192 x 1): BG0's nine-bit
 *                       horizontal scroll, which the rasterizer's readers
 *                       apply to the 3D line and this applies to the texel
 *   u_tex   sampler2D   the kept 3D texture (RGBA8): the rasterizer's six
 *                       bits of colour and five of alpha, expanded to eight
 *   u_mb    uint        engine A's master brightness register in bits
 *                       0-15; bit 31 set when the CPU compose keeps eight
 *                       bits (PC_VIEW_DEPTH=8), with the fade's brightness
 *                       in 1/128ths, plus 2048, in bits 16-27
 *                       (pc_gpu2d_present_word)
 *   u_pw    uint        the page's columns (256, or wider with margins)
 *   u_rs    uint        the grid scale (RW / pw) -- a fallback only: the
 *                       shader takes the scale from the kept texture's own
 *                       height (RH is 192 x the scale, exactly), because a
 *                       presenter that pairs a page with a frame of the
 *                       other grid while the grid moves would otherwise
 *                       divide one grid's width by the other page's
 *
 * The fragment's native position comes in as v_uv over the page (0..1 on
 * both axes); the grid position is v_uv times (RW, RH). A wide page's
 * margins carry only the 3D layer, as the CPU compose's hd_band() carries
 * them.
 */

#ifndef POKEPLATINUM_PC_GPU3D_COMBINE_H
#define POKEPLATINUM_PC_GPU3D_COMBINE_H

static const char pc_gpu3d_combine_vs[] =
    "#version 300 es\n"
    "in vec2 a_pos;\n"
    "in vec2 a_uv;\n"
    "out vec2 v_uv;\n"
    "void main() { v_uv = a_uv; gl_Position = vec4(a_pos, 0.0, 1.0); }\n";

static const char pc_gpu3d_combine_fs[] =
    "#version 300 es\n"
    "precision highp float;\n"
    "precision highp int;\n"
    "precision highp usampler2D;\n"
    /* u_pix and u_tex are decoded with t * 255.0: a mediump sampler (the
     * GLSL ES default a driver may take) returns fewer bits than that
     * arithmetic needs to land on the byte. */
    "precision highp sampler2D;\n"
    "in vec2 v_uv;\n"
    "out vec4 o_col;\n"
    "uniform sampler2D u_pix;\n"
    "uniform usampler2D u_u1;\n"
    "uniform usampler2D u_u2;\n"
    "uniform usampler2D u_st;\n"
    "uniform usampler2D u_bl;\n"
    "uniform usampler2D u_ofs;\n"
    "uniform sampler2D u_tex;\n"
    "uniform uint u_mb;\n"
    "uniform uint u_pw;\n"
    "uniform uint u_rs;\n"
    /* PC_VIEW_DEPTH=8: lanes carry a quarter-step fraction in bits 6-7,
     * pc_gpu2d.c's lane_q / lane_quarters / expand_lane. */
    "uint lane_q(uint q) { if (q > 255u) q = 255u; return (q >> 2) | ((q & 3u) << 6); }\n"
    "uint lane_quarters(uint l) { return ((l & 0x3Fu) << 2) | ((l >> 6) & 3u); }\n"
    "uint expand6(uint v) { return (v << 2) | (v >> 4); }\n"
    "uint expand_lane(uint l) {\n"
    "  uint v = l & 0x3Fu, f = (l >> 6) & 3u, e0 = expand6(v);\n"
    "  if (f == 0u || v == 63u) return e0;\n"
    "  return e0 + (((expand6(v + 1u) - e0) * f + 2u) >> 2);\n"
    "}\n"
    /* color_blend4_wide, color_bright_wide, color_blend5_wide. */
    "uint blend4_wide(uint v1, uint v2, uint eva, uint evb) {\n"
    "  uint o = 0xFF000000u; if (eva > 16u) eva = 16u; if (evb > 16u) evb = 16u;\n"
    "  for (int sh = 0; sh < 24; sh += 8) {\n"
    "    uint x = ((v1 >> uint(sh)) & 0x3Fu) * eva + ((v2 >> uint(sh)) & 0x3Fu) * evb;\n"
    "    o |= lane_q((x + 2u) >> 2) << uint(sh);\n"
    "  }\n"
    "  return o;\n"
    "}\n"
    "uint bright_wide(uint v, uint f, bool up) {\n"
    "  uint o = 0xFF000000u; if (f > 16u) f = 16u;\n"
    "  for (int sh = 0; sh < 24; sh += 8) {\n"
    "    uint c = (v >> uint(sh)) & 0x3Fu;\n"
    "    uint x = up ? c * 16u + (63u - c) * f : c * 16u - c * f;\n"
    "    o |= lane_q((x + 2u) >> 2) << uint(sh);\n"
    "  }\n"
    "  return o;\n"
    "}\n"
    "uint blend5_wide(uint v1, uint v2) {\n"
    "  uint eva = ((v1 >> 24) & 0x1Fu) + 1u, evb = 32u - eva, o = 0xFF000000u;\n"
    "  if (eva == 32u) return v1;\n"
    "  for (int sh = 0; sh < 24; sh += 8) {\n"
    "    uint x = ((v1 >> uint(sh)) & 0x3Fu) * eva + ((v2 >> uint(sh)) & 0x3Fu) * evb;\n"
    "    o |= lane_q((x + 4u) >> 3) << uint(sh);\n"
    "  }\n"
    "  return o;\n"
    "}\n"
    /* color_blend4: 16-step alpha between two six-bit colours. */
    "uint blend4(uint v1, uint v2, uint eva, uint evb) {\n"
    "  uint r = (((v1 & 0x3Fu) * eva) + ((v2 & 0x3Fu) * evb) + 0x8u) >> 4;\n"
    "  uint g = ((((v1 & 0x3F00u) * eva) + ((v2 & 0x3F00u) * evb) + 0x800u) >> 4) & 0x7F00u;\n"
    "  uint b = ((((v1 & 0x3F0000u) * eva) + ((v2 & 0x3F0000u) * evb) + 0x80000u) >> 4) & 0x7F0000u;\n"
    "  if (r > 0x3Fu) r = 0x3Fu; if (g > 0x3F00u) g = 0x3F00u; if (b > 0x3F0000u) b = 0x3F0000u;\n"
    "  return r | g | b | 0xFF000000u;\n"
    "}\n"
    /* color_blend5: the 3D pixel's own five-bit alpha, 32 steps. */
    "uint blend5(uint v1, uint v2) {\n"
    "  uint eva = ((v1 >> 24) & 0x1Fu) + 1u, evb = 32u - eva;\n"
    "  if (eva == 32u) return v1;\n"
    "  uint r = (((v1 & 0x3Fu) * eva) + ((v2 & 0x3Fu) * evb) + 0x10u) >> 5;\n"
    "  uint g = ((((v1 & 0x3F00u) * eva) + ((v2 & 0x3F00u) * evb) + 0x1000u) >> 5) & 0x7F00u;\n"
    "  uint b = ((((v1 & 0x3F0000u) * eva) + ((v2 & 0x3F0000u) * evb) + 0x100000u) >> 5) & 0x7F0000u;\n"
    "  if (r > 0x3Fu) r = 0x3Fu; if (g > 0x3F00u) g = 0x3F00u; if (b > 0x3F0000u) b = 0x3F0000u;\n"
    "  return r | g | b | 0xFF000000u;\n"
    "}\n"
    "uint bright_up(uint v, uint factor, uint bias) {\n"
    "  uint rb = v & 0x3F003Fu, g = v & 0x3F00u;\n"
    "  rb += ((((0x3F003Fu - rb) * factor) + (bias * 0x010001u)) >> 4) & 0x3F003Fu;\n"
    "  g += ((((0x3F00u - g) * factor) + (bias * 0x100u)) >> 4) & 0x3F00u;\n"
    "  return rb | g | 0xFF000000u;\n"
    "}\n"
    "uint bright_down(uint v, uint factor, uint bias) {\n"
    "  uint rb = v & 0x3F003Fu, g = v & 0x3F00u;\n"
    "  rb -= (((rb * factor) + (bias * 0x010001u)) >> 4) & 0x3F003Fu;\n"
    "  g -= (((g * factor) + (bias * 0x100u)) >> 4) & 0x3F00u;\n"
    "  return rb | g | 0xFF000000u;\n"
    "}\n"
    /* color_composite_at, whole. */
    "uint composite(uint blendcnt, uint e_eva, uint e_evb, uint e_evy, uint win, uint val1, uint val2) {\n"
    "  uint effect = 0u, eva = 0u, evb = 0u;\n"
    "  uint flag1 = val1 >> 24, flag2 = val2 >> 24, target2;\n"
    "  if ((flag2 & 0x80u) != 0u) target2 = 0x1000u;\n"
    "  else if ((flag2 & 0x40u) != 0u) target2 = 0x0100u;\n"
    "  else target2 = flag2 << 8;\n"
    "  if ((flag1 & 0x80u) != 0u && (blendcnt & target2) != 0u) {\n"
    "    effect = 1u;\n"
    "    if ((flag1 & 0x40u) != 0u) { eva = flag1 & 0x1Fu; evb = 16u - eva; }\n"
    "    else { eva = e_eva; evb = e_evb; }\n"
    "  } else if ((flag1 & 0x40u) != 0u && (blendcnt & target2) != 0u) {\n"
    "    effect = 4u;\n"
    "  } else {\n"
    "    if ((flag1 & 0x80u) != 0u) flag1 = 0x10u;\n"
    "    else if ((flag1 & 0x40u) != 0u) flag1 = 0x01u;\n"
    "    if ((blendcnt & flag1) != 0u && (win & 0x20u) != 0u) {\n"
    "      effect = (blendcnt >> 6) & 3u;\n"
    "      if (effect == 1u) {\n"
    "        if ((blendcnt & target2) != 0u) { eva = e_eva; evb = e_evb; }\n"
    "        else effect = 0u;\n"
    "      }\n"
    "    }\n"
    "  }\n"
    "  if (effect == 0u) return val1;\n"
    "  if ((u_mb & 0x80000000u) != 0u) {\n"
    "    if (effect == 1u) return blend4_wide(val1, val2, eva, evb);\n"
    "    if (effect == 2u) return bright_wide(val1, e_evy, true);\n"
    "    if (effect == 3u) return bright_wide(val1, e_evy, false);\n"
    "    return blend5_wide(val1, val2);\n"
    "  }\n"
    "  if (effect == 1u) return blend4(val1, val2, eva, evb);\n"
    "  if (effect == 2u) return bright_up(val1, e_evy, 8u);\n"
    "  if (effect == 3u) return bright_down(val1, e_evy, 7u);\n"
    "  return blend5(val1, val2);\n"
    "}\n"
    /* master_bright then expand: pc_gpu2d_present_px. */
    "vec4 present(uint c) {\n"
    /* Depth 8: master_bright_q7 by the fade's 1/128ths, then expand_lane. */
    "  if ((u_mb & 0x80000000u) != 0u) {\n"
    "    int q7 = int((u_mb >> 16) & 0xFFFu) - 2048;\n"
    "    uint f = uint(q7 < 0 ? -q7 : q7), w = 0u;\n"
    "    for (int sh = 0; sh < 24; sh += 8) {\n"
    "      uint l = (c >> uint(sh)) & 0xFFu;\n"
    "      if (q7 != 0) {\n"
    "        uint q = lane_quarters(l);\n"
    "        if (q7 > 0) q += ((252u - q) * f + 1024u) >> 11;\n"
    "        else q -= (q * f + 1024u) >> 11;\n"
    "        l = lane_q(q);\n"
    "      }\n"
    "      w |= expand_lane(l) << uint(sh);\n"
    "    }\n"
    "    return vec4(float(w & 0xFFu), float((w >> 8) & 0xFFu), float((w >> 16) & 0xFFu), 255.0) / 255.0;\n"
    "  }\n"
    "  uint mode = (u_mb >> 14) & 3u, factor = u_mb & 0x1Fu;\n"
    "  uint r = c & 0x3Fu, g = (c >> 8) & 0x3Fu, b = (c >> 16) & 0x3Fu;\n"
    "  if (factor > 16u) factor = 16u;\n"
    "  if (mode == 1u) {\n"
    "    r += ((0x3Fu - r) * factor) >> 4; g += ((0x3Fu - g) * factor) >> 4; b += ((0x3Fu - b) * factor) >> 4;\n"
    "  } else if (mode == 2u) {\n"
    "    r -= ((r * factor) + 15u) >> 4; g -= ((g * factor) + 15u) >> 4; b -= ((b * factor) + 15u) >> 4;\n"
    "  }\n"
    "  r = (r << 2) | (r >> 4); g = (g << 2) | (g >> 4); b = (b << 2) | (b >> 4);\n"
    "  return vec4(float(r), float(g), float(b), 255.0) / 255.0;\n"
    "}\n"
    /* The kept texel as the rasterizer's word: six bits of colour, five of alpha, the scroll applied. */
    "uint texel3d(ivec2 g, ivec2 grid, uint ny, uint rs) {\n"
    "  uint ofs = texelFetch(u_ofs, ivec2(int(ny), 0), 0).r & 0x1FFu;\n"
    "  int sh = (ofs & 0x100u) != 0u ? int(ofs) - 512 : int(ofs);\n"
    "  int sx = g.x + sh * int(rs);\n"
    "  if (sx < 0 || sx >= grid.x) return 0u;\n"
    "  vec4 t = texelFetch(u_tex, ivec2(sx, g.y), 0);\n"
    "  uvec4 b = uvec4(t * 255.0 + 0.5);\n"
    /* Alpha is (a + 1) / 32 in the texel (pc_gpu3d_gl.c gl_a8): decode it. */
    "  uint a5 = (b.a * 32u + 127u) / 255u;\n"
    "  a5 = a5 != 0u ? a5 - 1u : 0u;\n"
    "  return (b.r >> 2) | ((b.g >> 2) << 8) | ((b.b >> 2) << 16) | (a5 << 24);\n"
    "}\n"
    "void main() {\n"
    "  ivec2 grid = textureSize(u_tex, 0);\n"
    "  ivec2 g = ivec2(v_uv * vec2(grid));\n"
    "  g = clamp(g, ivec2(0), grid - 1);\n"
    "  uint rs = uint(grid.y) / 192u;\n"
    "  if (rs == 0u) rs = max(u_rs, 1u);\n"
    "  uint nx = uint(g.x) / rs, ny = uint(g.y) / rs;\n"
    "  uint margin = (u_pw - 256u) / 2u;\n"
    "  if (nx < margin || nx >= margin + 256u) {\n"
    "    uint raw = texel3d(g, grid, ny, rs);\n"
    "    o_col = (raw >> 24) != 0u ? present(raw) : vec4(0.0, 0.0, 0.0, 1.0);\n"
    "    return;\n"
    "  }\n"
    "  ivec2 n = ivec2(int(nx - margin), int(ny));\n"
    "  uint st = texelFetch(u_st, n, 0).r;\n"
    /* The composite is 0x00RRGGBB words, which as RGBA8 texels put B in r. */
    "  if ((st & 1u) == 0u) {\n"
    "    o_col = vec4(texelFetch(u_pix, ivec2(int(nx), int(ny)), 0).bgr, 1.0);\n"
    "    return;\n"
    "  }\n"
    "  uvec4 b1 = texelFetch(u_u1, n, 0), b2 = texelFetch(u_u2, n, 0);\n"
    "  uint u1 = b1.r | (b1.g << 8) | (b1.b << 16) | (b1.a << 24);\n"
    "  uint u2 = b2.r | (b2.g << 8) | (b2.b << 16) | (b2.a << 24);\n"
    "  uvec4 bl = texelFetch(u_bl, ivec2(int(ny), 0), 0);\n"
    "  uint win = (st & 2u) != 0u ? 0x20u : 0u;\n"
    "  uint raw = texel3d(g, grid, ny, rs);\n"
    "  uint val1, val2;\n"
    "  if ((raw >> 24) != 0u) { val1 = raw | 0x40000000u; val2 = u1; }\n"
    "  else { val1 = u1; val2 = u2; }\n"
    "  o_col = present(composite(bl.r, bl.g, bl.b, bl.a, win, val1, val2));\n"
    "}\n";

#endif /* POKEPLATINUM_PC_GPU3D_COMBINE_H */
