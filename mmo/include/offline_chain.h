/* offline_chain.h — the session records behind an offline save, in the bytes
 * the server reads them out of.
 *
 * A save file offered to the server (offline_import.h) says what a character
 * HAS. This says how it got there: the anchor the offline play started from,
 * and every session since, each one's own record beside the input recording
 * the game wrote while it was played. The server replays them and compares the
 * save it produces against the one it was given.
 *
 * Nothing here is believed by anybody. Every hash in a record is the client's
 * word, and the only honest use for one is as the thing a replay the SERVER
 * ran is compared against. This side neither checks nor invents any of it: it
 * copies what is on disk, so a player can read exactly what was sent.
 *
 * The blob shares one wire channel with the save report and names itself in
 * its first bytes -- the same `u8 4` plus a four-byte magic -- so a reader
 * knows which of the two it has before it reads a field of either.
 */
#ifndef MMO_OFFLINE_CHAIN_H
#define MMO_OFFLINE_CHAIN_H

#include <stddef.h>

#include "codec.h"
#include "mmo.h"

#define MMO_CHAIN_MAGIC   "OMCH"
#define MMO_CHAIN_VERSION 1

/* What one chain may carry. The server holds the same numbers.
 *
 * A recording is one line per input CHANGE -- about 24 bytes -- so an hour of
 * play is a quarter of a megabyte and an idle hour is nothing at all. The
 * server's own cap on a chain is sixty hours of the game being open, which is
 * around fifteen megabytes of recording if every one of those hours was spent
 * pressing something, so sixteen is the ceiling both ends carry. A chain past
 * it is not sent: this channel is shared with the session's own traffic, and
 * an upload nothing will accept is one that stalls the game for nothing. */
#define MMO_CHAIN_MAX_LINKS 4096
#define MMO_CHAIN_MAX_BYTES (16u * 1024u * 1024u)

/* The third blob on the same channel: the image a session wrote out for
 * offline play, sent as it was written so the server can keep it. That copy is
 * the anchor a later chain of sessions starts from -- the server boots it
 * itself and compares what it reads to the character it had just handed over,
 * so a chain claiming to start from it starts from state the server checked
 * rather than from the client's word. The head is the one the other two blobs
 * carry, `u8 4` plus the magic and a u16 version; then a U32LE length and the
 * image verbatim. */
#define MMO_EXPORT_MAGIC   "OMEX"
#define MMO_EXPORT_VERSION 1

/* The Platinum backup chip is 512 KiB; the server refuses anything else. This
 * side only refuses a file no chip could be, so a port that grows the image
 * fails on the far end with a sentence rather than here with a silent no. */
#define MMO_EXPORT_IMAGE_MAX_BYTES (1024u * 1024u)

/* One session: its record verbatim, and the recording it names. */
typedef struct {
    char  *record;       /* the `.link` file's text, NUL-terminated */
    u8    *input;        /* the `.inp` recording, or NULL when there is none */
    size_t input_len;
} mmo_chain_link;

/* `anchor` is the export hash the chain claims to start from, or the word
 * "none", which is a character played offline from a New Game -- the absence
 * of a file, which is not something a client could have forged. */
typedef struct {
    char            anchor[65];
    mmo_chain_link *links;
    int             nlinks;
} mmo_chain;

/* Encode into `w`. Returns 0, or -1 with w->err set and a line on stderr. */
int mmo_chain_encode(mmo_wbuf *w, const mmo_chain *c);

/* Read an encoded chain back off disk, checking the magic and the version.
 * *out is malloc'd and holds the whole blob including its head; the caller
 * frees it. Returns 0, or -1 with a line on stderr. */
int mmo_chain_read(const char *path, u8 **out, size_t *n);

/* Free what a collector filled in. Safe on a zeroed struct. */
void mmo_chain_free(mmo_chain *c);

/* Encode a save image as the offline-copy blob. Returns 0, or -1 with w->err
 * set and a line on stderr. */
int mmo_export_image_encode(mmo_wbuf *w, const u8 *image, size_t len);

#endif /* MMO_OFFLINE_CHAIN_H */
