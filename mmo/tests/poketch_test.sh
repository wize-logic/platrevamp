#!/bin/sh
# poketch_test.sh — the poketch mods are gone, and stay gone.
#
# The six platrevamp apps that used to be re-pointed onto the stock roster
# (chat on the watch, friends on the calculator, and the rest) were removed
# with the app-template framework and the PoketchSystem_InitApp hook patch;
# the window's UI layer (mmo/UI.md) is where those screens live now. What
# remains is one arrangement this suite pins so it cannot rot quietly:
#
#   1. the guest still ENABLES the vanilla device — a running PoketchSystem
#      is how the hud page can say lower=poketch at all;
#   2. no mod source seats an app on it, and no hook patch exists to;
#   3. the window HIDES the second screen whenever the guest says the
#      Poketch would be on it — draws nothing there, stops growing the
#      band for its pen, and publishes no touch onto the hidden screen.
#
# boot_test.sh holds the runtime half (a BOOT_WORLD log says "vanilla apps"
# and never "poketch take"); this file reads the sources, so it never SKIPs.
#
# Usage: poketch_test.sh <mmo-root> [build-dir] [engine-dir]
set -eu

ROOT=${1:?usage: poketch_test.sh <mmo-root> [build-dir] [engine-dir]}

POK="$ROOT/mods/platrevamp/src/platrevamp_poketch.c"
VIEW="$ROOT/viewer/viewer.c"

fail=0
ok()  { echo "  ok   $1"; }
bad() { echo "  FAIL $1"; echo "       $2"; fail=1; }

echo "the poketch mods are gone, the hide remains:"

if [ -f "$POK" ] && grep -q 'Poketch_Enable' "$POK" \
        && grep -q 'SystemFlag_ClearPoketchHidden' "$POK"; then
    ok "the guest still enables the vanilla device"
else
    bad "the guest still enables the vanilla device" \
        "platrevamp_poketch.c must keep Poketch_Enable + ClearPoketchHidden"
fi

if ! grep -rq 'PoketchSystem_SetAppFunctions' "$ROOT/mods/platrevamp/src"; then
    ok "no mod source seats an app on the device"
else
    bad "no mod source seats an app on the device" \
        "$(grep -rl 'PoketchSystem_SetAppFunctions' "$ROOT/mods/platrevamp/src")"
fi

if [ ! -e "$ROOT/mods/platrevamp/patches/src/applications/poketch/poketch_system.c.patch" ]; then
    ok "the PoketchSystem_InitApp hook patch is gone"
else
    bad "the PoketchSystem_InitApp hook patch is gone" \
        "the patch would re-point apps nothing provides any more"
fi

if ! grep -rq 'PLATREVAMP_POKETCH' "$ROOT/mods/platrevamp/src" "$ROOT/src"; then
    ok "the app-select env is gone with the apps"
else
    bad "the app-select env is gone with the apps" \
        "$(grep -rln 'PLATREVAMP_POKETCH' "$ROOT/mods/platrevamp/src" "$ROOT/src")"
fi

if grep -q 'viewer_hides_second' "$VIEW" \
        && grep -A 8 'static void viewer_blit_guest' "$VIEW" \
           | grep -q 'viewer_hides_second'; then
    ok "the window draws no second screen while the guest would show the Poketch"
else
    bad "the window draws no second screen while the guest would show the Poketch" \
        "viewer_blit_guest must stand down on viewer_hides_second"
fi

if grep -q 'touch_wanted && !viewer_hides_second' "$VIEW"; then
    ok "a hidden screen never grows the band for its pen"
else
    bad "a hidden screen never grows the band for its pen" \
        "the sec ramp must gate touch_wanted on the screen being visible"
fi

[ "$fail" -eq 0 ] && echo "poketch: ok" || echo "poketch: FAIL"
exit "$fail"
