#ifndef PLATREVAMP_CREATOR_H
#define PLATREVAMP_CREATOR_H
/* creator.h — the character list and the creator a person meets.
 *
 * The netcode already walks the list and can send CreateCharacter. This is
 * the screen in front of those verbs: a list with a "new character" row,
 * then name, gender and a body from the offered catalog. The name
 * is typed through the engine naming screen in the lobby, and through
 * entry.h in the portable suite. Gender
 * is the same two-way choice the engine's opening asks (boy / girl, values
 * 0 / 1). There is no region step: a character is made in region.h's one
 * playable region, and the list row names the region they are in now.
 * Appearance is appearance.h.
 *
 * Portable and engine-free so the suite can hold the steps without a
 * window. The lobby after the title draws what this exposes with the
 * engine's windows and text printer. */

#include "appearance.h"
#include "entry.h"
#include "game.h"
#include "region.h"

#include <stddef.h>

#define MMO_CREATOR_VISIBLE 8
#define MMO_CREATOR_ROW     40

typedef enum {
    MMO_CREATOR_HIDDEN = 0,
    MMO_CREATOR_SELECT,
    MMO_CREATOR_ACTION,   /* what to do with the row that was chosen */
    MMO_CREATOR_DELETE,   /* keep it or delete it, and nothing else */
    MMO_CREATOR_NAME,
    MMO_CREATOR_GENDER,
    MMO_CREATOR_APPEAR,
    MMO_CREATOR_WAIT
} mmo_creator_step;

typedef enum {
    MMO_CREATOR_UP = 0,
    MMO_CREATOR_DOWN,
    MMO_CREATOR_LEFT,
    MMO_CREATOR_RIGHT
} mmo_creator_dir;

typedef struct {
    char        text[MMO_CREATOR_ROW];
    int         selected;
    int         greyed;
    const char *reason;
} mmo_creator_row;

typedef struct {
    mmo_creator_step  step;
    mmo_character_list list;
    int               cursor;
    int               scroll;
    char              name[MMO_TEXT_BYTES(MMO_CHAR_NAME_MAX)];
    int               gender;     /* 0 boy, 1 girl */
    int               region;     /* wire region id */
    int               appear;     /* catalog index, offered */
    int               pick;       /* list index of an existing row, or -1 */
    int               creating;   /* 1 once NEW CHARACTER was confirmed */
    int               submitted;  /* 1 once A on the body finished the creator */
    int               acting;     /* list index the action menu is about, or -1 */
    int               deleting;   /* 1 once the delete confirmation was taken */
    int               fixed;      /* the list is all there is: see mmo_creator_fix_list */
    int               direct_new; /* the create row is one press: see mmo_creator_direct_new */
    char              refused[64]; /* why the last create came back, or empty */
} mmo_creator;

void mmo_creator_reset(mmo_creator *c);

/* The list is the whole screen: no NEW CHARACTER row, no action menu, and A on
 * a row is the pick itself. That is the offline front door, where there is one
 * save per cartridge and nobody to ask for a second one -- making a character
 * there is the port's own NEW GAME on its own title, and unmaking one is the
 * launcher's "restore an earlier save". Set it after mmo_creator_reset and
 * before mmo_creator_set_list; a reset clears it. */
void mmo_creator_fix_list(mmo_creator *c, int on);

/* The row past the end is a NEW GAME the caller starts itself, not the four
 * steps of the creator. That is the offline front door with nothing saved yet:
 * there is no server to make a character on, and the cartridge's own opening
 * asks the name and the gender already, so the four steps here would be asked
 * twice and answered once. A confirms it, mmo_creator_wants_new answers, and
 * the step does not move. Set it after mmo_creator_reset; a reset clears it,
 * and seating a list clears the answer. */
void mmo_creator_direct_new(mmo_creator *c, int on);

/* 1 when A was pressed on that row and the caller's own new game is what
 * happens next. */
int mmo_creator_wants_new(const mmo_creator *c);

/* Seat the account's list and open the select step. An empty list is a
 * new player's first screen: one row, NEW CHARACTER. A later call (the
 * list that comes back after a create) stays on select and prefers the
 * name that was just submitted. */
void mmo_creator_set_list(mmo_creator *c, const mmo_character_list *list);

/* The name step is the only one that types. The caller opens the field
 * with mmo_entry_open(..., MMO_ENTRY_NAME) and writes the committed
 * line back with mmo_creator_set_name. */
int mmo_creator_needs_entry(const mmo_creator *c);

void mmo_creator_move(mmo_creator *c, mmo_creator_dir dir);

/* A. On select, an existing row becomes the pick; NEW CHARACTER starts
 * the creator. Returns 1 when the
 * step changed or a pick/submit became ready. */
int mmo_creator_confirm(mmo_creator *c);

/* B. Back one step. On select, stays there. */
int mmo_creator_back(mmo_creator *c);

/* Commit the typed name (Latin-1, at most 32). Empty or too long is
 * refused and the step stays NAME. */
int mmo_creator_set_name(mmo_creator *c, const char *name);

/* Hide the screens (a pick or a create has gone on the wire). */
void mmo_creator_begin_wait(mmo_creator *c);

/* The create that was submitted was refused, with [why] a sentence a player
 * reads. The list that came back is already seated by mmo_creator_set_list;
 * this holds the reason as the hint over it, with the cursor on NEW CHARACTER,
 * until the next thing the player does on the list. Called with an empty or
 * null [why] it does nothing. */
void mmo_creator_refuse(mmo_creator *c, const char *why);

/* 1 when an existing list row has been chosen. */
int mmo_creator_has_pick(const mmo_creator *c);
int mmo_creator_pick_index(const mmo_creator *c);

/* 1 when a row's delete was confirmed, and which row it was. Two presses of A
 * on two different rows away from the list, because a character is the only
 * thing here a person cannot get back: the action menu names the character it
 * is about, and the confirmation opens on KEEP.
 *
 * origin: retail | mmo_creator_has_delete — the second step. 31914 asks for the
 * same thing harder, by making a player type the character's own name to
 * confirm (strings 1065-1068). A two-row confirmation is the engine's own idiom
 * and the naming screen is elsewhere on this screen already; the divergence is
 * the strength of the guard, not whether there is one. */
int mmo_creator_has_delete(const mmo_creator *c);
int mmo_creator_delete_index(const mmo_creator *c);

/* 1 when the four creator steps are filled and A on the body was hit. */
int mmo_creator_ready(const mmo_creator *c);

/* Fill a CreateCharacter request from the four steps. `out->name` points
 * at this object's name buffer. Returns 0, or -1 if not ready. */
int mmo_creator_fill_create(const mmo_creator *c, mmo_create_character *out);

const char *mmo_creator_title(const mmo_creator *c);
const char *mmo_creator_hint(const mmo_creator *c);

int mmo_creator_visible_count(const mmo_creator *c);
int mmo_creator_get_row(const mmo_creator *c, int vis, mmo_creator_row *out);

/* The whole step, not the visible window: every row of the current step,
 * addressed absolutely. A scrolling list widget owns its own window and
 * wants the full list; the visible pair above stays for the suite. */
int mmo_creator_row_count(const mmo_creator *c);
int mmo_creator_row_at(const mmo_creator *c, int idx, mmo_creator_row *out);

/* The walking graphics id of look row `idx` on the look step, or -1 off it:
 * what a preview beside the list draws. */
int mmo_creator_appear_gfx_at(const mmo_creator *c, int idx);

#endif /* PLATREVAMP_CREATOR_H */
