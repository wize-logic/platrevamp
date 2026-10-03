#!/usr/bin/env bash
#
# dev.sh -- put the APK on a device and watch it, from this checkout.
#
#   ./mmo/android/dev.sh build      # make the APK
#   ./mmo/android/dev.sh install    # build, then install it
#   ./mmo/android/dev.sh run        # install, launch, and follow the log
#   ./mmo/android/dev.sh log        # follow the log of whatever is running
#   ./mmo/android/dev.sh stop       # force-stop the app
#   ./mmo/android/dev.sh trace [SECS]  # Perfetto system trace: scheduling,
#                                      # CPU frequency, gfx/input, and
#                                      # SurfaceFlinger's frame timeline; open
#                                      # the file it names at ui.perfetto.dev
#   ./mmo/android/dev.sh hot [SECS]    # simpleperf CPU samples of the running
#                                      # game against the unstripped library;
#                                      # needs APK_DEBUGGABLE=1 dev.sh install
#
# trace and hot only record and send no input: they are for capturing a
# session the owner is playing. Results land in mmo/build/android/traces/.
#
# ADB IS ALLOWED TO BE A WINDOWS BINARY. Under WSL the only adb that sees the
# device is the one on the Windows side, and a Windows program cannot open a
# path under /home -- it can reach it over \\wsl.localhost, but that share is
# slow enough to matter for a 5 MB install. So an APK is copied to a staging
# directory on the Windows filesystem first and handed over by its Windows
# path. On a plain Linux host with a native adb, none of that happens.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
PKG=org.platrevamp.handheld
# The one Java class: NativeActivity subclassed to hear the document
# picker's answer. android.app.NativeActivity stopped existing here the day
# the cartridge started arriving through the system picker.
ACT=org.platrevamp.handheld.PlatRevampActivity
MK="$ROOT/mmo/Makefile.android"
APK="${APK:-$ROOT/mmo/build/android/platrevamp.apk}"

ADB="${ADB:-}"
if [ -z "$ADB" ]; then
    if command -v adb >/dev/null 2>&1; then
        ADB=adb
    elif [ -x /mnt/c/Users/"$USER"/platform-tools/adb.exe ]; then
        ADB=/mnt/c/Users/"$USER"/platform-tools/adb.exe
    else
        echo "dev.sh: no adb; set ADB=" >&2; exit 1
    fi
fi

# A Windows adb needs a Windows path. Stage, then say where it landed.
stage_apk() {
    case "$ADB" in
    *.exe)
        local dir=/mnt/c/Users/"$USER"/rg556-stage
        mkdir -p "$dir"
        cp -f "$APK" "$dir/platrevamp.apk"
        printf '%s' "C:\\Users\\$USER\\rg556-stage\\platrevamp.apk"
        ;;
    *)  printf '%s' "$APK" ;;
    esac
}

# THE PLAYABLE TARGET, NOT `apk`. A plain `make apk` pins the Makefile default
# address, 127.0.0.1, and on a device that is the DEVICE -- so the app dials
# itself, gets ECONNREFUSED, and the front door says the server refused the
# connection. It reads exactly like an outage and is not one. Worse, this
# function used to run on `install` and `run` as well, so a deliberately
# pinned build (`make apk-live`, or SERVER_HOST=... make apk) was rebuilt with
# the defaults on its way to the device and the pin was silently thrown away.
# APK_TARGET names another one for the rare local-server case.
cmd_build() { make -f "$MK" "${APK_TARGET:-apk-live}"; }

cmd_install() {
    cmd_build
    local path; path="$(stage_apk)"
    echo "installing $path"
    "$ADB" install -r -d "$path" || {
        echo "reinstall failed; removing and trying once more" >&2
        "$ADB" uninstall "$PKG" >/dev/null 2>&1 || true
        "$ADB" install "$path"
    }
}

cmd_stop() { "$ADB" shell am force-stop "$PKG"; }

cmd_run() {
    cmd_install
    "$ADB" shell am force-stop "$PKG" || true
    "$ADB" logcat -c || true
    "$ADB" shell am start -n "$PKG/$ACT"
    cmd_log
}

cmd_log() {
    "$ADB" logcat -v time platrevamp:V AndroidRuntime:E ActivityManager:I \
        DEBUG:V libc:E "*:S"
}

# A file for the device, by a path this side's adb can open: the Windows adb
# cannot read /home, so it goes through the stage like the APK.
stage_file() {  # stage_file LOCAL NAME -> prints the path to hand adb push
    case "$ADB" in
    *.exe)
        local dir=/mnt/c/Users/"$USER"/rg556-stage
        mkdir -p "$dir"
        cp -f "$1" "$dir/$2"
        printf '%s' "C:\\Users\\$USER\\rg556-stage\\$2"
        ;;
    *)  printf '%s' "$1" ;;
    esac
}
# And back: pull DEVICE_PATH to LOCAL.
pull_file() {
    case "$ADB" in
    *.exe)
        local dir=/mnt/c/Users/"$USER"/rg556-stage name
        name="$(basename "$2")"
        mkdir -p "$dir"
        "$ADB" pull "$1" "C:\\Users\\$USER\\rg556-stage\\$name" >/dev/null &&
            mv -f "$dir/$name" "$2"
        ;;
    *)  "$ADB" pull "$1" "$2" >/dev/null ;;
    esac
}

TRACES="$ROOT/mmo/build/android/traces"

# A system trace of whatever is on screen, for SECS. Perfetto ships on the
# device (Android 9+), so nothing is pushed; the config goes in on stdin.
cmd_trace() {
    local secs="${1:-20}" stamp dev out
    stamp="$(date +%Y%m%d-%H%M%S)"
    dev="/data/misc/perfetto-traces/platrevamp-$stamp.pftrace"
    out="$TRACES/platrevamp-$stamp.pftrace"
    mkdir -p "$TRACES"
    echo "tracing for ${secs}s"
    printf '%s\n' \
        'buffers: { size_kb: 131072 fill_policy: RING_BUFFER }' \
        'data_sources: { config { name: "linux.ftrace" ftrace_config {' \
        '  ftrace_events: "sched/sched_switch"' \
        '  ftrace_events: "sched/sched_wakeup"' \
        '  ftrace_events: "sched/sched_waking"' \
        '  ftrace_events: "power/cpu_frequency"' \
        '  ftrace_events: "power/cpu_idle"' \
        '  atrace_categories: "gfx"' \
        '  atrace_categories: "view"' \
        '  atrace_categories: "input"' \
        '  atrace_categories: "freq"' \
        "  atrace_apps: \"$PKG\"" \
        '} } }' \
        'data_sources: { config { name: "linux.process_stats" process_stats_config {' \
        '  scan_all_processes_on_start: true } } }' \
        'data_sources: { config { name: "android.surfaceflinger.frametimeline" } }' \
        "duration_ms: $((secs * 1000))" |
        "$ADB" shell perfetto --txt -c - -o "$dev" || exit 1
    pull_file "$dev" "$out" || { echo "dev.sh: could not pull $dev" >&2; exit 1; }
    "$ADB" shell rm -f "$dev" >/dev/null 2>&1 || true
    echo "$out"
    echo "open it at https://ui.perfetto.dev (Open trace file)"
}

# Where the CPU went inside the game, for SECS. simpleperf attaches with
# ptrace, which Android allows only into a debuggable package -- see
# APK_DEBUGGABLE in Makefile.android. The NDK's own simpleperf is pushed, so the
# device's version does not matter, and the report runs here against the
# unstripped library this tree built (the APK carries a stripped copy).
cmd_hot() {
    local secs="${1:-10}" stamp dev out ndk sp so abi
    ndk="${NDK:-$HOME/.local/opt/android-ndk-r27c}"
    so="$ROOT/mmo/build/android/fused/libpokeplatinum.so"
    abi="$("$ADB" shell getprop ro.product.cpu.abi | tr -d '\r')"
    case "$abi" in x86*) sp=x86 ;; *) sp=arm ;; esac
    if [ -z "$("$ADB" shell pidof "$PKG" | tr -d '\r')" ]; then
        echo "dev.sh: $PKG is not running -- start a session first" >&2; exit 1
    fi
    if ! "$ADB" shell run-as "$PKG" true >/dev/null 2>&1; then
        echo "dev.sh: $PKG is not debuggable; profile a build made with" >&2
        echo "        APK_DEBUGGABLE=1 ./mmo/android/dev.sh install" >&2
        exit 1
    fi
    stamp="$(date +%Y%m%d-%H%M%S)"
    dev="/data/local/tmp/platrevamp-$stamp.perf.data"
    out="$TRACES/platrevamp-$stamp.perf.data"
    mkdir -p "$TRACES"
    "$ADB" push "$(stage_file "$ndk/simpleperf/bin/android/$sp/simpleperf" simpleperf)" \
        /data/local/tmp/simpleperf >/dev/null || exit 1
    "$ADB" shell chmod 755 /data/local/tmp/simpleperf
    echo "sampling for ${secs}s"
    "$ADB" shell /data/local/tmp/simpleperf record --app "$PKG" \
        --duration "$secs" -g -o "$dev" || exit 1
    pull_file "$dev" "$out" || { echo "dev.sh: could not pull $dev" >&2; exit 1; }
    "$ADB" shell rm -f "$dev" >/dev/null 2>&1 || true
    echo "$out"
    # Symbols by build id: the library is mapped straight out of the APK
    # (extractNativeLibs is false), so no path on this side matches it, but
    # simpleperf also finds a binary through a build_id_list in the --symfs
    # directory, and the stripped copy in the APK keeps the unstripped one's
    # build id.
    local rep="$ndk/simpleperf/bin/linux/x86_64/simpleperf" symfs bid
    symfs="$TRACES/symfs"
    mkdir -p "$symfs"
    bid="$("$ndk/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-readelf" -n "$so" 2>/dev/null |
           awk '/Build ID/ { print $3; exit }')"
    if [ -n "$bid" ]; then
        ln -sf "$so" "$symfs/libpokeplatinum.so"
        printf '0x%s=libpokeplatinum.so\n' "$bid" > "$symfs/build_id_list"
    else
        echo "dev.sh: no build id in $so; the game's own frames stay unnamed" >&2
    fi
    # Per thread first -- the game thread is the one to read -- then per
    # function.
    "$rep" report -i "$out" --symfs "$symfs" --sort comm,tid -n --percent-limit 1 | head -25
    "$rep" report -i "$out" --symfs "$symfs" --sort dso,symbol -n --percent-limit 0.5 | head -60
}

case "${1:-run}" in
build)   cmd_build ;;
install) cmd_install ;;
run)     cmd_run ;;
log)     cmd_log ;;
stop)    cmd_stop ;;
trace)   shift; cmd_trace "$@" ;;
hot)     shift; cmd_hot "$@" ;;
*) echo "usage: dev.sh {build|install|run|log|stop|trace [SECS]|hot [SECS]}" >&2; exit 2 ;;
esac
