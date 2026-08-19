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
  signatures over them are committed at
  `launcher/src/test/resources/fixtures/feeds/`. A format of our own would have
  had no signed document to test against until we published one, which means
  the signature path would have gone in untested — and that is the one part of
  this where a bug is silent.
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

## What it does NOT do: fetch

**There is no download half and that is deliberate.** This build has no TLS
stack, and an unauthenticated fetch that then writes over the game's own
binaries is strictly worse than no fetch: it converts "the install is stale"
into "the install is whatever the network said". Writing one anyway would have
meant shipping a security-critical path with no way to test it this side of a
real mirror.

So the launcher verifies and refuses, and something else fetches — which is
also how retail splits it, the launcher being a separate program from the
updater it downloads. When a fetch lands here it needs, in this order: a TLS
implementation we can actually vendor, the mirror list as configuration rather
than a literal, and a staging directory so a half-written install is never one
the launcher would then agree to run.

**`revision.txt` is emitted.** `package.sh` writes the commit count
(`git rev-list --count HEAD`) into the install root, which is what
`mmo_feed_installed_revision` parses. A missing or unparseable file is still
"unknown" and still asks for a full update; a packaged tree no longer is.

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

The two RSA-3072 keys the retail client trusts are already in the tree at
`launcher/src/main/kotlin/de/fiereu/platrevamp/launcher/client/PokemmoFeedKeys.kt`;
the C suite reads them from there rather than keeping a second copy, so if that
list is ever corrected the suite follows it.
