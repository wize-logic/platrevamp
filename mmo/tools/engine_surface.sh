#!/bin/sh
# engine_surface.sh — the second half of the engine contract.
#
# ENGINE_COMMIT says which engine revision the fused build was verified against.
# That is a claim about 803,592 lines of C, and between the pinned commit and
# the engine's HEAD today sit 43 commits touching 6,080 files -- a diff nobody
# is going to read, so nobody reads any of it, and the drift banner becomes
# wallpaper. Almost none of those files can affect this client.
#
# ENGINE_SURFACE is the part that can: every engine path the fused build depends
# on by CONTENT rather than by name, with the hash it had when the pin was last
# verified. Then "the engine moved" turns into "three of the thirty-eight files
# you depend on moved, here they are, here are the commits" -- which is a review
# that fits in a run.
#
# Two hashing rules, because there are two kinds of dependency:
#
#   * a file we PATCH is hashed as what our patch is handed -- after
#     strip_asm.py and after the engine's own pc/patches diff
#     (engine_pipeline.sh). That is the surface our hunks' context lives on, and
#     it folds in changes to those two steps as well.
#   * everything else -- headers our mod sources include, the stub list, the
#     engine Makefile whose MODS/EXTRA_OBJS hooks the fused build rides on -- is
#     hashed as its bytes.
#
# This is deliberately NOT the same question as `patchcheck`. patchcheck asks
# whether our hunks still land on exact context, and fails when they do not.
# This asks whether anything we depend on changed AT ALL, including well away
# from a hunk: an early return added above our hook, a constant renamed in a
# header, a heap id renumbered. Those keep every hunk exact and can still change
# what the client does.
#
#   engine_surface.sh [--engine DIR] [--root DIR] [--manifest FILE]
#                     [--commit-file FILE] --check
#   engine_surface.sh [...] --update
#
# --check  exit 0 when every entry matches and the manifest covers everything it
#          should; exit 1 otherwise, naming each one. SKIPs (exit 0) with no
#          engine checkout.
# --update the pin bump's one write. Reads the engine's committed HEAD, writes
#          it to ENGINE_COMMIT, and rewrites the manifest from the engine as it
#          stands now, adding any patched file or newly included engine header
#          that is missing. Refuses a mid-edit engine: a sha names a commit,
#          and a tree with uncommitted changes is not one. Nothing here is
#          typed by hand -- the sha is read out of git, so the two files cannot
#          disagree and a mistyped tail cannot be recorded. Run it only after
#          the bump is verified (`make -C mmo pin` runs the gates first): the
#          files' whole value is that they record a state something verified.
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
. "$root/tools/engine_pipeline.sh"

engine=${ENGINE:-$(cd "$(dirname "$0")/../.." && pwd)/engine}
manifest=$root/ENGINE_SURFACE
commit_file=
mode=

while [ $# -gt 0 ]; do
    case $1 in
    --engine) engine=$2; shift 2 ;;
    --root) root=$2; shift 2 ;;
    --manifest) manifest=$2; shift 2 ;;
    --commit-file) commit_file=$2; shift 2 ;;
    --check) mode=check; shift ;;
    --update) mode=update; shift ;;
    *) echo "engine_surface: unknown argument $1" >&2; exit 2 ;;
    esac
done

if [ -z "$mode" ]; then
    echo "engine_surface: one of --check or --update is required" >&2
    exit 2
fi
# The engine's git history is the decompilation's. In this repo engine/ is the
# port with the decompilation linked in (tools/engine_overlay.py), so its git
# answers are PlatRevamp's; ask the checkout engine/src really lives in instead.
egit() {
    _eg=$engine
    if [ -L "$engine/src" ]; then _eg=$(cd "$engine/src" && pwd -P)/..; fi
    git -C "$_eg" "$@"
}

# --root can move after the default was computed, so resolve this late.
[ -n "$commit_file" ] || commit_file=$root/ENGINE_COMMIT

if [ ! -d "$engine/include" ]; then
    echo "pincheck: SKIP (no engine checkout at $engine)"
    exit 0
fi

patches=$root/mods/platrevamp/patches
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT INT TERM

# The pin, parsed the same way the Makefile parses it, so the two never disagree
# about which commit is claimed.
pin=$(grep -vE '^[[:space:]]*(#|$)' "$commit_file" 2>/dev/null | head -1 | tr -d '[:space:]' || true)

# Hash one engine path as the fused build consumes it. Prints the hash, or
# "GONE" if the engine no longer has the file, or "BASE-GONE" if the engine's
# own diff for it stopped applying.
surface_hash() {
    _sh_file=$1
    if [ ! -f "$engine/$_sh_file" ]; then
        echo GONE
        return
    fi
    if [ ! -f "$patches/$_sh_file.patch" ]; then
        sha256sum <"$engine/$_sh_file" | cut -d' ' -f1
        return
    fi
    rm -rf "$tmp/w"
    mkdir -p "$tmp/w/$(dirname "$_sh_file")"
    cp "$engine/$_sh_file" "$tmp/w/$_sh_file"
    if ! engine_pipeline_prepare "$engine" "$_sh_file" "$tmp/w"; then
        echo BASE-GONE
        return
    fi
    sha256sum <"$tmp/w/$_sh_file" | cut -d' ' -f1
}

# What the manifest must cover, derived rather than remembered.
#
#   * every file we patch -- a patch nobody hashes is the case this exists for
#   * every engine header a mod source includes and that resolves under
#     $ENGINE/include. An include that resolves nowhere is reported, not
#     ignored: generated/movement_actions.h is real and is built into
#     build/pc/geninclude, so no committed path can stand for it.
#
#   * three build-pipeline inputs that are not source at all: pc/Makefile, whose
#     MODS_DIR / MODS / EXTRA_OBJS hooks are the whole mechanism the fused build
#     rides on; pc/stubs.list, where a symbol appearing or vanishing decides
#     whether a dropped object still links; and tools/armrec/strip_asm.py, the
#     first step every patch is cut through.
#
#   * the runtime content door: pc_modfs.c / pc_modfs.h, the NARC hook, the
#     MapHeader_Lookup overlay, and the extra-prop load. The fused play path
#     forwards PC_MODS / PC_MODS_DIR into these; a pin that does not include
#     them is a pin that cannot serve a package.
required_paths() {
    # The port itself (pc/, tools/armrec/ ...) is tracked beside the client in
    # this repo, so a change there and the client change that needs it are one
    # commit and nothing about them can drift. What can drift is the
    # decompilation under it, and that is all the manifest covers.
    echo "src/narc.c"
    echo "src/map_header.c"
    echo "src/overlay005/area_data.c"
    echo "src/overlay005/map_prop_material_shape.c"
    find "$patches" -name '*.patch' | sed "s|^$patches/||; s|\.patch$||" |
        grep -vE '^(pc|3ds|tools/(armrec|nitromdl))/' || true
    for src in "$root"/mods/platrevamp/src/*.c; do
        [ -f "$src" ] || continue
        sed -n 's|^#include "\([^"]*\)".*|\1|p' "$src"
    done | sort -u | while read -r inc; do
        case $inc in
        ../*) continue ;;
        esac
        if [ -f "$engine/include/$inc" ]; then echo "include/$inc"; fi
    done
    true
}

unresolved_includes() {
    for src in "$root"/mods/platrevamp/src/*.c; do
        [ -f "$src" ] || continue
        sed -n 's|^#include "\([^"]*\)".*|\1|p' "$src"
    done | sort -u | while read -r inc; do
        case $inc in
        ../*) continue ;;
        esac
        if [ -f "$engine/include/$inc" ]; then continue; fi
        # The pc/ layer's own headers live beside the host code, not in include/.
        if [ -n "$(find "$engine/pc" -name "$(basename "$inc")" -print -quit 2>/dev/null)" ]; then
            continue
        fi
        echo "$inc"
    done
    true
}

manifest_paths() {
    [ -f "$manifest" ] || return 0
    grep -vE '^[[:space:]]*(#|$)' "$manifest" | awk '{ print $2 }' | not_port
}

# The port's own paths, which this repo tracks and so never pins (see
# required_paths). Filtered from both lists so an older manifest sheds them.
not_port() {
    grep -vE '^(pc|3ds|tools/(armrec|nitromdl))/|^tools/jsoncnv/convert\.py$|^tools/meson\.build$' || true
}

if [ "$mode" = update ]; then
    head=$(egit rev-parse HEAD 2>/dev/null || true)
    if [ -z "$head" ]; then
        echo "engine_surface: the engine at $engine has no git HEAD to pin" >&2
        exit 1
    fi
    dirty=$(egit status --porcelain --untracked-files=no -- . 2>/dev/null | wc -l)
    if [ "$dirty" -gt 0 ]; then
        echo "engine_surface: the engine checkout is MID-EDIT ($dirty uncommitted file(s))." >&2
        echo "  A pin names a commit; what this build was verified against is not one." >&2
        echo "  Commit or stash the engine's work, then pin." >&2
        exit 1
    fi
    pin=$head
    { manifest_paths; required_paths; } | sort -u >"$tmp/paths"
    {
        echo "# Engine paths this client depends on by content, and the hash each had"
        echo "# when mmo/ENGINE_COMMIT was last verified. Written together with that"
        echo "# file by \`make -C mmo pin\` (tools/engine_surface.sh --update), checked"
        echo "# by \`make -C mmo pincheck\`. The policy this file serves -- when the pin"
        echo "# moves at all, and what a bump has to prove -- is mmo/mods/platrevamp/README.md."
        echo "#"
        echo "# A path we patch is hashed as what the compile hands our patch (after"
        echo "# strip_asm.py and the engine's own pc/patches diff); everything else is"
        echo "# hashed as its bytes. Do not edit by hand: a hash nobody computed is"
        echo "# worse than no hash, because it reads as verified."
        echo "#"
        echo "# pin: $pin"
        echo ""
        while read -r p; do
            [ -n "$p" ] || continue
            h=$(surface_hash "$p")
            # Never record a non-hash. "GONE" written into the manifest would go
            # on matching a file that is still missing, for ever, and read as a
            # verified line every time.
            case $h in
            GONE | BASE-GONE)
                echo "engine_surface: refusing to record $p -- $h" >&2
                echo "REFUSED"
                continue
                ;;
            esac
            printf '%s  %s\n' "$h" "$p"
        done <"$tmp/paths"
    } >"$tmp/manifest"
    if grep -q '^REFUSED$' "$tmp/manifest"; then
        echo "engine_surface: manifest not written -- resolve the paths above first" >&2
        exit 1
    fi
    mv "$tmp/manifest" "$manifest"
    {
        echo "# The pokeplatinum pc/ engine commit the fused build was last verified against."
        echo "# Written by \`make -C mmo pin\` (tools/engine_surface.sh --update), which reads"
        echo "# the engine's HEAD and writes this sha and mmo/ENGINE_SURFACE together. Do not"
        echo "# edit by hand. \`make -C mmo enginecheck\` compares \$ENGINE_DIR's HEAD to it;"
        echo "# \`make -C mmo pincheck\` compares the surface. What a bump has to prove first:"
        echo "# mmo/mods/platrevamp/README.md, \"When the pin moves\". The history of every bump"
        echo "# is this file's git log."
        echo "$pin"
    } >"$commit_file"
    n=$(grep -cvE '^[[:space:]]*(#|$)' "$manifest" || true)
    echo "pincheck: pinned $(echo "$pin" | cut -c1-10) -- wrote $commit_file and $manifest ($n paths)"
    exit 0
fi

# --check
if [ ! -f "$manifest" ]; then
    echo "pincheck: FAIL -- no manifest at $manifest (create it with --update)"
    exit 1
fi

bad=0
changed=0
n=0

# A bump that moved ENGINE_COMMIT and left the manifest alone is the failure this
# catches: every hash below would then still match, and would be describing a
# commit nobody claimed. Cheap, and it cannot be got right by accident.
stamped=$(sed -n 's|^#[[:space:]]*pin:[[:space:]]*||p' "$manifest" | head -1 | tr -d '[:space:]')
if [ -n "$pin" ] && [ "$stamped" != "$pin" ]; then
    bad=1
    echo "  the manifest was written for a different pin than ENGINE_COMMIT names:"
    echo "        manifest: ${stamped:-none}"
    echo "        pin:      $pin"
    echo "        Re-verify the fused build, then engine_surface.sh --update."
fi

grep -vE '^[[:space:]]*(#|$)' "$manifest" >"$tmp/entries" || true
while read -r want path; do
    [ -n "$path" ] || continue
    n=$((n + 1))
    got=$(surface_hash "$path")
    [ "$got" = "$want" ] && continue
    changed=$((changed + 1))
    bad=1
    case $got in
    GONE) printf '  %-46s GONE -- the engine no longer has this file\n' "$path" ;;
    BASE-GONE) printf '  %-46s the engine own pc/patches diff no longer applies\n' "$path" ;;
    *) printf '  %-46s CHANGED\n' "$path" ;;
    esac
    if [ -n "$pin" ] && egit cat-file -e "$pin" 2>/dev/null; then
        egit log --oneline "$pin"..HEAD -- "$path" 2>/dev/null |
            head -4 | sed 's/^/        /'
    fi
done <"$tmp/entries"

required_paths | sort -u >"$tmp/required"
manifest_paths | sort -u >"$tmp/listed"
missing=$(comm -23 "$tmp/required" "$tmp/listed" || true)
if [ -n "$missing" ]; then
    bad=1
    echo "  the manifest does not cover everything it must:"
    echo "$missing" | sed 's/^/        /'
fi

unres=$(unresolved_includes)
if [ -n "$unres" ]; then
    echo "  note: included by a mod source and not a committed engine path --"
    echo "$unres" | sed 's/^/        /'
fi

if [ "$bad" -eq 0 ]; then
    echo "pincheck: ok ($n engine paths unchanged since the pin was verified)"
    exit 0
fi

echo "pincheck: $changed of $n engine paths this build depends on have moved since"
echo "  the pin was verified. Read each diff above before trusting a fused build,"
echo "  and see mmo/mods/platrevamp/README.md, 'When the pin moves', for what a bump"
echo "  has to prove. Once verified: mmo/tools/engine_surface.sh --update."
exit 1
