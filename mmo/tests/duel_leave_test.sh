#!/bin/sh
# duel_leave_test.sh — an opponent who leaves does not take your game with them.
#
# Two copies of the game open a duel and one of them is killed, which is what a
# dropped connection or a closed window is to the other. The one left has to get
# back to the field: not crash, and not sit in a battle nobody will ever end.
# The two sides take turns to leave, because one computes the fight and the
# other only draws it.
#
# The moments are the ones that went wrong. As the scene opens there is no battle
# yet for the notice to end; during the opening half of what the teardown frees
# does not exist; in the thick of it an animation is running; and at the command
# menu the menu itself is a task holding the battle.
#
# SKIPs without a fused build, a ROM or listening servers, on the same terms and
# with the same overrides as play_test.sh. Both characters need a monster that
# can fight and have to stand on the same map.
#
# Usage: duel_leave_test.sh <mmo-root> <build-dir> <engine-dir>
set -eu

ROOT=${1:?usage: duel_leave_test.sh <mmo-root> <build-dir> <engine-dir>}
BUILD=${2:?usage: duel_leave_test.sh <mmo-root> <build-dir> <engine-dir>}
ENGINE=${3:?usage: duel_leave_test.sh <mmo-root> <build-dir> <engine-dir>}

GAME="$BUILD/fused/pokeplatinum"
ROM="${PC_ROM:-$ENGINE/build/rom/pokeplatinum.us.nds}"
LOCAL_HOST=$(ip -4 -o addr show "$(ip -4 route show default 2>/dev/null | awk '{print $5; exit}')" scope global 2>/dev/null | awk '{split($4,a,"/"); print a[1]; exit}')
HOST="${PLATREVAMP_PLAY_HOST:-${LOCAL_HOST:-127.0.0.1}}"
PORT="${PLATREVAMP_PLAY_PORT:-2106}"
GAMEPORT="${PLATREVAMP_PLAY_GAMEPORT:-7778}"
export PLATREVAMP_SERVER="$HOST:$PORT"
export PLATREVAMP_GAMEPORT="$GAMEPORT"
USER_A="${PLATREVAMP_PLAY_USER:-test}"
PASS_A="${PLATREVAMP_PLAY_PASS:-test}"
USER_B="${PLATREVAMP_PLAY_USER2:-admin}"
PASS_B="${PLATREVAMP_PLAY_PASS2:-admin}"
CHAR_A="${PLATREVAMP_PLAY_CHAR:-PathA}"
CHAR_B="${PLATREVAMP_PLAY_CHAR2:-PathB}"

if [ ! -x "$GAME" ]; then
    echo "duel leave: SKIP (no fused build at $GAME)"
    exit 0
fi
if [ ! -f "$ROM" ]; then
    echo "duel leave: SKIP (no ROM at $ROM)"
    exit 0
fi

port_open() {
    bash -c "exec 3<>/dev/tcp/$1/$2" 2>/dev/null
}

for p in "$PORT" "$GAMEPORT"; do
    if ! port_open "$HOST" "$p"; then
        echo "duel leave: SKIP (nothing listening on $HOST:$p)"
        exit 0
    fi
done

tmp=$(mktemp -d)
a_pid=
b_pid=
stop() { # PID
    [ -n "$1" ] || return 0
    kill -9 "$1" 2>/dev/null || true
    wait "$1" 2>/dev/null || true
}
trap 'stop "$a_pid"; stop "$b_pid"; rm -rf "$tmp"' EXIT

fail=0
ok()  { echo "  ok   $1"; }
bad() { echo "  FAIL $1"; fail=1; }

# Two scripts of buttons, in frames. Both press A through the prompts that lead to
# the duel. `fight` keeps pressing it, which picks the first move every turn.
# `menu` stops before the fight opens, so the first command menu stays up. Late in
# both, the presses go back, across and in: a fainted monster has to be replaced,
# and A alone offers the fainted one for ever.
keys() { # FILE QUIET-FROM QUIET-TO CHOOSE-FROM
    awk -v q="$2" -v r="$3" -v c="$4" 'BEGIN {
        split("B B RIGHT A A A", choose, " ")
        for (t = 300; t < c; t += 40) {
            if (t >= q && t < r) continue
            printf "%d keys A\n%d keys none\n", t, t + 10
        }
        for (t = c; t < 60000; t += 60) {
            printf "%d keys %s\n%d keys none\n", t, choose[n++ % 6 + 1], t + 8
        }
    }' > "$1"
}
keys "$tmp/fight.keys" 0 0 4500
keys "$tmp/menu.keys" 900 3600 3600

seat() { # LOG USER PASS CHARACTER [CHALLENGE]
    env PC_ROM="$ROM" PC_SAVE=none PC_KEEP_ALIVE=1 PC_FRAMES=9000 \
        PC_INPUT="$tmp/$keys.keys" PLATREVAMP_SESSION=1 PLATREVAMP_USER="$2" \
        PLATREVAMP_PASS="$3" PLATREVAMP_CHARACTER="$4" \
        PLATREVAMP_DUEL="${5:-}" "$GAME" > "$1" 2>&1 &
}

await() { # SECONDS PID LOG TEXT
    _n=$(($1 * 5))
    while [ "$_n" -gt 0 ]; do
        grep -aq "$4" "$3" && return 0
        kill -0 "$2" 2>/dev/null || return 1
        sleep 0.2
        _n=$((_n - 1))
    done
    return 1
}

# A game with no window runs as fast as it can, so a moment of the fight is a
# frame count and not a time. This line is printed once every 300 frames.
beats() { # LOG
    grep -ac 'of the last 300 frames' "$1" || true
}

leave() { # WHO-LEAVES BEATS-INTO-THE-DUEL KEYS WHEN
    keys=$3
    seat "$tmp/b" "$USER_B" "$PASS_B" "$CHAR_B"
    b_pid=$!
    sleep 2
    seat "$tmp/a" "$USER_A" "$PASS_A" "$CHAR_A" "$CHAR_B"
    a_pid=$!
    if [ "$1" = challenger ]; then
        gone=$a_pid; left=$b_pid; log="$tmp/b"
    else
        gone=$b_pid; left=$a_pid; log="$tmp/a"
    fi
    if await 40 "$left" "$log" 'this client is net id'; then
        _at=$(($(beats "$log") + $2))
        while [ "$(beats "$log")" -lt "$_at" ] && kill -0 "$left" 2>/dev/null; do
            sleep 0.1
        done
        stop "$gone"
        if await 25 "$left" "$log" 'link battle ended' && sleep 3 \
            && kill -0 "$left" 2>/dev/null \
            && ! grep -aqE 'fatal signal|assertion failed' "$log"; then
            ok "the $1 leaves $4 and the other player is back in the field"
        else
            bad "the $1 leaves $4 and the other player is back in the field"
            grep -aE 'link battle|fatal signal|assertion failed' "$log" \
                | tail -5 | sed 's/^/       /'
        fi
    else
        bad "the two of them open a duel"
        grep -aE 'duel|battle|FAIL|disconnected' "$log" | tail -5 | sed 's/^/       /'
    fi
    stop "$a_pid"
    stop "$b_pid"
    a_pid=
    b_pid=
}

echo "an opponent who leaves does not take your game with them:"
leave challenger 0 menu "as the scene opens"
leave challenged 2 menu "during the opening"
leave challenger 8 fight "with the fight under way"
leave challenged 6 menu "with the command menu open"

if [ "$fail" -eq 0 ]; then
    echo "duel leave: all checks passed"
    exit 0
fi
echo "duel leave: FAILED"
exit 1
