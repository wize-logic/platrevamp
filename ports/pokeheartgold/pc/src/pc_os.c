/* Host definitions for the OS entry points whose own file cannot compile.
 *
 * lib/NitroSDK/src/os/os_reset.c has a statement-level `asm { }` in the
 * middle of OS_ResetSystem, and os_exception.c writes its handlers as whole
 * `asm` functions. strip_asm.py refuses both -- lifting a block out of a
 * working function quietly changes what that function does -- so the two
 * files are skipped whole and everything in them goes missing, not just the
 * assembly. What the rest of the tree calls out of them is supplied here.
 *
 * Without these, the ARM7's OS_ResetSystem and OS_InitReset answered the
 * ARM9's calls: the namespace map keeps a name unrenamed when the ARM9
 * references it and defines it nowhere, which is how it recognises libc, and
 * a skipped file looks exactly the same from there.
 */

#include <stdint.h>

#include "armrec_rt.h"

/* DTCM is at 0x027E0000 in main.lsf and armrec maps 128 KB there, so both
 * vector words are live memory. The literals stand in for the SDK's
 * HW_EXCP_VECTOR_BUF, which is written in terms of a linker-script symbol
 * this build does not define yet. */
#define EXCP_VECTOR_BUF          0x027E3FDCu
#define EXCP_VECTOR_BUF_DEBUGGER 0x027FFD9Cu

static void *OSi_DebuggerHandler;
static int OSi_IsInitReset;

void OSi_ExceptionHandler(void);
void OS_InitException(void);
void OS_InitReset(void);
void OS_ResetSystem(uint32_t parameter);

/*
 * The data-abort and undefined-instruction handler. On hardware it captures
 * the registers, hands off to a debugger if one is attached, and otherwise
 * spins forever, so a named abort is strictly better than the original.
 */
void OSi_ExceptionHandler(void) {
    armrec_trap("OSi_ExceptionHandler", "the guest took a CPU exception");
}

/*
 * OS_Init() calls this on every boot, so it is implemented and not trapped.
 * The body is the original's, which is ordinary C: adopt a debugger's handler
 * if one has left a plausible address in its slot, otherwise install ours in
 * both words. Nothing reads either word back on the host.
 */
void OS_InitException(void) {
    uint32_t vec = *(volatile uint32_t *)EXCP_VECTOR_BUF_DEBUGGER;

    if (0x02600000u <= vec && vec < 0x02800000u) {
        OSi_DebuggerHandler = *(void **)EXCP_VECTOR_BUF_DEBUGGER;
    } else {
        OSi_DebuggerHandler = NULL;
    }

    if (!OSi_DebuggerHandler) {
        *(volatile uint32_t *)EXCP_VECTOR_BUF_DEBUGGER =
            (uint32_t)(uintptr_t)&OSi_ExceptionHandler;
        *(volatile uint32_t *)EXCP_VECTOR_BUF =
            (uint32_t)(uintptr_t)&OSi_ExceptionHandler;
    }
}

/*
 * OS_Init() calls this one too. The original opens the reset channel to the
 * ARM7 and spins until the ARM7 answers, which would hang a build with no
 * ARM7 running; the flag is all it needs until the boot sequence lands.
 */
void OS_InitReset(void) {
    if (OSi_IsInitReset) {
        return;
    }
    OSi_IsInitReset = 1;
}

/*
 * Soft reset -- back to the system menu. The game reaches it from the error
 * screen and a few of its own paths. There is no host equivalent, and the
 * original never returns either.
 */
void OS_ResetSystem(uint32_t parameter) {
    (void)parameter;
    armrec_trap("OS_ResetSystem", "soft reset has no host equivalent yet");
}
