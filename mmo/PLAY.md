# How to play

Two windows on one machine already meet. This page is the path from sitting
down to that meeting: account, character, world, walk, read the name, say
hello. [HOST.md](HOST.md) is the other half — the advertised address and
what a friend on a second machine types.

The ROM is the real cost for a window. The headless client does not need
one, and it is how this path is checked without a person.

## Without a window

The login server is on 2106 and the game it advertises is 7777, which is
what this tree compiles in. A scratch game for the headless check listens
on 7778 instead, so it does not touch the shared 7777, whose seeded
characters sit in different regions and cannot see each other; the suite
names that one with `PLATREVAMP_GAMEPORT`.

**The client has no `--host`.** Which server it dials is compiled in — see
[the server is part of the build](#the-server-is-part-of-the-build) below —
and this tree's default is 2106 and 7777. A build from this tree
(`SERVER_SETTABLE=1`, the default) still reads `PLATREVAMP_SERVER` and
`PLATREVAMP_GAMEPORT`, which is how the two lines below aim at something else.

```bash
# one new character on an empty account, or a second on admin
mmo/build/platrevamp-client create \
    --user test --pass test --name PathA --gender female --region sinnoh

# two sessions, one map: they join, stand, walk, see each other, talk
# test first — two handshakes in one process with admin first were
# measured to get INVALID_PASSWORD on admin
mmo/build/platrevamp-client pair \
    --user test --pass test --user2 admin --pass2 admin \
    --character PathA --character2 PathB

# somewhere else, in a build from this tree only
PLATREVAMP_SERVER=10.0.0.5:2106 PLATREVAMP_GAMEPORT=7778 \
    mmo/build/platrevamp-client join --user test --pass test
```

`pair` prints each spawn, each observed step, then `A: chat play-path hello`
and B hearing it. The last line is

```
ok: two clients on one map saw each other spawn, walk and talk
```

Two more drives ride the same rig. `trade` runs the whole face-to-face
flow — A asks by name, B accepts, both pick slot 0, both confirm — and
exits 0 only when the leads crossed **by monster id** and neither party
grew or shrank (both dev checkpoints lead with the same species, so a
dex check would pass untraded):

```bash
mmo/build/platrevamp-client trade \
    --user tradeA --pass trady --character TradeAli \
    --user2 tradeB --pass2 trady --character2 TradeBea
```

`gtl` is the trade link with one session: no flags searches a page and
prints the rows; `--items`/`--own` switch the shelf, `--species`
`--minlvl` `--maxlvl` `--shiny` `--minprice` `--maxprice` narrow it,
`--list-mon <slot> --price N` and `--list-item <wire-id> --qty N
--price N` put things up, `--buy <id>` and `--cancel <id>` take them
down, `--log` asks for the (empty) history.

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
mmo/build/platrevamp-client talk --user admin --pass admin

# a person: press A where the join put you, turning first
mmo/build/platrevamp-client talk --here --face north \
    --user admin --pass admin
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
./mmo/play.sh --online --pair
```

That is two full clients, admin and test, distinct saves and channels.
Or run `./mmo/play.sh --online` twice. `--server HOST[:PORT]` aims them
somewhere other than the compiled-in address, and only a build from this
tree reads it. Or the launcher (`make -C mmo
launcher` → `mmo/build/platrevamp-launch`): the login screen, then Play. The
title is the splash; A or Start opens character select, drawn with the
engine's windows and font. An empty account is one row — NEW CHARACTER —
then the engine naming screen, gender, region and look.

A on an existing row opens what to do with that character: PLAY AS it, or
DELETE it. Delete asks once more, on a screen that opens on KEEP, and then
the row is gone for good — the server does the deleting, and only for a
session that has not selected a character yet.

In a windowed session the in-game UI is the window's own, drawn over the
picture in every layout and every screen the guest shows — walking, bag,
battle ([UI.md](UI.md) is that layer's guide). It is retail's:

* **the chat box**, bottom-left. Enter opens the line and the compose row
  shows it as it is typed; the wheel scrolls the log and a click on the box
  is the box's, not the pen's.
* **the HUD bar**, bottom-right, with retail's ten buttons in retail's
  order: Bag, Trainer, Community, PvP, Pokedex, Egg Incubators, Trade,
  Mail, Gift Shop, Menu, and one of ours before Menu: **Pokegear**,
  HeartGold's own device (its map of Johto and Kanto with Fly, its radio,
  its phone and its skins), which opens when the `hgss` package is loaded
  and says so when it is not -- a working build's button; a release is a
  Sinnoh client and has none. Retail's own default keys reach them without
  the pointer — **B** bag, **C** trainer, **N** pokedex, **D** the Menu
  popup, **V** friends, **G** team, **I** incubators, **P** trade, **H** the
  FAQ — and **M** is the Pokegear's.
  Bag, Trainer, Pokedex and (from Menu) Party and Settings open the
  *engine's* own screens — with their results: an item used from the bag
  runs (the Explorer Kit descends), the party menu's Summary opens the
  summary, moves teach, evolutions play. Community and Menu raise a popup;
  Menu > Logout asks with retail's own sentence and goes back to character
  select; the rest say why not, the way retail says it. A screen the
  character cannot open yet — no dex, no party — draws its button with
  retail's disabled art and a press answers with the sentence. The
  engine's own start menu opens nothing in a windowed session (every
  screen it offered is on this bar, so S on the field is a free key) —
  except in the Underground, whose own X menu has no second copy here.
* **the party strip**, right edge and vertically centred: six slots of
  name, level, HP and a bar that goes green, orange, red and then the
  fainted purple. Clicking a slot opens that Pokemon's own status page,
  the way retail's slots answer, and closing it drops straight back to
  the world; the strip's margin opens the engine party screen. **O**
  folds the strip away and back.
* **four frames** a HUD entry raises — Friends, Team, Nearby Players and
  Instance Info. Drag one by its title bar, scroll it with the wheel, close
  it with its button or with Esc. The Friends frame is retail's social
  window: two tabs (Friends List, Block List), column headers, and an Add
  Friend row — click the field, type the name, Enter sends it. **A click on
  any row that names a player** — a friend, a team member, somebody nearby —
  raises retail's player menu at the pointer: Challenge, Whisper, Trade,
  Invite to Link, Add/Remove Friend, Block, Copy Name. Every entry acts
  through the session's own wire (removal asks first, with retail's own
  sentence); a whisper opens the compose row addressed "To name:".

The window draws all of this with the retail client's own art and face when
it is given a theme — `--theme DIR` (or `PLATREVAMP_THEME`, or a `theme/`
folder beside the program, or `theme` in launcher.cfg), where DIR is an
extracted retail client's `data/themes/default`. The art never ships with
this client; without it the same UI draws itself from primitives.

F10 moves the window's UI between both screens, the top one and the bottom
one. Walking, there is no second
screen by default: the window draws nothing where the Poketch would be, so
the world and the box are the whole picture. K, or the bar's Poketch
button, brings the device back — the game's own watch, on the game's own
lower screen, in a band beside the world — and K puts it away again. It
stays as you left it through a bag, a battle and a map change. Bag and
battle keep the engine's own bottom screen in that band whichever way the
Poketch is set. Headless, START still opens the
engine keyboard on the lower screen — the same 6x13 grid a nickname is
drawn from, re-hosted so the field stays up. OK sends the line. A chat
line is 64 glyphs; [ENGINE_LIMITS.md](ENGINE_LIMITS.md) has where that
number comes from.

What you should see: Twinleaf bedroom (region 3, map 159), the other
player's name over their head, their step, and the line they typed.

**SELECT (Backspace) opens the debug menu**, which is the short way to the
two features being built: *Warp* lands on the Contest Hall lobby, the contest
stage, Hearthome, or the Underground Man's house; *Story flags* browses and
toggles every named flag and var by name (they report to the server like any
other progress, so a toggle survives a relog); *Contest* starts a Super
Contest or one practice round with a party Pokemon; *Underground* takes you
down from any outdoor tile and back up to the exact tile you left. Two players
who are both down there can talk: press A facing the other one and the cavern's
own conversation opens on both screens — show each other your Trainer Case, give
a good away, ask one of the questions and answer it, say goodbye. What the
Underground does not yet carry is in
[ENGINE_LIMITS.md](ENGINE_LIMITS.md) §7b.

**F8 and F9 move the world's clock**: an hour a press, and ten minutes a
step while the key is held, which sweeps a whole day past in about fourteen
seconds. F8 forward, F9 back. The world otherwise runs its clock at your rate, so
dusk, night and the month that picks the season are things you wait for;
this is the short way to see one. A development build's key, like the menu
above: a release ignores it and says so once.

**What F8 does NOT move is the world.** It changes what THIS CLIENT reads
the hour as and nothing else: the server goes on rolling its encounters,
its seasons and every other player's sky off the real hour, so the screen
can say night while the world says afternoon, and the press says how far
apart the two have been put. To move the world itself, type **`/time`** in
the chat box: `/time 23:00` puts everyone at eleven tonight, `/time +2h`
and `/time -90m` move it from where it stands, `/time real` puts it back,
and `/time` on its own says where it is. Every client on the server is
re-seated as the command answers, so nobody logs out to see it. It is a
developer's command, it lives in memory, and a server that restarts is on
the host's clock again.

**A contest counts now.** The Contest Hall in Hearthome takes a Pokemon
through the visual, dance and acting rounds, and what it leaves behind
survives the session: the ribbon on the winner, the accessory a first win
pays, the portrait in the hall's gallery. That matters more than it sounds,
because the ribbon is the ladder — the registration desk offers a rank only
when the Pokemon already holds that many ribbons of the type, so Great,
Ultra and Master are earned one contest at a time and were unreachable while
nothing kept them.

**Raising a Pokemon for one means Poffins**, which are the only thing in the
game that moves a contest condition. Cook them at the Poffin House, one door
from the Contest Hall: it wants the Poffin Case and a berry, and the berry's
flavour picks the condition — spicy for Cool, dry for Beauty, sweet for
Cute, bitter for Smart, sour for Tough. Nothing plants or sells berries yet,
so for now the developer `/shop` carries the case and one berry of each
flavour.

**A link contest is the same desk, one receptionist along.** Ask the link
receptionist instead of the official one and the hall puts you in a queue
rather than opening the DS's old "join a group / become the leader" screens:
two to four players who asked for the same rank and type are seated
together, and the engine fills any empty places with its own rivals, so it
never waits for a fourth. A link contest awards no ribbon — that is the
game's own rule, not ours — and what it leaves instead is a placement on
the link records board.

## When it goes wrong

Everything this client writes down is in `logs/` beside the install — the
same folder for all four programs, made the first time one of them runs:

| file | what it is |
|---|---|
| `platrevamp-client.log` | the game's own trace: every seat, spawn, correction and scene. Appended across sessions, each opening with a dated line, and rolled to `.1` at 16 MB |
| `platrevamp-view.out.log` | what the window printed — a theme that would not load, a page this build is too old to read, a gamepad it did not recognise |
| `platrevamp-view.log` | the sound ring's arithmetic: backlog, drops, starves, trims |
| `platrevamp-launch.log` | every line the front door put on its status bar — a refused update, a cartridge it could not find, the session that dropped — which the window otherwise loses when it closes |
| `crash-<program>-<when>-<pid>.log` | written by a crash, naming the signal or exception, the faulting address and the return addresses above it. The ten newest are kept |

The launcher's Settings panel has a **Logs** button that opens that folder,
which is the whole of what "send me your logs" should cost a player.
`$PLATREVAMP_LOGS` moves it; an install somewhere unwritable falls back to the
settings directory and then to the scratch directory.

A crash report's `frames` are the binary's own addresses — the load base is
already subtracted — so

```bash
addr2line -e mmo/build/fused/pokeplatinum 0x004a1c30 0x004a2118
```

turns them into places in the source. The shipped binaries keep their symbol
table (`package.sh` strips debugging sections and never the symbols), so this
answers for a release a player is running as well as for a build here.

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


## The server is part of the build

There is no server setting. A client dials one address, and that address is
compiled into it rather than read from `launcher.cfg`, a flag or the
environment — obfuscated on the way in (`mmo/include/obfstr.h`), so it is not
printable in the binary either. It comes from five make variables:

```bash
make -C mmo SERVER_HOST=play.example.net SERVER_LOGIN_PORT=2106 \
            SERVER_GAME_PORT=0 SERVER_SETTABLE=0 \
            SERVER_ROOT_KEY=/path/to/game.public.pem \
            all viewer launcher fused
```

`SERVER_GAME_PORT=0` takes whatever the login server advertises; a number
overrides it. `SERVER_SETTABLE` is the seam between this tree and a release:
1 (the default here) compiles in the `PLATREVAMP_SERVER` / `PLATREVAMP_GAMEPORT`
overrides that the suite and a local server need, and 0 compiles them out, so
the shipped programs have no override to find and no variable name to try.
`mmo/dist.sh` builds with 0 and takes `SERVER_HOST` from its own environment.

`SERVER_ROOT_KEY` is the same fact from the other side: whose ServerHello
signature the client will accept. The servers generate their keypair per
machine (`keys/build.gradle.kts`) and gitignore it, so pointing a build at
another server means giving it that server's `game.public.pem` too —
`mmo/tools/rootkey.sh` turns a pem or a hex point into the bytes, and the
default is this tree's own key. Get it wrong and the address, the ports and
the account are all right while every session stops at

    session failed: ServerHello signature does not verify: this client was
    built for another server
