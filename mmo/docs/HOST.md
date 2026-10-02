# A server a friend can dial

Two windows on one machine already meet. Two people need the rest of this
page: the client tarball, the other person's own legal backups of three
cartridges (Platinum, Heart Gold and Black), 32-bit C libraries and SDL2, an
account, and a login server that hands out an address that is not
`127.0.0.1`.

The cartridges are the real cost. Nothing here ships one, and nothing here
is a way around owning them.

## What the friend types

Their account name and password. Not an address: the **login** server — host
and port — is compiled into the build they were given (`mmo/docs/PLAY.md`, "the
server is part of the build"), so naming it is the operator's job and it is
done once, when the release is built.

After login the client dials the game address the login server advertised.
That is not the login host, and it is not `127.0.0.1` unless you left the
default alone. Leave the default alone and their game connect lands on
*their* loopback and dies.

## Operator: stand it up

You need JDK 25, the decomp submodules (`git submodule update --init
--recursive`), and the two Postgres containers (`docker compose up -d`).
Copy `.env.example` to `.env` if you have not.

Pick an address the other machine can route to. A LAN IP is enough for a
machine on the same network. `hostname -I` prints the candidates; loopback
is not one of them.

```bash
export JAVA_HOME=/usr/lib/jvm/jdk-25   # or wherever 25 lives
export GAME_SERVER_PUBLIC_IPV4=192.0.2.10   # the address they can reach
# export GAME_SERVER_PORT=7777               # only if it is not 7777
# export LOGIN_PORT=2106                     # only if 2106 is already taken

set -a && . ./.env && set +a
docker compose up -d
./gradlew :server.login:run
# other terminal:
./gradlew :server.game:run
```

Both servers already listen on every interface (`0.0.0.0`). The env var is
what login *tells* a client, not what the game binds.

Make them an account. This does not bind 2106 and does not need the login
process restarted:

```bash
./gradlew :server.login:run --args="create-user NAME PASSWORD"
```

Rejected: blank, longer than 32, whitespace in the name, a name that is
already taken. Give them the name and the password. The login address
(`GAME_SERVER_PUBLIC_IPV4:2106`) goes into the build, not into their hands:

```bash
SERVER_HOST=192.0.2.10 SERVER_LOGIN_PORT=2106 mmo/dist.sh
```

If somebody loses a password, or you have reason to think one got out,
replace it rather than deleting the account. This also signs that account out
everywhere, which is the point of it:

```bash
./gradlew :server.login:run --args="set-password NAME PASSWORD"
```

Both this and `create-user` take `-` in place of the password and read it from
standard input, which keeps it out of `ps` and out of your shell history.

A second login on the same machine, when 2106 is already occupied:

```bash
LOGIN_PORT=2107 GAME_SERVER_PUBLIC_IPV4=192.0.2.10 GAME_SERVER_PORT=7778 \
  ./gradlew :server.login:run
```

A second game server the same way, with its own database so you do not
touch the one already running:

```bash
# inside the game-db container, once:
#   CREATE DATABASE platrevamp_game_friend;
JAVA_OPTS=-Dserver.port=7778 GAME_DB_NAME=platrevamp_game_friend \
  GAME_DB_SEED_DEV=true ./gradlew :server.game:run
```

`GAME_SERVER_PORT` on the login side must match the port the game is
actually listening on.

## Friend: the client

They need the release tarball (`make -C mmo package`), not this tree.

```bash
tar xzf platrevamp-*-linux-x86_64.tar.gz
cd platrevamp-*

# Debian / Ubuntu
sudo dpkg --add-architecture i386
sudo apt install libc6:i386 libsdl2-2.0-0
```

Without `libc6:i386`, `bin/pokeplatinum` prints `No such file or directory`
for a file that is plainly there. That is the 32-bit loader missing.

**Three cartridge images, about half a gigabyte together.** Put legal
backups of your own Platinum, Heart Gold and Black cartridges in `rom/`,
under any file names: the front door reads the game code in each header,
and it refuses to start until all three are there (SoulSilver and White
stand in for the last two). They are game data and are not in the tarball.
The launcher and the game both look in `rom/` when nothing else names one.

Then:

```bash
./platrevamp
```

There is no server field. The address a release dials is compiled into it
(`mmo/docs/PLAY.md`, "the server is part of the build"), so a player fills in the
account they were given and presses Play. An empty account opens the
character list; New character is how a first session starts.

Which means **the operator builds the release**, with their own address:

```bash
SERVER_HOST=ADDRESS SERVER_LOGIN_PORT=2106 mmo/dist.sh
```

The headless client in `bin/platrevamp-client` does not need a ROM, a window,
or SDL2. It dials the same compiled-in address, and is how to check it
without a display:

```bash
bin/platrevamp-client join --user NAME --pass PASSWORD
```

A login that still advertises loopback ends with a sentence that names
`GAME_SERVER_PUBLIC_IPV4` rather than a refused connect to the friend's
own `127.0.0.1`.
