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
      mods/                      content packages, most of them composed here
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

`mmo/data/CARTRIDGES` is the only list of cartridges this client knows, and the
door reads it, so a build added there is a build the door accepts the same
day. The Heart Gold slot takes Soul Silver and the Black slot takes White:
the twin is the same game.

## Content packages, and how one reaches a device

A content package is a directory under `files/mods` with a `mod.toml` in it.
Three kinds reach a device by three different routes, and the difference is
worth holding on to:

* **Composed at Play, from the player's own cartridges.** The soundtrack
  (`sound_XX_YY`), the follower package (`followers`) and `imports` are built
  on the device the first time they are needed and kept. Each is asked EVERY
  press rather than only when the folder is empty: each stamps what it made,
  and the stamp is what lets a package be refilled when something around it
  changes. Gating on the folder existing defeats that, which is how
  `followers` and `hgss` came to claim the same 189 members of `mmodel.narc`.
  `imports` is the whole of the Gen 5 content, 141 MB of it, and it takes ten
  seconds on the RG556 (measured 2026-09-09, below).
* **Chosen.** `hgss` is Johto and Kanto, 538 maps out of the player's Heart
  Gold. A world package changes which region a player can walk into, so it is
  a choice somebody makes rather than one an install makes for them. The
  desktop makes that choice in a typed `mods` row; the app has the World row
  on the settings face, since a handheld has no keyboard to type one on. It is
  also the only package still staged by hand.

Staging a package by hand, which is the route for `hgss` and for anything a
run wants to put in front of the app before the fill writes it:

    tar -cf mods.tar -C mmo/mods hgss             # one tar, not a directory push
    adb push mods.tar /data/local/tmp
    adb shell "cd <files>/mods && tar -xf /data/local/tmp/mods.tar"
    adb shell "chmod -R a+rX <files>/mods/hgss"

183 MB pushes in about two seconds and unpacks in seven. A 22,000 file
directory push takes far longer. `chmod` the PACKAGES, not `mods/` itself:
shell is not its creator and cannot change its mode, which is correct and
does not matter.

A staged `imports` is LEFT ALONE by the fill: a package directory with no
stamp of ours in it is somebody's staged copy, and the two are byte for byte
the same package, so composing over it would spend ten seconds arriving where
it already was.

## The Gen 5 fill, and what holds it

The whole of it is C now, and a press of Play composes it. The state, every row
of it a package archive:

| what | where | held against |
| --- | --- | --- |
| the shared cartridge reader | `launcher/nitrorom.c` | both older composers use it |
| species, learnsets, evolutions, icons | `launcher/speciescompose.c` | `tools/portspecies.py` |
| the two name banks | same | same |
| the animation loops, 7824 members | same | same |
| the sheets: `pl_pokegra` and `height` | same | `tools/portsprites.py` |
| the 92 moves: table, text, animation, stub | same | `tools/portmoves.py` |
| the 41 abilities: three banks | same | `tools/portabilities.py` |
| the 156 Pokedex pages: two arrays, four banks | same | `tools/portdex.py` |
| the cries | `launcher/soundcompose.c` | `tools/portcries.py` |
| the seam | `mmo_speciescompose_ensure` | `tests/import_test.sh` |

**Every byte of it is the tools' own answer.** A package composed by the client
and the package the Python writes are identical over all 15,113 members and
`cries.bin` -- on this desktop and on the RG556, which is a different
architecture running a different compiler's floating point. What the fill adds
to a tree that has the tools is nothing at all; what it adds to every other
machine in the world is the content.

The composing and the PLACEMENT are shared with the plugin that draws the same
loop live (`src/blackcompose.c`): the change map, the loop's box, the fit into a
frame and the height byte are one body called by both, so a baked strip and the
loop drawn over it cannot be measured differently. Moving the placement there
is also what made the byte-identity possible, and it cost one real change:
`struct face.factor` is a double, because two of a sprite's sixteen colours can
sit 0.0004 apart in 25 from an averaged pixel and in float the bake and the tool
chose differently on 332 pixels of four faces.

The seam is `mmo_speciescompose_ensure`, beside the soundtrack's and the
follower's in `launcher.c` and in the app's `fd_go`. It is asked every press and
answers from a stamp in 3 ms when the package is already this build's; a
refusal is said and played through, because a missing `imports` is Platinum's
own art and a species declined by name rather than a file the engine will fail
to open. `platrevamp-launch --fill-imports` drives exactly what a press drives.

Two archives in the tree's own `imports` come from Heart Gold rather than Black
and are NOT composed: `trgra` (five members) and `item_icon` (two). They are not
a gap. They are the five lines of `mods/imports/port.recipe`, a demonstration of
the recipe door from 2026-08-21 -- three Johto starters wearing the Sinnoh
starters' numbers (since overwritten by the sprite fill), an Apricorn icon on
the Cherish Ball and Falkner standing where a Youngster does. Absent, the base
game's own icon and trainer picture answer, which is what should happen.

## What the fill costs a device

Measured on the RG556 on 2026-09-09, armeabi-v7a, cartridges read off
`/sdcard`, package written to `/data/local/tmp`:

| step | seconds |
| --- | --- |
| tables, names, icons, evolutions | 0.90 |
| the animation loops, 52 MB carried | 0.49 |
| the battle sheets, 1464 faces baked | 8.19 |
| the 92 moves | 0.27 |
| the 41 abilities | 0.25 |
| the cries | 0.20 |
| **total** | **10.30** |

Six seconds of that on this desktop. It was the open question phase 3 was not
allowed to be called done without: the Python bake is about ten seconds a
SPECIES, so a C bake that scaled the same way would have been a fill nobody
could sit through and would have needed a progress bar of its own. It does not.
The lines it already prints, one every 64 species, are the whole of what the
wait needs -- and the second press does not compose at all.

## A save that names a ported species

Opening an exported offline save WITHOUT `imports` present used to crash: the
party holds Gen 5 species and the species lookup ran off the end of a
508-member `pl_personal` rather than refusing. Two separate things were behind
that one signal, and both are answered now.

1. The client refuses a species it has no art for, by name, the way it already
   declines an unfilled follower (`e8d47f0b`, and the walk asks before anything
   reads a level or a gender).
2. **An offline save IS the cartridge's own image, with nothing of ours inside
   it, and the requirement is spoken by the READER.** It stays a plain Platinum
   save that any revision can open; a save whose party names a ported species
   is refused at the character select with the CARTRIDGE named, not the
   package: `SPECIES 634 NEEDS YOUR BLACK CARTRIDGE`.

   That only became an answer when the fill landed. "You need the IMPORTS
   package" named a thing that existed on one machine in the world, so the
   sentence was true and useless; the package is composed from the player's own
   cartridge at the next Play now, so the same refusal names a row on the
   settings face and a ten-second wait.

   The two alternatives and their cost, since both were live questions. An
   EXPORT that refused without the package would refuse to hand a player their
   own game over a client-side state that fixes itself at the next press -- and
   the server keeps giving out these species, so one in the party would mean a
   character that can never go offline at all. A save that stopped claiming to
   be a plain Platinum image would carry a manifest of ours inside the one file
   deliberately kept free of it, and every reader of one would have to learn the
   new shape to say the sentence the reader already says.

## One size does not fit all: the defaults a device earns

The app used to carry the RG556's answers as constants -- four render
threads, UI scale 2, SD, the big layout -- each measured on that device and
wrong on the next. `android/src/mmo_device_rules.c` turns them into a
function of what the device says about itself, and `android/src/mmo_device.c`
is the probe that asks: the panel's pixels and density (the configuration,
then the window), the cores and each one's ceiling (`cpuinfo_max_freq`, which
is what tells an A76 from an A55), the memory and `ro.config.low_ram`, and the
GL driver's name through a 1x1 pbuffer before any window exists. The log
prints two `device:` lines at start -- the facts and the defaults with the
rule that set each -- and `tests/device_test.c` holds a table of known
devices to the rules on the desktop.

| default | rule | the RG556 |
| --- | --- | --- |
| `PC_THREADS` | the big cores, never more than cpus minus two, 1..8; topology unreadable: cpus minus two capped at four | 4 |
| `hd3d` | never sharper than the glass (rows / 192, 2..4), and HD only with four or more workers and a hardware GL | HD |
| `ui-scale` | round(dpi / 180), 1..4, stepped down while the window would have under 320 logical rows | 2 |

Every one of these is a DEFAULT: `platrevamp.env` and a row in `launcher.cfg`
both win over it, and the file written at the first Play carries the value
the device earned, so a player's later choice is never overwritten by a
rule. `ULTRA` is never a default; it is a row on the face for a player who
has measured their own device. A device that reports nothing gets exactly
the old constants.

**The other end of the frame budget is the lighting**, and since 2026-09-14
it has rows of its own: Lighting (DS / per pixel / per pixel + shadows),
Lamps at night and Water, in the desktop file's own `light`, `lamps` and
`water` keys. The device pays for all three -- the sun's shadow map, the
pools of light at the map's lamps and the water's sparkle are drawn on top
of whatever `hd3d` costs -- so a player who wants the frame back has
somewhere on the glass to say so, which is the whole reason they are rows
here rather than knobs in `platrevamp.env`.

**They do not turn the producer off**, and that is the one place the app and
the desktop differ. gl is also keep mode here (the 3D layer stays on the GPU
as an EGLImage instead of landing in the rows), so it is the fast path
whatever the lighting says, and `mmo_android_main.c` asks for it on its own
terms. `light vanilla` on this device means the lit program stands down; on
the desktop, where there is no keep mode and the rasterizer is both the
default and the oracle, it means the software rasterizer draws.

**And what the device actually held, kept between sessions.** The rules
say what a device should hold from its specs; `android/src/mmo_calibrate.c`
counts what it did. The engine already prints a verdict every 300 frames
(`pc-pace: ... (N of 300 frames late, K pictures skipped)`) and a line when
the dynamic 3D step-down drops a scale, and both pass through the app's log
pump on their way to logcat, so they are read there and nothing in the
engine changes. A session long enough to be evidence (a minute of paced
frames past the boot) is folded into `calibration` beside `launcher.cfg`:

| the session was | which means | the cap |
| --- | --- | --- |
| bad: 3% late, or 2% of pictures skipped, or a step-down more than once a minute | this device cannot hold that level | one below the level it ran at, never below SD |
| clean: under 0.5% late, under 0.2% skipped, no step-downs, twice in a row | it has room | one up, never above the rules' answer |
| anything else | an ordinary session | unchanged, and the clean streak resets |

The fold always starts from the file as loaded, so the flush on pause, at
the end and once a minute (a killed app has no end) counts a session once.
Nothing between the pause and the resume counts, nor the block that
straddles the return: a backgrounded session keeps running on purpose (it
owes the server its side of the conversation) but Android moves it to the
little cores and takes its window, and 28 minutes of that once taught a
device "cap 2" with the screen off. A file with no `ran` line was written
before that rule and is discarded on load.

The file also keeps `ran`, the level the session spent most of its time at
after the engine's own step-downs, beside `level`, the one it asked for --
the store follows the scaler's four lines (`internal resolution now`, `room
again`, `trying`, `does not hold here`) and credits each five-second block
to the level in force. The hd3d row on the face reads what will run, in the
order the causes take effect: `SD (env)` when `platrevamp.env` names `PC_HD3D`
(it wins over every row); `AUTO (SD, measured)` when the cap took the rules'
level down, otherwise `AUTO (HD)`; `ULTRA (ran at SD)` when the last session
asked for this row and mostly ran below it; the plain level otherwise.
`auto` is what the file says while that step is chosen, and the answer is
resolved at each Play from the rules and the cap, so the file never freezes a
level. It is no longer the step a device starts on: since 2026-09-15 both
front doors default to a NAMED level, HD, because a row that says AUTO says
nothing about what will run until it has run (owner's call). AUTO, SD, HD and
ULTRA are all still the player's to pick, and a forced ULTRA that dropped
pictures still teaches AUTO. The log says `calibration: hd3d 4 (ran at 2) for 312 s, 8 of
18000 late ... -- held (cap 0, rule 3)` at every flush. `tests/device_test.c`
pins the fold.

**The measurements the rules stand on** are the RG556's, in the notes on the
worker pool (eight workers on eight cores starved the surface thread; six
put two on the little cores and doubled the worst frame; four held) and on
the HD envelope (HD holds 60 through 48,993 presents of real play, and the
title demo, which cannot, is what `PC_HD3D_DYNAMIC` steps down for). The
other rows of the table are reasoned from those, which is why they are
pinned in a test rather than trusted.

## The 3D layer stays on the GPU

The port's GPU producer (`PC_GPU3D=gl`) used to draw the 3D layer into a
framebuffer and read it back into the rasterizer's rows so that nothing
downstream knew which renderer had answered -- and on this device that
readback was the frame: 21 ms at ULTRA with the CPU idle. The app now asks
the engine to keep its frames instead (the engine's `pc_gpu3d_gl.h` keep
mode): the producer draws into a ring of three textures, exports each as an
EGLImage, and fences every frame; the 2D engine composes the picture with
the 3D layer absent and writes down, per native pixel, what its blend unit
would have needed; the page (version 1008) carries that block natively
instead of a picture replicated S times; and the window's shim
(`android/sdlshim/sdlshim.c`) binds the slot's image, waits on the engine's
fence, draws the engine's own combine shader (`pc_gpu3d_combine.h`, the DS
blend unit in integer GLSL) at the grid into a texture of its own, and shows
that where the viewer draws the game. The shader is proved against the CPU
compose byte for byte on the desktop (`PC_GPU3D_KEEP_CHECK`).

Measured on the RG556 at `hd3d ultra` with the scaler off, five and a half
minutes running round Jubilife: 60.0 fps on the glass in every ten-second
window after the join, 12 late frames of 19,800, no picture skipped, where
the soft rasterizer at SD gave 4.4% late and the readback path at HD lost
half its frames. The app turns this on when the shim's combine program
compiles on the display (`hd3d: the combine runs here` in the log) and
`PC_GPU3D=soft` in platrevamp.env turns it off. Frames the game captures with
DISPCAPCNT (a fade's first frame, the encounter slice) and frames the
producer refuses still take the readback path, one frame at a time.

## The keyboard is the system's

A text field on the desktop is typed on a real keyboard; on a handheld the
glass is the only keyboard there is, and the app used to draw one of its own
over the right half of the screen. It draws none now. When a field opens
(`SDL_StartTextInput`, from the chat line, the search box, the mail composer,
the character creator or the front door's name and password) the shim asks
the activity to raise the device's own input method, and what is typed on it
arrives in the game as the same `SDL_TEXTINPUT` and `SDL_KEYDOWN` events a
desktop keyboard makes. Nothing above the shim knows the difference.

**Why there is Java in it.** An input method types into an `InputConnection`,
an object the framework asks the focused view for, and the NDK has no way to
supply one. Without it an IME falls back to key events, which carry a keycode
and lose everything else: a word swiped, a suggestion taken, any character
that is not a key on a US layout. So `PlatRevampActivity` holds a view whose
only job is to have focus and answer `onCreateInputConnection`, which makes
the keyboard the fourth job of the one Java class, and the same shape as the
other three: a framework object with no C entry point.

**What crosses to C is bytes down a pipe**, not a JNI callback. The C side
makes the pipe at start, hands the write end over (`imeAttach`) and reads the
other end on the looper it already runs, so a keystroke wakes the glue thread
the way an input event does and there is no `RegisterNatives`, no
`JNI_OnLoad` and no thread the C side did not have. The stream is UTF-8 text
with a few control bytes for the edits a character stream cannot say
(backspace, delete, the SEND key, the caret keys) and one record for the rows
of glass the keyboard covers; the values are written out in
`PlatRevampActivity.java` and `sdlshim.c`, "The keyboard".

**The connection keeps a mirror of the line.** The keyboard reads what is
before the caret to correct a word it committed, so the connection holds its
own copy (the `Editable` the base class edits) and sends every edit as the
difference against what C was last told: delete this many, insert these. An
edit that reaches the end of the line is anchored with END rather than
counted from the last caret, so a field that quietly capped the line, or was
typed into by the pen as well, still deletes the character the player sees.
The mirror is emptied every time a field opens: the name box and the
password box open one after the other and must not carry the name across.

**The window lays itself out above the keyboard.** The keyboard takes the
bottom of the glass, which is where the chat line composes, so while it is up
the output size the viewer reads is the glass above it, and the viewer lays
itself out again the way it does for a desktop window being resized. The
surface itself is never resized (`SOFT_INPUT_ADJUST_NOTHING`, set in
`onCreate` after `super` because `NativeActivity` sets its own mode over the
manifest's, and `STATE_ALWAYS_HIDDEN` for the same reason: with a focused
editor view and `STATE_UNSPECIFIED` the framework raised the keyboard on its
own the first time a dialog closed over the door).

**Two things the player can do with it.** Back puts the keyboard away and
leaves the field open with its half-typed line; the next finger on the glass
asks for it back, and still goes where it was going. The SEND key is the
line being sent, which on the front door moves from the name to the
password and then submits.

Measured on the RG556 (Android 14, the AOSP keyboard) on 2026-09-11: the door
slides to the top-left, `hello`, a backspace, a space and `w` land as
`hell w`, SEND moves to the password, three masked characters, SEND submits
and the keyboard leaves with the layout restored. The keyboard covers 609 of
the 1080 rows on that panel.

## The name and the icon

The app is **Platinum Revamped** and its icon is the site's favicon on white.
Both are set as defaults in `mmo/Makefile.android`, so every APK carries them
-- a hand build, an emulator run and the one `mmo/dist.sh` hands to
`publish.sh` are the same app with the same name and the same mark. Neither
`dist.sh` nor `publish.sh` passes a brand of its own; there is nothing for
either to remember.

Both are still build knobs, and nothing about rebranding a build requires
editing a tracked file:

    make -f mmo/Makefile.android APK_LABEL='Kanto Online' apk
    make -f mmo/Makefile.android APK_ICON=~/art/kanto.png apk
    make -f mmo/Makefile.android APK_LABEL='Kanto Online' \
         APK_ICON=~/art/kanto.png APK_ICON_BG=2E7D32 apk

`APK_LABEL` is the name a launcher writes under the icon and the name the
installer says it is about to install. It defaults to `Platinum Revamped`. The
manifest carries `@string/app_name` in both places rather than a literal,
which is the change that made the knob possible at all;
`mmo/android/res/values/strings.xml` holds the same name, but only as what
this tree would say if it were ever compiled without the makefile -- the
staged copy always wins.

`APK_ICON` is ONE square image and the packaging cuts it three ways, which is
the part worth knowing before handing one over. Since API 26 -- this app's
minimum, so every device it ships to -- a launcher draws an **adaptive** icon:
a background layer and a foreground layer, each 108dp square, masked to
whatever shape that launcher likes and animated against each other. Only the
middle two thirds of the square is guaranteed to survive the mask. So the art
is scaled into that safe zone rather than dropped in whole (a round mask would
otherwise bite its corners off), the ground behind it comes from
`APK_ICON_BG`, and the legacy `ic_launcher.png` is rewritten too for the share
sheets and tools that still read it. Aspect ratio is kept: a wide logo is
centred, never stretched.

`APK_ICON` defaults to `web/public/icon-512.png`, which is the site's favicon
and not a copy of it: `web/public/favicon.svg` is that exact PNG wrapped in an
`<image>` element, so redrawing the site's mark redraws the app's. The
committed `mmo/android/res/mipmap*` art stays in the tree as its own fallback
and is what a build that sets `APK_ICON=` empty packages.

`APK_ICON_BG` takes a colour or a path to an image. **Write the colour with no
leading `#`**: a `#` starts a comment in a makefile, so `APK_ICON_BG=#2E7D32`
sets it EMPTY and every icon comes out on a transparent ground. On the command
line either spelling works if it is quoted. The default is `FFFFFF`: the
favicon is a dark rounded square drawn to sit on a page, and white is what
keeps it readable in the corners a launcher's mask leaves showing, on any
wallpaper.

**How it works, and why it is staged rather than overlaid.** aapt2 no longer
compiles `mmo/android/res` directly. `mmo/tools/apkbrand.py` copies that tree
to `build/android/gen/res`, writes the label into the copy and regenerates the
icon at all five densities, and aapt2 compiles the copy. Nothing it does
touches a tracked file, whichever way the knobs are set. An aapt2 overlay (`-R` twice) would have been
fewer moving parts, but overlay precedence is per resource and per qualifier,
so an override supplying one density leaves the other four and the adaptive
XML on the old art: a rebranded icon on one device and the original on the
next. A staged tree cannot do that.

**What these do not rename.** The application id stays `org.platrevamp.handheld`
and there is deliberately no knob for it. It is not a display name: it is the
identity Android files the app's data directory under, the identity the
package installer matches an update against, and the identity the update
channel in `FEED.md` hands a new APK to. Change it and the build installs
BESIDE the old one and can never receive an update meant for it, which is a
decision about distribution rather than branding; aapt2's
`--rename-manifest-package` is the one flag for anyone taking it on purpose.
The wordmark the front door draws is a third thing again --
`mmo/res/launcher/wordmark.png`, packaged as an asset -- and so is the release
filename, which `dist.sh` builds out of the revision.

## The emulator, which is qemu

`android/emu.sh` runs the app on the Android emulator -- Google's qemu, with
KVM on this host -- as each of the device classes in `android/emu.conf`: a
720p phone with two big cores, a current 1080p phone, a 1440p flagship, a
cheap tablet, a 4:3 tablet, the RG556's own panel and a one-core box, each
with its own panel, density, core count, memory and GL driver. It needs the
x86 build of the app:

    ./mmo/android/freetype.sh x86                        # once
    make -f mmo/Makefile.android ANDROID_ABI=x86 apk     # build/android-x86/platrevamp.apk
    ./mmo/android/emu.sh check
    ./mmo/android/emu.sh sweep                           # every row of emu.conf
    ./mmo/android/emu.sh run phone-720 90                # one, for 90 s

`ANDROID_ABI=x86` is the same sources through the NDK's i686 compiler, with
the engine driven through `android/engine-x86.mk`, which includes the engine's
own Android makefile and takes out the three ARM-only lines (its header says
which); the engine checkout is not written. The one engine source change it
needed -- the i386 fiber switch typed for clang's tail call -- rides as a mod
patch (`mods/platrevamp/patches/pc/src/pc_os_context.c.patch`).

A run boots a fresh AVD with the row's hardware, installs the APK, pushes
the cartridge, writes an `platrevamp.env` that skips the front door
(`PLATREVAMP_SESSION=0`) and turns the traces on, runs the title demo for a
fixed window, and reads back the `device:` decision, the engine's `pc-pace`
blocks and the window's `view-frames` tally, plus a screenshot, into
`build/emu/<name>/`. The sweep's rows go to `build/emu/sweep.tsv`.

**What it measures and what it does not.** A vCPU is one of this machine's
cores, faster than any phone's, so a frame time here says nothing about a
device. What each row does say: what the app decided on that panel and core
count, whether the layout fits the glass, whether a one- or two-core box
still paces, and how the software GL compares with the host's. The RG556 is
the only real number and stays in its own notes; the emulator is for the
devices that are not on this desk.

## What is deferred

None of the following is broken. Each is work that has not been done, written
down here so the next run starts from what is true rather than rediscovering
it.

* **`hgss` on a device has never been walked into.** It loads and the member
  collision behind it is fixed, and that is the whole of what is known.
* **The system keyboard has been typed on, but not in the game.** The front
  door's fields took a line, a backspace, a space and two SENDs from it over
  adb (above); a chat line in the world, with the chat box moved up above
  the keys, is the human test.
* **Nobody has yet SEEN a ported species on the handheld.** The fill is held to
  the tools byte for byte and the device composes the same bytes as this desk,
  which says the package is right; it does not say the app draws it. That is a
  human test and a run does not tick one.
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
