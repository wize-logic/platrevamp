#!/bin/sh
# playthrough_test.sh — the Sinnoh mainline, without a person.
#
# play_test.sh is create / join / walk / sight / chat. This is the same
# SKIP discipline over the story: each named gate is asserted against a
# scratch game, the furthest one reached is printed as the front, and a
# machine without that game is not a red suite.
#
# Default listeners are 127.0.0.1:2106 and game 7778 — never the shared
# 7777. The run uses admin's seeded Sinnoh character so /story can jump.
# Override with PLATREVAMP_PLAY_HOST / _PORT / _GAMEPORT / _USER / _PASS /
# _CHAR.
#
# Usage: playthrough_test.sh <mmo-root> <build-dir>
set -eu

ROOT=${1:?usage: playthrough_test.sh <mmo-root> <build-dir>}
BUILD=${2:?usage: playthrough_test.sh <mmo-root> <build-dir>}

CLIENT="${PLATREVAMP_PLAY_CLIENT:-$BUILD/platrevamp-client}"
HOST="${PLATREVAMP_PLAY_HOST:-127.0.0.1}"
PORT="${PLATREVAMP_PLAY_PORT:-2106}"
GAMEPORT="${PLATREVAMP_PLAY_GAMEPORT:-7778}"
USER="${PLATREVAMP_PLAY_USER:-admin}"
PASS="${PLATREVAMP_PLAY_PASS:-admin}"
CHAR="${PLATREVAMP_PLAY_CHAR:-Sinnoh}"

if [ ! -x "$CLIENT" ]; then
    echo "playthrough: SKIP (no client at $CLIENT)"
    exit 0
fi

# A TCP port is reachable — bash's /dev/tcp, so no nc dependency. The
# same probe play_test.sh uses.
port_open() {
    bash -c "exec 3<>/dev/tcp/$1/$2" 2>/dev/null
}

if ! port_open "$HOST" "$PORT"; then
    echo "playthrough: SKIP (no login on $HOST:$PORT)"
    exit 0
fi
if ! port_open "$HOST" "$GAMEPORT"; then
    echo "playthrough: SKIP (no game on $HOST:$GAMEPORT — stand one up on 7778; see PLAY.md)"
    exit 0
fi

echo "the playthrough still works without a person:"

out=$("$CLIENT" playthrough --host "$HOST" --port "$PORT" --gameport "$GAMEPORT" \
    --user "$USER" --pass "$PASS" --character "$CHAR" 2>&1) || rc=$?
rc=${rc:-0}

printf '%s\n' "$out" | sed 's/^/       /'

if [ "$rc" -eq 0 ] \
    && printf '%s\n' "$out" | grep -q 'playthrough: all .* gates passed'; then
    echo "playthrough: all checks passed"
    exit 0
fi
echo "playthrough: FAILED"
exit 1
