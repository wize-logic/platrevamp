#!/usr/bin/env bash
#
# Start the databases, the login server and the game server for local play.
# Safe to run twice: anything already listening is left alone.
#
#   ./start-server.sh                 # start everything that is not up
#   PLATREVAMP_GAMEPORT=7777 ./start-server.sh
#
# "Everything" includes the website, because the front page's status panel and
# the registration form are the only way a player gets an account, and until
# now nothing but web/deploy.sh ever started it.
#
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"

LOGIN_PORT="${PLATREVAMP_LOGIN_PORT:-2106}"

# WHERE THE GAME SERVER LISTENS IS NOT A LOCAL PREFERENCE. Every client is
# told an address by the LOGIN server, and what the login server says is
# .env's GAME_SERVER_PORT -- so that is the port the game server has to bind,
# or the one place a client looks is the one place nothing is.
#
# This used to default to the local launcher's `gameport` instead, which is
# the config of one machine's own client and says nothing about what anybody
# is told. With no such line it fell through to 7777 while .env advertised
# 7778, so a plain `./start-server.sh` came up refusing every client on the
# machine and both halves logged success. Cost a play session on 2026-09-01,
# twice, and had been papered over that morning with a one-off
# PLATREVAMP_GAMEPORT= in front of the command.
#
# Read out of .env rather than sourced, because .env is sourced later and
# only for the game server's own environment.
LAUNCHER_CFG="${XDG_CONFIG_HOME:-$HOME/.config}/platrevamp/launcher.cfg"
cfg_port="$(awk '$1 == "gameport" { print $2 }' "$LAUNCHER_CFG" 2>/dev/null | tail -1)"
env_port="$(awk -F= '$1 == "GAME_SERVER_PORT" { gsub(/[^0-9]/, "", $2); print $2 }' \
    .env 2>/dev/null | tail -1)"
GAME_PORT="${PLATREVAMP_GAMEPORT:-${env_port:-${cfg_port:-7777}}}"

# LISTEN ON IPv4 AS WELL AS IPv6, or a Windows client cannot reach this at all.
#
# A JVM's wildcard bind is the IPv6 one, and on Linux that still accepts IPv4
# through the v4-mapped address -- so everything inside WSL connects and looks
# right. What does not is the WSL relay: it mirrors the family it sees, so
# Windows gets a listener on ::1 and NOTHING on 127.0.0.1, and every client
# built from this tree dials the IPv4 literal (mmo/Makefile's SERVER_HOST).
# The symptom from the far end is "the target machine actively refused it",
# which reads as the server being down while it is plainly up and while a
# client on this side joins it happily. Measured 2026-09-01, after the owner
# had restarted twice.
IPV4_STACK="-Djava.net.preferIPv4Stack=true"

JAVA_HOME="${JAVA_HOME:-$HOME/.jdks/jdk-25.0.4+7}"
LOG_DIR="${PLATREVAMP_LOG_DIR:-/tmp}"
LOGIN_LOG="$LOG_DIR/platrevamp-login-server.log"
GAME_LOG="$LOG_DIR/platrevamp-game-server.log"
WAIT_SECS="${PLATREVAMP_WAIT_SECS:-120}"

say()  { printf '\033[1m[platrevamp]\033[0m %s\n' "$1"; }
warn() { printf '\033[33m[platrevamp]\033[0m %s\n' "$1"; }
die()  { printf '\033[31m[platrevamp]\033[0m %s\n' "$1" >&2; exit 1; }

listening() { ss -ltn 2>/dev/null | grep -q ":$1 "; }

# A machine that has had deploy/install.sh run on it keeps the servers under
# systemd, where they restart on their own and come back after a reboot. Two
# ways to start the same servers is one way too many -- the second one binds
# nothing and reads like the first has failed -- so hand over rather than
# racing it for the ports.
if systemctl cat platrevamp.target &>/dev/null && [[ "${PLATREVAMP_IGNORE_SYSTEMD:-0}" != 1 ]]; then
    say "this machine runs PlatRevamp under systemd"
    say "starting platrevamp.target (databases, login, game, website)"
    sudo systemctl start platrevamp.target
    systemctl --no-pager --lines=0 status 'platrevamp-*' | grep -E '^(●|×|\s+Active)' || true
    say "stop with ./stop-server.sh, or sudo systemctl stop platrevamp.target"
    exit 0
fi

[[ -f .env ]] || die ".env not found. It holds the local database and key settings."

# Both servers refuse to start on the session secret this repository ships with, because a public
# secret is a signing key anybody can use to mint a join ticket for any account. A desk does not
# need a real one, so say so here rather than making every checkout set one before it can play.
if [[ -z "${PLATREVAMP_SESSION_SECRET:-}" ]]; then
  export PLATREVAMP_ALLOW_DEV_SECRET=1
fi
[[ -x "$JAVA_HOME/bin/java" ]] || die "No JDK at $JAVA_HOME. Set JAVA_HOME to a JDK 25."
command -v docker &>/dev/null || die "docker not found; the databases run in containers."
export JAVA_HOME
export PATH="$JAVA_HOME/bin:$PATH"

java_ver="$("$JAVA_HOME/bin/java" -version 2>&1 | head -1)"
case "$java_ver" in
    *'"25'*) ;;
    *) warn "JAVA_HOME looks like $java_ver, not a JDK 25. Carrying on." ;;
esac

say "databases"
docker compose up -d login-db game-db >/dev/null || die "the database containers would not start"

if listening "$LOGIN_PORT"; then
    say "login server already listening on $LOGIN_PORT"
else
    say "starting login server on $LOGIN_PORT (log: $LOGIN_LOG)"
    # The login server takes its own copy of this in server.login/build.gradle.kts,
    # because it runs under gradle's `run` task -- which forwards a fixed list of
    # variables, no JVM arguments, and whose fork inherits the daemon's
    # environment rather than this line's.
    ./gradlew :server.login:run </dev/null >"$LOGIN_LOG" 2>&1 &
fi

# The game server runs from its installed distribution rather than the gradle
# run task, because that is the only one of the two that takes a port: the
# port lives in application.conf with no environment override, and the run
# task forwards a fixed list of variables that does not include it. The
# generated start script passes JAVA_OPTS through to the server itself, where
# -Dserver.port wins over the packaged default.
if listening "$GAME_PORT"; then
    say "game server already listening on $GAME_PORT"
else
    say "building the game server distribution"
    ./gradlew :server.game:installDist </dev/null >"$GAME_LOG" 2>&1 \
        || { tail -20 "$GAME_LOG"; die "the game server would not build"; }

    # The database settings and the session secret come from .env; the signing
    # key is left blank there, so point at the one in the tree.
    set -a
    # shellcheck disable=SC1091
    . ./.env
    set +a
    : "${PLATREVAMP_GAME_PRIVATE_KEY_FILE:=$PWD/server.game/src/main/resources/game.private.pem}"
    export PLATREVAMP_GAME_PRIVATE_KEY_FILE

    say "starting game server on $GAME_PORT (log: $GAME_LOG)"
    JAVA_OPTS="-Dserver.port=$GAME_PORT $IPV4_STACK" \
        ./server.game/build/install/server.game/bin/server.game \
        </dev/null >>"$GAME_LOG" 2>&1 &
fi

# The website. It is the one process that answers /api/register and /api/status,
# so a server pair without it has no way to make an account and no online count.
# Installed, it is a systemd service; in a checkout it is the installed
# distribution run in the foreground. Either way, skip it if the port is taken.
WEB_PORT="${PLATREVAMP_WEB_PORT:-8088}"
WEB_LOG="$LOG_DIR/platrevamp-web-server.log"
start_website() {
    if listening "$WEB_PORT"; then
        say "website already listening on $WEB_PORT"
        return 0
    fi
    if systemctl list-unit-files platrevamp-web.service &>/dev/null &&
       systemctl cat platrevamp-web.service &>/dev/null; then
        say "starting the website (systemd: platrevamp-web)"
        sudo -n systemctl start platrevamp-web 2>/dev/null ||
            warn "could not start platrevamp-web; run: sudo systemctl start platrevamp-web"
        return 0
    fi
    if [[ -x ./server.web/build/install/server.web/bin/server.web ]]; then
        say "starting the website on $WEB_PORT (log: $WEB_LOG)"
        PLATREVAMP_WEB_PORT="$WEB_PORT" PLATREVAMP_WEB_ROOT="${PLATREVAMP_WEB_ROOT:-$PWD/web/public}" \
            ./server.web/build/install/server.web/bin/server.web \
            </dev/null >"$WEB_LOG" 2>&1 &
    else
        warn "no website: build it with ./gradlew :server.web:installDist, or install it with sudo ./web/deploy.sh"
    fi
}
start_website

say "waiting for both to accept connections"
deadline=$((SECONDS + WAIT_SECS))
while (( SECONDS < deadline )); do
    if listening "$LOGIN_PORT" && listening "$GAME_PORT"; then
        say "login on $LOGIN_PORT, game on $GAME_PORT — ready"
        listening "$WEB_PORT" && say "website on $WEB_PORT" ||
            warn "the website is not on $WEB_PORT; registration and the online count are down"
        say "play with ./play.sh, stop with ./stop-server.sh"
        exit 0
    fi
    sleep 2
done

warn "still not up after ${WAIT_SECS}s. Last lines of each log:"
for l in "$LOGIN_LOG" "$GAME_LOG"; do
    printf '\n--- %s\n' "$l"
    tail -15 "$l" 2>/dev/null || echo "(no log)"
done
exit 1
