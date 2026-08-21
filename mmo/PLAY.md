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

The story used to be the same check over a whole game — `platrevamp-client
playthrough` jumping each gate with `/story`, twenty-one of them to the
Hall of Fame. **It no longer runs.** Every scene it reached came from the
server's Kotlin corpus, and that corpus was deleted on 2026-08-20 when the
client's own script VM became the thing that runs a cutscene
(`DIVERGENCE.md`, "who runs a cutscene"). `tests/playthrough_test.sh`
SKIPs and says so.

The headless client cannot replace it: it has no engine, so it has no VM.
Walking the story now means driving the **fused** client — a ROM, an
`PLATREVAMP_LOCAL_SCRIPTS` session, a `PC_INPUT` keypad script and strided
frame dumps — and asserting on what the engine draws. The retired test's
gate list is the specification for that, and nothing does it yet.

## Pressing A

```bash
# a sign: walk from the bedroom spawn to the Wii and press A
mmo/build/platrevamp-client talk --host 127.0.0.1 --port 2106 --gameport 7778 \
    --user admin --pass admin

# a person: press A where the join put you, turning first
mmo/build/platrevamp-client talk --here --face north \
    --host 127.0.0.1 --port 2106 --gameport 7778 --user admin --pass admin
```

The first ends `dialog: type 3` — a sign, which has no speaker. The second
ends `dialog: type 4`, a box that points at the person, and it is the check
that A reaches somebody: the tile in front of the player is worked out on the
server from a position and a facing it owns, and whoever is standing there
answers before a sign under them does.

`--here` presses where it stands rather than walking, so the character has to
already be next to somebody. Standing the Sinnoh dev character at (108, 890)
in Twinleaf Town puts it under the collector, whose line is bank 554 entry 11.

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
then the engine naming screen, gender, region and look.

A on an existing row opens what to do with that character: PLAY AS it, or
DELETE it. Delete asks once more, on a screen that opens on KEEP, and then
the row is gone for good — the server does the deleting, and only for a
session that has not selected a character yet.

In a windowed session the walking log is the host panel on the Poketch
overlay (Enter to chat; the footer shows the line as it is typed). Bag
and battle keep the engine's own bottom screen in a band beside the
world. Headless, START still opens the engine keyboard on the Poketch —
the same 6x13 grid a nickname is drawn from, re-hosted so the field stays
up. OK sends the line. A chat line is 64 glyphs;
[ENGINE_LIMITS.md](ENGINE_LIMITS.md) has where that number comes from.

What you should see: Twinleaf bedroom (region 3, map 159), the other
player's name over their head, their step, and the line they typed.

**SELECT (Backspace) opens the debug menu**, which is the short way to the
two features being built: *Warp* lands on the Contest Hall lobby, the contest
stage, Hearthome, or the Underground Man's house; *Story flags* browses and
toggles every named flag and var by name (they report to the server like any
other progress, so a toggle survives a relog); *Contest* starts a Super
Contest or one practice round with a party Pokemon; *Underground* takes you
down from any outdoor tile and back up to the exact tile you left. What the
Underground does not yet carry is in
[ENGINE_LIMITS.md](ENGINE_LIMITS.md) §7b.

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
