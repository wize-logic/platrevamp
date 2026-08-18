# How to play

Two windows on one machine already meet. This page is the path from sitting
down to that meeting: account, character, world, walk, read the name, say
hello. [HOST.md](HOST.md) is the other half — the advertised address and
what a friend on a second machine types.

The ROM is the real cost for a window. The headless client does not need
one, and it is how this path is checked without a person.

## Without a window

The login server is on 2106. A scratch game for this path listens on 7778
so it does not touch the shared 7777, whose seeded characters sit in
different regions and cannot see each other.

```bash
# one new character on an empty account, or a second on admin
mmo/build/platrevamp-client create --host 127.0.0.1 --port 2106 --gameport 7778 \
    --user test --pass test --name PathA --gender female --region sinnoh

# two sessions, one map: they join, stand, walk, see each other, talk
# test first — two handshakes in one process with admin first were
# measured to get INVALID_PASSWORD on admin
mmo/build/platrevamp-client pair --host 127.0.0.1 --port 2106 --gameport 7778 \
    --user test --pass test --user2 admin --pass2 admin \
    --character PathA --character2 PathB
```

`pair` prints each spawn, each observed step, then `A: chat play-path hello`
and B hearing it. The last line is

```
ok: two clients on one map saw each other spawn, walk and talk
```

`make -f mmo/Makefile test` runs that path when 2106 and 7778 are
listening, and SKIPs when they are not. It creates `PathA` on test and
`PathB` on admin if they are missing. A second create of the same name
mints a duplicate row; the check probes first.

A scratch game, once, so the check has something to talk to:

```bash
# inside the game-db container, once:
#   CREATE DATABASE platrevamp_game_play;
JAVA_HOME=… JAVA_TOOL_OPTIONS=-Dserver.port=7778 GAME_DB_NAME=platrevamp_game_play \
  GAME_DB_SEED_DEV=true ./gradlew :server.game:run
```

`JAVA_OPTS` only reaches the Gradle wrapper. `JAVA_TOOL_OPTIONS` reaches the
application JVM, which is what reads `server.port`.

Do not point this at 7777. A default pair against the shared database is
a map mismatch, not a play path.

## With a window

Need the fused binary, the viewer, a 128 MiB cartridge image, and a login
that advertises an address the other window can reach ([HOST.md](HOST.md)).

```bash
./mmo/play.sh --server 127.0.0.1:2106 --gameport 7778 --pair
```

That is two full clients, admin and test, distinct saves and channels.
Or run `./mmo/play.sh --server HOST` twice. Or the launcher (`make -C mmo
launcher` → `mmo/build/platrevamp-launch`): the login screen, then Play. The
title is the splash; A or Start opens character select, drawn with the
engine's windows and font. An empty account is one row — NEW CHARACTER —
then the engine naming screen, gender, region and look. A on an existing
row joins. START opens chat; Enter sends.

What you should see: Twinleaf bedroom (region 3, map 159), the other
player's name over their head, their step, and the line they typed.

## What still is not this path

- The 1F stairs in the player's house do not fire. That is a server
  behaviour gap, not a missing client send.
- A dropped session returns to the launcher with a sentence. Resume is
  not built.
- Encounters are the server's. A grass step can start a fight; Run
  leaves it. A character with no party still has to survive that.
- Shared-database default join still picks admin's first row, which is
  not Sinnoh.

A person meeting another person in two windows is the bar after this
page. The check above is what keeps the path from rotting until then.
