/*
 * vram_load.h -- loads something to where the display shows it from, now.
 * VramTransfer_Request does the same at the next chance (vram_transfer.c).
 */
#ifndef VRAM_LOAD_H
#define VRAM_LOAD_H

#include <nitro.h>
#include <nnsys.h>

void Vram_Load(NNS_GFD_DST_TYPE type, u32 to, const void *from, u32 size);

#endif /* VRAM_LOAD_H */
