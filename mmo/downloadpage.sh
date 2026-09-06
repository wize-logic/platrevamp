#!/usr/bin/env bash
#
# mmo/downloadpage.sh -- the page a player lands on, written from what a
# publish actually put in the folder.
#
#   mmo/downloadpage.sh DEST_DIR VERSION REVISION
#
# It lists the downloads that are THERE, with the hash beside each one, so a
# page can never offer a build the publish did not write. publish.sh calls it
# once the zips are in place; run it by hand against a staged folder to read
# the wording without building anything.
#
# The page owns one name, download.html, for the reason publish.sh replaces
# only the release's own names: the folder may be somebody's web root and
# index.html is theirs. Link to it, or serve it as the index yourself.

set -uo pipefail

[ $# -eq 3 ] || { printf 'usage: downloadpage.sh DEST_DIR VERSION REVISION\n' >&2; exit 2; }
DEST=$1; VERSION=$2; REVISION=$3

[ -d "$DEST" ] || { printf 'downloadpage: no folder at %s\n' "$DEST" >&2; exit 1; }

esc() { sed -e 's/&/\&amp;/g' -e 's/</\&lt;/g' -e 's/>/\&gt;/g'; }

# What this build is called where a person can read it.
label() {
    case $1 in
        *-linux-x86_64.*)  printf 'Linux, 64-bit' ;;
        *-linux-*.*)       printf 'Linux' ;;
        *-windows-x86.*)   printf 'Windows, 32-bit' ;;
        *-windows-*.*)     printf 'Windows' ;;
        *-android-*.apk)   printf 'Android' ;;
        *)                 printf '%s' "$1" ;;
    esac
}

rows=''
found=0
apk=0
desktop=0
for f in "$DEST"/platrevamp-"$VERSION"-*; do
    [ -e "$f" ] || continue
    name=$(basename "$f")
    case $name in
        *.sha256) continue;;
        *.apk)    apk=1;;
        *)        desktop=1;;
    esac
    # The archive's own hash, taken from the file that is in the folder. The
    # .sha256 beside a desktop zip is package.sh's manifest of the unpacked
    # tree, not the zip's digest, and this used to read a sidecar under a
    # name nothing wrote, so the column stayed empty on every release.
    sha=$(sha256sum "$f" 2>/dev/null | cut -d' ' -f1)
    size=$(( ( $(stat -c %s "$f" 2>/dev/null || stat -f %z "$f") + 1048575 ) / 1048576 ))
    rows="$rows      <tr><td><a href=\"$(printf '%s' "$name" | esc)\">$(label "$name" | esc)</a></td>"
    rows="$rows<td>${size} MB</td><td class=\"sha\">$(printf '%s' "$sha" | esc)</td></tr>
"
    found=$((found + 1))
done
[ "$found" -gt 0 ] || {
    printf 'downloadpage: no platrevamp-%s-* downloads in %s\n' "$VERSION" "$DEST" >&2
    exit 1
}

# The update promise is the desktop launcher's and nobody else's: an APK is
# owned by the phone's package installer and cannot replace itself, so a page
# that told an Android player it stays current would be lying to them.
note=''
[ "$desktop" = 1 ] && note='<p>Unzip it anywhere and run it. There is nothing to
configure: it already knows which server it belongs to, and it checks it is
current every time you play.</p>'
[ "$apk" = 1 ] && note="$note"'<p>The Android build installs like any other app
and does not update itself. Come back here when there is a newer one.</p>'

cat > "$DEST/download.html" <<HTML
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>PlatRevamp</title>
<style>
body { max-width: 42rem; margin: 2rem auto; padding: 0 1rem;
       font: 16px/1.6 system-ui, sans-serif; color: #1b1b1b; background: #fbfbfb; }
h1 { margin-bottom: 0; }
h1 + p { margin-top: .25rem; color: #555; }
h2 { margin-top: 2.5rem; font-size: 1.15rem; }
table { border-collapse: collapse; width: 100%; margin-top: .5rem; }
td { padding: .4rem .5rem; border-bottom: 1px solid #e4e4e4; vertical-align: top; }
.sha { font: 12px/1.5 ui-monospace, monospace; color: #777; word-break: break-all; }
footer { margin-top: 3rem; color: #777; font-size: .9rem; }
</style>
</head>
<body>
<h1>PlatRevamp</h1>
<p>Sinnoh, start to finish, on your own or with everyone else.</p>

<h2>Download</h2>
<table>
$rows</table>
$note

<h2>Play offline</h2>
<p>Pick <strong>Play offline</strong> on the launcher and the whole game is
yours with no account, no connection and nothing else running. It is the same
Sinnoh, the same save, and it needs no update to start.</p>

<h2>Go online whenever, and keep what you did</h2>
<p>When you feel like company, sign in and bring your offline save with you.
Your party, your boxes, your badges, how far you have got, your Pokedex, your
key items and your money come across, and you carry on from where you were.
It works the other way too: take a session back out to an offline save and
keep playing with the server off.</p>
<p>Some things stay behind, because they are quick to earn again online and
they are exactly what an edited save would be used for: medicine, balls,
berries and other consumables, TMs, mail, the Battle Frontier's points and
records, and everything from the Underground.</p>

<h2>What the market and the ladder take</h2>
<p>Anything that arrives from an offline save is marked. A marked Pokemon
plays, battles and trains like any other one, and it is yours. What it cannot
do is be traded, be listed on the GTL, be posted, or be entered in a ranked
queue, and a friend you challenge is told your team includes Pokemon caught
offline before they accept.</p>
<p>That line is the whole deal, and it is deliberately the only one: the
market and the ladder take what was earned on the server's own dice, so
nobody has to wonder whether the Pokemon they are bidding on came out of a
save file. Everything else about your game is yours to play however you like.</p>

<h2>What you need</h2>
<p>Your own cartridges. The launcher reads three of them by their header and
will not start without all three: <strong>Pokemon Platinum</strong>,
<strong>Pokemon HeartGold</strong> (SoulSilver works in its place) and
<strong>Pokemon Black</strong>. No game files are distributed here and none
are included in the download.</p>

<footer>
Version $(printf '%s' "$VERSION" | esc), revision $(printf '%s' "$REVISION" | esc).
Verify a download against the hash beside it before you unzip it.
</footer>
</body>
</html>
HTML

printf 'downloadpage: %s/download.html, %s download(s), revision %s\n' \
    "$DEST" "$found" "$REVISION"
