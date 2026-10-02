#!/bin/sh
# playthrough_test.sh — the Sinnoh mainline, without a person. RETIRED.
#
# This walked the story with the headless client, which has no engine and
# therefore no script VM: every scene it reached came from the server's
# Kotlin corpus. That corpus was deleted on 2026-08-20 when the client's
# own VM became the thing that runs a cutscene (mmo/docs/DIVERGENCE.md, "who
# runs a cutscene"), so this client can no longer reach a single gate and
# the test SKIPs rather than reporting a front of zero.
#
# It is kept, not deleted, because the gap it leaves is real and worth
# naming: **there is no automated walk of the story any more.** Replacing
# it means driving the FUSED client instead — a ROM, PC_INPUT keypad
# script and strided frame dumps, the way mmo/docs/PLAY.md describes — and
# asserting on what the engine draws rather than on what a server sends.
# The gate list below is the specification for that replacement.
#
# play_test.sh is create / join / walk / sight / chat. This was the same
# SKIP discipline over the story: each named gate asserted against a
# scratch game, the furthest one reached printed as the front, and a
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

# No --host on the client any more: the address is compiled in. A build from
# this tree still reads these two so the suite can aim at a local server.
export PLATREVAMP_SERVER="$HOST:$PORT"
export PLATREVAMP_GAMEPORT="$GAMEPORT"
USER="${PLATREVAMP_PLAY_USER:-admin}"
PASS="${PLATREVAMP_PLAY_PASS:-admin}"
CHAR="${PLATREVAMP_PLAY_CHAR:-Sinnoh}"

# The corpus this drove is gone. Nothing below can pass, and a red suite
# would say the story broke rather than that the thing measuring it did.
echo "playthrough: SKIP (the server script corpus it walked was deleted on"
echo "            2026-08-20; the story is the fused client's now and needs"
echo "            a fused-client walk -- see the header of this file)"
exit 0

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

out=$("$CLIENT" playthrough \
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
