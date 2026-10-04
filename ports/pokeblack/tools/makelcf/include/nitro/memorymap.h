#ifndef NITRO_MEMORYMAP_H_
#define NITRO_MEMORYMAP_H_

// The ARM9 address ranges makelcf sorts spec addresses into. Values match
// lib/include/nitro/hw/ARM9/mmap.h; only the constants createlcf.c compares
// against are here, so the host build needs none of the SDK headers.

#define HW_ITCM_IMAGE           0x01000000
#define HW_ITCM                 0x01FF8000
#define HW_ITCM_SIZE            0x00008000
#define HW_ITCM_END             (HW_ITCM + HW_ITCM_SIZE)

#define HW_MAIN_MEM             0x02000000
#define HW_MAIN_MEM_SIZE        0x00400000
#define HW_MAIN_MEM_EX_SIZE     0x00800000
#define HW_MAIN_MEM_END         (HW_MAIN_MEM + HW_MAIN_MEM_SIZE)
#define HW_MAIN_MEM_EX_END      (HW_MAIN_MEM + HW_MAIN_MEM_EX_SIZE)
#define HW_MAIN_MEM_DEBUGGER    (HW_MAIN_MEM + 0x00700000)

#define HW_MAIN_MEM_SHARED_SIZE 0x00001000
#define HW_MAIN_MEM_SHARED      (HW_MAIN_MEM_EX_END - HW_MAIN_MEM_SHARED_SIZE)
#define HW_MAIN_MEM_SHARED_END  HW_MAIN_MEM_EX_END

#define HW_MAIN_MEM_MAIN        HW_MAIN_MEM
#define HW_MAIN_MEM_MAIN_SIZE   0x003E0000
#define HW_MAIN_MEM_MAIN_END    (HW_MAIN_MEM_MAIN + HW_MAIN_MEM_MAIN_SIZE)
#define HW_MAIN_MEM_SUB         (HW_MAIN_MEM_MAIN_END + 0x400000)
#define HW_MAIN_MEM_SUB_SIZE    (HW_MAIN_MEM_SIZE - HW_MAIN_MEM_MAIN_SIZE - HW_MAIN_MEM_SHARED_SIZE)
#define HW_MAIN_MEM_SUB_END     (HW_MAIN_MEM_SUB + HW_MAIN_MEM_SUB_SIZE)

#define HW_WRAM                 0x037F8000
#define HW_WRAM_SIZE            0x00008000
#define HW_WRAM_END             (HW_WRAM + HW_WRAM_SIZE)

#define HW_BG_PLTT              0x05000000
#define HW_CTRDG_ROM            0x08000000

#endif /* NITRO_MEMORYMAP_H_ */
