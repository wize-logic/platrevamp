# The game on an Anbernic Linux handheld

`mmo/anbernic/build.sh` builds the client for a handheld that runs Linux and
packs it as a [PortMaster](https://portmaster.games) port, which is what the
Ports menu of ROCKNIX and the other firmwares expects. The first device is the
RG DS Plus. An Anbernic that runs Android, such as the RG556, takes the APK
instead ([ANDROID.md](ANDROID.md)).

    SERVER_HOST=<address> SERVER_ROOT_KEY=<game.public.pem> mmo/anbernic/build.sh

It needs Docker and the engine's ROM build (`make BUILD=build/rom rom` in
`engine/`). The result is `mmo/build/dist/rg-ds-plus-r<revision>/platrevamp.zip`.
The server is compiled in, as in every build. Without `SERVER_HOST` the build
can only be played offline, and it says so.

## On the device

1. Unzip into `roms/ports`, or `Ports` on Anbernic's own system, so that
   `Platinum Revamped.sh` and `platrevamp/` are directly in it. Windows'
   "Extract all" adds a folder around them, and a menu does not look inside it.
2. Keep the three cartridge images with the other DS games: `Roms/NDS` on
   Anbernic's own system, on either card, or `roms/nds` elsewhere. They must be
   `.nds` files, not archives, and may have any names, because the script reads
   the code in each header. It remembers what it found in `launcher.cfg` and
   looks again when a file is gone. `platrevamp/rom` still works, last of all.
3. Put the account in `platrevamp/settings.txt`, since there is no keyboard.
   `start=online` or `start=offline` goes past the front door.

`platrevamp/log.txt` says what the start script found: the firmware, whether
its kernel can hold the game's memory map (`pc-probe`), and which screens it
got. `platrevamp/logs` has the game's and the window's own.

## Three programs

| file | what it is | what it needs |
| --- | --- | --- |
| `pokeplatinum` | the game, 32-bit, linked static | a kernel that runs 32-bit code |
| `platrevamp-view` | the window, 64-bit | the firmware's SDL2 |
| `platrevamp` | the menu, 64-bit; it starts the other two | the firmware's SDL2 |

The game can only be 32-bit (`Makefile.arm`), and Anbernic's own system has no
32-bit library on it: the RG DS Plus's log of 2026-12-25 says so, and says its
kernel runs the code and holds the memory map. So the two that draw are native,
as they are in a desktop working tree, and meet the game in shared memory.

## Anbernic's own system

It is Buildroot, 64-bit throughout, with SDL2 2.32 under Weston (the RG DS
Plus's logs of 2026-12-25). It runs scripts in `Ports` with or without
PortMaster, and SDL sees two displays, 0 the top panel and 1 the bottom. No one window can lie over
both, so the front door and the game's window each open one on both
(`PLATREVAMP_DISPLAYS`; `hand_open`, `viewer_open_two`): the world or a picture
on the first, the touch screen, the UI and the menus on the second. The touch
panel's window is always opened first. Weston has a new window on the first
display for a moment, and SDL minimizes whatever was fullscreen there.

**Touch** is read from the kernel (`viewer/handheld.h`, `PLATREVAMP_TOUCH`), as
Weston gives the bottom panel's touches to the top window. Anbernic's
menu also turns the panel off when it starts a port, by writing 1 to
`/sys/class/anbernic_misc/tpctrl`; the script writes 0 and puts it back at the
end.

**The picture** is the DS's own (`PLATREVAMP_DS_PICTURE`, `plan_build`): 256x192,
retail's camera distance, no SD, HD or Ultra and no wider view, all of which put
pixels of two sizes on a screen that is exactly four DS screens across. It is a
whole multiple of the DS's on each panel, and its filter is
set on the textures, because `SDL_RENDER_SCALE_QUALITY` in the environment
outranks the hint and softens it.

**The buttons** come from the `.conf` (`PLATREVAMP_PAD_MAP`), by place. A mapping
in `SDL_GAMECONTROLLERCONFIG` outranks one a program adds, and the firmware's
goes by the letters, which swaps A with B: it is put aside. The front door's
D-pad, A and B are `launcher/launch_hand.c`, which is only in this build. The
window's log names each button as it is first pressed.

**The overworld runs at the DS's thirty**, and there is no setting for it: sixty
is twice the game's own work. Outdoors that did not fit in a frame, and
the pacer paid for it with every picture there was: 56 frames a second and
nothing on the screen (2026-12-26). Now a frame nobody will see is not composed
(`pc_gpu2d_skip_next`), never more than three in a row go unseen, and a 3D list
already drawn is kept for the second refresh (`PC_REUSE_3D`).

**The front door has one page of settings** there (`draw_hand_settings`): the
buttons, the soundtrack and sound. The rest are a
desktop's, or are the script's to settle.

**The card is left alone while the game runs.** Logs are in `/tmp` and are copied
to `platrevamp/logs` now and then and at the end, Platinum is read into memory
once, and only a new save is flushed at once. Flushing everything every five
seconds, as the script once did, stalled the game as often. The script also runs
the cores at full speed and puts their governor back at the end; `threads` in
the `.conf` is how many draw. `pc-pace:` lines in the game's log say how fast it
ran.

The window opens before the game does there and says it is loading. That is
also what lets Select + Start stop a game that is still loading: PortMaster's
shortcut closes the window, and with none to close the only way out was the
power button, on a card that was mounted.

## The port

`mmo/anbernic/port` holds what PortMaster reads (`port.json`, `gameinfo.xml`,
`README.md`, the screenshot) and the start script, which is PortMaster's own
template and then two things of ours:

* **Both screens**, below.
* **The cartridge**, found by the code in its header.

This is a build for a player's own device. It is not fit to submit to
PortMaster as it stands: a decompilation of a Nintendo game has to be vetted
there first, and a port has to be tested on several firmwares.

## The two screens

| the firmware's compositor | what the player gets |
| --- | --- |
| sway, as on ROCKNIX through 20261202 | the world on the top panel; the game's touch screen and the MMO UI on the bottom one |
| none that sway's commands reach, with two panels, as on Anbernic's own | the same, in a window on each |
| one panel | one window, in the `fill` layout |

ROCKNIX's development branch has moved this device to KWin, so a later release
will take the second row until the script learns to ask KWin.

Under sway there is no second window. The script puts the panels side by side in sway's
layout and lays the game's window over the pair, so the `wide` layout lands one
DS screen on each at exactly four times its size. With `PLATREVAMP_TWO_PANELS`
set, the window puts the UI layer on the bottom panel ([UI.md](UI.md), "The
canvas") and takes that value as its app id, which is how sway tells it from the
front door. ROCKNIX keeps the bottom panel off and scales its touch for an
arrangement of its own, so the script states the panel's power, its place and
its touch, and reloads sway's configuration when the game ends.

## Adding a device

Add `mmo/anbernic/<name>.conf` with its panels and connectors, then build with
`--device <name>`. The programs are the same for every 64-bit ARM Linux handheld;
only the package differs. A device with one panel needs the script to learn
about it first: today every `.conf` names two.
