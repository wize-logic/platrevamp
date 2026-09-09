# The game on a handheld

The app is one program. The front door that collects a name and a password,
the game, and the window it draws through are the same process on Android, so
there is no launcher to fork and nothing to install beside it. What the
desktop does in two programs and three steps, this does in one.

That single difference is behind most of what follows: anything the desktop
launcher can be TOLD, by editing a settings file with a keyboard, the app has
to be able to be ASKED, with a thumb.

## Where a device keeps things

`/sdcard/Android/data/org.platrevamp.handheld/files` is the app's own external
directory. It needs no permission from the app and no All Files Access, and a
person can reach it with any file manager or `adb push`, which is why the
cartridge goes there.

    files/
      pokeplatinum.us.nds        the player's own image, or any name (below)
      platrevamp.env                one KEY=VALUE a line; every PC_* knob
      platrevamp.log                the frontend's log
      platrevamp-view.log           the window's, including the audio ring
      mods/                      content packages
      save/                      the offline save, its sessions and reports

Saves and the token live in `internalDataPath`, which `adb` cannot read on a
release build. `XDG_CONFIG_HOME` in `platrevamp.env` moves the settings, the
token and the cartridge choices somewhere readable, which is how a device is
debugged without the owner's password.

**The modes matter and cost a day when they are wrong.** The storage layer
applies the app's umask, which is 0007 here: a directory the app makes at
0755 lands as `drwxr-s---`, group read and execute and no write. `adb push`
and every file manager are then refused while `ls` shows the folder plainly,
and it cannot even be emptied and remade, because unlinking an entry needs
write on the folder itself. The directory ABOVE it is `drwxrws---`, made by
the system, which is why pushing a cartridge into `files/` has always worked.
`mods/` is now made at the front door at 0770 for exactly this reason, and an
older build's 0750 one is widened. A file pushed by `adb` also needs
`chmod 666` before the app can read it, and a staged directory needs
`chmod -R a+rX` or it reads as `modfs: unknown package`.

## The three cartridges

The door has a slot each for Platinum, Heart Gold and Black, and Play is
refused until all three are there. Platinum is the image the game runs on;
the other two are asked for as proof the player owns the game, and are read
for the content below.

A slot takes a document from the system picker, whose URI is the truth: the
footer asks the provider live, so deleting the file flips the face. The boot
reads a cached copy cut from the granted fd, stamped with the source's URI and
size so an unchanged cartridge is copied once. A slot also takes a path, and
Heart Gold and Black are found automatically beside a Platinum named by path,
which is what makes `adb push` of three files into `files/` a working setup.

`mmo/CARTRIDGES` is the only list of cartridges this client knows, and the
door reads it, so a build added there is a build the door accepts the same
day. The Heart Gold slot takes Soul Silver and the Black slot takes White:
the twin is the same game.

## Content packages, and how one reaches a device

A content package is a directory under `files/mods` with a `mod.toml` in it.
Three kinds reach a device by three different routes, and the difference is
worth holding on to:

* **Composed at Play, from the player's own cartridge.** The soundtrack
  (`sound_XX_YY`) and the follower package (`followers`) are built on the
  device the first time they are needed and kept. Both are asked EVERY press
  rather than only when the folder is empty: each stamps what it made, and the
  stamp is what lets a package be refilled when something around it changes.
  Gating on the folder existing defeats that, which is how `followers` and
  `hgss` came to claim the same 189 members of `mmodel.narc`.
* **Named if present.** `imports` is the Gen 5 species content. Nothing on
  the device can produce it yet (see below), so it is named when it is there
  and its absence is said in the log rather than passed over in silence.
* **Chosen.** `hgss` is Johto and Kanto, 538 maps out of the player's Heart
  Gold. A world package changes which region a player can walk into, so it is
  a choice somebody makes rather than one an install makes for them. The
  desktop makes that choice in a typed `mods` row; the app has the World row
  on the settings face, since a handheld has no keyboard to type one on.

Staging a package by hand, which is the only route for `imports` today:

    tar -cf mods.tar -C mmo/mods imports hgss     # one tar, not a directory push
    adb push mods.tar /data/local/tmp
    adb shell "cd <files>/mods && tar -xf /data/local/tmp/mods.tar"
    adb shell "chmod -R a+rX <files>/mods/imports <files>/mods/hgss"

183 MB pushes in about two seconds and unpacks in seven. A 22,000 file
directory push takes far longer. `chmod` the PACKAGES, not `mods/` itself:
shell is not its creator and cannot change its mode, which is correct and
does not matter.

## What is deferred

None of the following is broken. Each is work that has not been done, written
down here so the next run starts from what is true rather than rediscovering
it.

### The Gen 5 fill, phases 3 to 5

The state, and every row of it is a package archive:

| what | where | done |
| --- | --- | --- |
| the shared cartridge reader | `launcher/nitrorom.c` | yes |
| species, learnsets, evolutions, icons | `launcher/speciescompose.c` | yes |
| the two name banks | same | yes |
| the animation loops, 7824 members | same | yes |
| the shared sprite composer | `src/blackcompose.c` | yes |
| **the sheets: `pl_pokegra` and `height`** | | **no** |
| **the 92 moves: table, text, animation, stub** | | **no** |
| **the seam: an `_ensure` beside the other two** | | **no** |

Everything marked done comes out byte-identical to `tools/portspecies.py` on
the same two cartridges, and is held two ways: the appended members match the
tool's, and the shared range (every species BOTH games have) rebuilds from
the cartridge and matches this game's own archive at the tool's own counts.

**Nothing calls any of it yet, on purpose.** Seven archives are read for a
species the client is asked to draw, and a package holding some of them is a
Pokemon that exists in a box and cannot be looked at. The seam is last.

What the sheets need, and why the composer was split first: a Gen 5 sprite is
a character map, a bank of cells, a cell animation per moving part and a
multi-cell saying where each part sits. `src/blackcompose.c` composes one and
is shared with the plugin that draws the same loop live, so the fill inherits
an oracle instead of needing a new one. What remains is the fill's own half:
choosing eight keyframes out of a period, fitting them to the frame, seating
each by its height byte, and encoding the strip.

Two archives in the package come from Heart Gold rather than Black and go
through the recipe porter instead: `trgra` (five members) and `item_icon`
(two). `cries.bin` is a third door again (`tools/portcries.py`).

### A save that needs a package to be readable

Opening an exported offline save WITHOUT `imports` present crashes: the party
holds Gen 5 species and the species lookup dereferences null rather than
refusing. Two separate things are behind that one signal:

1. The client should refuse a species it has no art for, by name, the way it
   already declines an unfilled follower. That is a defect on its own terms
   and the fix does not depend on anything below.
2. An offline save has been described as the cartridge's own image with
   nothing of ours inside, so that any revision reads it. That is not true of
   a save carrying ported species: it needs a runtime package to be READABLE
   and not merely to look right. Whether the answer is that exports refuse
   without the package, or that offline saves stop claiming to be plain
   Platinum images, is a decision about what an offline save IS.

### Not yet measured

* **The full suite has not been run** against the current tree.
  `tests/play_test.sh` and `tests/contest_test.sh` sign in as `test` and
  `admin`, the server allows one session an account, and `test` is the
  owner's own, so running it while somebody is playing evicts them and reads
  from their end as a server fault. Run it when the servers are free.
* **`hgss` on a device has never been walked into.** It loads and the member
  collision behind it is fixed, and that is the whole of what is known.
* **The panel's refresh rate is per session, not per device.** The RG556
  reports 59.97, 60.01 and 59.92 Hz across three boots with nothing changed
  but a restart. All three lock, so nothing here is at risk, but a device
  nearer an edge of the pacing band would lock on one boot and not the next,
  and the `vsync:` line is the only place that says which happened.

## Two habits this platform rewards

**Ask which input this platform does not supply, before asking what the logic
got wrong.** Four defects in one day had the same shape: a mechanism that
exists, is correct and works, with one of its inputs never wired up here. The
follower fill allocates its member base over the `mods` row and the app has no
such row. The display lock had nothing carrying the vsync mark across a
process boundary. A content package could be named and never delivered. Each
presents as the mechanism being broken rather than absent, and each survives
review because the code reads correct, which it is.

**A mechanism that works can still fail the person in front of it.** Three
messages were wrong this way and every one was found by somebody using the app
cold, never by reading it: a composition step that announced itself as
"reading ... this happens once" and was taken for an update; a refusal that
named the server when nothing was listening at all; an offline row that opens
the game's own title screen without saying the exported character is behind
CONTINUE and that NEW GAME overwrites it.
