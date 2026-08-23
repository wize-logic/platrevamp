#!/usr/bin/env bash
#
# mmo/dist.sh — both releases, as two zips, in one command.
#
# `make package` writes the release for the host you are standing on.  Handing
# the client to a person means both hosts, and it means two files that open the
# same way, so this builds the ELF tree and the mingw tree, packages each
# through package.sh -- same layout, same allowlist, same manifest, only the
# `.exe` suffix and the front door differ -- and writes:
#
#   build/dist/platrevamp-<version>-linux-x86_64.zip
#   build/dist/platrevamp-<version>-windows-x86.zip
#
# AND THEN IT OPENS THEM.  Three Windows hand-offs went out broken because the
# archive was written and never unpacked, so a zip is not finished here until it
# has been unpacked into a temporary directory, checked file by file against the
# MANIFEST inside it, and -- on the host that can run the programs -- started.
# What cannot be run here is still read: a PE that is not 32-bit x86, or a
# missing SDL2.dll, is a broken release whichever machine notices it.
#
# NO GAME DATA TRAVELS.  That is package.sh's rule and mmo/PACKAGE.md is the
# allowlist; this script adds no file to the folder and removes none.  Both
# archives are local builds.  Writing them is not publishing them.
#
#   mmo/dist.sh                    # build both, package both, check both
#   mmo/dist.sh --host windows     # just the one
#   mmo/dist.sh --no-build         # package the trees as they already stand
#   mmo/dist.sh --out DIR          # somewhere else (default: mmo/build/dist)
#   mmo/dist.sh --version V        # name them yourself (default: git describe)
#   mmo/dist.sh --jobs N           # make -j (default: as many as there are cpus)
#   mmo/dist.sh --keep             # leave the unpacked copies for a look
#   mmo/dist.sh --loopback         # allow a loopback windows build (see below)
#
# THE SERVER IS PART OF THE BUILD. These two archives dial one address, and
# there is no setting for it -- not in launcher.cfg, not on a command line, not
# in the environment. It is compiled in (obfuscated, mmo/src/endpoint.c) from:
#
#   SERVER_HOST=play.example.net SERVER_LOGIN_PORT=2106 mmo/dist.sh
#
# Unset, the Makefile's default is used, which in this tree is 127.0.0.1 -- a
# release nobody but this machine can play. dist.sh says so before it builds,
# and REFUSES the windows half outright, because on Windows loopback is the
# player's own machine and the servers here are in WSL: the zip would end every
# session at the login connect. --loopback is for the case where the servers
# really do run on the machine the .exe does.
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
HOSTS=(linux windows)
OUT="$ROOT/build/dist"
VERSION="${VERSION:-}"
BUILD=1
KEEP=0
LOOPBACK_OK=0
JOBS="$(nproc 2>/dev/null || echo 4)"

usage() { awk 'NR==1{next} /^#/{sub(/^# ?/,""); print; next} {exit}' "$0"; }

while [[ $# -gt 0 ]]; do
    case "$1" in
        --host)     HOSTS=("$2"); shift 2;;
        --out)      OUT="$2"; shift 2;;
        --version)  VERSION="$2"; shift 2;;
        --jobs|-j)  JOBS="$2"; shift 2;;
        --no-build) BUILD=0; shift;;
        --keep)     KEEP=1; shift;;
        --loopback) LOOPBACK_OK=1; shift;;
        -h|--help)  usage; exit 0;;
        *) printf 'dist: unknown option %s (try --help)\n' "$1" >&2; exit 2;;
    esac
done

for h in "${HOSTS[@]}"; do
    case "$h" in
        linux|windows) ;;
        *) printf 'dist: --host must be linux or windows, not %s\n' "$h" >&2; exit 2;;
    esac
done

# One version string across both archives, resolved once. Two `git describe`
# calls a minute apart can disagree (a commit lands between them), and a pair of
# releases whose names disagree is a pair nobody can tell came from one tree.
if [[ -z "$VERSION" ]]; then
    VERSION="$(git -C "$ROOT" describe --tags --always --dirty 2>/dev/null)"
    VERSION="${VERSION:-dev}"
fi

say()  { printf '\033[1mdist:\033[0m %s\n' "$1"; }
warn() { printf '\033[33mdist:\033[0m %s\n' "$1"; }
bad()  { printf '\033[31mdist:\033[0m %s\n' "$1" >&2; }

command -v zip   >/dev/null || { bad "no zip -- install it (apt install zip)";   exit 1; }
command -v unzip >/dev/null || { bad "no unzip -- the check unpacks what it writes"; exit 1; }

WORK="$(mktemp -d "${TMPDIR:-/tmp}/platrevamp-dist-XXXXXX")"
cleanup() { [[ "$KEEP" -eq 1 ]] || rm -rf "$WORK"; }
trap cleanup EXIT INT TERM

fails=0
ARCHIVES=()

# ---------------------------------------------------------------- building

# The programs a player is handed, per host. `fused` is the game and wants the
# engine checkout; the other three are ours alone. Named rather than left to a
# default goal, because a package missing one of them is refused by name later
# and the message should be about the build, not about the package.
# A release is pinned to its server. SERVER_SETTABLE=0 compiles the
# PLATREVAMP_SERVER / PLATREVAMP_GAMEPORT overrides out, so the programs in the zip
# dial the address they were built with and nothing else; SERVER_HOST and the
# two ports come from the environment here (mmo/Makefile holds the defaults, and
# this tree's default is a loopback server, which is a build for nobody else).
SERVER_HOST="${SERVER_HOST:-}"
SERVER_LOGIN_PORT="${SERVER_LOGIN_PORT:-}"
SERVER_GAME_PORT="${SERVER_GAME_PORT:-}"

pin_vars() {
    printf 'SERVER_SETTABLE=0'
    [[ -n "$SERVER_HOST" ]]       && printf ' SERVER_HOST=%s' "$SERVER_HOST"
    [[ -n "$SERVER_LOGIN_PORT" ]] && printf ' SERVER_LOGIN_PORT=%s' "$SERVER_LOGIN_PORT"
    [[ -n "$SERVER_GAME_PORT" ]]  && printf ' SERVER_GAME_PORT=%s' "$SERVER_GAME_PORT"
}

# The address a build actually pins: this script's environment when it carries
# one, and mmo/Makefile's default when it does not -- read from the Makefile
# rather than repeated here, so the two cannot drift apart.
pin_host() {
    if [[ -n "$SERVER_HOST" ]]; then
        printf '%s' "$SERVER_HOST"
    else
        sed -n 's/^SERVER_HOST  *?= *//p' "$ROOT/Makefile" | head -1
    fi
}

# An empty answer is "not known", not "loopback": a guard that fires on a
# reading it failed to take would refuse builds that are fine.
is_loopback() {  # is_loopback <host>
    case "$1" in
        127.*|localhost|localhost.*|::1|0.0.0.0) return 0;;
        *) return 1;;
    esac
}

# What the windows half would dial. With --no-build that is not this run's
# environment at all but the pin already sitting in the tree about to be zipped,
# which is the same broken hand-off by a quieter route.
windows_pin_host() {
    if [[ "$BUILD" -eq 1 ]]; then
        pin_host
    else
        sed -n 's/^#define PLATREVAMP_PIN_HOST  *"\(.*\)"$/\1/p' \
            "$ROOT/build/win/gen/endpoint_pin.h" 2>/dev/null | head -1
    fi
}

# The address on the interface that carries the default route -- the one a
# machine off this host reaches, and under WSL the one Windows reaches. A hint
# for the message below, not a decision: a real release wants a name.
reachable_hint() {
    local dev ip
    dev="$(ip -4 route show default 2>/dev/null | awk '{print $5; exit}')"
    ip="$(ip -4 -o addr show ${dev:+dev "$dev"} scope global 2>/dev/null |
              awk '{split($4,a,"/"); print a[1]; exit}')"
    printf '%s' "${ip:-play.example.net}"
}

build_host() {  # build_host <host>
    local pin
    read -r -a pin <<<"$(pin_vars)"
    case "$1" in
        linux)   make -C "$ROOT" -j"$JOBS" "${pin[@]}" all viewer launcher fused;;
        windows) make -C "$ROOT" -f Makefile.win -j"$JOBS" "${pin[@]}" programs fused;;
    esac
}

# ---------------------------------------------------------------- checking

# Every file in the folder, against the hashes the folder carries. A MANIFEST
# that agrees with a truncated copy of itself proves nothing, so this reads the
# unpacked tree, not the staged one the manifest was written from.
check_manifest() {  # check_manifest <unpacked dir>
    local dir="$1" out
    out="$(cd "$dir" && grep -E '^[0-9a-f]{64}  ' MANIFEST | sha256sum -c --quiet - 2>&1)"
    if [[ -n "$out" ]]; then
        bad "the unpacked tree does not match its own MANIFEST:"
        printf '%s\n' "$out" >&2
        return 1
    fi
    return 0
}

# What `file` says each program is. The two hosts disagree about everything
# except the answer to "is this 32-bit x86", which is the one thing that is not
# negotiable: the client's structs are the console's.
check_binaries() {  # check_binaries <unpacked dir> <host>
    local dir="$1" host="$2" exe="" want="ELF 32-bit" rc=0 f desc
    [[ "$host" == windows ]] && { exe=".exe"; want="PE32 executable"; }

    for f in pokeplatinum; do
        desc="$(file -b "$dir/bin/$f$exe")"
        case "$desc" in
            *"$want"*80386*) ;;
            *) bad "bin/$f$exe is not 32-bit x86: $desc"; rc=1;;
        esac
    done
    # The window and the front door are 64-bit ELF on Linux (the host's SDL2 is)
    # and 32-bit PE on Windows, so only their existence and their format are
    # worth asserting here.
    for f in platrevamp-view platrevamp-launch platrevamp-client; do
        desc="$(file -b "$dir/bin/$f$exe")"
        case "$desc" in
            ELF*|PE32*) ;;
            *) bad "bin/$f$exe is not a program: $desc"; rc=1;;
        esac
    done
    if [[ "$host" == windows && ! -f "$dir/bin/SDL2.dll" ]]; then
        bad "no bin/SDL2.dll -- the window does not open without it"
        rc=1
    fi
    return $rc
}

# Start the front door the way a person does, from the unpacked folder and with
# nothing else on the machine. `--help` is the whole session that does not need
# a display, a ROM or a server, and it is enough to catch the failures a release
# actually has: a front door that cannot find bin/, a launcher that will not
# load, a missing library.
#
# A Windows exe cannot run here. If wine is installed it is asked; if not, that
# is said out loud rather than passed over in silence, because "the checks
# passed" must never mean "the checks were skipped".
check_runs() {  # check_runs <unpacked dir> <host>
    local dir="$1" host="$2" out rc
    if [[ "$host" == linux ]]; then
        out="$(cd "$dir" && timeout 60 ./platrevamp --help 2>&1)"; rc=$?
    elif command -v wine >/dev/null 2>&1; then
        out="$(cd "$dir" && timeout 120 wine bin/platrevamp-launch.exe --help 2>&1)"; rc=$?
    else
        warn "  not run: no wine on this machine, so the .exe was read and not started"
        return 0
    fi
    if [[ $rc -ne 0 ]]; then
        bad "the front door exited $rc:"
        printf '%s\n' "$out" | head -5 >&2
        return 1
    fi
    case "$out" in
        *usage:*) return 0;;
        *) bad "the front door started but printed no usage:"; printf '%s\n' "$out" | head -5 >&2; return 1;;
    esac
}

check_archive() {  # check_archive <zip> <host>
    local ar="$1" host="$2" dir rc=0
    dir="$WORK/$host"
    rm -rf "$dir"; mkdir -p "$dir"
    unzip -qq "$ar" -d "$dir" || { bad "the zip does not unpack"; return 1; }

    local top
    top="$(find "$dir" -mindepth 1 -maxdepth 1 -type d | head -1)"
    [[ -d "$top" ]] || { bad "the zip has no folder in it"; return 1; }

    check_manifest "$top" || rc=1
    check_binaries "$top" "$host" || rc=1
    # An unpacked front door nobody can run is the failure that reads as "the
    # download is broken". zip keeps the mode bits in the external attributes,
    # which is exactly what this is here to prove is still true.
    local door="platrevamp"
    [[ "$host" == windows ]] && door="PlatRevamp.cmd"
    if [[ ! -f "$top/$door" ]]; then
        bad "no $door at the top of the folder"; rc=1
    elif [[ "$host" == linux && ! -x "$top/$door" ]]; then
        bad "$door unpacked without its execute bit"; rc=1
    fi
    check_runs "$top" "$host" || rc=1
    return $rc
}

# ---------------------------------------------------------------- the run

say "platrevamp $VERSION -> $OUT"
# Said out loud because it cannot be changed afterwards: a zip is a client for
# one server, and a release built with the tree's loopback default is a release
# nobody can play.
if [[ "$BUILD" -eq 1 ]]; then
    if [[ -n "$SERVER_HOST" ]]; then
        say "  server $SERVER_HOST (compiled in, no setting for it)"
    else
        say "  server: mmo/Makefile's SERVER_HOST -- set it here for a release"
    fi
fi

# Refused rather than warned about, because the failure it prevents does not
# look like this decision: the player gets "the target machine actively refused
# it" at the login connect, and SERVER_SETTABLE=0 has already compiled out every
# override that could rescue the zip. Windows only -- a loopback linux release
# dials the servers on the machine that unpacked it, which is this one -- and it
# reads the tree's own pin under --no-build, where this run compiles nothing.
if [[ "$LOOPBACK_OK" -eq 0 ]]; then
    for host in "${HOSTS[@]}"; do
        [[ "$host" == windows ]] || continue
        if is_loopback "$(windows_pin_host)"; then
            bad "the windows release would dial $(windows_pin_host), which on Windows is the"
            bad "player's own machine and not this one. Every session would end at the"
            bad "login connect, and a release has no override left to fix it with."
            bad "Pin the address a Windows client can reach:"
            bad "    SERVER_HOST=$(reachable_hint) mmo/dist.sh --host windows"
            bad "--loopback builds it anyway (the servers are on that machine)."
            exit 2
        fi
    done
fi

mkdir -p "$OUT" || exit 1

for host in "${HOSTS[@]}"; do
    say "--- $host"
    if [[ "$BUILD" -eq 1 ]]; then
        say "  building"
        if ! build_host "$host" >"$WORK/$host-build.log" 2>&1; then
            bad "the $host build failed -- last lines:"
            tail -25 "$WORK/$host-build.log" >&2
            fails=$((fails + 1))
            continue
        fi
    fi

    # Staged under the work directory, not under $OUT: both hosts stage a folder
    # of the same name, and a release directory left behind from the OTHER host
    # is exactly the sort of thing that gets handed over by mistake. What lands
    # in $OUT is the two zips and nothing else.
    say "  packaging"
    if ! "$ROOT/package.sh" --host "$host" --archive zip \
                            --out "$WORK/pkg-$host" --version "$VERSION"; then
        bad "the $host package was not written"
        fails=$((fails + 1))
        continue
    fi

    platform="linux-x86_64"
    [[ "$host" == windows ]] && platform="windows-x86"
    ar="$OUT/platrevamp-$VERSION-$platform.zip"
    mv -f "$WORK/pkg-$host/platrevamp-$VERSION-$platform.zip" "$ar" || {
        bad "the $host zip could not be moved to $OUT"
        fails=$((fails + 1))
        continue
    }

    say "  checking $(basename "$ar")"
    if check_archive "$ar" "$host"; then
        say "  ok"
        ARCHIVES+=("$ar")
    else
        fails=$((fails + 1))
    fi
done

printf '\n'
if [[ "${#ARCHIVES[@]}" -gt 0 ]]; then
    for ar in "${ARCHIVES[@]}"; do
        printf 'dist: %s (%s)\n' "$ar" "$(du -h "$ar" | cut -f1)"
    done
fi
[[ "$KEEP" -eq 1 ]] && say "unpacked copies left in $WORK"

if [[ "$fails" -gt 0 ]]; then
    bad "$fails of ${#HOSTS[@]} release(s) FAILED -- do not hand these over"
    exit 1
fi
say "${#ARCHIVES[@]} release(s) written, unpacked and checked."
say "The cartridge image is still the player's to supply; these are local builds."
