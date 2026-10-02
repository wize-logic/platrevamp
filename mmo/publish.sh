#!/usr/bin/env bash
#
# mmo/publish.sh — one command from this tree to a folder your web server
# serves: build both releases the way dist.sh does, sign each install into
# its update channel, and lay everything out where players and their
# launchers will fetch it.
#
#   mmo/publish.sh PRIVATE_KEY DEST_DIR URL
#
# PRIVATE_KEY  the operator's RSA key (openssl genrsa -out feed_private.pem
#              3072 -- once, and it never enters the repository or DEST).
#              A relative path is read from where you are standing, which is
#              not necessarily where you made the key.
# DEST_DIR     the folder your web server serves. The release's own names are
#              what it replaces; a site sharing the folder is left alone.
#              It has to be writable by the account that BUILDS -- a web root
#              usually is not, and the answer is to own the one folder:
#                  sudo mkdir -p DEST && sudo chown "$USER" DEST
#              never to run this under sudo. Everything after the checks is a
#              build, and root's build leaves root-owned objects in mmo/build
#              that your next ordinary build cannot overwrite. Both are
#              refused before the build starts rather than after it.
# URL          the public address DEST_DIR is served at, https:// (or http://
#              for a server on a laptop). It is baked into the launchers
#              (feed_pin.h) beside the server pin, so a player configures
#              NOTHING: unzip, run, and every Play fetches <URL>/linux or
#              <URL>/windows. The signature is the trust either way
#              (mmo/docs/FEED.md); an https channel is verified against the roots
#              the launcher compiles in and needs no rule at the proxy. ONE
#              CARRY-OVER: a launcher from before 2026-09-05 speaks plain
#              http only and refuses a redirect, so the http path has to
#              stay open until every installed one has updated itself once.
#              The read-back at the end says whether it still is.
#
# The last thing this does is fetch every channel back through URL with the
# launcher it just built -- the same fetch, roots, signature and hash checks a
# Play makes -- into a throwaway install, and then hold that install to the
# feed the way the gate does. It exits 1 if a channel does not answer with the
# revision it just signed, or if what it serves does not make an install the
# gate accepts. A folder can be right while the address is wrong: a proxy
# caching yesterday's documents, a certificate the roots do not reach, a
# path the site does not serve, a file the sweep took away. It costs one
# download of each release, which is the only way to learn that the files
# behind the documents are really there.
#
# DEST_DIR afterwards:
#
#   linux/ windows/ android/          the signed channels the clients poll
#   platrevamp-windows.zip               the first install a player downloads,
#   platrevamp-linux.zip                 with the channel and key baked in. NO
#   platrevamp-android.apk               revision in the name: a player picks
#                                     "Windows", not r1186 (owner, 2026-09-07);
#                                     the version is the page's footer and
#                                     the archive's own revision.txt. The
#                                     versioned copies stay in build/dist
#   platrevamp-*.sha256                  the archive's digest, beside each, in
#                                     sha256sum's format under the same name
#   feed-key.pem                      the public key, for anyone configuring
#                                     a build-tree launcher by hand
#   download.html                     the page a player lands on, listing the
#                                     downloads that are actually there. It is
#                                     download.html and not index.html because
#                                     index.html belongs to whoever owns the
#                                     folder; link it or serve it as the index
#
#   --host linux|windows|android   just the one (repeat it to name a set)
#   --version V            name the release yourself (default: git describe)
#   --min-revision N       the repair floor feedgen writes (default: 0)
#   --jobs N               make -j (default: dist.sh's own)
#
# Everything dist.sh enforces still holds -- release trees, pinned server,
# zips unpacked and started before they count -- because dist.sh is what runs.
# There is deliberately no --no-build: the URL is compiled into the binaries,
# so publishing binaries this run did not build could ship yesterday's pin
# under today's channel.
#
# A client that fetches while this is copying fails closed (the hashes will
# not agree) and is current on its next Play; a channel lands in three steps
# (sync_channel below) to keep that window as small as a folder can make it.

set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

usage() { awk 'NR==1{next} /^#/{sub(/^# ?/,""); print; next} {exit}' "$0"; }

[[ $# -ge 3 ]] || { usage; exit 2; }
KEY=$1; DEST=$2; URL=$3; shift 3
HOSTS=(linux windows android); VERSION=""; MINREV=0; JOBS=""
while [[ $# -gt 0 ]]; do
    case "$1" in
        --host)         if [[ "${HOSTS_CHOSEN:-0}" -eq 0 ]]; then
                            HOSTS=("$2"); HOSTS_CHOSEN=1
                        else
                            HOSTS+=("$2")
                        fi
                        shift 2;;
        --version)      VERSION="$2"; shift 2;;
        --min-revision) MINREV="$2"; shift 2;;
        --jobs|-j)      JOBS="$2"; shift 2;;
        -h|--help)      usage; exit 0;;
        *) printf 'publish: unknown option %s (try --help)\n' "$1" >&2; exit 2;;
    esac
done

say()  { printf '\033[1mpublish:\033[0m %s\n' "$1"; }
warn() { printf '\033[33mpublish:\033[0m %s\n' "$1" >&2; }
bad()  { printf '\033[31mpublish:\033[0m %s\n' "$1" >&2; }

if [[ ! -f "$KEY" ]]; then
    bad "no private key at $(realpath -m -- "$KEY")"
    bad "the path is read from where you are standing, not from the repository"
    bad "root -- make one once with: openssl genrsa -out $KEY 3072"
    exit 1
fi
case "$URL" in
    https://*) ;;
    http://*)  warn "$URL is plain http: every fetch a player's launcher makes"
               warn "will be readable on the path. Fine for a server on a laptop;"
               warn "a release bakes an https:// address (mmo/docs/FEED.md)";;
    *) bad "$URL is not an https:// or http:// URL"; exit 1;;
esac
command -v openssl >/dev/null || { bad "no openssl"; exit 1; }
command -v rsync   >/dev/null || { bad "no rsync -- apt install rsync"; exit 1; }
URL="${URL%/}"

# Root is refused when it is somebody else's sudo, because the build is what
# runs next: root's make writes root-owned objects into that person's
# mmo/build, and their next ordinary build cannot overwrite them. A web root
# that this account cannot write is fixed by owning the one folder --
#   sudo mkdir -p DEST && sudo chown "$USER" DEST
# -- not by running the whole of a build under sudo. A genuine root operator
# (no SUDO_USER) is left alone.
if [[ ${EUID:-$(id -u)} -eq 0 && -n "${SUDO_USER:-}" ]]; then
    bad "do not sudo this: the build would write root-owned objects into"
    bad "$SUDO_USER's mmo/build. Give yourself the destination instead:"
    bad "  sudo mkdir -p $DEST && sudo chown $SUDO_USER $DEST"
    exit 1
fi

# The destination is proved writable BEFORE the build, not after it. dist.sh
# builds, packages, unpacks and starts two hosts; finding out at the end of
# all that that the web root belongs to root is the whole build spent for
# nothing, which is exactly how this script used to fail.
if [[ ! -d "$DEST" ]] && ! mkdir -p "$DEST" 2>/dev/null; then
    bad "cannot create $DEST (its parent belongs to someone else) -- run"
    bad "  sudo mkdir -p $DEST && sudo chown $(id -un) $DEST"
    exit 1
fi
if ! probe="$(mktemp "$DEST/.publish-probe-XXXXXX" 2>/dev/null)"; then
    bad "$DEST is not writable by $(id -un) -- run"
    bad "  sudo chown $(id -un) $DEST"
    exit 1
fi
rm -f "$probe"

# THE ANDROID TOOLCHAIN IS PROVED BEFORE THE BUILD, for the same reason DEST
# is proved above it: dist.sh builds, packages and checks every host it was
# given, and finding out at the end of all that that this machine has no NDK
# is the whole build spent for nothing. Android is in the default host set
# because a release is meant to include it -- so the machine that cannot make
# one is told at the top, by name, along with the flag that leaves it out.
for h in "${HOSTS[@]}"; do
    [[ "$h" == android ]] || continue
    missing=""
    [[ -d "${NDK:-$HOME/.local/opt/android-ndk-r27c}" ]] \
        || missing="the NDK at ${NDK:-$HOME/.local/opt/android-ndk-r27c}"
    if [[ ! -x "${APKSIGNER:-$HOME/.local/opt/android-sdk/build-tools/35.0.0/apksigner}" ]]; then
        missing="${missing:+$missing and }apksigner"
    fi
    # The third dependency, and the one nothing else names: a STATIC armeabi-v7a
    # FreeType. Makefile.android reads its headers into VIEWOBJS and links
    # lib/libfreetype.a straight onto EXTRA_FUSED_OBJS, so a machine without it
    # gets all the way through the app objects and dies at the fused link --
    # which is exactly the whole-build-spent-for-nothing this block exists to
    # prevent, and it went unchecked because the two machines that build
    # android already had one. Found 2026-08-28 on a fresh checkout.
    if [[ ! -f "${FT_ANDROID:-$HOME/.local/opt/freetype-android}/lib/libfreetype.a" ]]; then
        missing="${missing:+$missing and }a static armeabi-v7a FreeType at ${FT_ANDROID:-$HOME/.local/opt/freetype-android}"
    fi
    if [[ -n "$missing" ]]; then
        bad "the android release needs $missing, which this machine does not have."
        bad "Publish the desktop pair alone with:"
        bad "    $0 $KEY $DEST $URL --host linux --host windows"
        bad "(mmo/Makefile.android's header says where the NDK and SDK go; its"
        bad " FT_ANDROID says where the FreeType goes.)"
        exit 1
    fi
done

WORK="$(mktemp -d "${TMPDIR:-/tmp}/platrevamp-publish-XXXXXX")"
trap 'rm -rf "$WORK"' EXIT INT TERM

# The public half, derived rather than asked for: two key arguments would be
# two chances to hand the wrong pair out.
openssl rsa -in "$KEY" -pubout -out "$WORK/feed-key.pem" 2>/dev/null \
    || { bad "$KEY is not an RSA private key"; exit 1; }

# dist.sh builds, packages, unpacks and starts both releases, with the
# channel baked in; --keep leaves the staged install trees under our own
# TMPDIR, which is where feedgen reads them from.
say "building and packaging through dist.sh"
# Resolved here and passed down, because the staged folder is plain `platrevamp`
# now (a folder that names a revision lies as soon as the install updates) and
# so no longer carries the version to read back. Same rule dist.sh applies: a
# release is r<commit count>, -dirty when the tree is.
if [[ -z "$VERSION" ]]; then
    VERSION="$(git -C "$ROOT" rev-list --count HEAD 2>/dev/null)"
    VERSION="${VERSION:+r$VERSION}"
    VERSION="${VERSION:-dev}"
    if [[ -n "$(git -C "$ROOT" status --porcelain --ignore-submodules=all 2>/dev/null)" ]]; then
        VERSION="$VERSION-dirty"
    fi
fi
distargs=(--keep --version "$VERSION")
[[ -n "$JOBS" ]] && distargs+=(--jobs "$JOBS")
# EVERY host, named. This used to pass --host only when there was exactly one
# of them and otherwise let dist.sh pick its own default, which was the pair
# of desktop hosts -- so the moment a third host existed, asking to publish it
# quietly published the other two instead.
for h in "${HOSTS[@]}"; do distargs+=(--host "$h"); done
if ! TMPDIR="$WORK" RELEASE_FEED_URL="$URL" \
     RELEASE_FEED_KEY="$WORK/feed-key.pem" \
     "$ROOT/dist.sh" "${distargs[@]}"; then
    bad "dist.sh failed -- nothing was published"
    exit 1
fi

# A CHANNEL LANDS IN THREE STEPS, AND THE ORDER IS THE POINT. Until the four
# documents are replaced, what the folder serves is the PREVIOUS release's
# inventory, and a launcher mid-update is fetching the files THAT one names.
# So the new files go in beside the old ones first (a file nothing names yet
# costs a reader nothing), then the documents, and only then does the sweep
# take what the new inventory does not list. The --delete used to ride the
# copy, which took a file the live documents still named out from under a
# launcher and answered its fetch with a 404 -- measured, on a release that
# drops a file. A file the new release only CHANGES still has a window, and
# always will while a channel serves a file at its name: for the moment
# between the copy and the documents its bytes are not the ones the live
# inventory signed, and the launcher that meets that says so and installs
# nothing. That one fails closed and retries on the next Play; the file that
# went away was a 404 for the same window and is the one this order removes.
#
# NOTHING HERE IS DECIDED BY A TIMESTAMP. rsync's quick check is size and
# mtime, and both collide in this folder: a .sig256 is the key's modulus
# length in every release that will ever be published, and a rollback (which
# FEED.md says is a legitimate act) copies an older build over a newer one.
# Two files that differ only in content then look identical to it and it
# skips them, which serves a document its own signature does not match, or a
# payload the inventory does not vouch for. Both were measured, with fixtures
# minutes old. So the payload is compared by content, which is what a channel
# addressed by sha256 means, and the four documents are simply always written.
#
# Inventory before revision, so a reader that catches the swap mid-way holds
# a new inventory against an old revision rather than the other way round.
sync_channel() {
    local host=$1 doc

    mkdir -p "$DEST/$host" || return 1
    rsync -a --checksum "$WORK/chan-$host/files/" "$DEST/$host/files/" \
        || return 1
    for doc in update_feed.txt update_feed.sig256 \
               main_feed.txt main_feed.sig256; do
        rsync -a --ignore-times "$WORK/chan-$host/$doc" \
              "$DEST/$host/$doc" || return 1
    done
    rsync -a --checksum --delete "$WORK/chan-$host/files/" \
          "$DEST/$host/files/" || return 1
}

for host in "${HOSTS[@]}"; do
    if [[ "$host" == android ]]; then
        # THE ANDROID CHANNEL IS AN INSTALL OF ONE FILE. The desktop
        # channels describe a folder the launcher rewrites file by file; an
        # app cannot do that to itself, because on Android the package
        # installer owns the APK. So this channel carries the one file,
        # signed and hashed like any other, and the app's front door fetches
        # exactly that file when the revision here is ahead of its own,
        # proves it against this inventory, and hands it to the installer
        # (mmo/docs/FEED.md, "the android channel"). Same documents, same
        # signature, same layout as the other two, so nothing downstream
        # needs a second shape to read -- and the .apk must be the ONLY
        # entry with that suffix, because the app takes the first.
        apk=("$ROOT"/build/dist/platrevamp-"$VERSION"-android-*.apk)
        if [[ ! -f "${apk[0]}" ]]; then
            bad "no android APK for $VERSION in $ROOT/build/dist"
            exit 1
        fi
        rm -rf "$WORK/inst-android"
        mkdir -p "$WORK/inst-android" || exit 1
        # Under the stable name the download page also uses. Nobody sees this
        # one: the app fetches it by its .apk suffix into a private file, and
        # the revision rides in the channel's own main_feed.txt.
        cp -f "${apk[0]}" "$WORK/inst-android/platrevamp-android.apk" || exit 1
        # THE REVISION, which feedgen requires and package.sh writes for the
        # hosts that go through it. This host does not -- an APK is already
        # the package -- so the same line is written here, from the same
        # commit count the release is named by. Without it feedgen refuses,
        # and it is right to: a channel with no revision asks every client
        # for a full update on every check.
        revcount="$(git -C "$ROOT" rev-list --count HEAD 2>/dev/null)"
        if [[ -z "$revcount" ]]; then
            bad "cannot count commits for the android channel's revision.txt"
            exit 1
        fi
        printf '%s\n' "$revcount" > "$WORK/inst-android/revision.txt" || exit 1
        say "signing the android channel"
        if ! "$ROOT/feedgen.sh" "$WORK/inst-android" "$KEY" \
                "$WORK/chan-android" --min-revision "$MINREV" > /dev/null; then
            bad "feedgen failed for android"
            exit 1
        fi
        sync_channel android || exit 1
        continue
    fi

    staged=("$WORK"/platrevamp-dist-*/pkg-"$host"/platrevamp/)
    if [[ ! -d "${staged[0]}" ]]; then
        bad "no staged $host install under $WORK -- dist.sh did not leave one"
        exit 1
    fi
    say "signing the $host channel"
    if ! "$ROOT/feedgen.sh" "${staged[0]%/}" "$KEY" "$WORK/chan-$host" \
            --min-revision "$MINREV" > /dev/null; then
        bad "feedgen failed for $host"
        exit 1
    fi
    sync_channel "$host" || exit 1
done

# The zips are the first install; everything after arrives through the feed.
# ONE NAME PER HOST, AND THE NAME NEVER CHANGES. build/dist names every
# archive by revision, which is right for the operator's shelf and wrong for
# a player: r1186 in a filename is a number they have no use for and a page
# whose links change every release. So each host is published as
# platrevamp-<host>.zip (or .apk), overwritten in place, with the archive's own
# digest beside it under the same name. The download page links each with
# its hash as a query string, so a caching proxy in front of the folder
# never hands out yesterday's archive under today's page.
#
# THIS RUN'S HOSTS ARE WRITTEN; THE OTHERS ARE LEFT. `--host` can name a
# subset, and publishing the android build alone must not delete the windows
# and linux downloads a player is mid-click on. What does go is anything
# else that starts with platrevamp- -- the versioned names an earlier publish
# left, which a stale link could still find.
stable_name() {  # stable_name <host> -> platrevamp-<host>.<ext>
    case $1 in
        android) printf 'platrevamp-android.apk';;
        *)       printf 'platrevamp-%s.zip' "$1";;
    esac
}
for stale in "$DEST"/platrevamp-*; do
    [[ -e "$stale" ]] || continue
    case "$(basename "$stale")" in
        platrevamp-windows.zip|platrevamp-linux.zip|platrevamp-android.apk|\
        platrevamp-windows.sha256|platrevamp-linux.sha256|platrevamp-android.sha256) continue;;
    esac
    rm -f "$stale"
done
for host in "${HOSTS[@]}"; do
    src=("$ROOT"/build/dist/platrevamp-"$VERSION"-"$host"-*.zip \
         "$ROOT"/build/dist/platrevamp-"$VERSION"-"$host"-*.apk)
    got=''
    for f in "${src[@]}"; do [[ -e "$f" ]] && { got="$f"; break; }; done
    if [[ -z "$got" ]]; then
        bad "the $VERSION $host download is not in $ROOT/build/dist"
        exit 1
    fi
    name=$(stable_name "$host")
    cp -f "$got" "$DEST/$name.new" \
        || { bad "could not copy $(basename "$got") into $DEST"; exit 1; }
    mv -f "$DEST/$name.new" "$DEST/$name" || exit 1
    # The digest of the file that is in the folder, named as it is there, so
    # `sha256sum -c platrevamp-<host>.sha256` beside it agrees.
    ( cd "$DEST" && sha256sum "$name" ) > "$DEST/${name%.*}.sha256" \
        || { bad "could not write the $host digest"; exit 1; }
done
cp -f "$WORK/feed-key.pem" "$DEST/feed-key.pem"

rev=$(sed -n 's/.*<revision>\([0-9]*\)<.*/\1/p' "$WORK/chan-${HOSTS[0]}/main_feed.txt")
# Last, and from DEST rather than from the build: the page offers the files
# that are in the folder, so it cannot advertise a download this run did not
# manage to copy.
if ! "$ROOT/downloadpage.sh" "$DEST" "$VERSION" "$rev"; then
    bad "the downloads are published but the page was not written"
    exit 1
fi
say "revision $rev is live in $DEST"

# ------------------------------------------------------------- the read-back
#
# INSTALL EACH CHANNEL BACK THROUGH THE ADDRESS THAT WAS BAKED. Everything
# above wrote a folder; what a player's launcher meets is a URL, and the two
# part company in every way that shows up late: a proxy caching yesterday's
# main_feed.txt over today's files, a certificate the compiled-in roots do
# not chain to, a path the site does not actually serve, a file the sweep
# took while the documents still named it. So the last step is a whole
# update, driven into a throwaway root -- the same fetch, the same roots, the
# same signature and per-file hashes a Play makes, out through the proxy and
# back -- and it has to answer with the revision this run just signed. Then
# the gate is asked about the install it produced, because "the bytes
# arrived" and "this is an install that starts" are two claims and only the
# second one is the release. Reading the documents alone proved neither: a
# channel whose files a sweep had taken answered perfectly.
#
# The launcher that asks is the one this run built when the linux host is in
# the set; otherwise the tree's own release build stands in, and a tree with
# neither says so and skips. It runs from OUTSIDE the throwaway root, so the
# update has no self to swap and this program's own binary is never in it.
# A read that fails is exit 1: the files are live either way, and this is the
# moment the operator can still act.
checker=""
if [[ " ${HOSTS[*]} " == *" linux "* ]]; then
    staged=("$WORK"/platrevamp-dist-*/pkg-linux/platrevamp/bin/platrevamp-launch)
    [[ -x "${staged[0]}" ]] && checker="${staged[0]}"
fi
if [[ -z "$checker" && -x "$ROOT/build-release/platrevamp-launch" ]]; then
    checker="$ROOT/build-release/platrevamp-launch"
fi
readback=0
if [[ -z "$checker" ]]; then
    warn "no linux launcher to read the channels back with (build the linux"
    warn "host in this publish, or make -C mmo launcher RELEASE=1) -- skipped"
else
    mkdir -p "$WORK/check"
    printf 'probe\n' > "$WORK/check/rom.probe"
    for host in "${HOSTS[@]}"; do
        want=$(sed -n 's/.*<revision>\([0-9]*\)<.*/\1/p' "$WORK/chan-$host/main_feed.txt")
        into="$WORK/check/$host"
        rm -rf "$into"
        mkdir -p "$into" || exit 1
        printf 'rom %s\nfeed %s/feed\nfeed-key %s/feed-key.pem\nfeed-url %s/%s\n' \
            "$WORK/check/rom.probe" "$into" "$WORK" "$URL" "$host" \
            > "$WORK/check/$host.cfg"
        say "fetching $URL/$host back into a throwaway install"
        PLATREVAMP_ROOT="$into" "$checker" --config "$WORK/check/$host.cfg" \
            --update > "$WORK/check/$host.log" 2>&1
        rc=$?
        # The verdict is the LAST line: an update says what it is downloading
        # as it goes, and only then what it did. The revision is read out of
        # it only when the update itself succeeded, so no failure that happens
        # to name a number is mistaken for an answer.
        line=$(tail -1 "$WORK/check/$host.log")
        got=''
        [[ $rc -eq 0 ]] && got=$(printf '%s\n' "$line" |
                                 sed -n 's/.*revision \([0-9]*\).*/\1/p')
        if [[ -n "$got" && "$got" == "$want" ]]; then
            if PLATREVAMP_ROOT="$into" "$checker" --config "$WORK/check/$host.cfg" \
                   --check-feed >> "$WORK/check/$host.log" 2>&1; then
                say "$URL/$host serves r$got whole: it installed, and the gate"
                say "a Play applies accepts what it installed"
            else
                bad "$URL/$host serves r$got, but the install it makes is not"
                bad "one this launcher will start:"
                bad "  $(tail -1 "$WORK/check/$host.log" | sed 's/^platrevamp-launch: //')"
                readback=1
            fi
        elif [[ -n "$got" ]]; then
            bad "$URL/$host still answers r$got, not the r$want just written:"
            bad "something between here and the player is caching the channel"
            bad "documents. Purge $URL/$host/main_feed.txt, update_feed.txt and"
            bad "their .sig256 at the proxy, then ask again"
            readback=1
        elif [[ "$line" == *"speaks plain http"* ]]; then
            warn "the launcher at $checker predates https and cannot ask --"
            warn "build the linux host in this publish; the read-back is skipped"
            break
        else
            bad "$URL/$host does not answer as published:"
            bad "  ${line#platrevamp-launch: }"
            readback=1
        fi
        # It has said everything it is going to, and the next host wants the
        # room: a filled install is the whole release over again on disk.
        rm -rf "$into"
    done
fi

# THE PATH A LAUNCHER FROM BEFORE 2026-09-05 STILL DIALS. Those speak plain
# http only and refuse a redirect, so whether http still answers on the
# update path is whether an install from that era can bring itself up to
# this release -- after which it speaks https like this one. Asked with curl
# and redirects not followed, because the question is exactly whether there
# is one. A plain-http URL has nothing to ask.
if [[ "$URL" == https://* ]] && command -v curl > /dev/null; then
    plain="http://${URL#https://}/${HOSTS[0]}/main_feed.txt"
    code=$(curl -sS -o /dev/null -w '%{http_code}' --max-redirs 0 --max-time 20 \
                "$plain" 2>/dev/null || true)
    case "$code" in
        200) say "plain http still answers on the update path, so a launcher"
             say "from before 2026-09-05 (http only, no redirects) can still"
             say "update itself to this release; close it once none is left";;
        301|302|303|307|308)
             warn "plain http on the update path redirects (HTTP $code): a"
             warn "launcher from before 2026-09-05 refuses a redirect and will"
             warn "not update itself. Expected once every install is newer than"
             warn "that; until then, exempt the path from the forced https";;
        *)   warn "plain http on the update path answers ${code:-nothing}: a"
             warn "launcher from before 2026-09-05 cannot update through it";;
    esac
fi

say "serve that folder at $URL -- players download a zip once and are"
say "current on every Play after; nothing to configure on their side"
for h in "${HOSTS[@]}"; do
    [[ "$h" == android ]] || continue
    say "the android build is served as an APK a player installs once; every"
    say "start after asks $URL/android which revision is current, and a newer"
    say "one is fetched, proved and handed to the package installer in-app."
done
exit $readback
