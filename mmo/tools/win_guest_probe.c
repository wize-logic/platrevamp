/*
 * win_guest_probe.c — is it this binary, or is it this machine?
 *
 * The fused game cannot claim the console's addresses on one Windows machine:
 * ITCM (0x01FF8000), main RAM (0x02000000) and shared work (0x027E0000) are
 * already occupied at the PE entry point, which is the earliest code a program
 * has. A 21 MB section with no backing file sits across them, at a different
 * base every run and always the same size, so it is placed by the loader with
 * ASLR and nothing inside the process can be early enough to beat it.
 *
 * Two things can explain that, and they need opposite fixes:
 *
 *   the BINARY -- something about a 94 MB image based at 0x10000000, or about
 *   the flags it is linked with, makes the loader put that section there. Then
 *   it is ours and a link change fixes it.
 *
 *   the MACHINE -- something maps into every 32-bit process on that host: an
 *   overlay, an anti-cheat, security software, a compatibility shim. Then no
 *   change to this tree fixes it and the answer is an exclusion.
 *
 * This program is the smallest possible version of the same question. It is a
 * few KB, it links the same way the game does, and it does nothing but ask for
 * the nine regions and print what is in the way. If a 5 KB exe loses the same
 * three regions, the machine is the answer. If it holds all nine, the binary
 * is, and the next question is which part of it.
 *
 *   make -C mmo -f Makefile.win winprobe
 *   (then run build/win/platrevamp-guest-probe.exe on the Windows machine)
 */
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "platform.h"

/*
 * The answer goes to a FILE, next to the exe and named after it. The first
 * version printed to stdout and was run by double-clicking, which opens a
 * console, prints into it and closes it faster than anyone can read -- so the
 * run happened and the answer did not survive it. A program whose whole
 * purpose is to be run once, elsewhere, by someone else, has to keep its own
 * output rather than hand it to whatever started it.
 *
 * Named after the exe and not after the program, because there are two of
 * these and they differ only in how they were linked. One shared name would
 * mean the second run answering over the top of the first one's answer.
 */
static void to_own_log(void)
{
    char exe[512], log[600], dir[512];

    if (mmo_plat_exe_path(exe, sizeof exe) == 0) {
        snprintf(log, sizeof log, "%s.log", exe);
        if (freopen(log, "a", stdout) != NULL) {
            fprintf(stderr, "guest-probe: writing %s\n", log);
            return;
        }
    }
    /* Beside the exe is where a person will look for it, but a folder is not
     * always writable. Temp always is, and it is where the game's own log
     * already lives, so the fallback lands somewhere familiar. */
    if (mmo_plat_temp_dir(dir, sizeof dir) == 0) {
        snprintf(log, sizeof log, "%s%splatrevamp-guest-probe.log", dir,
                 mmo_plat_sep());
        if (freopen(log, "a", stdout) != NULL)
            fprintf(stderr, "guest-probe: writing %s\n", log);
    }
}

/*
 * Parent mode spawns THIS SAME EXE with --child, through the spawn the
 * launcher uses for the game: suspended, regions reserved across the process
 * boundary, then resumed. The child releases them and tries to claim them the
 * way the engine does, and writes the answer to the same log.
 *
 * Testing the mechanism rather than describing it, and in a second rather than
 * in a 38 MB download with a cartridge and a server behind it. If the child
 * says it claimed all nine, the game boots on this machine.
 */
static int parent(const char *self)
{
    char log[600], exe[512];
    char *av[3];
    mmo_proc *ch;
    int code = -1, i;

    if (mmo_plat_exe_path(exe, sizeof exe) != 0)
        snprintf(exe, sizeof exe, "%s", self);
    snprintf(log, sizeof log, "%s.log", exe);

    av[0] = exe;
    av[1] = (char *)"--child";
    av[2] = NULL;

    fprintf(stderr, "guest-probe: starting a child with the regions reserved\n");
    ch = mmo_proc_spawn_guest(av, NULL, log);
    if (ch == NULL) {
        fprintf(stderr, "guest-probe: could not start the child: %s\n",
                mmo_plat_error());
        return 1;
    }
    for (i = 0; i < 200 && !mmo_proc_exited(ch, &code); i++)
        mmo_plat_sleep_us(50000);
    fprintf(stderr, "guest-probe: the child answered in %s\n", log);
    return 0;
}

int main(int argc, char **argv)
{
    time_t now = time(NULL);
    char when[64], verdict[192];

    if (argc < 2 || strcmp(argv[1], "--child") != 0)
        return parent(argv[0]);

    to_own_log();
    strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", localtime(&now));
    printf("\n==== guest-probe %s ====\n", when);

    /* Captured at the entry point, long before this line: the status is a
     * static string filled in before the C runtime existed, so redirecting
     * stdout above cannot have lost it. */
    printf("guest-probe: at the entry point, %s\n",
           mmo_plat_guest_hold_status());
    mmo_plat_guest_release();
    printf("guest-probe: after the handover, %s\n",
           mmo_plat_guest_hold_status());
    if (mmo_plat_guest_claim_test(verdict, sizeof verdict) == 0) {
        printf("guest-probe: %s\n", verdict);
        printf("guest-probe: done\n");
        fflush(stdout);
        return 0;
    }
    /* Only the failing run needs the map. A run that claimed everything has
     * nothing to explain, and 70 lines of address space in the log of a
     * success is 70 lines nobody reads. */
    printf("guest-probe: %s\n", verdict);
    mmo_plat_map_report("what is in the console's address range:",
                        0x00010000UL, 0x0B000000UL);
    printf("guest-probe: done\n");
    fflush(stdout);
    return 1;
}
