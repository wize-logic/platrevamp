#!/bin/sh
# windev_test.sh — windows/dev.sh, as far as a machine without Windows can see.
#
# dev.sh only does anything on a WSL host with a Windows side, so what is
# checked here is what can rot without one:
#
#   1. IT PARSES. bash -n over dev.sh, and the two helpers it hands to other
#      programs (etwhot.py to python, start.ps1 is checked for its one load-
#      bearing line below).
#   2. EVERY VERB IS DOCUMENTED, AND EVERY DOCUMENTED VERB EXISTS. The usage
#      header is the manual; a verb added to the dispatcher and not to the
#      header is one nobody finds, and the reverse is a manual that lies.
#   3. NOTHING STARTS A PROGRAM THROUGH Start-Process WITH ITS OUTPUT
#      REDIRECTED. That path hands the program every inheritable handle
#      PowerShell holds, interop's stdout pipe among them, and the caller then
#      waits for the program to exit -- a `run` that never returns. start.ps1
#      exists to pass the log files alone (PROC_THREAD_ATTRIBUTE_HANDLE_LIST).
#   4. WINDOWS.md POINTS AT IT, so the page a person reads first names the tool.
#
# Usage: windev_test.sh <mmo-root>
set -eu

ROOT=${1:?usage: windev_test.sh <mmo-root>}
DEV="$ROOT/windows/dev.sh"
fail=0
bad() { printf 'windev: FAIL %s\n' "$*"; fail=1; }

bash -n "$DEV" || bad "dev.sh does not parse"
python3 -c 'import ast, sys; ast.parse(open(sys.argv[1]).read())' "$ROOT/windows/etwhot.py" ||
    bad "etwhot.py does not parse"

# The dispatcher's verbs: lines of the form `    name)   cmd_...` in the final case.
verbs=$(sed -n '/^case "\$verb" in/,/^esac/p' "$DEV" |
        sed -n 's/^ *\([a-z][a-z]*\)) *cmd_.*/\1/p' | sort -u)
# The header's verbs: `#   ./mmo/windows/dev.sh VERB ...`.
documented=$(sed -n '1,/^set -uo pipefail/p' "$DEV" |
             sed -n 's|^#   \./mmo/windows/dev\.sh \([a-z][a-z]*\).*|\1|p' | sort -u)
[ -n "$verbs" ] || bad "found no verbs in the dispatcher"
for v in $verbs; do
    printf '%s\n' "$documented" | grep -qx "$v" || bad "verb '$v' is not in the usage header"
done
for v in $documented; do
    printf '%s\n' "$verbs" | grep -qx "$v" || bad "the header documents '$v', which the dispatcher does not have"
done

if grep -n 'Start-Process' "$DEV" | grep -q 'RedirectStandard'; then
    bad "dev.sh starts a program with Start-Process -RedirectStandard* (use start.ps1)"
fi
grep -q '0x20002' "$ROOT/windows/start.ps1" ||
    bad "start.ps1 no longer restricts inheritance to the log files (PROC_THREAD_ATTRIBUTE_HANDLE_LIST)"

grep -q 'windows/dev.sh' "$ROOT/docs/WINDOWS.md" || bad "docs/WINDOWS.md does not name windows/dev.sh"

[ "$fail" -eq 0 ] || exit 1
printf 'windev: ok (%s verbs, all documented)\n' "$(printf '%s\n' "$verbs" | wc -l | tr -d ' ')"
