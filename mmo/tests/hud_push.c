/* hud_push.c — push one HUD command into a running fused client's page.
 *
 * The window is the only thing that writes the command ring, so a headless
 * run has no way to press the in-game menu's rows: Continue Offline, Logout,
 * a screen. This is that press with nobody at the window: open the page by
 * the channel name the client published it under (PC_VIEW plus the .hud
 * suffix, mods/platrevamp/src/platrevamp_hud.c), write the command word and bump
 * the head, exactly as the window does (platrevamp_hud_push). The ring is the
 * window's discipline (hud_channel.h), so this must be the only writer while
 * it runs -- which is what "headless" means.
 *
 * Built -m32 like the game: the page is that binary's struct, and the layout
 * check is that the file is exactly sizeof the struct.
 *
 *   hud_push <channel> export
 *   hud_push <channel> <kind> [arg]
 */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include "hud_channel.h"

int main(int argc, char **argv)
{
    char name[160];
    struct stat st;
    struct platrevamp_hud_shm *h;
    uint32_t kind;
    int32_t arg = 0;
    int fd;

    if (argc < 3) {
        fprintf(stderr, "usage: %s <channel> export|<kind> [arg]\n", argv[0]);
        return 2;
    }
    if (strcmp(argv[2], "export") == 0)
        kind = PLATREVAMP_HUD_CMD_EXPORT;
    else
        kind = (uint32_t)strtoul(argv[2], NULL, 10);
    if (argc > 3)
        arg = (int32_t)strtol(argv[3], NULL, 10);

    snprintf(name, sizeof name, "/%s%s", argv[1], PLATREVAMP_HUD_SUFFIX);
    fd = shm_open(name, O_RDWR, 0);
    if (fd < 0) {
        perror(name);
        return 1;
    }
    if (fstat(fd, &st) != 0 || (size_t)st.st_size != sizeof *h) {
        fprintf(stderr, "%s: %ld bytes, not the %zu of this build's page\n",
                name, (long)st.st_size, sizeof *h);
        close(fd);
        return 1;
    }
    h = mmap(NULL, sizeof *h, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (h == MAP_FAILED) {
        perror("mmap");
        return 1;
    }
    if (h->magic != PLATREVAMP_HUD_MAGIC || h->version != PLATREVAMP_HUD_VERSION) {
        fprintf(stderr, "%s: magic %08x version %u, wanted %08x version %u\n",
                name, h->magic, h->version, PLATREVAMP_HUD_MAGIC,
                PLATREVAMP_HUD_VERSION);
        munmap(h, sizeof *h);
        return 1;
    }
    platrevamp_hud_push(h, kind, arg);
    printf("pushed command %u arg %d onto %s (head now %u)\n", kind, arg,
           name, h->cmd_head);
    munmap(h, sizeof *h);
    return 0;
}
