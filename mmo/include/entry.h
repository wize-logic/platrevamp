#ifndef PLATREVAMP_ENTRY_H
#define PLATREVAMP_ENTRY_H
/* entry.h — which text-entry path a surface uses.
 *
 * The client has three mechanisms that take text and three surfaces that need
 * it. The mechanisms are not interchangeable:
 *
 *   * the engine naming screen (applications/naming_screen.c) is a 3,358-line
 *     overlay with a fixed charcode grid, a caller-chosen maxChars and a
 *     20-slot buffer. It is the right tool for an engine-native name field
 *     (a nickname, a box) whose storage is already charcode_t.
 *   * src/osk.c is a portable UTF-16 field with a pad/pen key grid.
 *   * the viewer's real keyboard writes UTF-16 events onto the .text page
 *     (text_channel.h). The client sets `want` while a field is open so
 *     typing "start" does not also walk the player north.
 *
 * A name on CreateCharacter is UTF-16 VARCHAR(32). The naming screen cannot
 * hold that — nameInputRaw[20] including the EOS slot, so at most 19
 * charcodes — so the creator name and a search box use the field: host
 * keyboard when a window has published the page, on-screen keyboard from the
 * pad and pen, one buffer.
 *
 * A CHAT LINE IS THE NAMING SCREEN, and the 19 is what it costs. The field is
 * a key grid this project drew, and next to the engine's own keyboard — which
 * the lobby has been launching for a character name all along — it reads as a
 * placeholder. Owner's call, and the trade is stated rather than hidden: a chat
 * line is at most 19 glyphs, because that buffer is in a struct every caller of
 * the overlay allocates and widening it is an engine-wide change rather than a
 * mod patch. What the mod's own patch does widen is the row those glyphs are
 * drawn in, which stopped at twelve
 * (mods/platrevamp/patches/src/applications/naming_screen.c.patch).
 *
 * This header is the table the character creator and the chat window must
 * call rather than picking a mechanism themselves. The field itself is osk.h;
 * mmo_entry_open resets one and caps it at the surface's max. */

#include "osk.h"

#include <stddef.h>

/* The surfaces that take typed text. ENGINE_NAME is a nickname or box name
 * the engine already stores as charcode; the other three go on the wire as
 * UTF-16. */
typedef enum {
    MMO_ENTRY_NAME = 0,     /* character creator; CreateCharacter VARCHAR(32) */
    MMO_ENTRY_CHAT,         /* a chat line */
    MMO_ENTRY_SEARCH,       /* GTL / search box */
    MMO_ENTRY_ENGINE_NAME   /* engine naming screen: nickname, box, … */
} mmo_entry_surface;

/* How that surface is typed. FIELD is osk.c plus the .text page. */
typedef enum {
    MMO_ENTRY_FIELD = 0,
    MMO_ENTRY_NAMING_SCREEN
} mmo_entry_path;

/* The naming screen's nameInputRaw[20] including the EOS slot: at most 19
 * glyphs. Measured in include/applications/naming_screen.h. */
#define MMO_ENTRY_NAMING_MAX 19

/* Which mechanism this surface uses. Unknown values take the field, so a
 * new surface fails by being typed rather than by launching a 3,358-line
 * overlay that cannot hold its bytes. */
mmo_entry_path mmo_entry_path_for(mmo_entry_surface s);

/* Cap of the surface, in UTF-16 code units. NAME is 32 (the wire); SEARCH is
 * OSK_MAX_TEXT; CHAT and ENGINE_NAME are MMO_ENTRY_NAMING_MAX. */
size_t mmo_entry_max_units(mmo_entry_surface s);

/* Nonzero if this surface should set the .text page's `want` (host keys
 * become characters) and draw the on-screen grid. Both are true of FIELD
 * and false of the naming screen, which reads the pad itself. */
int mmo_entry_wants_host(mmo_entry_surface s);
int mmo_entry_wants_osk(mmo_entry_surface s);

/* Reset `k` and cap it at this surface's max. Returns 1 for a FIELD surface.
 * Returns 0 without touching `k` for the naming screen — the caller launches
 * that overlay instead of driving this widget. */
int mmo_entry_open(osk_state *k, mmo_entry_surface s);

#endif /* PLATREVAMP_ENTRY_H */
