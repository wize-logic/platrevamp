/* cartridge.h — every cartridge this client can be handed, and what each serves.
 *
 * A cartridge here is a SLOT, not a path. The player does not name a file for a
 * porter to read; they own an image, the client works out which slot it fills,
 * and every question after that — what it unlocks, why it was turned away, what
 * a screen calls it — is a lookup into one table. `mmo/data/CARTRIDGES` is that
 * table and `tools/gen_cartridges.py` renders it into `src/cartridges.gen.h`,
 * so `tools/modport.sh` and this client read the same rows rather than each
 * keeping its own list.
 *
 * A ROW IS A BUILD. The fourth character of an NDS game code is the region the
 * cartridge was pressed for, and it is where the language comes from — IPKE and
 * IPKD are the same game and not the same cartridge. So the lookup is over four
 * characters, and a code that shares its first three with a slot we know is
 * refused by that slot's NAME with the language spelled out, rather than as an
 * unreadable file. That is retail's shape: it turns down a build it does not
 * know with a sentence naming the slot ("The language or version of the selected
 * {0} ROM is not currently compatible"), never with a parse error.
 *
 * NOTHING HERE IS BELIEVED, ONLY MEASURED. `MMO_CART_READ` means an image of
 * that exact code was opened by this repository and the archive it names was
 * counted. Every other build of a game we know is `MMO_CART_UNREAD`: the slot
 * exists, and no claim is made about its archives until one is in front of us.
 *
 * origin: retail | slot table — that five cartridges are slots with names,
 * accepted codes and a per-slot refusal, read out of the 31914 client's ROM
 * handling. Which cartridges, which statuses, and every sentence here are ours.
 */
#ifndef PLATREVAMP_CARTRIDGE_H
#define PLATREVAMP_CARTRIDGE_H

#include <stddef.h>

/* What handing this image to the porter as a SOURCE does. The registry defines
 * each of these in prose; the short version is that only READ can fill. */
typedef enum {
    /* The player's own image: the game runs on it, nothing is taken from it. */
    MMO_CART_HOST = 0,
    /* Measured here. Serves the kinds on its row. */
    MMO_CART_READ,
    /* The porter copies members out and the engine's loader does not draw
     * them, so a fill is refused on the porter's own warning. */
    MMO_CART_EXTRACTS,
    /* Turned away before its archive is read: the layout is not one this
     * engine's loaders read at all. */
    MMO_CART_REFUSES,
    /* A slot we know, and no image of this build has been read here. */
    MMO_CART_UNREAD
} MmoCartStatus;

typedef struct {
    const char   *code;   /* the four characters in the cartridge header */
    const char   *slot;   /* which cartridge this is, as an identifier */
    const char   *name;   /* and what a player calls it, which is what a
                           * refusal says: "Heart Gold", not "heartgold" */
    MmoCartStatus status;
    const char   *kinds;  /* port.recipe kinds it serves, comma separated */
    const char   *title;  /* the title its own header carries, "" if unread */
    const char   *note;   /* how the row was arrived at */
    /* Which direction this game scrambles sprite character data, in the
     * engine's own build tool's numbering (1 back-to-front, 2 front-to-back,
     * 0 not scrambled or not measured). Two Gen 4 games that disagree here
     * need one re-encoded on the way in; that disagreement, and nothing else,
     * is why Diamond's sheet used to draw as noise. */
    int           scramble;
} MmoCartridge;

typedef struct {
    char        region;  /* the code's fourth character */
    const char *name;    /* the language that character means */
    int         read;    /* an image carrying it has been opened here */
} MmoCartridgeLang;

/* The registry, in file order. */
int                 mmo_cartridge_count(void);
const MmoCartridge *mmo_cartridge_at(int index);

/* The row for a four-character code, or NULL when no row claims it. `code`
 * need not be NUL-terminated past its fourth character. */
const MmoCartridge *mmo_cartridge_by_code(const char *code);

/* The slot a code belongs to even when that exact build is unlisted: matches on
 * the first three characters, which are the game. NULL when nothing matches, so
 * "a cartridge we have not read" and "not one of ours" stay distinguishable. */
const MmoCartridge *mmo_cartridge_slot_of(const char *code);

/* The language the fourth character names, or NULL for a character the registry
 * does not define. */
const char *mmo_cartridge_language(char region);

/* Whether a fill may take content out of this image, and the kinds it serves. */
int mmo_cartridge_serves(const MmoCartridge *cart, const char *kind);

/* One sentence saying why this image cannot fill a package, written to `buf`.
 * Returns the length written, or -1 when the image CAN fill one (a read slot)
 * or the arguments are unusable. Every refusal names the slot when there is a
 * slot to name — a player who owns SoulSilver is told this client has not read
 * SoulSilver, not that their file is unreadable. */
int mmo_cartridge_refusal(const char *code, char *buf, size_t n);

#endif /* PLATREVAMP_CARTRIDGE_H */
