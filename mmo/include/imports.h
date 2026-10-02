/* imports.h — what a content package takes out of a cartridge, and what it
 * costs when nobody has one.
 *
 * A package that names lines it cannot serve is the quiet failure this exists
 * to stop. `mods/imports` tracks a recipe and not the bytes: on a machine whose
 * owner has the cartridge it is four lines of Johto art, and on one whose owner
 * does not it is four lines of nothing — and the game looks identical, because
 * an unclaimed member falls through to the player's own image. Nothing is
 * broken in that second case and nothing says so either, which is exactly the
 * placeholder-that-says-nothing `mmo/docs/ASSETS.md` was written to prevent.
 *
 * So a package is asked two questions and both are answered in a sentence a
 * player can read: which cartridge does this want, and is that cartridge here.
 * `region.c` already does this one level up — a region refuses with a reason
 * rather than drawing an empty map — and this is that discipline pushed down
 * to content.
 *
 * Nothing here opens a cartridge. The recipe says what is wanted and the fill
 * log says what answered; both are the package's own files.
 */
#ifndef PLATREVAMP_IMPORTS_H
#define PLATREVAMP_IMPORTS_H

#include <stddef.h>

#define MMO_IMPORT_KINDS 4

typedef struct {
    char code[5];      /* the cartridge every line asks for, "" if the recipe
                        * is empty or names more than one */
    int  lines;        /* recipe lines that name content */
    int  kinds;        /* how many distinct kinds those lines use */
    char kind[MMO_IMPORT_KINDS][16];
    int  per_kind[MMO_IMPORT_KINDS];
    int  filled;       /* a fill log records a cartridge having answered */
    char filled_by[5]; /* which code did, "" when none has */
} MmoImportPackage;

/* Read a package directory's port.recipe and port.log. Returns 0 when there
 * was a recipe to read, -1 when there was not — a directory with no recipe is
 * not an unfilled package, it is not a package. */
int mmo_imports_read(const char *dir, MmoImportPackage *out);

/* Whether a scan of the player's cartridge folder found the one this package
 * wants, and under what filename. `manifest` is a `cartridges.found` written by
 * tools/scan_cartridges.sh. Returns 1 and fills `file` when a readable image of
 * that code is there, 0 otherwise — including when there is no manifest, which
 * is the ordinary case on a machine nobody has scanned. */
int mmo_imports_found(const char *manifest, const char *code,
                      char *file, size_t n);

/* The sentence a player is told about this package, written to `buf`.
 * Returns its length, or -1 when the package is filled and costs nothing (so a
 * caller can print only what is missing). Names the cartridge by the name on
 * the box, and says what the lines were going to bring.
 *
 * `have` is the filename the wanted cartridge was found under, or NULL. It is
 * the difference between telling somebody what they are missing and telling
 * them what to do: a player whose Heart Gold is already in the folder does not
 * need to be told to go and get one. */
int mmo_imports_shortfall(const MmoImportPackage *pkg, const char *have,
                          char *buf, size_t n);

#endif /* PLATREVAMP_IMPORTS_H */
