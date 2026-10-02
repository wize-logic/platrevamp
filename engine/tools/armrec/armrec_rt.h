/*
 * armrec — static recompiler runtime
 *
 * Guest (ARM946E-S / NDS ARM9) state and memory model for statically
 * recompiled code.
 *
 * Memory model: the DS address space is *identity mapped* into the host
 * process, i.e. guest address 0x02000000 lives at host address 0x02000000.
 * That makes a guest pointer and a host pointer the same value, so recompiled
 * code and hand-decompiled C can pass pointers to each other for free. See
 * armrec_mem_init().
 */

#ifndef ARMREC_RT_H
#define ARMREC_RT_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Guest memory                                                       */
/* ------------------------------------------------------------------ */

/* DS ARM9 memory map regions we reserve. */
#define ARM_MAIN_RAM_BASE 0x02000000u
#define ARM_MAIN_RAM_SIZE 0x00400000u /* 4 MB */
#define ARM_SHARED_BASE   0x027E0000u
#define ARM_SHARED_SIZE   0x00020000u
#define ARM_WRAM_BASE     0x03000000u
#define ARM_WRAM_SIZE     0x00010000u
#define ARM_IO_BASE       0x04000000u
#define ARM_IO_SIZE       0x00100000u
#define ARM_PALETTE_BASE  0x05000000u
#define ARM_PALETTE_SIZE  0x00001000u
/*
 * THE ONE REGION THE CONSOLE DOES NOT HAVE.
 *
 * 0x02800000-0x03000000 is main-RAM *mirror* on a DS and this port maps none
 * of it, so nothing the game can address is there. 6.2.7 took a slice of it by
 * hand, with its own mmap, because a host object's address does not fit the
 * FIFO's 26-bit data field; 6.3 needed the same thing for the sound heap and
 * for the same reason -- SOUNDxSAD is 27 bits and the SPU is a DMA engine, so
 * a wave in the port's own BSS is both unreachable and untruncatable. Two
 * private mmaps into one hole is two truths about what is there, so the hole
 * is a region now and pc/src/pc_guest_window.c is the only thing that hands it
 * out. Everything that walks armrec_region_at() -- the state digest, --watch,
 * the determinism runs, the SPU's sound DMA, MIi_DmaSetParams' span check --
 * therefore sees it without being told.
 *
 * SIZED, NOT THE WHOLE HOLE, and that is the point of the number. What is
 * mapped is what the port has asked for; 0x02800000-0x02A00000 and
 * 0x02C00000-0x03000000 stay unmapped so a stray guest access there still
 * faults instead of quietly reading zeros.
 *
 * THE ELF PROVIDES IT, NOT mmap, WHICH IS WHY IT IS ONE REGION AND NOT TWO.
 * Two kinds of object need to be here and only one of them can be allocated:
 * pc_pxi.c's mirror is built at run time, but `static struct SoundData
 * sSoundDataBuffer` is a *link-time* object, and GCC inlines
 * `GetSoundDataPointer()` inside sound.c so that every reference to it is a
 * `.bss + 0x20` relocation -- there is no accessor left to override and no
 * pointer to redirect. So pc/Makefile's PC_GUEST_BSS names the objects whose
 * `.bss` the linker places *here*, a generated fragment does it, and what is
 * left over is what pc_guest_window_alloc() hands out. armrec_mem_init()
 * therefore does not map this region: the kernel already did, at exec, and an
 * mmap over it would replace the game's own statics with zeroed anonymous
 * pages.
 */
#define ARM_PORT_WINDOW_BASE 0x02A00000u
#define ARM_PORT_WINDOW_SIZE 0x00200000u /* 2 MB */
/* The name armrec_region_at() reports it under. pc_guest_window.c finds the
 * region by this name rather than repeating the address, so the base is
 * written down exactly once. */
#define ARMREC_PORT_WINDOW_NAME "port window"
/*
 * VRAM IS NOT ONE REGION AND NOT PLAIN MEMORY.
 *
 * Nine banks totalling 0xA4000 appear in five CPU-visible windows, wherever
 * VRAMCNT puts them, each window mirroring its contents to fill its slot. A
 * bank is in at most one window at a time, so the windows below are the guest
 * *addresses*; the storage behind them is armrec_vram_bank_ptr()'s, shared
 * between every address a bank is reachable at. ARM_VRAM_BASE..ARM_VRAM_END is
 * the whole address range the mapping owns; the per-window sizes are the
 * addressable content, which is what armrec_region_at() reports and therefore
 * what gets digested -- a mirror would otherwise be hashed four to sixteen
 * times.
 */
#define ARM_VRAM_BASE     0x06000000u
#define ARM_VRAM_END      0x07000000u
#define ARM_VRAM_SIZE     (ARM_VRAM_END - ARM_VRAM_BASE)
#define ARM_VRAM_BLK      0x00004000u /* the mapping granularity, 16 KB */
#define ARM_VRAM_BANKS    9
#define ARM_VRAM_STORE    0x000A4000u /* = HW_LCDC_VRAM_SIZE; the nine banks */
#define ARM_OAM_BASE      0x07000000u
#define ARM_OAM_SIZE      0x00001000u
#define ARM_ITCM_BASE     0x01FF8000u
#define ARM_ITCM_SIZE     0x00008000u
/*
 * THE ARM7'S OWN MEMORY.
 *
 * One region rather than two, because the two are contiguous and the ARM7's
 * linker script spans both: 0x037F8000-0x03800000 is the last mirror of the
 * 32 KB shared WRAM in the ARM7's WRAM window, where the `Autoload WRAM`
 * section of arm7/arm7.lsf is placed, and 0x03800000-0x03810000 is the ARM7's
 * private 64 KB IWRAM. The dump agrees: the ARM7 module's own autoload list
 * puts 0xF70C bytes plus 0x4220 of bss at 0x037F8000, which ends at
 * 0x0380B92C, and the module's literal pools put its stacks at 0x0380FF80 and
 * above.
 *
 * NOT ALIASED TO THE ARM9'S WRAM AT 0x03000000, and 6.1.2 measured the
 * condition that makes that safe rather than leaving it as a claim. On
 * hardware the 32 KB really is one memory and WRAMCNT says which processor
 * sees it; here the two are separate storage, which is only right while the
 * ARM9 does not use its window. **It does not.** Six literals in the whole
 * ARM9 half look like addresses in that range and every one is a PXI command
 * payload rather than an address -- 0x03006500 in SPI_pm.s is the word the
 * port's own trap prints as "PXI tag 8 (PM) ... with data 0x3006500", and the
 * other five are in SPI_mic.s, SPI_tp.s and DWC_backup.s alongside it. No ARM9
 * code in this tree writes 0x03000000, and nothing writes WRAMCNT either.
 */
#define ARM_ARM7_WRAM_BASE 0x037F8000u
#define ARM_ARM7_WRAM_SIZE 0x00018000u

/* Emulated stack lives at the top of main RAM, as on hardware. */
#define ARM_STACK_TOP 0x023E0000u

/*
 * THE FIRST I/O PAGE IS PER-PROCESSOR.
 *
 * 0x04000000-0x04000FFF is separate hardware on the two CPUs: separate IME,
 * IE, IF, four timers and four DMA channels, all at the same addresses. One
 * mapping cannot be both, so armrec_cpu_switch() saves the page the outgoing
 * processor was using and restores the incoming one's. 4 KB is the span the
 * sweep found any per-CPU register in; everything above it is one mapping
 * still. armrec_rt.c says why this is a save and not VRAM's mmap.
 *
 * WHAT IS MEASURED AND WHAT IS NOT. `pcdiff-melon --io-selftest` writes a
 * marker to each of the 2,048 halfwords from each processor in turn on a
 * freshly reset machine and reads it back from both. 83 halfwords are private
 * and writable -- 21 to the ARM9 alone, 39 to the ARM7 alone, 23 private to
 * each -- 1,963 are read-only or absent, and exactly two are visible across:
 * IPCSYNC (0x04000180) and EXMEMCNT (0x04000204). Neither is *shared storage*
 * -- IPCSYNC's send nibble appears as the other side's receive nibble and
 * EXMEMCNT's high byte is the ARM9's alone -- so neither is in the mirror
 * list below.
 *
 * The baseline is re-read after every reset rather than taken once: Reset()
 * does not clear every I/O register, and reusing a stale baseline reports
 * three of the ARM9's display registers as visible from the ARM7.
 */
#define ARM_IO_PERCPU_SIZE 0x00001000u
#define ARMREC_CPU_ARM9 0
#define ARMREC_CPU_ARM7 1

/* Which processor's I/O page, stack pointer and CPSR are live. */
extern int armrec_cpu;

/*
 * Make `cpu` the running processor: save the outgoing one's I/O page, stack
 * pointer and CPSR, copy the mirrored registers across, and install the
 * incoming one's. Returns 0, or -1 with armrec_mem_strerror() set. A switch to
 * the processor already running is a no-op and costs nothing. Measured at
 * 107 ns.
 */
int armrec_cpu_switch(int cpu);

/* The `cpu`'s I/O page -- the live one at 0x04000000 if it is running, its
 * saved copy if it is not -- so the host hardware model can reach the
 * processor that is not. NULL before armrec_mem_init(). */
void *armrec_io_page(int cpu);

/* The mirrored registers: halfwords both processors read the same value for,
 * copied to the incoming page on every switch. i in [0, armrec_io_mirror_count).
 */
int armrec_io_mirror_count(void);
uint32_t armrec_io_mirror_at(int i, const char **name);

/*
 * Reserve and zero the guest address space. Returns 0 on success, negative on
 * failure (which normally means the host has already mapped something in the
 * low address range — see armrec_mem_strerror()).
 */
/*
 * A host stack at a fixed address, and armrec_rt.c for why
 * the port does not run on the one the kernel gives it. Returns the *low* end
 * of `size` bytes with an unmapped guard page below, or NULL when the arena is
 * exhausted; nothing frees one. Every host stack the port executes on comes
 * from here, because a pointer to a decompiled caller's local reaches guest
 * memory and the determinism contract says guest memory does not move.
 */
void *armrec_host_stack(size_t size);

int armrec_mem_init(void);
void armrec_mem_free(void);
const char *armrec_mem_strerror(void);

/* True once armrec_mem_init() has succeeded. */
extern int armrec_mem_ready;

/*
 * Walk the regions armrec_mem_init() maps. This is the one place that knows
 * what guest memory *is*, and two things outside it need that: pc/src/
 * pc_state.c digests every region to compare one run against another
 *, and the same walk is what a memory diff against an
 * emulator will need (2.6.5). Exposing the table beats copying it, because a
 * copy would go stale exactly when a region is added -- which is Phase 3.1's
 * first act.
 *
 * Returns the number of regions; armrec_region_at() fills whichever of its
 * out-parameters are non-NULL and returns 0 for an index out of range.
 */
int armrec_region_count(void);
int armrec_region_at(int i, uint32_t *base, uint32_t *size, const char **name);

/* ------------------------------------------------------------------ */
/* VRAM bank mapping                                                  */
/* ------------------------------------------------------------------ */

/*
 * THE ONE PLACE GUEST MEMORY IS NOT A FIXED MAPPING. Everything else armrec
 * maps stays where armrec_mem_init() put it; VRAM moves, because VRAMCNT
 * decides which of the nine banks is reachable through which of the five
 * windows, and the same 16 KB can be at 0x06800000 one instant and 0x06000000
 * the next.
 *
 * IMPLEMENTED BY ALIASING RATHER THAN BY INDIRECTION, which settled decision 1
 * forces and is also what makes it cheap. Recompiled code reaches VRAM through
 * ARM_ST32 and decompiled C -- bg_window.c, render_text.c, palette.c,
 * gf_gfx_loader.c -- reaches it through a plain u16*, so there is no accessor
 * to put a bank lookup behind. The nine banks therefore live in one shared
 * backing object and each window is an mmap of the slices VRAMCNT selects, so
 * a store through the LCDC window is visible through the BG window with no
 * work at all. 16 KB is the granularity of every placement the hardware can
 * express, which is a whole number of host pages -- that is the fact that lets
 * this be mmap rather than a software MMU, and pc/tests/test_vram.c measures
 * it rather than assuming it.
 *
 * armrec_vram_touch() IS THE WHOLE INTERFACE: "VRAMCNT may have changed".
 * It re-reads the nine registers and remaps if they differ from what is
 * mapped, and is cheap when they do not. Both halves of the port call it --
 * recompiled code through ARM_ST8's ARMREC_VRAM_HOOK form, decompiled C
 * through -finstrument-functions on the three SDK files that write these
 * registers (pc/Makefile's VRAMCNT_SRCS). It has to be called *after* the
 * store, which is why the decompiled side hooks function exit rather than
 * using the pointer-returning shape reg_CP_* uses: a macro cannot run code
 * after an assignment through it.
 */
void armrec_vram_touch(void);

/* Host pointer to a bank's storage, 0 <= bank < 9. NULL before init. */
void *armrec_vram_bank_ptr(int bank);

/* A bank's size in bytes, and where LCDC puts it. Both from the sweep. */
uint32_t armrec_vram_bank_size(int bank);
uint32_t armrec_vram_bank_lcdc(int bank);

/* The guest address of bank b's VRAMCNT register. Not nine consecutive bytes:
 * WRAMCNT sits at 0x04000247, between G and H. */
uint32_t armrec_vram_cnt_addr(int bank);

/* How many times armrec_vram_touch() has actually remapped. For tests. */
unsigned long armrec_vram_remaps(void);

/*
 * The frame's render, bracketed. On POSIX these are no-ops -- every VRAM view
 * is the same memory by mmap. On Windows the 64 KB mapping granularity forces
 * a copy model (see vram_copy() in armrec_rt.c), and these are where CPU
 * writes reach the bank store and capture writes reach the windows.
 * pc/src/pc_video.c calls them around the renderer.
 */
void armrec_vram_render_begin(void);
void armrec_vram_render_end(void);

/*
 * Which bank, if any, guest address `a` currently reads, and at what offset
 * into it. Returns 0 when nothing is mapped there -- a read of such an address
 * gives zero, as on hardware, and a write to it is refused loudly rather than
 * dropped. See armrec_vram_remap() in armrec_rt.c for why that is a trap and
 * not an emulation of the console's silence.
 */
int armrec_vram_lookup(uint32_t a, int *bank, uint32_t *off);

/*
 * The two roles VRAMCNT can put a bank in that have no address in the ARM9's
 * map at all, and that a renderer therefore cannot reach through a window.
 * They live here rather than in pc/hw/ because "what does this VRAMCNT value
 * mean" is one question with one answer, and vram_place_bank() above already
 * answers the other half of it.
 *
 * armrec_vram_extpal() returns the 8 KB extended-palette slot `slot` of one of
 * the four palette regions, or NULL when no bank is mapped there -- which a
 * caller must read as "all zeros" rather than "do not draw", because that is
 * what an unmapped read gives. Slots are 0-3 for the two BG regions and 0 for
 * the two OBJ ones. armrec_vram_bank_in_lcdc() answers DISPCNT's VRAM display
 * mode, which scans a bank out directly and shows black if it is not in LCDC.
 */
enum { ARMREC_EXTPAL_ABG, ARMREC_EXTPAL_BBG, ARMREC_EXTPAL_AOBJ,
       ARMREC_EXTPAL_BOBJ };
void *armrec_vram_extpal(int which, int slot);
int armrec_vram_bank_in_lcdc(int bank);

/*
 * ...and the two the 3D engine reads. armrec_vram_texture()
 * returns one of the four 128 KB texture slots, armrec_vram_texpal() one of
 * the eight 16 KB texture-palette slots; NULL means no bank is mapped there
 * and reads as zeros, exactly as an unmapped read does on hardware. Slots 6
 * and 7 of the palette space have no bank that can reach them at all.
 */
#define ARMREC_TEX_SLOT_SIZE    0x20000u   /* 128 KB, four of them */
#define ARMREC_TEXPAL_SLOT_SIZE 0x4000u    /* 16 KB, eight of them */
void *armrec_vram_texture(int slot);
void *armrec_vram_texpal(int slot);

/* The VRAMCNT window: nine registers over 0x04000240-0x04000249, with
 * WRAMCNT at 0x247 inside it. A store anywhere in it is a possible remap. */
#define ARM_VRAM_CNT_BASE 0x04000240u
#define ARM_VRAM_CNT_SIZE 0x0Au
#define ARM_VRAM_CNT_HIT(a) \
    (__builtin_expect((uint32_t)((a) - ARM_VRAM_CNT_BASE) < ARM_VRAM_CNT_SIZE, 0))

/* ------------------------------------------------------------------ */
/* Memory accessors                                                   */
/* ------------------------------------------------------------------ */

/*
 * THE ONE PLACE GUEST MEMORY IS NOT MEMORY: the maths coprocessor's control
 * and result registers, 0x04000280-0x040002B7. See armrec_cp_ptr() in
 * armrec_rt.c for the model. Everything else is a plain dereference, identity mapping being the
 * whole point (settled decision 1).
 *
 * The window is one contiguous compare, and it is laid out so it can be:
 * DIVCNT (0x280), the divider's operands (0x290, 0x298, read through),
 * DIV_RESULT (0x2A0), DIVREM_RESULT (0x2A8), SQRTCNT (0x2B0) and SQRT_RESULT
 * (0x2B4). SQRT_PARAM at 0x2B8 is storage and stays outside.
 */
#define ARM_CP_READ_BASE 0x04000280u
#define ARM_CP_READ_SIZE 0x38u

uint32_t armrec_cp_read32(uint32_t a);
uint32_t armrec_cp_read16(uint32_t a);
uint32_t armrec_cp_read8(uint32_t a);

/*
 * THE COMPLETION POINT, and the one function both halves of the port go
 * through. `addr` is a register in the block above that is about to be
 * touched; whatever the unit owning it would have produced from the operands
 * currently in memory is computed and *stored* at its real guest address, and
 * a plain pointer to that address comes back. armrec_cp_read32() is one
 * dereference of it, and pc/include/registers.h's `reg_CP_*` macros are the
 * lvalue form for decompiled C.
 *
 * A POINTER RATHER THAN A VALUE because the lvalue form has to keep compiling:
 * `reg_CP_DIVCNT = 0;` is a write through a macro and cannot become a call,
 * and three sites take the address of a *result* register -- FX_DivS32 and
 * FX_ModS32 spell the low word `*(REGType32v *)&reg_CP_DIV_RESULT`, and
 * ov21_02254C5C caches `(u32)&reg_CP_DIV_RESULT_L` in a local.
 *
 * THE REGISTER RATHER THAN A SHADOW, which is what 2.6.8 changed. 2.6.6
 * returned a private word filled at the moment the address was taken, and that
 * is exactly right for a site that reads it immediately and silently stale for
 * one that keeps the pointer across a second division. ov21_02254C5C does the
 * latter, so its second quotient was the first one's. Storing into the
 * register means the value survives the pointer: any later read of that
 * address -- through this hook, through a cached raw pointer, or as plain
 * memory in a file the per-file hook does not cover -- sees what the unit
 * left, exactly as on hardware. Touching a CNT is a completion point too, so
 * the `while (CNT & 0x8000)` every caller in this tree spells is where the
 * answer lands.
 */
void *armrec_cp_ptr(uint32_t addr);

#define ARM_CP_HIT(a) \
    (__builtin_expect((uint32_t)((a) - ARM_CP_READ_BASE) < ARM_CP_READ_SIZE, 0))

/*
 * ARMREC_CP_HOOK IS PER FILE, AND THAT IS A MEASUREMENT RATHER THAN A
 * PRECAUTION. Putting the window test on every recompiled load costs 3.2x the
 * text -- 625 KB against 197 KB over thirty real translation units, at -O1 and
 * at -O2 alike. It is not the call: the same test with `return 0` in place of
 * it costs 574 KB, so what is expensive is turning every load in a function
 * with fourteen live register variables into a two-way branch. armrec.py
 * therefore defines this only for the files whose assembly *names* an address
 * in 0x04000280-0x040002BF, which is 13 of 549 and 91,478 of 1,156,431 lines.
 *
 * Sound because ARM cannot build 0x040002A0 with an immediate -- it is not an
 * 8-bit value rotated by an even amount -- so a function that reads a result
 * register either has the address in its own literal pool or was handed it,
 * and pc/tests/test_cp_div.c checks that no assembly file reaches the window
 * off a base it names some other way.
 */
#define ARM_HOSTPTR(a) ((void *)(uintptr_t)(uint32_t)(a))

/*
 * THE SECOND PLACE GUEST MEMORY IS NOT MEMORY: the geometry engine's command
 * ports and result registers, and pc/include/pc_gpu3d.h for
 * the model behind them.
 *
 * Two windows, because they are two different claims. 0x04000400-0x040005CB is
 * a *FIFO*: each store pushes a command or a parameter, so the last store must
 * not simply win, which is what identity-mapped memory would give. The
 * hook is on the store and there is nothing to read there.
 * 0x04000600-0x040006A3 is the status and result block -- GXSTAT, RAM_COUNT,
 * the two test results and the clip and direction matrices -- which is read far
 * more often than written and is computed rather than stored, so it is hooked
 * on the load as well.
 *
 * PER FILE FOR THE COPROCESSOR'S REASON, and this window is bigger so the
 * argument is the same one: a test on every recompiled load costs 3.2x the
 * text (see above). armrec.py defines ARMREC_GX_HOOK for the files whose
 * assembly names an address in either window.
 *
 * THE SOUNDNESS ARGUMENT IS THE VRAMCNT ONE RATHER THAN THE COPROCESSOR'S, so
 * it is checked instead of assumed: 0x04000440 *can* be reached as the
 * immediate 0x04000000 plus a #0x440 offset, so naming it is not the only way
 * in. pc/tests/run_tests.py's test_gpu3d walks every .s for both shapes and
 * for the C-side call sites that hand a port address to a function, and fails
 * if the set is not the one the build hooks.
 */
#define ARM_GX_PORT_BASE 0x04000400u
#define ARM_GX_PORT_SIZE 0x1CCu          /* 0x0400 .. 0x05CB */
#define ARM_GX_REG_BASE  0x04000600u
#define ARM_GX_REG_SIZE  0x0A4u          /* 0x0600 .. 0x06A3 */

#define ARM_GX_PORT_HIT(a) \
    (__builtin_expect((uint32_t)((a) - ARM_GX_PORT_BASE) < ARM_GX_PORT_SIZE, 0))
#define ARM_GX_REG_HIT(a) \
    (__builtin_expect((uint32_t)((a) - ARM_GX_REG_BASE) < ARM_GX_REG_SIZE, 0))

void armrec_gx_store(uint32_t a, uint32_t v, int size);
uint32_t armrec_gx_load(uint32_t a, int size);

/*
 * A channel keyon, named by the ARM7 sound driver's own start sites --
 * see arm7/lib/include/registers.h (reg_SOUNDxCNT_KEYON) for why the SPU
 * latch cannot recover this event from register state alone. Weak no-op
 * default in armrec_rt.c; pc/hw/pc_spu.c has the real one.
 */
void pc_spu_keyon_note(int idx);

/*
 * THE DECOMPILED-C ENTRY POINTS, and the shape is forced rather than chosen.
 * `reg_G3_MTX_TRANS = x;` is an assignment through a macro and C gives no way
 * to run code after one -- the same wall 3.1's VRAMCNT hook hit -- so what
 * pc/include/registers.h hands back is a *staging* word and the command is
 * committed by the next access of any kind. armrec_gx_port() is that, and
 * pc_gpu3d_flush() is the explicit commit for the end of a frame.
 *
 * The staging area is 32 words, not one, because a caller may hand the port's
 * address to a block copy: G3_MultMtx33 sends nine words through MI_Copy36B.
 * The commit feeds the leading run of words that were actually written, which
 * is why the buffer is refilled with a sentinel each time.
 *
 * armrec_gx_reg() is the read side. It refreshes the whole status and result
 * block in guest memory before handing back a plain pointer into it, so a
 * block read of the clip matrix -- G3X_GetClipMtx does exactly that through
 * MI_Copy64B -- sees the model's answer with no hook of its own; and it
 * notices a write the guest made through the pointer it handed out last time,
 * which is how `reg_G3X_GXSTAT |= 0x8000` reaches the model at all.
 */
uint32_t *armrec_gx_port(uint32_t addr);
void *armrec_gx_reg(uint32_t addr);

/*
 * THE THIRD PLACE GUEST MEMORY IS NOT MEMORY: the IPC block that connects the
 * two processors, and pc/include/pc_ipc.h for the model.
 *
 * Four registers and not one of them is storage. IPCSYNC (0x04000180) *crosses*
 * -- a processor's output nibble is the other's input nibble and its own input
 * nibble is read-only, so a plain 16-bit store of `c << 8` also wipes the half
 * the other processor owns. IPCFIFOCNT (0x04000184) reports the two queues'
 * empty and full bits and has a write-1-to-clear error bit and a write-only
 * clear bit. IPCFIFOSEND (0x04000188) is a push, so the last store must not
 * simply win, and IPCFIFORECV (0x04100000) is a pop, so two reads must not give
 * the same word.
 *
 * TWO WINDOWS BECAUSE THEY ARE A MEGABYTE APART, which is why this is two
 * compares rather than the coprocessor's one.
 *
 * PER FILE FOR THE COPROCESSOR'S REASON: a window test on every recompiled load
 * costs 3.2x the text. armrec.py defines ARMREC_IPC_HOOK for the files whose
 * assembly names an address in either window, which is one of the 576 --
 * arm7/asm/PXI_fifo.s -- and run_tests.py's test_ipc re-derives that set two
 * ways, because 0x04100000 is an ARM immediate and 0x04000184 is reachable as
 * an offset off one.
 */
#define ARM_IPC_REG_BASE  0x04000180u
#define ARM_IPC_REG_SIZE  0x0Cu          /* SYNC, FIFOCNT, FIFOSEND */
#define ARM_IPC_RECV_BASE 0x04100000u
#define ARM_IPC_RECV_SIZE 0x04u

#define ARM_IPC_HIT(a)                                                        \
    (__builtin_expect((uint32_t)((a) - ARM_IPC_REG_BASE) < ARM_IPC_REG_SIZE   \
                      || (uint32_t)((a) - ARM_IPC_RECV_BASE)                  \
                             < ARM_IPC_RECV_SIZE, 0))

void armrec_ipc_store(uint32_t a, uint32_t v, int size);
uint32_t armrec_ipc_load(uint32_t a, int size);

/*
 * THE FOURTH PLACE GUEST MEMORY IS NOT MEMORY: the ARM7's SPI bus --
 * pc/include/pc_spi.h has the model.
 *
 * Two registers, neither of them storage. SPICNT (0x040001C0) selects one of
 * three chips, holds or releases its chip select, and *releases* it as a side
 * effect when the enable bit is dropped -- so a plain store loses the thing that
 * separates one transaction from the next. SPIDATA (0x040001C2) is a shift
 * register: writing it clocks a byte out and a byte in, so what a read gives is
 * the chip's reply to the *previous* write rather than the value last stored.
 *
 * ONE WINDOW, four bytes wide, so this is one compare.
 *
 * PER FILE FOR THE COPROCESSOR'S REASON, and the set is four -- all of them
 * arm7/asm/, because the ARM9 has no SPI bus at all: SPI_pm.s, SPI_tp.s,
 * SPI_mic.s and NVRAM.s. run_tests.py's test_spi re-derives that set two ways,
 * because 0x040001C0 is reachable as an offset off an I/O base as well as by
 * being named.
 */
#define ARM_SPI_BASE 0x040001C0u
#define ARM_SPI_SIZE 0x04u               /* SPICNT and SPIDATA */

#define ARM_SPI_HIT(a)                                                        \
    (__builtin_expect((uint32_t)((a) - ARM_SPI_BASE) < ARM_SPI_SIZE, 0))

void armrec_spi_store(uint32_t a, uint32_t v, int size);
uint32_t armrec_spi_load(uint32_t a, int size);

#ifdef ARMREC_CHECKED_MEM
uint32_t armrec_ld32(uint32_t a);
uint32_t armrec_ld16(uint32_t a);
uint32_t armrec_ld8(uint32_t a);
void armrec_st32(uint32_t a, uint32_t v);
void armrec_st16(uint32_t a, uint32_t v);
void armrec_st8(uint32_t a, uint32_t v);
#define ARM_LD32(a)    armrec_ld32(a)
#define ARM_LD16(a)    armrec_ld16(a)
#define ARM_LD8(a)     armrec_ld8(a)
#define ARM_ST32(a, v) armrec_st32((a), (v))
#define ARM_ST16(a, v) armrec_st16((a), (v))
#define ARM_ST8(a, v)  armrec_st8((a), (v))
#else
/*
 * Loads and stores are hooked independently, because the two hooks are for
 * different windows and a file can need one, both or neither. Inline functions
 * rather than macros wherever the address is evaluated twice (once for the
 * window test): generated code hands these expressions like `r4 + 0x18`, and
 * a macro would re-evaluate them.
 */
#if defined(ARMREC_CP_HOOK) || defined(ARMREC_GX_HOOK) || defined(ARMREC_IPC_HOOK) \
    || defined(ARMREC_SPI_HOOK)
static inline uint32_t ARM_LD32(uint32_t a) {
#ifdef ARMREC_CP_HOOK
    if (ARM_CP_HIT(a)) return armrec_cp_read32(a);
#endif
#ifdef ARMREC_GX_HOOK
    if (ARM_GX_REG_HIT(a)) return armrec_gx_load(a, 4);
#endif
#ifdef ARMREC_IPC_HOOK
    if (ARM_IPC_HIT(a)) return armrec_ipc_load(a, 4);
#endif
#ifdef ARMREC_SPI_HOOK
    if (ARM_SPI_HIT(a)) return armrec_spi_load(a, 4);
#endif
    return *(uint32_t *)ARM_HOSTPTR(a);
}
static inline uint32_t ARM_LD16(uint32_t a) {
#ifdef ARMREC_CP_HOOK
    if (ARM_CP_HIT(a)) return armrec_cp_read16(a);
#endif
#ifdef ARMREC_GX_HOOK
    if (ARM_GX_REG_HIT(a)) return armrec_gx_load(a, 2);
#endif
#ifdef ARMREC_IPC_HOOK
    if (ARM_IPC_HIT(a)) return armrec_ipc_load(a, 2);
#endif
#ifdef ARMREC_SPI_HOOK
    if (ARM_SPI_HIT(a)) return armrec_spi_load(a, 2);
#endif
    return *(uint16_t *)ARM_HOSTPTR(a);
}
static inline uint32_t ARM_LD8(uint32_t a) {
#ifdef ARMREC_CP_HOOK
    if (ARM_CP_HIT(a)) return armrec_cp_read8(a);
#endif
#ifdef ARMREC_GX_HOOK
    if (ARM_GX_REG_HIT(a)) return armrec_gx_load(a, 1);
#endif
#ifdef ARMREC_IPC_HOOK
    if (ARM_IPC_HIT(a)) return armrec_ipc_load(a, 1);
#endif
#ifdef ARMREC_SPI_HOOK
    if (ARM_SPI_HIT(a)) return armrec_spi_load(a, 1);
#endif
    return *(uint8_t *)ARM_HOSTPTR(a);
}
#else
/* Identity mapping makes these plain dereferences, which is the whole point. */
#define ARM_LD32(a)    (*(uint32_t *)ARM_HOSTPTR(a))
#define ARM_LD16(a)    ((uint32_t) * (uint16_t *)ARM_HOSTPTR(a))
#define ARM_LD8(a)     ((uint32_t) * (uint8_t *)ARM_HOSTPTR(a))
#endif

#if defined(ARMREC_VRAM_HOOK) || defined(ARMREC_GX_HOOK) || defined(ARMREC_IPC_HOOK) \
    || defined(ARMREC_SPI_HOOK)
/*
 * A store into 0x04000240-0x04000249 remaps VRAM, so it has to be seen. The
 * hook is per file for the same reason the CP one is -- armrec.py sets it for
 * the files whose assembly names an address in the window, which is one of the
 * 549 -- and it is on the *store* because that is what changes the mapping;
 * reads of VRAMCNT are ordinary memory.
 *
 * A store into the geometry engine's windows is the other case, and it comes
 * first because it does not fall through to memory at all: a FIFO push is not
 * a store, and letting it also land at the register's address would leave the
 * last word of every display list sitting in the I/O page.
 */
static inline void ARM_ST32(uint32_t a, uint32_t v) {
#ifdef ARMREC_GX_HOOK
    if (ARM_GX_PORT_HIT(a) || ARM_GX_REG_HIT(a)) { armrec_gx_store(a, v, 4); return; }
#endif
#ifdef ARMREC_IPC_HOOK
    if (ARM_IPC_HIT(a)) { armrec_ipc_store(a, v, 4); return; }
#endif
#ifdef ARMREC_SPI_HOOK
    if (ARM_SPI_HIT(a)) { armrec_spi_store(a, v, 4); return; }
#endif
    *(uint32_t *)ARM_HOSTPTR(a) = v;
#ifdef ARMREC_VRAM_HOOK
    if (ARM_VRAM_CNT_HIT(a) || ARM_VRAM_CNT_HIT(a + 3)) armrec_vram_touch();
#endif
}
static inline void ARM_ST16(uint32_t a, uint32_t v) {
#ifdef ARMREC_GX_HOOK
    if (ARM_GX_PORT_HIT(a) || ARM_GX_REG_HIT(a)) { armrec_gx_store(a, v, 2); return; }
#endif
#ifdef ARMREC_IPC_HOOK
    if (ARM_IPC_HIT(a)) { armrec_ipc_store(a, v, 2); return; }
#endif
#ifdef ARMREC_SPI_HOOK
    if (ARM_SPI_HIT(a)) { armrec_spi_store(a, v, 2); return; }
#endif
    *(uint16_t *)ARM_HOSTPTR(a) = (uint16_t)v;
#ifdef ARMREC_VRAM_HOOK
    if (ARM_VRAM_CNT_HIT(a) || ARM_VRAM_CNT_HIT(a + 1)) armrec_vram_touch();
#endif
}
static inline void ARM_ST8(uint32_t a, uint32_t v) {
#ifdef ARMREC_GX_HOOK
    if (ARM_GX_PORT_HIT(a) || ARM_GX_REG_HIT(a)) { armrec_gx_store(a, v, 1); return; }
#endif
#ifdef ARMREC_IPC_HOOK
    if (ARM_IPC_HIT(a)) { armrec_ipc_store(a, v, 1); return; }
#endif
#ifdef ARMREC_SPI_HOOK
    if (ARM_SPI_HIT(a)) { armrec_spi_store(a, v, 1); return; }
#endif
    *(uint8_t *)ARM_HOSTPTR(a) = (uint8_t)v;
#ifdef ARMREC_VRAM_HOOK
    if (ARM_VRAM_CNT_HIT(a)) armrec_vram_touch();
#endif
}
#else
#define ARM_ST32(a, v) (*(uint32_t *)ARM_HOSTPTR(a) = (uint32_t)(v))
#define ARM_ST16(a, v) (*(uint16_t *)ARM_HOSTPTR(a) = (uint16_t)(v))
#define ARM_ST8(a, v)  (*(uint8_t *)ARM_HOSTPTR(a) = (uint8_t)(v))
#endif
#endif

/* Signed loads sign-extend into a 32-bit register. */
#define ARM_LD16S(a) ((uint32_t)(int32_t)(int16_t)ARM_LD16(a))
#define ARM_LD8S(a)  ((uint32_t)(int32_t)(int8_t)ARM_LD8(a))

/* ------------------------------------------------------------------ */
/* Stack pointer                                                      */
/* ------------------------------------------------------------------ */

/*
 * r13 is global: recompiled functions share one emulated stack, exactly as on
 * hardware. r0-r12 and lr are per-function C locals — see the note on the
 * calling convention in PORTING.md.
 */
extern uint32_t armrec_sp;
#define ARM_SP armrec_sp

/* ------------------------------------------------------------------ */
/* Flag helpers                                                       */
/* ------------------------------------------------------------------ */

#define ARM_NZ(nf, zf, x)          \
    do {                           \
        uint32_t _t = (uint32_t)(x); \
        (nf) = _t >> 31;           \
        (zf) = (_t == 0);          \
    } while (0)

/* Carry out of an unsigned add; overflow out of a signed add. */
#define ARM_ADD_C(a, b, r) ((uint32_t)(r) < (uint32_t)(a))
#define ARM_ADD_V(a, b, r) ((((uint32_t)(a) ^ (uint32_t)(r)) & ((uint32_t)(b) ^ (uint32_t)(r))) >> 31)
/* ARM subtract sets C = NOT borrow, i.e. C = (a >= b) unsigned. */
#define ARM_SUB_C(a, b, r) ((uint32_t)(a) >= (uint32_t)(b))
#define ARM_SUB_V(a, b, r) ((((uint32_t)(a) ^ (uint32_t)(b)) & ((uint32_t)(a) ^ (uint32_t)(r))) >> 31)

/* Rotate right, the ARM barrel shifter primitive. */
static inline uint32_t arm_ror(uint32_t v, uint32_t n) {
    n &= 31;
    return n ? ((v >> n) | (v << (32 - n))) : v;
}

/* Register-amount shifts use the full 8-bit amount, so >=32 is meaningful. */
static inline uint32_t arm_lsl_r(uint32_t v, uint32_t n) { return n >= 32 ? 0 : v << n; }
static inline uint32_t arm_lsr_r(uint32_t v, uint32_t n) { return n >= 32 ? 0 : v >> n; }
static inline uint32_t arm_asr_r(uint32_t v, uint32_t n) {
    return n >= 32 ? (uint32_t)((int32_t)v >> 31) : (uint32_t)((int32_t)v >> n);
}
static inline uint32_t arm_ror_r(uint32_t v, uint32_t n) { return arm_ror(v, n & 31); }

/* Shifter carry-out for register-amount shifts (0 amount leaves C alone; the
 * generated code handles that case by not emitting an update). */
static inline uint32_t arm_lsl_rc(uint32_t v, uint32_t n, uint32_t oldc) {
    if (n == 0) return oldc;
    if (n > 32) return 0;
    return (v >> (32 - n)) & 1;
}
static inline uint32_t arm_lsr_rc(uint32_t v, uint32_t n, uint32_t oldc) {
    if (n == 0) return oldc;
    if (n > 32) return 0;
    return (v >> (n - 1)) & 1;
}
static inline uint32_t arm_asr_rc(uint32_t v, uint32_t n, uint32_t oldc) {
    if (n == 0) return oldc;
    if (n >= 32) return v >> 31;
    return (v >> (n - 1)) & 1;
}

/* Count leading zeros (CLZ, ARMv5). */
static inline uint32_t arm_clz(uint32_t v) {
    uint32_t n = 0;
    if (v == 0) return 32;
    while (!(v & 0x80000000u)) { v <<= 1; n++; }
    return n;
}

/* ------------------------------------------------------------------ */
/* Control transfer                                                   */
/* ------------------------------------------------------------------ */

/*
 * Recompiled functions all have this signature. The return value packs r0 in
 * the low half and r1 in the high half so 64-bit ARM returns survive.
 */
typedef uint64_t (*armrec_fn)(uint32_t, uint32_t, uint32_t, uint32_t);

/*
 * Recompiled functions are emitted under their *real* symbol names, so the
 * linker wires up all three directions for free:
 *
 *   recompiled -> recompiled     direct C call
 *   decompiled C -> recompiled   the C prototype binds to the recompiled body
 *   recompiled -> decompiled C   the call binds to the hand-written C
 *
 * Decompiling a function is then just deleting its .s file and rebuilding.
 * The signatures line up because AAPCS passes the first four integer/pointer
 * arguments in r0-r3 and returns in r0(:r1), matching these four parameters
 * and the packed return value. Arguments *past* the fourth do not line up on
 * their own -- see ARMREC_CALL_EXT below, which is how they are delivered.
 */
#define ARM_RETURN()  return (((uint64_t)r1 << 32) | (uint64_t)r0)
/* Not every function touches every register; keep -Wunused quiet. */
#define ARMREC_UNUSED()                                                       \
    do {                                                                      \
        (void)a0; (void)a1; (void)a2; (void)a3;                               \
        (void)r0; (void)r1; (void)r2; (void)r3; (void)r4; (void)r5;           \
        (void)r6; (void)r7; (void)r8; (void)r9; (void)r10; (void)r11;         \
        (void)r12; (void)lr;                                                  \
        (void)nf; (void)zf; (void)cf; (void)vf;                               \
    } while (0)
#define ARMREC_CALL(f, a0, a1, a2, a3) (f)((a0), (a1), (a2), (a3))
#define ARM_TAILCALL(f, a0, a1, a2, a3) return (f)((a0), (a1), (a2), (a3))
/*
 * THE LINK REGISTER HAS A VALUE, AND IT IS THIS.
 *
 * A recompiled function returns by *returning*: `bx lr` and `pop {pc}` become
 * ARM_RETURN(), and the guest's lr is never consulted. That works until a
 * function saves lr and comes back through a different register:
 *
 *     push {r0, r1, r2, r3}
 *     push {r4, r5, r6, lr}
 *     ...
 *     pop  {r4, r5, r6}
 *     pop  {r3}            ; the saved lr, now in r3
 *     add  sp, #0x10
 *     bx   r3              ; ...and this is the return
 *
 * There is nothing about `bx r3` that says "return", so armrec translates it
 * as an indirect branch -- correctly, because it *is* one. The value it
 * branches to is whatever `push {..., lr}` stored, and lr was initialised to
 * 0, so the port aborted on an indirect branch to address 0. ov05_021F4344 is
 * the one that found it; it is on the path out of a menu in overlay 5.
 *
 * So lr is initialised to a value that cannot be a code address instead, and
 * an indirect branch to it is a return. That is general in the way a pattern
 * match would not be: the value travels through the guest stack like any
 * other, so it survives being spilled, reloaded into a different register,
 * and popped any number of frames later.
 *
 * Bit 0 is the Thumb bit on a `bx`, and a return address pushed from Thumb
 * code has it set, so the comparison masks it.
 *
 * The value is outside every region in regions[] and outside the port's own
 * text, so armrec_dispatch() would have rejected it anyway -- this turns a
 * diagnosed abort into the return it always was, and leaves every genuine
 * wild branch still aborting with its diagnostic.
 */
#define ARMREC_LR_SENTINEL 0xFFFFFFF0u
#define ARM_TAILCALL_IND(x, a0, a1, a2, a3)                                   \
    do {                                                                      \
        uint32_t armrec_tc_ = (uint32_t)(x);                                  \
        if ((armrec_tc_ & ~1u) == ARMREC_LR_SENTINEL) ARM_RETURN();           \
        return armrec_dispatch(armrec_tc_, (a0), (a1), (a2), (a3));           \
    } while (0)

/* ------------------------------------------------------------------ */
/* The C boundary: arguments past the fourth                          */
/* ------------------------------------------------------------------ */

/*
 * ARM passes arguments 1-4 in r0-r3 and the rest *on the stack*. A recompiled
 * function's stack is armrec_sp, the emulated one; a decompiled C callee reads
 * the host stack. So the four parameters above deliver a call into decompiled
 * C correctly only while it has four parameters or fewer, and above that the
 * callee reads whatever the host stack happened to hold. That is what stopped
 * the boot in CTRDG_Init: OS_CreateThread takes six, and it saw stackSize == 0.
 *
 * The fix rests on one fact about this build, and it is only true because the
 * port is 32-bit (settled decision 2). i386 System V passes *every* argument
 * on the stack as a sequence of 4-byte words, and for the types this tree uses
 * -- integers, pointers, float, double, long long, small structs by value --
 * that sequence is word for word the sequence ARM builds, once ARM's first
 * four words are taken out of r0-r3. Both 4-align an 8-byte type: i386 always,
 * and the legacy ARM ABI mwcc targets here (see pc/Makefile's ABI comment).
 * So a call whose host argument list is
 *
 *     r0, r1, r2, r3, [sp+0], [sp+4], ...
 *
 * hands a decompiled C callee exactly the words the ARM caller built, and the
 * callee's own declaration -- the compiler's, not ours -- decides how many of
 * them it reads. That is the one source of truth for the arity, which is what
 * makes this robust: nothing here has to know how many parameters the callee
 * has, and nothing parses C to find out.
 *
 * i386 is cdecl, so passing more words than the callee declares is harmless:
 * the caller cleans up and the callee reads only what its prototype names.
 * ARMREC_EXT_STACK_WORDS is therefore a ceiling rather than a count, and it is
 * measured: the widest such callee in the tree is sub_02008AA4 at 15 words
 * (11 past the registers), which pc/tests/run_tests.py's test_abi_boundary
 * re-derives from the compiler's own DWARF and fails on if it ever exceeds
 * this. Do not lower it to save code without moving that test.
 *
 * Used only for calls to symbols no .s in this tree defines. A recompiled
 * callee reads its stack arguments from armrec_sp itself, exactly as the
 * caller wrote them, so that direction was never broken and pays nothing.
 *
 * THE OTHER HALF OF THE SAME BOUNDARY IS armrec_stkargs_call() BELOW, and it
 * was open from 2.5 until 6.2.6. See the comment there.
 */
#define ARMREC_EXT_STACK_WORDS 16

typedef uint64_t (*armrec_extfn)(uint32_t, uint32_t, uint32_t, uint32_t,
                                 uint32_t, uint32_t, uint32_t, uint32_t,
                                 uint32_t, uint32_t, uint32_t, uint32_t,
                                 uint32_t, uint32_t, uint32_t, uint32_t,
                                 uint32_t, uint32_t, uint32_t, uint32_t);

#define ARMREC_STACK_ARGS                                                     \
    ARM_LD32(ARM_SP +  0u), ARM_LD32(ARM_SP +  4u),                           \
    ARM_LD32(ARM_SP +  8u), ARM_LD32(ARM_SP + 12u),                           \
    ARM_LD32(ARM_SP + 16u), ARM_LD32(ARM_SP + 20u),                           \
    ARM_LD32(ARM_SP + 24u), ARM_LD32(ARM_SP + 28u),                           \
    ARM_LD32(ARM_SP + 32u), ARM_LD32(ARM_SP + 36u),                           \
    ARM_LD32(ARM_SP + 40u), ARM_LD32(ARM_SP + 44u),                           \
    ARM_LD32(ARM_SP + 48u), ARM_LD32(ARM_SP + 52u),                           \
    ARM_LD32(ARM_SP + 56u), ARM_LD32(ARM_SP + 60u)

/*
 * -DARMREC_NO_STACK_ARGS puts the defect back, and it is not a debugging
 * switch: test_abi_boundary builds the same generated code both ways and
 * requires the arguments to be wrong without it. A test written against a bug
 * that is already fixed passes either way.
 */
#ifdef ARMREC_NO_STACK_ARGS
#define ARMREC_CALL_EXT(f, a0, a1, a2, a3) ARMREC_CALL(f, a0, a1, a2, a3)
#else
#define ARMREC_CALL_EXT(f, a0, a1, a2, a3)                                    \
    ((armrec_extfn)(f))((a0), (a1), (a2), (a3), ARMREC_STACK_ARGS)
#endif
#define ARM_TAILCALL_EXT(f, a0, a1, a2, a3)                                   \
    return ARMREC_CALL_EXT(f, a0, a1, a2, a3)

/* ------------------------------------------------------------------ */
/* The same boundary in the other direction                            */
/* ------------------------------------------------------------------ */

/*
 * Decompiled C *calling* a recompiled function with more than four argument
 * words pushes them on the *host* stack, where the recompiled body -- which
 * reads armrec_sp -- cannot see them. 2.5 fixed the forward direction and left
 * this one open with a ceiling on it; task 6.2.6 is what closes it, and the
 * defect it closes is the reason: SND_main.c calls the ARM7's own
 *
 *     OS_SetPeriodicAlarm(&sAlarm, tick + 0x10000, 2728, sub_037fc330, NULL)
 *
 * which is seven words because OSTick is 64 bits -- so the handler and its
 * argument, words six and seven, arrived as zeros. The 192 Hz alarm that wakes
 * SndThread was armed with a NULL callback and the sound thread never took its
 * first tick in the whole life of the project.
 *
 * THE SHAPE. tools/armrec/icall_thunk.py already rewrites the *compiler's
 * output* for decompiled guest C (settled decision 53), so the .c stays
 * untouched. It now also rewrites a direct `call NAME` to a recompiled function
 * into `call armrec_stk_NAME` -- a generated trampoline (gen_stkargs.py) that is
 * one line each and does nothing but call this:
 *
 *     uint64_t armrec_stk_F(a0..a3, s0..s15)
 *     { return armrec_stkargs_call((armrec_extfn)F, a0..a3, s0..s15); }
 *
 * so the whole mechanism is one runtime function and the generated file carries
 * no logic to get wrong.
 *
 * WHY IT NEEDS NO ARITY, which is the property worth keeping. i386 cdecl lets a
 * caller pass more words than the callee reads, so this reads a fixed
 * ARMREC_EXT_STACK_WORDS past the fourth and stores all of them below the
 * emulated stack pointer -- exactly the ceiling-not-a-count argument settled
 * decision 12 makes for ARMREC_CALL_EXT, applied symmetrically. Words the
 * caller never pushed are the caller's own frame, which is mapped, and the
 * callee reads only what its own prototype names. So nothing here has to know
 * how many arguments a call passes, and nothing parses C to find out: a
 * mechanism that claimed an arity could be wrong about one function, and this
 * one cannot be.
 *
 * IT FORWARDS THE WORDS AS WELL AS STORING THEM, and that is not redundant. The
 * name may resolve to a *decompiled* definition rather than a recompiled one --
 * that is what a weak armrec body means -- and a decompiled callee reads its
 * arguments from the host stack. Storing covers the recompiled case, forwarding
 * covers the decompiled one, and neither disturbs the other.
 *
 * The 64 bytes go *below* ARM_SP and ARM_SP is put back, which is what an ARM
 * caller's own outgoing-argument area is. Writing at ARM_SP+0 without moving it
 * would land on the last recompiled frame's locals, because decompiled C runs
 * on the host stack and never advances the emulated one.
 */
#define ARMREC_STK_PARAMS                                                     \
    uint32_t s0, uint32_t s1, uint32_t s2, uint32_t s3,                       \
    uint32_t s4, uint32_t s5, uint32_t s6, uint32_t s7,                       \
    uint32_t s8, uint32_t s9, uint32_t s10, uint32_t s11,                     \
    uint32_t s12, uint32_t s13, uint32_t s14, uint32_t s15
#define ARMREC_STK_FORWARD                                                    \
    s0, s1, s2, s3, s4, s5, s6, s7, s8, s9, s10, s11, s12, s13, s14, s15

uint64_t armrec_stkargs_call(armrec_extfn fn, uint32_t a0, uint32_t a1,
                             uint32_t a2, uint32_t a3, ARMREC_STK_PARAMS);

/*
 * A call that has not returned still has its words below the emulated stack
 * pointer, and the ARM7 is parked inside one for most of the run -- see the
 * comment above armrec_stkargs_call() in armrec_rt.c. These put them back and
 * re-apply them, and they nest, so anything reading guest memory *as state*
 * brackets itself with the pair. pc_state_digest_span() is the one place that
 * does it, because every digest in the port goes through it.
 *
 * Diagnostics that read guest memory as memory -- --watch, a trace dump -- do
 * not, deliberately: they are for looking at what is actually there.
 */
void armrec_stkargs_settle(void);
void armrec_stkargs_resume(void);
int armrec_stkargs_live_count(void);

/*
 * A callee whose ABI the word sequence above cannot express, named by
 * armrec.py --abi-trap. There is exactly one today and the audit in
 * test_abi_boundary is what keeps that true: a decompiled C function that
 * returns a struct larger than a register. i386 gives it a hidden result
 * pointer that *the callee pops* (`ret $4`), so the recompiled caller's own
 * stack cleanup then runs four bytes short and corrupts its frame. Trapping is
 * the MIi_UncompressBackward rule: the call site is real but nothing can
 * exercise it yet, and a wrong answer here is far more expensive to find later
 * than a message naming the function is now.
 */
void armrec_abi_trap(const char *name, const char *why);
#define ARMREC_CALL_ABI_TRAP(name, why) \
    (armrec_abi_trap((name), (why)), (uint64_t)0)

/* Register a guest address -> recompiled function mapping, for code that is
 * always resident. Two different functions at one address is a hard error:
 * silently keeping the first is what hid the overlay collision for the life of
 * this project. */
void armrec_register(uint32_t addr, armrec_fn fn, const char *name);

/*
 * Register every decompiled function whose name encodes a guest address.
 *
 * Generated by tools/armrec/gen_decomp_syms.py from the link's own symbols and
 * called by pc_main.c after armrec_init_all(). Decompiling a function deletes
 * the .s that said where it lived, so without this nothing reaching it through
 * a stored guest address resolves.
 *
 * Weakly defined as a no-op in armrec_rt.c, because most of this project's
 * tests link the runtime without the generated file and do not need it.
 */
void armrec_register_decompiled(void);
extern const int armrec_decomp_sym_count;

/* ------------------------------------------------------------------ */
/* Overlays: a guest address means whatever is resident there          */
/* ------------------------------------------------------------------ */

/*
 * 87 overlays share 11 load addresses -- 33 of them start at 0x021D74E0 --
 * because on hardware only one occupies a window at a time. So a guest address
 * inside a window does not identify a function on its own: it identifies one
 * per claimant, and which one is meant depends on what is loaded. Settled
 * a settled decision.
 *
 * armrec_register_overlay() reserves a slot owned by `ovl`. The slot exists
 * from startup so that a dispatch to a non-resident address can say who owns
 * it, and several slots may share an address as long as their owners differ.
 * Nothing is ever removed from the table: the residency of an overlay is one
 * byte in an array beside it, so loading and unloading cannot disturb the
 * probe chain of a key that hashed past one of its slots.
 *
 * armrec_load_overlay() takes the window from its caller rather than from a
 * table of its own, because the ROM's overlay table is the one thing that
 * knows it -- arm9.lsf places every overlay with `After`, so ram_address and
 * the sizes are computed by the SDK linker and are not in this repository.
 * pc/src/pc_fs_overlay.c reads them out of the dump and passes them in.
 *
 * Loading evicts every resident overlay whose live range intersects the
 * incoming one, which is the same overlap test CanOverlayBeLoaded() applies in
 * arm9/src/poke_overlay.c -- the port adopts the game's own model rather than
 * inventing one. It is an interval relation and not a set of windows: 116
 * pairs of overlays at *different* load addresses intersect, because ov02 at
 * 0x021D7520 is 32 bytes sitting inside ov04's 0x021D74E0..0x02211E60.
 */
#define ARMREC_MAX_OVERLAYS 128

void armrec_register_overlay(uint32_t addr, armrec_fn fn, const char *name,
                             int ovl);

/* Make overlay `id` resident over [ram_address, ram_address + total_size),
 * evicting whatever it overlaps, and write its static data into the window. */
void armrec_load_overlay(int id, uint32_t ram_address, uint32_t total_size);

/* Drop overlay `id`. Its addresses then abort by name instead of resolving to
 * code whose data is gone -- which is the failure this whole model ends. */
void armrec_unload_overlay(int id);

int armrec_overlay_resident(int id);

/*
 * The generated data half, one call per overlay (tools/armrec/armrec.py emits
 * it into armrec_init.c). Weak here so the runtime links on its own, in which
 * case an overlay becomes resident and simply has no data to write -- which is
 * exactly what a test that registers its own functions wants.
 */
void armrec_overlay_data(int id);

/* Copy a static data blob into guest memory at load time. */
void armrec_load_data(uint32_t addr, const void *src, uint32_t len);

/* Synthetic guest addresses for symbols that live in hand-decompiled C, so
 * that recompiled code can still take their address and call through it. */
uint32_t armrec_extern_addr(const char *name, void *fn);

/* Look up and call by guest address (BX/BLX to a register, function pointers
 * loaded out of data tables, etc.). Traps if the address is unknown. */
uint64_t armrec_dispatch(uint32_t addr, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3);

/* True if `addr` falls inside one of the DS regions armrec_mem_init() maps. */
int armrec_is_guest_addr(uint32_t addr);

/* True if `addr` is inside this program's own loaded text, i.e. is a host
 * function pointer rather than a guest address. Identity mapping makes the two
 * indistinguishable by value, so the linker's own bounds are what settle it. */
int armrec_is_host_text(uint32_t addr);

/* Is this whole span inside the port's own loaded image -- text, rodata and
 * initialised data? armrec_rt.c has the argument; pc/src/pc_dma.c is the
 * caller, for a DMA *source* that is a decompiled `static const`. */
int armrec_host_data_span_ok(uint32_t addr, uint32_t len);

/*
 * True if the whole of [addr, addr+len) lies inside *one* mapped region.
 *
 * Two calls to armrec_is_guest_addr() on the ends is not the same claim and
 * would pass on a span that straddles a hole -- there is a 4 MB one between
 * main RAM's end (0x02400000) and the shared work area (0x027E0000). Anything
 * that walks a range rather than touching one address wants this: the DMA
 * engine in pc/src/pc_dma.c does, and armrec_load_data() below is written on
 * top of it so there is one implementation of "is this span mapped".
 *
 * A zero length is true anywhere from a region's base to its end inclusive,
 * which is what an empty range should be: callers that care about the address
 * itself pass a length.
 */
int armrec_guest_span_ok(uint32_t addr, uint32_t len);

/*
 * Call a code address that may be *either* a guest address or a host function
 * pointer, and say which it was if it is neither.
 *
 * armrec_dispatch() answers the first case only. The second arises wherever
 * decompiled C hands a function pointer to something that will later call it
 * through a stored word rather than by name -- OS_CreateThread's `func`
 * argument is the first, OS_SetIrqFunction's table is the
 * next (2.3). A decompiled C function's address is a host address, so nothing
 * registers it and identity mapping makes it directly callable; a recompiled
 * function's *guest* address is not its host address and only the table knows
 * the mapping. Preferring the table keeps that order right.
 */
uint64_t armrec_call_code(uint32_t addr, uint32_t a0, uint32_t a1, uint32_t a2,
                          uint32_t a3);

/*
 * The same resolution handed back instead of called, for the case where the
 * arguments are already where the callee wants them.
 *
 * Decompiled *guest* C calls a function pointer with C's own `p(a, b)` and its
 * own prototype, so nothing needs marshalling; only the target is wrong,
 * because a word read out of guest memory is a guest address. tools/armrec's
 * icall_thunk.py rewrites every indirect call in guest C to go through
 * armrec_icall, which asks this for the host entry point and jumps to it with
 * the frame untouched. Never returns NULL: an address that is neither
 * registered nor host text aborts by name, which is the diagnostic the bare
 * `0x021d8d11 in ?? ()` segfault did not have.
 */
void *armrec_resolve_code(uint32_t addr);

/* The i386 thunks icall_thunk.py emits calls to. Declared for the linker's
 * sake and for tests; they are not C-callable -- see armrec_rt.c. */
void armrec_icall(void);
void armrec_icall_tail(void);

/* Resolve a guest address to a name, for diagnostics. Never NULL. */
const char *armrec_name_of(uint32_t addr);

/* Called when recompiled code reaches something we cannot execute. */
void armrec_trap(const char *fn, const char *what) __attribute__((noreturn));

/* Software interrupt (BIOS call). Implemented by the platform layer. */
uint32_t armrec_swi(uint32_t num, uint32_t r0, uint32_t r1, uint32_t r2, uint32_t r3);

/* Coprocessor access (CP15: caches, TCM, protection unit). Platform layer. */
uint32_t armrec_mrc(uint32_t cp, uint32_t op1, uint32_t crn, uint32_t crm, uint32_t op2);
void armrec_mcr(uint32_t cp, uint32_t op1, uint32_t crn, uint32_t crm, uint32_t op2, uint32_t v);

/* CPSR/SPSR access. The port runs everything in one mode, so these are
 * bookkeeping only — the interrupt-enable bit is the part that matters. */
uint32_t armrec_mrs(int spsr);
void armrec_msr(int spsr, uint32_t mask, uint32_t v);

/* ------------------------------------------------------------------ */
/* Instrumentation                                                    */
/* ------------------------------------------------------------------ */

/* Set ARMREC_TRACE=1 in the environment to log every dispatched call. */
extern int armrec_trace;

#ifdef __cplusplus
}
#endif

#endif /* ARMREC_RT_H */
