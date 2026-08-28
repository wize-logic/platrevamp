#!/usr/bin/env bash
#
# dev.sh -- put the APK on a device and watch it, from this checkout.
#
#   ./mmo/android/dev.sh build      # make the APK
#   ./mmo/android/dev.sh install    # build, then install it
#   ./mmo/android/dev.sh run        # install, launch, and follow the log
#   ./mmo/android/dev.sh log        # follow the log of whatever is running
#   ./mmo/android/dev.sh stop       # force-stop the app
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

case "${1:-run}" in
build)   cmd_build ;;
install) cmd_install ;;
run)     cmd_run ;;
log)     cmd_log ;;
stop)    cmd_stop ;;
*) echo "usage: dev.sh {build|install|run|log|stop}" >&2; exit 2 ;;
esac
