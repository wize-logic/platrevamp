# `pc/hw/` — hardware models derived from melonDS

Everything in this directory is **derived from melonDS** (GPLv3-or-later) and
is therefore GPLv3-or-later itself. The files came here by way of the
pokediamond port's `pc/hw/`, where each was transcribed from the melonDS
sources named in its header comment and validated against melonDS itself
(`pcdiff-melon --bg-selftest` replays the 2D engine sweep pixel for pixel;
the rasterizer was compared frame by frame). Keep the upstream copyright
notice on anything added here.

| file | derived from |
|---|---|
| `pc_gpu2d.c` | `src/GPU2D_Soft.cpp`, `src/GPU2D.cpp`, `src/GPU_Soft.cpp`, `src/GPU_ColorOp.h`, `src/GPU.h` |
| `pc_gpu3d.c` | `src/GPU3D.cpp`, `src/GPU3D.h` |
| `pc_gpu3d_soft.c` | `src/GPU3D_Soft.cpp`, `src/GPU3D_Soft.h` |

The cores read guest state through `tools/armrec/armrec_rt.h` — registers at
their identity-mapped addresses, VRAM through the bank model's
`armrec_vram_*` resolvers — and write the surfaces `pc/include/pc_video.h`
hands out. Nothing outside this directory is derived from melonDS.

These files are deliberately byte-close to pokediamond's copies: a fix
found by that tree's differential harness (which links melonDS as an
oracle) applies here by the same diff. Do not fork them casually — if a
platinum-specific behaviour difference ever seems needed, it is almost
certainly a glue bug in `pc/src`, not a core difference; the DS hardware
is the same hardware.

Bare numbers in the header comments (`3.2`, `5.1` and so on) are the
section numbers of pokediamond's port notes, kept so the comments still line
up with that tree's diffs.
