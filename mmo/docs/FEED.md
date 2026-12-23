# The update feed, and what the front door does with it

A launcher that starts whatever binary is on disk is a shortcut with a menu. The
thing that makes it a front door is that it can *refuse*: hold the install to an
inventory the operator signed, and say plainly why the game is not starting.
This page is the register of what that check does, what it deliberately does
not, and which of the retail updater's answers were not copied and why.

The code is `mmo/launcher/feed.h`, `feed.c` (documents, rules, verdict) and
`feed_verify.c` (the signature). The suite is `mmo/tests/feed_test.c`.

## Where the format came from

The format is the PokeMMO 31914 updater's, recovered from its own
`FeedManager`, `UpdateFile` and `Util.sanitize`. It was chosen over inventing
one for three reasons, in this order:

* **There is an oracle.** Two real feeds and the operator's own detached
  signatures over them are committed at `mmo/tests/fixtures/feeds/`. A format of
  our own would have had no signed document to test against until we published
  one, which means the signature path would have gone in untested — and that is
  the one part of this where a bug is silent.
* **There is already a server for it.** The Kotlin `:launcher` module reads,
  writes and serves this format, so the two halves of a release can be checked
  against each other without a second implementation appearing first.
* **It is published under signature by someone who runs it at scale.** The
  shape has been through the failure modes.

The documents are two per channel, each beside a detached `.sig256` holding a
raw PKCS#1 v1.5 SHA-256 RSA signature over the document's bytes:

| file | carries |
|---|---|
| `main_feed.txt` | `<ip>`, `<port>`, `<revision>`, `<min_revision>` |
| `update_feed.txt` | one `<file>` per install file: `name`, `sha256`, `size`, and optionally `os`, `arch`, `executable`, `only_if_not_exists`, `option_name` |

**Both are verified before either is parsed.** A document that has not been
verified never reaches a reader, so a bug in the reader is not reachable by
anyone who can only serve bytes.

## What is checked, in order

1. The feed's `min_launcher_version` against `MMO_FEED_LAUNCHER_VERSION`. A
   feed that needs a newer front door stops this one before anything else.
2. Every entry the rules accept, and that `mmo_feed_should_download` puts in
   scope for this install, is hashed on disk and compared.
3. The binary that would be launched must be one the feed vouches for
   (`mmo_feed_declares`, which excludes `only_if_not_exists` entries because
   those are never byte-checked and so carry no promise about contents).

The verdict is one line addressed to a player, not a diagnostic. "4 of 261
files are missing or changed, starting with bin/pokeplatinum" is actionable; a
signature failure printed in hex is not.

`--check-feed` runs exactly this and exits 0 or 1, with no display and no fork,
which is how a run drives it.

## The fetch, and what https adds to a signed feed

The download half is `launcher/fetch.c` (one HTTP GET over the client's own
socket layer, plain or under TLS), `launcher/tls.c` (the TLS session, on
mbedTLS) and `launcher/update.c` (the sequencing). Its suite is
`tests/update_test.sh`: feedgen signs a channel, a stock python server serves
it over http and then over https, and the real binary updates a stale install,
and is shown refusing an unsigned feed, a payload with the wrong bytes, a
certificate no trusted root signed, and a redirect from https back down to
plain http.

* **The mirror is configuration, and a release compiles it in.** A player
  configures nothing: `make FEED_URL=... FEED_KEY=...` generates
  `feed_pin.h` the way the server pin works (`endpoint_pin.h`), so the zip a
  player unpacks already knows its channel and the key it verifies under,
  and keeps its feed under `feed/` in the install root. `launcher.cfg`'s
  `feed-url` / `feed` / `feed-key` rows override each for a tester (the
  first two need each other at parse), and `feed-ca` names a PEM file of
  certificates trusted beside the compiled-in roots, for an https channel
  under a private authority. The Makefile refuses a URL with no key, a fetch
  nobody vouches for, and both empty, every working build's default, means
  no fetch at all. `--update` runs just the fetch; Play runs it before the
  gate, and a fetch that fails (server down, offline) is reported and played
  through: the gate still holds whatever is on disk to the local feed.
* **Staging before install.** Both documents are verified against the pinned
  key before either is parsed; every stale file lands in `update.staging/`
  and is hashed against the signed inventory there; only when every download
  has proven itself is anything moved into place. The verified documents are
  written into the local feed dir last, so a crash mid-install leaves the old
  feed refusing the mix. The launcher's own binary is swapped by rename
  (`.old` beside it until the next run), so the running image survives.
* **TLS, verified, with the signature still underneath.** An `https://`
  channel is fetched under TLS 1.3 (1.2 where a server has nothing newer),
  and the server's certificate must chain to one of the roots compiled in
  and carry the host the URL names: `MBEDTLS_SSL_VERIFY_REQUIRED`, the
  library's default profile (SHA-256 and up, RSA 2048 and up, P-256 and up).
  The roots are Mozilla's store as curl publishes it, `third_party/cacert.pem`,
  refreshed by `tools/roots.sh` and compiled in at build (`tls_roots.gen.h`),
  so a release ships the roots of its day and the next release ships the
  next. What the signature already guaranteed does not move: nothing fetched
  is used before it verifies. What TLS adds is what a signature cannot:
  nobody on the path reads which files a player fetches, replays an old but
  signed feed to hold an install at a revision the operator has moved past,
  or blocks the update while looking like a dead mirror. An earlier revision
  of this page held that the transport could only fail, not lie. It could
  also hold, and holding was the residual that revision named.
* **A redirect is followed up, never down.** A proxy that forces https
  answers a plain URL with a 301, and the fetch follows it: http to https,
  http to http, https to https, three hops at most. https back to plain http
  is refused by name, so a channel that started under TLS is not let out of
  it by whoever answers on the path. Plain http still works end to end, for
  a tester's server on a laptop; a release bakes https, and the site in
  front of a channel can keep Always Use HTTPS on for every path.

The library is mbedTLS 3.6 (the LTS line), a shallow git submodule at
`third_party/mbedtls` pinned to the tag the build compiles, under our own
configuration in `launcher/mmo_mbedtls_config.h`: a client and nothing else,
no session tickets, no file I/O, one AEAD family, and the three things it
would otherwise take from the host supplied by us -- the clock (`time()` is
the DS stack's in the fused binary, so it is `mmo_plat_unix_time`), the
calendar (a gmtime of our own, because the two C runtimes spell it
differently), and the random source (`mmo_plat_random`, so the Windows
launcher imports no bcrypt.dll). It is Apache-2.0 (dual GPL-2.0-or-later)
beside our AGPLv3 and the port's GPLv3; the root bundle is MPL-2.0
(`third_party/cacert.LICENSE`). A build machine without the submodule checked
out fetches it once, which the Makefile does itself
(`git submodule update --init -- mmo/third_party/mbedtls`).

**A feed that names a lower revision than the install is followed, not
refused.** That is deliberate, twice over. A rollback is an operator's
legitimate act, and the revision is the publishing checkout's own count
(`revision.txt`, `package.sh`), which two checkouts do not share: the live
channel said r896 on 2026-09-05 while this tree counted 1078, so a launcher
that refused to go backwards would strand every install the moment the
channel was published from the other machine. What a lower revision can cost
is a wasted download, since every file still has to match the signed
inventory; what it cannot cost is a corrupted install. The cache in front of
a channel is the one thing that can move installs backwards without anyone
meaning it to, and publish.sh's read-back names that case by revision.

**`.forceupdate` beside the install is a full repair** — the retail updater's
own trigger, honoured on both hosts. With it present the hash shortcut is
skipped, so every file the feed vouches for is fetched and proven again,
current or not; the file is removed only after the repair succeeds, so a
failed one repairs again next Play. It is how an operator re-pulls a channel
end to end without staling a file by hand.

**Publishing is `mmo/publish.sh`.** One command from this tree to the folder
a web server serves: it drives `dist.sh` with the channel URL and key baked
into both releases, signs each staged install into its channel through
`mmo/feedgen.sh` (two signed documents plus `files/<name>`, which any static
server serves as-is), and lays out `DEST/linux`, `DEST/windows`, `DEST/android`, the
first-install downloads and the public key. Each host bakes `<URL>/linux`,
`<URL>/windows` or `<URL>/android`, which is exactly where publish.sh puts
that host's channel — the first two to update against file by file, the third
to fetch one package from (below).
Every file URL carries its own hash as a query string, so a caching proxy
never serves yesterday's binary under today's feed: a new release asks for a
name the cache has never seen. The private key is made once with
`openssl genrsa -out feed_private.pem 3072` and never enters this repository
or DEST; publish.sh derives the public half itself.

## The android channel is one file, and the app installs it itself

`DEST/android` is written by the same feedgen and carries the same two signed
documents. Unlike the other two it is an install of **one file**: the APK,
listed in `update_feed.txt` with its sha256 and size like any other, beside
`revision.txt`. On Android the package installer owns the APK, so the
file-by-file patcher the desktop launcher runs has no counterpart there. What
an app can do is what every self-updating Android app does: fetch the new
package, prove it, and ask the installer to put it in place. Since 2026-09-07
the handheld's front door does exactly that.

**The read comes first.** The android build bakes `<URL>/android` and the
same public key, and at start asks `mmo_update_latest_revision`
(`launcher/update.c`) for `main_feed.txt` and its signature -- those two
documents and nothing else, verified before parsed -- and compares the
published revision with its own, compiled in from the same `tools/revision.sh` as
its `versionCode`. A rail button, CHECK FOR UPDATES, is the same ask by hand,
and answers on its own label ("UP TO DATE (r1181)") so a current build has no
panel to dismiss.

**Then the fetch, only when it is behind.** `mmo_update_fetch_package`
fetches both documents, verifies both signatures before parsing either, takes
the one entry whose name ends in `.apk`, streams it into the app's *private*
directory (`update.apk`, which no other app can write) with a progress bar on
the panel, and holds the bytes to the signed sha256 and size. Anything short
of that removes the file and says why. `--fetch-package PATH` on
`platrevamp-launch` is the same read from a terminal, and `tests/update_test.sh`
holds it: the fetched file byte-identical to the published one, a payload
with the wrong bytes refused and removed, a channel with no `.apk` refused by
name.

**Then the installer, which is the framework's.** The one Java class streams
the proven file into a `PackageInstaller` session and commits it with an
Intent back to the activity; the verdict arrives at `onNewIntent` and is
written to `update.result` beside the package, which the C side polls once a
frame (`android/src/mmo_update_notice.c`). The system's own confirmation
dialog is shown from that verdict, and on the first update Android also opens
its per-app "install unknown apps" switch (`REQUEST_INSTALL_PACKAGES` in the
manifest is what makes the switch exist); the install carries on by itself
when the player comes back with it on. Play Protect may offer a scan in front
of the confirmation the first time it sees the app. When the player confirms,
the installer stops the app, replaces it, and leaves the device on its home
screen: nothing restarts it, and the panel says to open platrevamp again.
Cancelling, a signature that does not match the installed app, or any other
refusal comes back as one sentence on the panel with a TRY AGAIN.

**The security ordering is the one the rest of this page describes.** The
signature under the operator's pinned key vouches for the inventory, the
inventory's sha256 vouches for the package, the package is hashed in the
app's own private directory, and the bytes handed to the installer are read
from that same file by the same process. TLS underneath as for the other two
channels. What Android adds on top is its own: the update must be signed by
the same certificate as the installed app (`make -f Makefile.android
releasekey`, and Makefile.android's account of why that key can never be
lost) and carry a `versionCode` no lower than the installed one, which the
climbing revision (`mmo/tools/revision.sh`) guarantees.

The APK also sits at `<URL>/platrevamp-android.apk` for a first install from the
download page. The published names carry no revision (owner's call,
2026-09-07): a player picks an operating system, and the version is the page's
footer and the channel's `main_feed.txt`.

Measured end to end on the RG556 on 2026-09-07: a build numbered r1180 against
a channel publishing r1181, through the permission page, a cancelled
confirmation and its failure panel, a retry, the Play Protect offer, and the
replaced app relaunched reporting current against the live channel.

**`revision.txt` is emitted.** `package.sh` writes the commit count
plus a fixed base (`mmo/tools/revision.sh`) into the install root, which is what
`mmo_feed_installed_revision` parses. A missing or unparseable file is still
"unknown" and still asks for a full update; a packaged tree no longer is.

## The login server reads the same floor, and the page beside it

`<min_revision>` is the operator's lever twice over. The launcher uses it to
decide a full repair; the login server reads the same tag out of the same
document and refuses a client whose installation revision is below it, with
`LoginState.CLIENT_OUT_OF_DATE`, which the client turns into one sentence
telling the player to update. `server.clientFeed`
(`PLATREVAMP_CLIENT_FEED`) names the published `main_feed.txt`; unset is no gate
at all, which is what a checkout wants. The file is re-read when it changes, so
a publish that raises the floor takes effect without a restart.

It is a path on the operator's own disk rather than a fetch, so no signature is
checked there: the document is theirs, at the same level of trust as the
server's configuration file. A path that is named and cannot be read stops the
server at start rather than at the first login it should have refused. What the
client reports is its own claim and nothing stops it lying, which is why this is
a gate for getting players onto a current build and not a fence; the fences are
on the game server.

**PLAY (the offline game, the front door's default) never asks any of it.**
That row states `PLATREVAMP_SESSION=0` and
carries no account (`tests/launcher_test.c`, "PLATREVAMP_SESSION is STATED as 0"),
so it opens no session, reaches no login server, and runs no update.

**`downloadpage.sh` writes the page a player lands on**, from the downloads that
are actually in DEST once publish.sh has copied them: a page cannot advertise a
build the publish did not manage to write, and a version with nothing to
download is refused rather than published empty. It is `download.html` and not
`index.html` for the reason publish.sh replaces only the release's own names.

## Where retail's answer was not copied

**`needsRepair` is inverted.** The retail updater's own line is

    return revision <= 0 ? true : minRevision > 0 && revision >= minRevision;

which triggers a repair when the installed revision is at or **above** the
floor, and not when it is below it — the opposite of both its name and of what
its one caller wants. `mmo_feed_needs_repair` implements the corrected sense
(repair when the revision is unknown, or below the floor) and
`feed_test.c:test_repair` pins the two cases where the two disagree. This is a
candidate for 6.9.7's list: it is retail's answer and it is the wrong one.

**`sha256` and `size` are held to a shape.** The retail updater accepts any
non-empty string as a hash and parses size with `Integer.parseInt`. Ours
requires 64 hex characters and a positive integer that consumes its whole
attribute. A hash that is not a hash can never match a file, so accepting one
only moves the failure somewhere less clear. The Kotlin `:launcher` was already
strict here and stays so.

**The XML reader refuses what it does not model.** Retail hardens a real XML
parser — doctypes disallowed, external entities off, expansion off. We do not
have a real XML parser, so the scanner refuses a DOCTYPE, an entity or CDATA
section, an unterminated tag, and any `&name;` outside the five predefines,
rather than skipping them. There is no construct whose handling has to be
argued about.

## Divergences found in our own Kotlin, and fixed

`FeedParser.readFile` ignored `option_name` entirely, so the module accepted
optional-component entries that the client these feeds are written for skips
before it reads anything else about them — syncing files into a runtime tree
that client does not expect. Fixed with the retail rule and a test.

## Keys

The C side takes a PEM (or bare base64 SPKI) public key as configuration —
`feed-key` in `launcher.cfg`, beside `feed` naming the directory. Neither is
allowed without the other: a feed with no key is a feed nobody vouched for, and
a key with no feed is a check that never runs, and each of those reads as
protection while being none. A build tree configures neither and the check is
skipped.

The two RSA-3072 keys the retail client trusts are in the tree at
`mmo/tests/fixtures/feeds/pokemmo_keys.txt`, beside the feeds they verify; the C
suite reads them from there rather than compiling a copy in, so if that list is
ever corrected the suite follows it.

## The one program, and installs from before it

A release is one program now (`platrevamp.exe`, `platrevamp` on Linux, at the top of
the folder; `PACKAGE.md`), and its feed lists that file where it used to list
`bin/platrevamp-launch`, `bin/platrevamp-view`, `bin/pokeplatinum` and the front
door script. The program updates itself the way the launcher always did: its
own path relative to the install root is the self the update swaps by rename.

An install from before that is NOT carried across by its own updater. Its
launcher is `bin/platrevamp-launch`, which the new feed no longer names, so it
fetches the new files beside its own and goes on starting the old game out of
`bin/`; nothing in a feed can reach in and replace the program that is
reading it under a name the feed does not list. Such an install is moved over
by unpacking the new zip, once. Nothing in it is lost by that: settings live
in `%APPDATA%\platrevamp` (`~/.config/platrevamp`), and `save/` and `mods/` can be
copied across from the old folder.
