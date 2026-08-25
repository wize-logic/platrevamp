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
# URL          the public http:// address DEST_DIR is served at. It is baked
#              into the launchers (feed_pin.h) beside the server pin, so a
#              player configures NOTHING: unzip, run, and every Play fetches
#              <URL>/linux or <URL>/windows. Plain http on purpose -- the
#              signature is the trust (mmo/FEED.md) -- so behind Cloudflare
#              the path needs a rule exempting it from Always Use HTTPS.
#
# DEST_DIR afterwards:
#
#   linux/ windows/                   the two signed channels the launchers poll
#   platrevamp-<v>-linux-x86_64.zip      the first install a player downloads,
#   platrevamp-<v>-windows-x86.zip       with the channel and key baked in
#   *.sha256                          beside each zip, as always
#   feed-key.pem                      the public key, for anyone configuring
#                                     a build-tree launcher by hand
#
#   --host linux|windows   just the one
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
# not agree) and is current on its next Play; the channel documents are
# synced last to keep that window small.

set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

usage() { awk 'NR==1{next} /^#/{sub(/^# ?/,""); print; next} {exit}' "$0"; }

[[ $# -ge 3 ]] || { usage; exit 2; }
KEY=$1; DEST=$2; URL=$3; shift 3
HOSTS=(linux windows); VERSION=""; MINREV=0; JOBS=""
while [[ $# -gt 0 ]]; do
    case "$1" in
        --host)         HOSTS=("$2"); shift 2;;
        --version)      VERSION="$2"; shift 2;;
        --min-revision) MINREV="$2"; shift 2;;
        --jobs|-j)      JOBS="$2"; shift 2;;
        -h|--help)      usage; exit 0;;
        *) printf 'publish: unknown option %s (try --help)\n' "$1" >&2; exit 2;;
    esac
done

say() { printf '\033[1mpublish:\033[0m %s\n' "$1"; }
bad() { printf '\033[31mpublish:\033[0m %s\n' "$1" >&2; }

if [[ ! -f "$KEY" ]]; then
    bad "no private key at $(realpath -m -- "$KEY")"
    bad "the path is read from where you are standing, not from the repository"
    bad "root -- make one once with: openssl genrsa -out $KEY 3072"
    exit 1
fi
case "$URL" in
    http://*) ;;
    https://*) bad "the launcher speaks plain http (the signature is the trust; mmo/FEED.md) -- bake the http:// address"; exit 1;;
    *) bad "$URL is not an http:// URL"; exit 1;;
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
[[ ${#HOSTS[@]} -eq 1 ]] && distargs+=(--host "${HOSTS[0]}")
if ! TMPDIR="$WORK" RELEASE_FEED_URL="$URL" \
     RELEASE_FEED_KEY="$WORK/feed-key.pem" \
     "$ROOT/dist.sh" "${distargs[@]}"; then
    bad "dist.sh failed -- nothing was published"
    exit 1
fi

for host in "${HOSTS[@]}"; do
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
    # Files first, the four documents last: a launcher that reads mid-copy
    # sees a feed whose files are all still there, or fails closed on hashes.
    mkdir -p "$DEST/$host"
    rsync -a --delete "$WORK/chan-$host/files/" "$DEST/$host/files/" || exit 1
    for doc in main_feed.txt main_feed.sig256 update_feed.txt update_feed.sig256; do
        cp "$WORK/chan-$host/$doc" "$DEST/$host/$doc" || exit 1
    done
done

# The zips are the first install; everything after arrives through the feed.
# THIS release's pair only, and older pairs go: build/dist accumulates every
# version ever written, and a folder of stale zips beside a live channel is
# exactly the download that then updates on its first Play -- slowly, when
# handing out the current one costs nothing.
rm -f "$DEST"/platrevamp-*.zip "$DEST"/platrevamp-*.sha256
cp -f "$ROOT"/build/dist/platrevamp-"$VERSION"-*.zip \
      "$ROOT"/build/dist/platrevamp-"$VERSION"-*.sha256 "$DEST/" || {
    bad "the $VERSION zips are not in $ROOT/build/dist"
    exit 1
}
cp -f "$WORK/feed-key.pem" "$DEST/feed-key.pem"

rev=$(sed -n 's/.*<revision>\([0-9]*\)<.*/\1/p' "$WORK/chan-${HOSTS[0]}/main_feed.txt")
say "revision $rev is live in $DEST"
say "serve that folder at $URL -- players download a zip once and are"
say "current on every Play after; nothing to configure on their side"
