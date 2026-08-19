#!/bin/sh
# script_cov_test.sh — SCRIPTS.md against the command set it claims to count.
#
# origin: engine | script_cov_test.sh — the 800/204 names it re-reads are
# ScriptCommand rows in the engine dispatch headers; the 78/800 baseline
# is pc/tests/script-coverage.txt
#
# SCRIPTS.md is the coverage number: how many of
# ScriptContext's primitives a seated Sinnoh script has actually called,
# how many the generated corpus calls, and how many of the engine field
# table the port's own suite has executed. Nothing compiles a word of
# those counts, so a seated script that starts calling say, or a new
# public method on ScriptContext, would leave the page reading as if
# the system were still one primitive deep.
#
# The survey reads this repository always. The engine half SKIPs when
# that checkout or its coverage baseline is absent; the rest never does.
#
# Usage: script_cov_test.sh <mmo-root> [engine-dir]
set -eu

ROOT=${1:?usage: script_cov_test.sh <mmo-root> [engine-dir]}
ENGINE=${2:-}

DOC="$ROOT/SCRIPTS.md"
SURVEY="$ROOT/tools/script_cov.py"
CTX="$ROOT/../server.game/src/main/kotlin/de/fiereu/platrevamp/server/game/script/ScriptContext.kt"

for f in "$DOC" "$SURVEY" "$CTX"; do
    if [ ! -f "$f" ]; then
        echo "script cov: SKIP (no $f)"
        exit 0
    fi
done

if ! command -v python3 >/dev/null 2>&1; then
    echo "script cov: SKIP (no python3)"
    exit 0
fi

fail=0
echo "the script-coverage page and the trees it describes agree:"

ok()  { echo "  ok   $1"; }
bad() { echo "  FAIL $1"; echo "       $2"; fail=1; }

eng_args=
if [ -n "$ENGINE" ]; then
    eng_args="--engine $ENGINE"
fi

# The trees parse, and a generated script only calls a public method.
if ! python3 "$SURVEY" --repo "$ROOT/.." --check $eng_args >/dev/null; then
    bad "the survey's own checks passed" "script_cov.py --check failed"
else
    ok "the survey's own checks passed"
fi

facts=$(python3 "$SURVEY" --repo "$ROOT/.." --facts $eng_args)
fact() { printf '%s\n' "$facts" | sed -n "s/^$1 //p"; }

page=$(tr '\n' ' ' < "$DOC" | tr -s ' ')

says() {
    what=$1
    shift
    for want in "$@"; do
        case "$page" in
        *"$want"*) ;;
        *)
            bad "$what" "SCRIPTS.md does not say: $want"
            return
            ;;
        esac
    done
    ok "$what"
}

prim=$(fact primitives)
used=$(fact generated_used)
seated=$(fact seated)
unused=$(fact unused)
files=$(fact generated_files)
objs=$(fact generated_scripts)
sinnoh=$(fact sinnoh_scripts)
seated_names=$(fact seated_names)
unused_names=$(fact unused_names)
hoenn=$(fact hoenn_used)
kanto=$(fact kanto_used)

says "the page publishes the primitive count" "**$prim**"
says "the page publishes seated coverage" "**$seated** of **$prim**"
says "the page publishes generated coverage" "**$used** of **$prim**"
# Each seated primitive by name, the way the unused ones are named below: one
# backticked list stopped being readable the moment a second one was seated.
oldifs=$IFS
IFS=,
set -- $seated_names
IFS=$oldifs
for name in "$@"; do
    says "the page names the seated primitive $name" "\`$name\`"
done
says "the page publishes the generated file and script counts" \
    "**$files**" "**$objs**"
says "the page publishes the seated Sinnoh script count" "**$sinnoh**"
says "the page publishes the Hoenn and Kanto depths" \
    "**$hoenn**" "**$kanto**"

# unused_names is a comma list in source order (trainerBattle,setDynamicWarp).
oldifs=$IFS
IFS=,
set -- $unused_names
IFS=$oldifs
for name in "$@"; do
    says "the page names the unused primitive $name" "\`$name\`"
done

# The corpus half: what the region's own bytecode asks for, and the price the
# page puts on each command it names. A count that moves and a page that does
# not is the whole failure this file exists to catch.
if [ -n "$(fact corpus_lines)" ]; then
    says "the page publishes the corpus size" \
        "**$(fact corpus_mnemonics)**" "**$(fact corpus_lines)**" \
        "**$(fact corpus_files)**"
    says "the page publishes the corpus distribution" \
        "**$(fact corpus_top30)%**" "**$(fact corpus_top60)%**" \
        "**$(fact corpus_top100)%**" "**$(fact corpus_top200)%**" \
        "**$(fact corpus_once)**"

    # corpus_cited is Name=count, comma separated, in the survey's own order.
    oldifs=$IFS
    IFS=,
    set -- $(fact corpus_cited)
    IFS=$oldifs
    for pair in "$@"; do
        name=${pair%%=*}
        count=${pair#*=}
        says "the page prices $name" "\`$name\`" "**$count**"
    done
else
    echo "  skip corpus half (no platinum script sources)"
fi

if [ -n "$(fact field_real)" ]; then
    says "the page publishes the engine field baseline" \
        "**$(fact field_baseline)**" "of **$(fact field_real)**"
    says "the page publishes the engine frontier baseline" \
        "**$(fact frontier_baseline)**" "of **$(fact frontier_real)**"
    says "the page publishes the field table width" \
        "**$(fact field_slots)**"
    says "the page publishes the field script count" \
        "**$(fact field_scripts)**"
else
    echo "  skip engine half (no scrcmd headers or coverage baseline)"
fi

if [ "$fail" -ne 0 ]; then
    echo "script cov: checks failed"
    exit 1
fi
echo "script cov: all checks passed"
