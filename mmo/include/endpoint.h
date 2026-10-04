/* endpoint.h — the one server this client talks to.
 *
 * There is no server setting. A copy of this client dials the address it was
 * built with and nothing else: it is not in launcher.cfg, not on the command
 * line, not in the environment of a release build. That is a decision about
 * what the program IS -- one operator's client for one operator's world --
 * rather than a lock, and it is why the address is compiled in rather than
 * read from anywhere at run time.
 *
 * Compiled in, it would otherwise be printable in the binary, so it is carried
 * through obfstr.h and only ever exists in clear in a caller's frame, for as
 * long as the connect takes. Hence the shape of the host call: it fills a
 * buffer the caller owns, and the caller is expected to hand that buffer back
 * to platrevamp_endpoint_forget() when the socket has it.
 *
 * The values come from mmo/Makefile (SERVER_HOST, SERVER_LOGIN_PORT,
 * SERVER_GAME_PORT), which writes them into a generated header so that
 * changing one rebuilds exactly the object that carries it.
 */
#ifndef MMO_ENDPOINT_H
#define MMO_ENDPOINT_H

#include <stddef.h>

#include "mmo.h"
#include "obfstr.h"

/* A buffer big enough for any address this client can be built with. */
#define PLATREVAMP_ENDPOINT_HOST_MAX OBFSTR_MAX

/* The login server's address, into `buf`, NUL-terminated; returns buf. */
const char *platrevamp_endpoint_host(char *buf, size_t cap);

/* The login server's TCP port. */
u16 platrevamp_endpoint_login_port(void);

/* The game server's TCP port, or 0 to take the one login advertises. The host
 * for that connection is never ours: it comes out of the handoff. */
u16 platrevamp_endpoint_game_port(void);

/* Wipe a buffer platrevamp_endpoint_host() filled, once the address is no longer
 * needed. Same call as obfstr_wipe, named for this use so the pairing reads. */
void platrevamp_endpoint_forget(char *buf, size_t cap);

/* 1 in a release build: the address above is the only one this program can
 * reach. 0 in a build from this tree, where the suite and a local server need
 * to point it somewhere else and the environment is allowed to. Programs that
 * say where they are going should say it through this rather than guess. */
int platrevamp_endpoint_is_pinned(void);

/* 1 in a build from this tree, 0 in a release: whether the screens that are
 * not a Sinnoh release's -- HeartGold's Pokegear, the Johto and Kanto card,
 * Eldritch's boat to Olivine -- are in this program at all. On 0 the window builds
 * no button for them and the guest refuses their command, and no setting and
 * no environment variable turns them back on: a release is a Sinnoh client,
 * and this is what says so (mmo/Makefile, DEV_FEATURES). */
int platrevamp_dev_features(void);

/* getenv for a variable that must do nothing in a release.
 *
 * A player runs the same binary a developer does, so every PLATREVAMP_* the
 * program reads is a door they can reach. Most of them only turn on a printf
 * and can stay open. The ones that change what the game DOES -- a local new
 * save instead of a session, a synthetic crowd, a fight or a trade asked for
 * on join, the crowd cull off -- go through here instead of getenv, and in a
 * release read as unset whatever the environment holds. Setting one anyway
 * gets a line saying so, because a door that is ignored in silence comes back
 * as a bug report about the door.
 *
 * The rule for choosing: if the variable only makes the program SAY more, it
 * is a report and plain getenv is right. If it makes the program DO something
 * different, it is a development build's and belongs here. */
const char *platrevamp_dev_env(const char *name);

#endif /* MMO_ENDPOINT_H */
