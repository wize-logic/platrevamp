/* view_status.c — attaching to the session-state page, and deciding what of it
 * is worth putting in front of a player. view_status.h says why it is separate
 * from the drawing. */

#include "view_status.h"

#include <stdio.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#endif

void view_status_init(struct view_status *st)
{
    memset(st, 0, sizeof *st);
    st->fd = -1;
}

void view_status_attach(struct view_status *st, const char *channel)
{
    char name[192];
    const struct platrevamp_status_shm *p = NULL;

    if (st == NULL || st->page != NULL || channel == NULL) return;
    snprintf(name, sizeof name, "%s%s", channel, PLATREVAMP_STATUS_SUFFIX);

#if defined(_WIN32)
    {
        HANDLE h;
        char local[224];

        snprintf(local, sizeof local, "Local\\%s", name);
        h = OpenFileMappingA(FILE_MAP_READ, FALSE, local);
        if (h == NULL) return;
        p = (const struct platrevamp_status_shm *)
            MapViewOfFile(h, FILE_MAP_READ, 0, 0, sizeof *p);
        if (p == NULL) { CloseHandle(h); return; }
        st->fd = -1;
    }
#else
    {
        int fd = shm_open(name, O_RDONLY, 0600);
        void *m;

        if (fd < 0) return;
        m = mmap(NULL, sizeof *p, PROT_READ, MAP_SHARED, fd, 0);
        if (m == MAP_FAILED) { close(fd); return; }
        p = (const struct platrevamp_status_shm *)m;
        st->fd = fd;
    }
#endif

    /*
     * The game zeroes the page and writes the magic last, so a page caught
     * mid-setup is dropped and tried again next frame rather than read as a
     * session that is somehow DISCONNECTED with no words. A page whose version
     * is not ours is a real mismatch and is said out loud once — but it is not
     * fatal here the way it is for the frame page: every field of the picture
     * moved, whereas this is a caption, and a window that refused to show the
     * game because it could not caption it would be the wrong trade.
     */
    if (p->magic != PLATREVAMP_STATUS_MAGIC) {
        view_status_close(st);
        return;
    }
    if (p->version != PLATREVAMP_STATUS_VERSION) {
        fprintf(stderr, "platrevamp-view: status page '%s' is version %u, this "
                        "window reads %u; the session goes uncaptioned\n",
                name, (unsigned)p->version, (unsigned)PLATREVAMP_STATUS_VERSION);
        view_status_close(st);
        return;
    }
    st->page = p;
}

void view_status_close(struct view_status *st)
{
    if (st == NULL) return;
#if !defined(_WIN32)
    if (st->page != NULL) munmap((void *)st->page, sizeof *st->page);
    if (st->fd >= 0) close(st->fd);
#endif
    st->page = NULL;
    st->fd = -1;
}

int view_status_poll(struct view_status *st)
{
    uint32_t state = 0, flags = 0, gen = 0;
    char reason[PLATREVAMP_STATUS_REASON];

    if (st == NULL || st->page == NULL) return 0;
    if (!platrevamp_status_read(st->page, &state, &flags, &gen, reason)) return 0;
    if (st->any && gen == st->gen) return 0;
    st->any = 1;
    st->gen = gen;
    st->state = state;
    st->flags = flags;
    snprintf(st->reason, sizeof st->reason, "%s", reason);
    return 1;
}

int view_status_banner(const struct view_status *st, unsigned ms_since_change,
                       char *line, size_t line_cap,
                       char *detail, size_t detail_cap, uint32_t *colour)
{
    if (st == NULL || !st->any) return 0;
    if (!(st->flags & PLATREVAMP_STATUS_F_SESSION)) return 0;

    /*
     * A session that is over stays on screen: it is the one thing the player
     * has to be told and there is nothing else happening. A session that
     * ARRIVED somewhere good says so and then gets out of the way — a banner
     * standing across a game being played is worse than no banner. JOINING
     * is that arrival now: the character lobby sits there until a pick, so
     * the word must not stay over the list. CONNECTING still stays up,
     * because that one is still trying.
     */
    if (!platrevamp_status_over(st->state, st->flags) &&
        (st->state == PLATREVAMP_ST_IN_GAME ||
         st->state == PLATREVAMP_ST_AUTHED ||
         st->state == PLATREVAMP_ST_REQUESTING_GAME ||
         st->state == PLATREVAMP_ST_JOINING_GAME) &&
        ms_since_change >= PLATREVAMP_VIEW_STATUS_SETTLED_MS)
        return 0;

    if (line != NULL)
        snprintf(line, line_cap, "%s",
                 platrevamp_status_caption(st->state, st->flags));
    if (detail != NULL)
        snprintf(detail, detail_cap, "%s", st->reason);
    if (colour != NULL)
        *colour = platrevamp_status_colour(st->state);
    return 1;
}
