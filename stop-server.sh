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
cfg_port="$(awk '$1 == "gameport" { print $2 }' "$LAUNCHER_CFG" 2>/dev/null | tail -1 || true)"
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
# `pgrep -f` cannot ask this question, and that is worth stating because it cost
# a working session. -f matches the WHOLE command line of every process on the
# machine, so `pgrep -f ':server.game:run'` also finds anything that merely
# quotes that string -- a wrapper script, an editor holding the file, a long
# running command that took the task name as an argument. Signalled from here
# they die mid-work with no message, which reads as a crash.
#
# So the walk is over /proc and `comm` is the first test, the same way
# kill-servers.sh does it: one of these servers is always a java process, and
# nothing that only carries the words in its arguments gets past that line. The
# command line is then read from the process itself rather than from a pattern
# somebody else's arguments can satisfy.
kill_servers() {
    local sig="$1" d pid cmd hit=0
    for d in /proc/[0-9]*; do
        pid=${d#/proc/}
        [[ "$(cat "$d/comm" 2>/dev/null)" == java ]] || continue
        cmd=$(tr '\0' '\n' < "$d/cmdline" 2>/dev/null) || continue
        case "$cmd" in
            # Spared first, so a daemon is spared even if a task name has found
            # its way into its arguments. A daemon never holds a port.
            *org.gradle.launcher.daemon.bootstrap.GradleDaemon*) continue ;;
            *org.jetbrains.kotlin.daemon.KotlinCompileDaemon*)   continue ;;
        esac
        case "$cmd" in
            *de.fiereu.platrevamp.server.login.MainKt*|\
            *de.fiereu.platrevamp.server.game.MainKt*|\
            *gradle-wrapper.jar*:server.login:run*|\
            *gradle-wrapper.jar*:server.game:run*)
                kill "-$sig" "$pid" 2>/dev/null && hit=1 ;;
        esac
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
