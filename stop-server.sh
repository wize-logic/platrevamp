#!/usr/bin/env bash
#
# Stop the login and game servers. The databases keep running unless asked,
# because starting them again is the slow part and they hold the accounts.
#
#   ./stop-server.sh                  # stop the two servers
#   ./stop-server.sh --db             # stop the database containers as well
#
# This stops the pair on the ports THIS checkout is configured for, which is
# what the counterpart to start-server.sh should do. For a server on some other
# port, or one left behind by a session that has ended, ./kill-servers.sh
# sweeps the whole machine instead.
#
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"

STOP_DB=0
[[ "${1:-}" == "--db" ]] && STOP_DB=1

LOGIN_PORT="${PLATREVAMP_LOGIN_PORT:-2106}"
LAUNCHER_CFG="${XDG_CONFIG_HOME:-$HOME/.config}/platrevamp/launcher.cfg"
cfg_port="$(awk '$1 == "gameport" { print $2 }' "$LAUNCHER_CFG" 2>/dev/null | tail -1)"
GAME_PORT="${PLATREVAMP_GAMEPORT:-${cfg_port:-7777}}"

say()  { printf '\033[1m[platrevamp]\033[0m %s\n' "$1"; }
warn() { printf '\033[33m[platrevamp]\033[0m %s\n' "$1"; }

listening() { ss -ltn 2>/dev/null | grep -q ":$1 "; }

# Under systemd, stopping the processes by hand only earns them a restart five
# seconds later, so stop the target instead. The databases keep running either
# way: platrevamp-db.service has no ExecStop, for the same reason this script
# leaves the containers alone unless asked.
if systemctl cat platrevamp.target &>/dev/null && [[ "${PLATREVAMP_IGNORE_SYSTEMD:-0}" != 1 ]]; then
    say "stopping platrevamp.target (login, game, website)"
    sudo systemctl stop platrevamp.target
    if [[ "$STOP_DB" -eq 1 ]]; then
        say "stopping the databases"
        docker compose stop login-db game-db >/dev/null || warn "the containers would not stop"
    fi
    exit 0
fi

# The gradle wrapper, then the server it launched. Matched on the exact task
# and main class so a compiling gradle daemon, and anything else on this
# machine, are left alone.
#
# `pkill -f` on its own is not "anything else is left alone", and that is worth
# stating because it cost a working session. -f matches the WHOLE command line
# of every process on the machine, so a plain `pkill -TERM -f ':server.game:run'`
# also kills anything that merely quotes that string -- a wrapper script, an
# editor holding the file, a long-running command that took the task name as an
# argument. They die mid-work with no message, which reads as a crash.
#
# The pattern is therefore a first pass and `comm` is the check: one of these
# servers is always a java process, and nothing that only carries the words in
# its arguments survives that test.
kill_servers() {
    local sig="$1" pat pid comm hit=0
    for pat in ':server.login:run' \
               ':server.game:run' \
               'de.fiereu.platrevamp.server.login.MainKt' \
               'de.fiereu.platrevamp.server.game.MainKt'; do
        for pid in $(pgrep -f "$pat" 2>/dev/null); do
            comm=$(cat "/proc/$pid/comm" 2>/dev/null) || continue
            [[ "$comm" == java ]] || continue
            kill "-$sig" "$pid" 2>/dev/null && hit=1
        done
    done
    return $(( ! hit ))
}

say "stopping the servers"
kill_servers TERM || true

for _ in $(seq 1 15); do
    listening "$LOGIN_PORT" || listening "$GAME_PORT" || break
    sleep 1
done

still=""
listening "$LOGIN_PORT" && still="$still $LOGIN_PORT"
listening "$GAME_PORT"  && still="$still $GAME_PORT"

if [[ -n "$still" ]]; then
    warn "still listening on$still, sending KILL"
    kill_servers KILL || true
    sleep 2
fi

if listening "$LOGIN_PORT" || listening "$GAME_PORT"; then
    warn "something is still holding a port:"
    ss -ltnp 2>/dev/null | grep -E ":($LOGIN_PORT|$GAME_PORT) " || true
else
    say "both servers are down"
fi

if [[ "$STOP_DB" -eq 1 ]]; then
    say "stopping the databases"
    docker compose stop login-db game-db >/dev/null || warn "the containers would not stop"
fi
