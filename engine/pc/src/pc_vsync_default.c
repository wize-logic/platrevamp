/*
 * pc_vsync_default.c -- the display-paced frame deadline when no client is
 * linked in.
 *
 * pc_view.c asks mmo_plat_vsync_next() when the next refresh is due. The
 * client's own answer is in mmo/src/platform.c; an engine built without the
 * client has no display to ask, and 0 is that function's way of saying so:
 * the pacer keeps the console's own frame.
 *
 * A file of its own because a PE caller binds to a weak definition in the same
 * object and the client's strong one would never be reached (pc/Makefile.win).
 */
__attribute__((weak)) int mmo_plat_vsync_next(long long *when_ns,
                                              long long *period_ns)
{
    (void)when_ns;
    (void)period_ns;
    return 0;
}
