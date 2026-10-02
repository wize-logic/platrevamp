# PlatRevamp

## ToC
- [Description](#description)
- [Building](#building)
- [Configuration](#configuration)
- [Running as a service](#running-as-a-service)
- [Website](#website)
- [Releases](#releases)
- [Documentation](#wiki)
- [License](LICENSE)
- [Disclaimer](#disclaimer)

## Description

> PlatRevamp is currently in development and not yet ready for any real use.

PlatRevamp is an open-source implementation of the PokeMMO server.
The goal is it to provide a free and open-source alternative to the PokeMMO server.

## Building

Game data is generated at build time from decompilation projects, and all of them
arrive through **one** submodule: `decomp/pokediamond`, which carries the
sibling trees as submodules of its own under `other_games/`. Clone recursively:

```bash
git clone --recurse-submodules <repo-url>
# or, for an existing clone:
git submodule update --init --recursive
```

That gives `pokeplatinum` (Sinnoh, and the engine this client renders with),
`pokeheartgold`, `pokeemerald` and `pokefirered`. Without them the `:codegen`
build fails, naming the tree it could not find. The Gen 5 item tables are not a
checkout at all — they are two committed JSON files under `codegen/items/`,
because the tree they came from is private and carries commits that are on no
remote, so nothing that clones this repository could reconstruct it.

A machine that also works on those decompilations reads the working trees
instead. Set `DECOMP_DIR` to the directory holding them (it defaults to
`~/decomp`); a name found there wins and any name that is
not falls back to the vendored copy. `./gradlew :codegen:printDecompTrees` prints
the resolved path for each, and `mmo/tools/decomp_dir.sh <name>` answers the same
question for the shell.

### ROMs

A dialog id is a file offset into the retail GBA ROM. The decomp is byte-identical
to it, so the generator encodes a text from the decomp, finds those bytes in the
ROM, and packs the offset into the id. The decomp alone has no offsets.

Resolving them needs the retail ROMs, so the result is committed instead, one
file per region under `codegen/dialog/`. The build reads only those, which is
why CI and the release images get the same dialog as a local build.

ROMs are needed only to **change** that table, after a decomp bump renames or
adds a label. Put the Emerald (`BPEE`) and FireRed (`BPRE`) ROMs in `roms/`,
which is **gitignored** because this project ships no ROMs, and run:

```bash
./gradlew :codegen:refreshDialogTable   # then commit codegen/dialog/
```

Filenames do not matter, each ROM is identified by the game code in its GBA
header.

## Configuration

All local configuration and secrets live in a `.env` file at the repository
root. It is **gitignored**, never commit it. Use the tracked
[`.env.example`](.env.example) as the template:

```bash
cp .env.example .env          # then edit the values
docker compose up -d          # start all docker containers
./start-server.sh             # build and run the servers
```

For local-only tweaks to the container setup, create a
`docker-compose.override.yml` (also gitignored). 
Docker Compose merges it automatically on `docker compose up`. 
For deployment,supply a proper `.env` and run `docker compose -f docker-compose.yml up -d` to skip any override.

### Game server address

The login server hands the client an address to reach the game server on. It
defaults to loopback, which serves a client on that same machine and nothing
else. Set `GAME_SERVER_PUBLIC_IPV4` for anything reachable from elsewhere,
`GAME_SERVER_PUBLIC_IPV6` if you serve one, and `GAME_SERVER_PORT` if it is not
7777. The client dials that advertised address, not the login host. A friend
who can reach login and then lands on their own `127.0.0.1` is this default
still in place. The followable steps are [mmo/docs/HOST.md](mmo/docs/HOST.md).

The same response also carries a local address and hostname, which every capture
of the retail server has as `127.0.0.1` and `localhost` no matter how public the
addresses beside them are. `GAME_SERVER_LOCAL_ADDRESS` and
`GAME_SERVER_LOCAL_HOSTNAME` exist to experiment with that, not to be pointed at
your public address.

An empty value is not the same as an unset one. It replaces the default with
nothing, and the server refuses to start rather than advertising an address no
client can reach.

### First account

A fresh login database has no users in it at all. The [website](#website) is how
players get one; these two variables are how the first one gets made.

Set `PLATREVAMP_ADMIN_USERNAME`
and `PLATREVAMP_ADMIN_PASSWORD` and the server creates that account on startup,
but only while the user table is still empty. It never touches an account that
already exists, so changing either value later does nothing and is not a way to
reset a password. Leave both unset and no account is created.

The client hashes the password before it sends it, so what arrives is a SHA-1.
That is not what gets stored. The row holds PBKDF2-HMAC-SHA256 over it, 600,000
iterations against a random salt of its own, written as
`pbkdf2-sha256$<iterations>$<salt>$<key>`, so reading the user table yields
nothing that can be replayed as a login.

The stored string carries its own iteration count, so the cost can be raised
later and every row written before that still verifies. An account signing in
against an older or cheaper row has it rewritten at the current cost, and a
startup sweep rewrites any row still unsalted that nobody signs into.

### Changing a password

An account that already exists can be given a new one:

```bash
./gradlew :server.login:run --args="set-password NAME PASSWORD"
```

It revokes that account's remembered logins at the same time, because each of
those is proof of the password being replaced.

A password given on the command line is visible in `ps` while the command runs
and stays in the shell history afterwards, which is a poor place for one that
was just chosen to replace a password that got out. Write `-` instead and it is
read from standard input:

```bash
printf '%s' "$NEW_PASSWORD" | server.login set-password alice -
```

`create-user` takes `-` the same way.

This is the only remediation there is for a credential that got out, and it is
worth knowing when to reach for it. Any copy of the user table taken before the
column was salted holds the same value the wire carries, so it can still be
signed in with no matter how the live table is stored today. If such a backup
exists, destroy it, and rotate the accounts that were in it.

### What this does not protect against

Worth stating plainly, because the storage above does not cover it. The client
hashes the password and the server authenticates whoever presents that hash, so
the value on the wire is equivalent to the password itself. Hashing the table
protects the table; it does not change what the protocol accepts.

In practice that value is hard to come by. It crosses the wire inside an
ECDH session cipher, and the handshake that sets the session up is signed by a
root key the client pins, over the ephemeral point, the checksum size and the
client's own timestamp, so it cannot be downgraded or replayed from a recorded
session by anything short of the root private key.

What remains is a copy of the user table from before the column was salted.
Those rows are the wire value, so they can still be signed in with. Rotate the
accounts in any such backup and destroy it.

Closing the gap properly means the server never seeing a replayable value at
all, which is a password-authenticated key exchange rather than a hash on the
wire. That changes the client, the protocol and every stored row at once, so it
is a deliberate decision rather than a patch, and it is not made here.

### Server key

Both servers share one private key. A local build generates it, so development
needs no setup.

Released archives ship no keys. Generate a pair with
`./gradlew :keys:generateGame` and pass the private key to both servers through
`PLATREVAMP_GAME_PRIVATE_KEY` (the PEM) or `PLATREVAMP_GAME_PRIVATE_KEY_FILE` (a path
to it). Clients need a patched build carrying the matching public key.

## Running as a service

`./start-server.sh` and `./stop-server.sh` are for a checkout: they run the
servers out of `build/`, in the foreground of whoever typed the command. A
machine that hosts the game wants neither of those properties, so
`deploy/install.sh` installs the whole product under systemd instead — the two
servers into `/opt/platrevamp`, their configuration into `/etc/platrevamp/*.env` (from
`.env`, once; edit the installed copies afterwards), and the website through
`web/deploy.sh`.

```bash
sudo ./deploy/install.sh          # build, install, enable
sudo systemctl start platrevamp.target   # databases, login, game, website
sudo systemctl stop  platrevamp.target
systemctl status 'platrevamp-*'
journalctl -u platrevamp-game -f
```

`platrevamp.target` is the one handle: every service is `PartOf=` it, so the four
start and stop together, and it is `WantedBy=multi-user.target` so they come
back after a reboot. Each service restarts itself if it dies, and treats the
JVM's exit-on-SIGTERM as the clean exit it is — the earlier unit did not, which
left the website stopped and failed for hours with nothing to bring it back.

The databases are the exception on the way down. `platrevamp-db.service` starts the
two postgres containers and has no `ExecStop`, so stopping the target stops the
three servers and leaves the data running; `docker compose stop login-db game-db`
is how you mean it deliberately.

Where the target is installed, `./start-server.sh` and `./stop-server.sh` hand
over to it rather than starting a second copy that binds nothing.

## Website

`web/` is the public site: what PlatRevamp is, where to get the client, and a
registration form, because the login protocol has no registration packet and an
account has to come from somewhere. The pages are static and apache serves them;
`server.web` is a small service on loopback that apache proxies `/api/` to, and
it writes accounts through the same rules as `server.login create-user`.

```bash
sudo ./web/deploy.sh          # build, install under systemd, configure apache
./gradlew :server.web:run     # or just serve the whole thing on :8088 locally
```

TLS is Cloudflare's: the origin speaks plain HTTP on port 80 behind a proxied
DNS record. [`web/README.md`](web/README.md) covers the certificate, the origin
firewall and the domain.

## Releases

[release-please](https://github.com/googleapis/release-please) cuts releases from
the commit history. Pull requests are squash merged, so their titles become the
commit messages it reads and must follow
[Conventional Commits](https://www.conventionalcommits.org/). CI rejects titles
that do not.

`feat` bumps the minor version, `fix` the patch version. Below `1.0.0` a
breaking change bumps the minor version instead of jumping to `1.0.0`.

Every push to `master` opens or updates a release pull request. Merging it tags
the release and attaches the server archives. It also publishes a container
image per server, under the release version, its `major.minor` line and
`latest`:

```bash
docker pull ghcr.io/wize-logic/platrevamp-login:latest
docker pull ghcr.io/wize-logic/platrevamp-game:latest
```

Every push to `master` publishes a `dev` image alongside those, so `dev` is
always the current default branch rather than the last release. Each one also
gets a `sha-<short commit>` tag, which is what to pin when a build needs to stay
put. These are built from whatever was pushed and do not wait for the test suite,
so `dev` can be broken in a way `latest` is not.

```bash
docker pull ghcr.io/wize-logic/platrevamp-game:dev
```

`deploy/` holds a Compose stack per server, each with its own database, taking
the `dev` images by default. Copy `deploy/.env.example`, fill it in, and bring
the game side up first:

```bash
docker compose --env-file .env -f game.compose.yml up -d
docker compose --env-file .env -f login.compose.yml up -d
```

The private key is mounted as a Compose secret, so the file has to be readable
by uid 10001, which is what the servers run as. Only `2106` and `7777` are
published, and neither database is.

An image carries no keys and no `.env`, so pass the database settings, the
session secret, the private key and the game server address as environment
variables. Build one yourself with:

```bash
./gradlew :server.login:installDist
docker build -f server.login/Dockerfile -t platrevamp-login .
```

The version lives in `gradle.properties` and applies to every module, do not
edit it by hand.

## Wiki

The documentation wiki can be found [here](https://github.com/wize-logic/platrevamp/tree/main/docs).
Or you can navigate to it via the `docs` folder in this repository.

## Disclaimer
[PokeMMO](https://pokemmo.eu/) is not affiliated with this project in any way.
Hosting/Using a private server might be against the [PokeMMO ToS](https://pokemmo.com/tos/).
