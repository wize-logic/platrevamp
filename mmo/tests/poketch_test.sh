#!/bin/sh
# poketch_test.sh — the second screen is still the engine's device.
#
# origin: engine | poketch_test.sh — the rectangle it re-reads is
# POKETCH_SCREEN_MIN/MAX and POKETCH_SCREEN_TILE_OFFSET_* in the engine
# headers; the roster names are generated/poketch_apps.txt; the hook is
# the call in PoketchSystem_InitApp
#
# 11.7 seated the device and shipped no suite because the screen was the
# claim. Eleven apps later the numbers can drift without a build noticing:
# the hook hunk still applies while the call is gone, the window is no
# longer the engine's four constants, the roster walks a different order,
# or someone "tidies" the HUD so draw_labels, compose, the walking log,
# the keyboard and the NET: line all share one field gate.
#
# limits_test.sh is the model: read the numbers back out of the mod source
# so ENGINE_LIMITS.md and the code cannot disagree quietly. The static
# half never SKIPs. The engine constants SKIP without a checkout. The
# applied-source hook and the dumped frame SKIP without a fused build
# and a ROM.
#
# Usage: poketch_test.sh <mmo-root> [build-dir] [engine-dir]
set -eu

ROOT=${1:?usage: poketch_test.sh <mmo-root> [build-dir] [engine-dir]}
BUILD=${2:-}
ENGINE=${3:-}

APP_H="$ROOT/mods/platrevamp/src/platrevamp_poketch_app.h"
APP_C="$ROOT/mods/platrevamp/src/platrevamp_poketch_app.c"
POK="$ROOT/mods/platrevamp/src/platrevamp_poketch.c"
CHAT="$ROOT/mods/platrevamp/src/platrevamp_chat.c"
BOOT="$ROOT/mods/platrevamp/src/platrevamp_boot.c"
PATCH="$ROOT/mods/platrevamp/patches/src/applications/poketch/poketch_system.c.patch"
LIMITS="$ROOT/ENGINE_LIMITS.md"

for f in "$APP_H" "$APP_C" "$POK" "$CHAT" "$BOOT" "$PATCH" "$LIMITS"; do
    if [ ! -f "$f" ]; then
        echo "poketch: SKIP (no $f)"
        exit 0
    fi
done

fail=0
ok()  { echo "  ok   $1"; }
bad() { echo "  FAIL $1"; echo "       $2"; fail=1; }

echo "the Poketch is still the engine's device:"

defined() {
    sed -n "s/^#define $2[[:space:]]\{1,\}\([^[:space:]]\{1,\}\).*/\1/p" "$1" | head -1
}

has() {
    if grep -Fq "$2" "$3"; then
        ok "$1"
    else
        bad "$1" "$3 does not contain: $2"
    fi
}

# The page is prose and wraps where it likes, so match against it as one
# line with runs of whitespace squeezed: a sentence that reflows is not
# a drift.
flat=$(tr '\n' ' ' < "$LIMITS" | tr -s ' ')

says() {
    if printf '%s\n' "$flat" | grep -Fq "$2"; then
        ok "$1"
    else
        bad "$1" "ENGINE_LIMITS.md does not say: $2"
    fi
}

# ---------------------------------------------------------------- hook
# patchcheck covers the hunk. This covers the call: take is invoked on
# the PoketchSystem that is about to run currAppInit, not somewhere else.

has "the patch still calls platrevamp_poketch_take on the system" \
    "platrevamp_poketch_take(poketchSys);" "$PATCH"
has "the patch still calls take before currAppInit" \
    "poketchSys->currAppInit" "$PATCH"
has "take still lives in the mod" \
    "void platrevamp_poketch_take(PoketchSystem *poketchSys)" "$POK"

take_line=$(grep -n 'platrevamp_poketch_take(poketchSys);' "$PATCH" | head -1 | cut -d: -f1)
init_line=$(grep -n 'poketchSys->currAppInit' "$PATCH" | head -1 | cut -d: -f1)
if [ -n "$take_line" ] && [ -n "$init_line" ] && [ "$take_line" -lt "$init_line" ]; then
    ok "the hunk still places take before currAppInit"
else
    bad "the hunk still places take before currAppInit" \
        "take line ${take_line:-?} vs currAppInit line ${init_line:-?}"
fi

# ---------------------------------------------------------------- geometry
win_x=$(defined "$APP_H" PLATREVAMP_POKETCH_WIN_X)
win_y=$(defined "$APP_H" PLATREVAMP_POKETCH_WIN_Y)
win_w=$(defined "$APP_H" PLATREVAMP_POKETCH_WIN_W)
win_h=$(defined "$APP_H" PLATREVAMP_POKETCH_WIN_H)
layer=$(defined "$APP_H" PLATREVAMP_POKETCH_LAYER)
fg=$(defined "$APP_H" PLATREVAMP_POKETCH_TEXT_FG)
shadow=$(defined "$APP_H" PLATREVAMP_POKETCH_TEXT_SHADOW)
bg=$(defined "$APP_H" PLATREVAMP_POKETCH_TEXT_BG)
rows=$(defined "$APP_H" PLATREVAMP_POKETCH_ROWS)
body=$(defined "$APP_H" PLATREVAMP_POKETCH_BODY_ROWS)
cols=$(defined "$APP_H" PLATREVAMP_POKETCH_COLS)
pitch=$(defined "$APP_H" PLATREVAMP_POKETCH_LINE_PX)

if [ -n "$win_x" ] && [ -n "$win_y" ] && [ -n "$win_w" ] && [ -n "$win_h" ]; then
    ok "the template still names a window (${win_x}, ${win_y}) ${win_w}x${win_h}"
else
    bad "the template still names a window" "$APP_H is missing WIN_X/Y/W/H"
fi

has "the template still opens that window on the named layer" \
    "Window_Add(app->bgConfig, &app->window, PLATREVAMP_POKETCH_LAYER," "$APP_C"
has "the template still owns SUB_2 only" \
    "PLATREVAMP_POKETCH_LAYER BG_LAYER_SUB_2" "$APP_H"
has "the compile-time asserts still pin the window to the engine screen" \
    "POKETCH_SCREEN_MAX_X - POKETCH_SCREEN_MIN_X + 1" "$APP_C"
has "the compile-time asserts still pin the origin to the tile offset" \
    "POKETCH_SCREEN_TILE_OFFSET_X != PLATREVAMP_POKETCH_WIN_X" "$APP_C"

says "the limits page still publishes the window tiles" \
     "tile ($win_x, $win_y) ${win_w}x${win_h}"
says "the limits page still publishes the text colour" \
     "TEXT_COLOR($fg, $shadow, $bg)"
says "the limits page still publishes ten rows at the compiled pitch" \
     "Ten rows at a $pitch px pitch"
says "the limits page still says the apps own SUB_2 only" \
     "BG_LAYER_SUB_2"

# ---------------------------------------------------------------- roster
# Cycle order is app-id order. sRoster is that walk; take re-points each id.

roster=$(awk '
    /static const enum PoketchAppID sRoster\[\] = \{/ { on=1; next }
    on && /};/ { exit }
    on {
        gsub(/^[ \t]+|,/, "");
        if ($0 != "") print
    }
' "$POK")

want_roster="POKETCH_APPID_DIGITALWATCH
POKETCH_APPID_CALCULATOR
POKETCH_APPID_MEMOPAD
POKETCH_APPID_PEDOMETER
POKETCH_APPID_PARTYSTATUS
POKETCH_APPID_FRIENDSHIPCHECKER"

if [ "$roster" = "$want_roster" ]; then
    ok "sRoster is still 0-5 in id order"
else
    bad "sRoster is still 0-5 in id order" "got:
$roster"
fi

has "take still re-points the watch at the chat log" \
    "PoketchSystem_SetAppFunctions(platrevamp_chat_poketch_new, platrevamp_poketch_app_exit)" "$POK"
has "take still re-points the calculator at friends" \
    "PoketchSystem_SetAppFunctions(platrevamp_friends_poketch_new, platrevamp_poketch_app_exit)" "$POK"
has "take still re-points the memo pad at the guild" \
    "PoketchSystem_SetAppFunctions(platrevamp_guild_poketch_new, platrevamp_poketch_app_exit)" "$POK"
has "take still re-points the pedometer at who is on this map" \
    "PoketchSystem_SetAppFunctions(platrevamp_map_poketch_new, platrevamp_poketch_app_exit)" "$POK"
has "take still re-points party status at the server party" \
    "PoketchSystem_SetAppFunctions(platrevamp_party_poketch_new, platrevamp_poketch_app_exit)" "$POK"
has "take still re-points the friendship checker at the connection" \
    "PoketchSystem_SetAppFunctions(platrevamp_net_poketch_new, platrevamp_poketch_app_exit)" "$POK"

says "the limits page still publishes the roster as 0-5" \
     "stock ids **0, 1, 2, 3, 4, 5**"

# ---------------------------------------------------------------- not uniform
# The end state is deliberate. draw_labels is untouched. Compose still
# paints the upper strip. Only the walking log, draw_osk and the NET:
# line are gated to no-field.

# An unconditional call is four spaces, the same indent as pc_gpu2d_render.
# Wrapping it in if (!chat_device_up()) would indent it further or put the
# if on the same line.
if grep -qx '    draw_labels(frame);' "$BOOT"; then
    ok "draw_labels is still not field-gated"
else
    bad "draw_labels is still not field-gated" \
        "$BOOT no longer calls draw_labels(frame) unconditionally"
fi

# The function itself must not have grown a device check either.
# First line of the definition through the closing brace at column 0.
labels_body=$(awk '
    /^static void draw_labels\(uint64_t frame\)$/ { on=1 }
    on { print; if (/^}$/) exit }
' "$BOOT")
case "$labels_body" in
*chat_device_up*|*Poketch*)
    bad "draw_labels itself is still not a Poketch gate" \
        "the function now mentions the device"
    ;;
*)
    if [ -n "$labels_body" ]; then
        ok "draw_labels itself is still not a Poketch gate"
    else
        bad "draw_labels itself is still not a Poketch gate" \
            "could not read the function"
    fi
    ;;
esac

has "compose still decides the strip from mmo_chatwin_composing" \
    "upper = mmo_chatwin_composing(w);" "$CHAT"
has "the walking log is still the only chat branch gated to the device" \
    "if (!upper && chat_on_device())" "$CHAT"
has "compose still paints the upper engine" \
    "upper ? pc_video_upper_engine()" "$CHAT"
has "compose still tells the player the strip is the log" \
    "ENTER SENDS  START CLOSES" "$CHAT"

has "draw_osk is still gated off while the device owns compose" \
    "mmo_chatwin_composing(&g_chat) && !chat_device_up()" "$BOOT"

has "the NET: line is still gated to no-field" \
    'if (g_client != NULL && g_started && g_hud_on && !chat_device_up()) {' "$BOOT"
has "that gate is still the one that paints NET:" \
    '"NET: "' "$BOOT"

says "the limits page still names this check" \
     "tests/poketch_test.sh"

# ---------------------------------------------------------------- engine constants
if [ -n "$ENGINE" ] && [ -d "$ENGINE" ]; then
    SYS_H="$ENGINE/include/applications/poketch/poketch_system.h"
    GFX_H="$ENGINE/include/applications/poketch/poketch_graphics.h"
    APPS_TXT="$ENGINE/generated/poketch_apps.txt"
    if [ ! -f "$SYS_H" ] || [ ! -f "$GFX_H" ]; then
        echo "  skip engine half (no poketch_system.h / poketch_graphics.h)"
    else
        min_x=$(defined "$SYS_H" POKETCH_SCREEN_MIN_X)
        max_x=$(defined "$SYS_H" POKETCH_SCREEN_MAX_X)
        min_y=$(defined "$SYS_H" POKETCH_SCREEN_MIN_Y)
        max_y=$(defined "$SYS_H" POKETCH_SCREEN_MAX_Y)
        tile_x=$(defined "$GFX_H" POKETCH_SCREEN_TILE_OFFSET_X)
        tile_y=$(defined "$GFX_H" POKETCH_SCREEN_TILE_OFFSET_Y)

        pix_w=$((max_x - min_x + 1))
        pix_h=$((max_y - min_y + 1))
        tile_w=$((pix_w / 8))
        tile_h=$((pix_h / 8))

        if [ "$win_x" = "$tile_x" ] && [ "$win_y" = "$tile_y" ]; then
            ok "the window origin is still the engine tile offset ($tile_x, $tile_y)"
        else
            bad "the window origin is still the engine tile offset" \
                "mod ($win_x, $win_y) vs engine ($tile_x, $tile_y)"
        fi
        if [ "$win_w" = "$tile_w" ] && [ "$win_h" = "$tile_h" ]; then
            ok "the window size is still the engine screen in tiles (${tile_w}x${tile_h})"
        else
            bad "the window size is still the engine screen in tiles" \
                "mod ${win_w}x${win_h} vs engine ${tile_w}x${tile_h} (pixel ${pix_w}x${pix_h})"
        fi

        says "the limits page still publishes the engine pixel rect" \
             "pixel ($min_x, $min_y) ${pix_w}x${pix_h}"
    fi

    if [ -f "$APPS_TXT" ]; then
        engine_six=$(sed -n '1,6p' "$APPS_TXT")
        if [ "$engine_six" = "$want_roster" ]; then
            ok "the engine enum still numbers those six ids 0-5"
        else
            bad "the engine enum still numbers those six ids 0-5" \
                "generated/poketch_apps.txt starts:
$engine_six"
        fi
    else
        echo "  skip engine roster (no generated/poketch_apps.txt)"
    fi
else
    echo "  skip engine half (no checkout)"
fi

# ---------------------------------------------------------------- a frame
FUSED=
if [ -n "$BUILD" ]; then
    FUSED="$BUILD/fused/pokeplatinum"
fi
ROM=
if [ -n "$ENGINE" ]; then
    ROM="${PC_ROM:-$ENGINE/build/rom/pokeplatinum.us.nds}"
fi

if [ -z "$BUILD" ] || [ ! -x "$FUSED" ]; then
    echo "  skip fused half (no fused build: run \`make -C mmo fused\`)"
elif [ -z "$ROM" ] || [ ! -f "$ROM" ]; then
    echo "  skip fused half (no ROM under ${ENGINE:-?})"
else
    APPLIED="$BUILD/fused/obj/game/src/applications/poketch/poketch_system.o.mod-platrevamp-patches.c"
    if [ ! -f "$APPLIED" ]; then
        APPLIED="$BUILD/fused/obj/game/src/applications/poketch/poketch_system.o.patched.c"
    fi
    if [ ! -f "$APPLIED" ]; then
        bad "the fused tree still has the applied InitApp" \
            "no poketch_system.o.mod-platrevamp-patches.c under $BUILD/fused"
    else
        has "the applied InitApp still calls take on that system" \
            "platrevamp_poketch_take(poketchSys);" "$APPLIED"
        applied_take=$(grep -n 'platrevamp_poketch_take(poketchSys);' "$APPLIED" | head -1 | cut -d: -f1)
        applied_init=$(grep -n 'poketchSys->currAppInit' "$APPLIED" | head -1 | cut -d: -f1)
        if [ -n "$applied_take" ] && [ -n "$applied_init" ] \
                && [ "$applied_take" -lt "$applied_init" ]; then
            ok "the applied InitApp still calls take before currAppInit"
        else
            bad "the applied InitApp still calls take before currAppInit" \
                "take line ${applied_take:-?} vs currAppInit line ${applied_init:-?}"
        fi
    fi

    tmp=$(mktemp -d)
    trap 'rm -rf "$tmp"' EXIT

    boot() { # LOG DIR [VAR=VALUE ...]
        _log=$1; shift
        _dir=$1; shift
        env "$@" \
            PC_ROM="$ROM" PC_SAVE="$tmp/run.sav" PC_FRAMES=200 PC_PACE=0 \
            PC_DUMP_FRAMES="$_dir" PC_DUMP_FROM=200 \
            "$FUSED" > "$_log" 2>&1 && echo 0 || echo $?
    }

    digest200() {
        awk '$1=="000200"{print $NF}' "$1/frames.txt" 2>/dev/null
    }

    rc=$(boot "$tmp/chat.log" "$tmp/chat" \
            PLATREVAMP_SERVER=127.0.0.1:1 PLATREVAMP_BOOT_WORLD=1)
    chat_dig=$(digest200 "$tmp/chat")
    if [ "$rc" -ne 0 ]; then
        bad "a BOOT_WORLD boot still returns (exit $rc)" \
            "$(sed -n '$p' "$tmp/chat.log")"
    elif grep -q 'poketch take chat (0)' "$tmp/chat.log" \
            && grep -q 'poketch app started (0)' "$tmp/chat.log" \
            && grep -q 'poketch chat ready' "$tmp/chat.log" \
            && grep -q 'poketch roster 0,1,2,3,4,5' "$tmp/chat.log" \
            && grep -q 'poketch cycle 1,2,3,4,5,0' "$tmp/chat.log"; then
        ok "BOOT_WORLD still takes chat on id 0 and registers 0-5"
    else
        bad "BOOT_WORLD still takes chat on id 0 and registers 0-5" \
            "$(grep -E 'poketch' "$tmp/chat.log" || true)"
    fi
    if [ -n "$chat_dig" ] && [ "$chat_dig" != "-" ] \
            && [ -f "$tmp/chat/frame-000200.png" ]; then
        ok "BOOT_WORLD still dumps frame 200 of the chat app"
    else
        bad "BOOT_WORLD still dumps frame 200 of the chat app" \
            "digest '$chat_dig'"
    fi

    rc=$(boot "$tmp/party.log" "$tmp/party" \
            PLATREVAMP_SERVER=127.0.0.1:1 PLATREVAMP_BOOT_WORLD=1 \
            PLATREVAMP_POKETCH=party)
    party_dig=$(digest200 "$tmp/party")
    if [ "$rc" -ne 0 ]; then
        bad "PLATREVAMP_POKETCH=party still returns (exit $rc)" \
            "$(sed -n '$p' "$tmp/party.log")"
    elif grep -q 'poketch take party (4)' "$tmp/party.log" \
            && grep -q 'poketch app started (4)' "$tmp/party.log" \
            && grep -q 'poketch party ready' "$tmp/party.log"; then
        ok "PLATREVAMP_POKETCH=party still takes the glance on id 4"
    else
        bad "PLATREVAMP_POKETCH=party still takes the glance on id 4" \
            "$(grep -E 'poketch' "$tmp/party.log" || true)"
    fi
    if [ -n "$party_dig" ] && [ "$party_dig" != "-" ] \
            && [ -f "$tmp/party/frame-000200.png" ]; then
        ok "PLATREVAMP_POKETCH=party still dumps frame 200"
    else
        bad "PLATREVAMP_POKETCH=party still dumps frame 200" \
            "digest '$party_dig'"
    fi
    if [ -n "$chat_dig" ] && [ -n "$party_dig" ] \
            && [ "$chat_dig" != "-" ] && [ "$party_dig" != "-" ] \
            && [ "$chat_dig" != "$party_dig" ]; then
        ok "the two apps still paint different frames"
    else
        bad "the two apps still paint different frames" \
            "chat '$chat_dig' party '$party_dig'"
    fi
fi

if [ "$fail" -ne 0 ]; then
    echo "poketch: FAILED"
    exit 1
fi
echo "poketch: all checks passed"
