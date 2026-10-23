# Settings, and which program owns each one

<!-- origin: retail | SETTINGS.md — the config-key groups and the thirty
     bindable actions with their default keys are the 31914 client's own, read
     out of its action table and its own keycode names; the ownership rule and
     everything said about this project's three programs is ours -->

Three programs in this project hold settings — the front door
(`launcher/launch_plan.c`, `$XDG_CONFIG_HOME/platrevamp/launcher.cfg`), the window
(`viewer/`, its argv) and the game itself (the engine's own OPTIONS screen,
written into the save) — and a fourth, the PlatRevamp server, holds the ones that
are account state rather than preferences. A returning PokeMMO player arrives
expecting a fifth arrangement: 31914's, where one `config/main.properties`
holds all 220 of them.

**The rule this page is here to keep: one setting, one owner, and the owner is
whichever program implements the behaviour.** Text speed is the engine's because
the engine's text printer is what reads it. The key map is the window's because
the window is what turns a key into a pad bit. Nothing is stored in two places
and reconciled, because reconciling is what a settings bug looks like from
inside.

There was exactly one setting that broke the rule and it is fixed below.

## The retail client's own surface, by group

220 config keys, all plaintext literals in the decompiled tree, all reachable
from `config/main.properties`. Grouped by prefix, with where the same question
is answered here:

| retail group | keys | who owns the same question here |
|---|---|---|
| `client.ui.*` | 40 | the chat window is the UI layer's box over the picture (Enter or START opens the line; `--ui-screen` and F10 say which screen it draws on); its tabs, languages and filters are still later. `client.ui.login.{username,password,auto}` is `launcher.cfg`'s `user`/`pass`; Remember Me on the login face writes `pass`, and unchecking it forgets the password when the window closes |
| `client.graphics.*` | 32 | the window: `scale`, `render-scale`, `layout`, `filter`, `fit`, `fullscreen`. `scale` is of the 256-column panel; extra published columns do not take layout space. `max_visible_players` is the engine ceiling instead (`PLATREVAMP_CROWD_*`, 12 by measurement) and retail's default for it is **-1**, no limit at all |
| `client.controls.*` | 31 | the window's key map — the table below. `controller_input_maps_gdx` has no counterpart: our gamepad map is positional and not rebindable |
| `client.gui.*` | 25 | the HUD's own geometry. The chat box hangs from its canvas's bottom-left corner and sizes itself from the canvas (mmo/docs/UI.md); headless, the frame still lives on the lower screen while walking and as a strip on the upper screen while composing. `scale.guiscale` is the window's `scale` |
| `client.hotbar.*` | 21 | nothing: there is no hotbar. **Phase 8** when the bag has one |
| `client.sound_engine.*` | 12 | `launcher.cfg`'s `audio`, `audio-device`, `music` and `sfx`. The last two are 0–100 (default 100) and scale the engine's sequence players — FIELD/BGM/ME versus SE/PV — through `Sound_SetPlayerVolume`. The engine's SOUND row is still stereo/mono. Retail defaults both volumes to 50 and also has a MIDI bank (a Java-synth GS/XG choice for its Gen 3 music, `client.sound_engine.midi.*`); our bank to choose is `soundtrack` — whose cartridge's music Sinnoh plays, composed per track rather than synthesized |
| `client.mobile.*`, `client.android.*` | 9 | the app's on-screen pad, which is not retail's setting but answers the same question. A DS's twelve buttons are drawn on the glass when nothing else can send them: `PLATREVAMP_TOUCH_PAD` (auto — drawn until a real gamepad speaks, so a phone keeps it and a handheld with sticks drops it on the first press), `PLATREVAMP_TOUCH_ALPHA` (0–100), `PLATREVAMP_TOUCH_SIZE` (percent), and `PLATREVAMP_TOUCH_FACES` / `PLATREVAMP_TOUCH_DPAD` as `X,Y` or `X%,Y%`. `platrevamp.env` in the app's external directory is where an app with no command line reads them. ABXY is a diamond at the bottom right, riding above where one would naturally sit: the right-hand screen is the DS's touch panel, and because the pad claims a pointer before the pen sees it, a button over a menu is a menu that cannot be tapped at all. The lift is a default, not an answer — no position at the bottom right clears that panel, which is what the two position knobs are for |
| `client.dev.*` | 8 | the port's own `PC_*` flags and `PLATREVAMP_*` reports. A report is all a shipped build answers: the `PLATREVAMP_*` variables that change what the game does rather than what it says go through `platrevamp_dev_env` (`include/endpoint.h`, which holds the rule for choosing) and read as unset unless the build is one from this tree. The plain list, the launcher's handoff and the reports, is in `tests/settings_test.sh`, which reads every `PLATREVAMP_*` name the mod sources hold and fails on one that is on neither side. The same rule holds outside the game, on its own shorter list: the install's own directories and the window's face and theme are a player's, while the one-process page, the Discord identity and socket and the window's self-screenshot are a development build's. |
| `client.gameplay.*` | 6 | `textspeed` is the engine's TEXT SPEED row (retail's scale is 0–4 with a default of 4; the engine's is three values); the rest are behaviours nothing here has |
| `client.roms.*` | 5 | `launcher.cfg`'s `rom`: the Platinum image, or the folder that holds it; Heart Gold and Black are found beside it by header code (any file names) or named by `rom-hg` / `rom-bw`, and Play refuses until all three are there. Retail names five ROMs (`em`, `fr`, `nds`, `nds2`, `nds3`) because it reads its assets out of Gen 3 cartridges — `ASSETS.md` — and we read one |
| `client.misc.*`, `client.mods.*` | 6 | `ignore_feed` is `launcher.cfg`'s `feed`/`feed-key` pair left unset — `FEED.md`. Runtime packages are `launcher.cfg`'s `mods` / `mods-dir` (`PC_MODS` / `PC_MODS_DIR`), not retail's zip-in-`data/mods/` |
| `client.saved_credentials.*` | 3 | see below |
| `force.{ls,gs,cs}.*`, `loginserver.network.client.*` | 8 | compiled in (mmo/src/endpoint.c) |
| everything else | 14 | **Discord presence is `launcher.cfg`'s `discord`** (default on): where the player is and who they are, and nothing else — `mmo/src/presence.c` for the wire and `mods/platrevamp/src/platrevamp_presence.c` for the two facts. Notifications, error reporting, caches, GPU profile and the accessibility workarounds are the other thirteen, and none of those exists here |

## The key map

`viewer/view_input.c` binds by SDL **scancode** — a physical key, so a binding
survives a keyboard-layout change — and the window's own `--bind PAD=KEY`
replaces any of them. The map belongs to the window and only to the window.
What the front door keeps since 2026-08-24 is the player's *overrides*: its
Controls panel lists the twelve buttons, takes the next key pressed for the
one clicked, and writes `launcher.cfg`'s `bind` row in `--bind`'s own syntax,
holding only what differs from the window's defaults — so Defaults on that
panel is simply the row erased, and an untouched map writes nothing. The
panel's copy of the default keys is a transcription of the window's table and
`tests/settings_test.sh` holds the two together.

**The confirm and cancel keys are retail's, not the base port's.** 31914's own
bindable-action table is 30 entries with a default libGDX keycode each, read out
of its class and checked against the bytecode; the eight it shares with a DS pad
are these, and A and B are the opposite way round from the port we build on:

| DS button | retail 31914 | ours | the port's |
|---|---|---|---|
| A | Z | **Z** | X |
| B | X | **X** | Z |
| X | S | S | S |
| Y | A | A | A |
| Up / Down / Left / Right | arrows | arrows | arrows |
| L | *unbound* | Q | Q |
| R | *unbound* | W | W |
| START | *unbound* | Return | Return |
| SELECT | *unbound* | Backspace | Backspace |

Retail binds no L, R, START or SELECT at all: its rewritten client has no need
of them, so those four keep the port's keys, which are also the only prior art
a player of this build has.

**What this build puts on the two the field leaves free.** The engine's own
field reads exactly two buttons — X opens the start menu and Y uses the
registered item (`src/overlay005/field_control.c:128`, `:132`). START opens and
closes chat compose, and **SELECT (Backspace) opens the debug menu**: warps to
the Contest Hall and the Underground, the story flags either of them reads, and
a way to start a contest or go underground outright
(`mods/platrevamp/src/platrevamp_debug.c`). It is **off unless this is a build from
this tree and `PLATREVAMP_DEBUG_MENU=1` is set**, because everything on it is a
thing the server then keeps: a flag written here is reported on c2s 0xCB and
survives a relog, and a warp is reported as ScriptWarpArrived and moves the
stored position. On by default it was a story editor and a teleporter on one
keypress in every shipped build, and on the variable alone it was the same thing
one line of shell away.

The other 22 retail bindings are for screens a DS does not have, and each is
listed here so a phase that builds one knows what key a returning player will
reach for: hotbars 1–9 on `1`–`9`, friends list `V`, bag `B`, trainer `C`,
monster dex `N`, game menu `D`, FAQ `H`, team `G`, trade link `P`, incubator
`I`, next/previous `Page Down`/`Page Up`, screenshot `F11`, hide GUI `F12`.
One key is ours and not retail's: `M` opens the Pokegear, HeartGold's device,
which 31914 has no screen for.

## The one setting that was owned twice

The engine's OPTIONS screen has six rows. Five of them are the engine's own
behaviour and stay there:

| row | field | who implements it |
|---|---|---|
| TEXT SPEED | `textSpeed` | the engine's text printer |
| SOUND | `soundMode` | the engine's mixer (stereo/mono) |
| BATTLE SCENE | `battleScene` | the engine's battle |
| BATTLE STYLE | `battleStyle` | the engine's battle |
| MESSAGE BOX | `frame` | the engine's window frames |
| BUTTON MODE | `buttonMode` | **input — which is the window's** |

BUTTON MODE is the wall. Its three settings — `normal`, `start-is-x` (START
behaves as X) and `l-is-a` (L behaves as A) — are applied by `src/system.c`'s
`ApplyButtonModeToInput` to every frame's key words, *after* the window has
already decided which key is which pad bit, and its value lived in the save
file. Two stores, two screens, and they compose: rebinding confirm in the
launcher and then choosing L IS A in-game leaves two keys confirming and neither
L nor R reaching the game, because that mode clears them.

The engine's `enum ButtonMode` in `include/system.h` has a fourth, `SWAP_XY`,
which `enum OptionsButtonMode` does not expose and no screen can reach. It is
left alone: three is what the game offers, so three is what the front door
offers.

**So the save stopped deciding it.** `PLATREVAMP_BUTTON_MODE` — written by the
front door's `button-mode` setting — is the mode in force.
`mods/platrevamp/src/platrevamp_input.c` holds it; `mods/platrevamp/patches/src/game_options.c.patch`
points the engine's three accessors at it, so `Options_ButtonMode` reports the
host's answer, `Options_SetButtonMode` no longer writes the save's two bits, and
`Options_SetSystemButtonMode` ignores the `SaveData` it is handed. The row still
draws and still shows the mode in force; a change made there does not survive
leaving the screen.

The mode is kept rather than pinned to normal because the gamepad map is
positional and not rebindable, so on a pad the DS-level modes are the only remap
there is. On a keyboard it is redundant: bind the key to `a` in the window.

**Measured, on the fused build, four scripted boots from one save** (start menu
opened with X at frame 2900, one key at 3100, the frame at 3400 digested):

| button mode | L pressed | A pressed | nothing |
|---|---|---|---|
| `normal` | `C9E62A3A14A67EC3` | `DB10E87B23C2B795` | `C9E62A3A14A67EC3` |
| `l-is-a` | `DB10E87B23C2B795` | — | — |

L draws what nothing draws until the host says otherwise, and then it draws what
A draws. `tests/settings_test.sh` is that measurement.

## What the front door keeps

The Android app's front door (`mmo/android/src/mmo_frontdoor.c`) keeps the
same file under the same keys in the app's own config directory, so either
file reads as the other. Its Settings face is the desktop's Graphics face
first, in the desktop's order and with its defaults: 3D detail, overworld
rate, lighting, lamps, water, seasons, cloud shadows, the DS's outline width,
smooth fades, lower 3D when heavy, viewport (all five shapes), render scale,
layout, filter and scaling (fit). Then the device's own rows: UI scale,
music, SFX, button mode, the drawn pad's three, soundtrack and World. Every
one of them is stated into the session the way the desktop plan states it
(PC_FIELD_HZ, PC_HD3D_DYNAMIC, PC_GPU3D_CLOUDS, PC_VIEW_DEPTH,
PC_GPU3D_OUTLINE, PC_ASPECT, the window's --integer / --stretch), and the two
debug-build smoothing rows are stated off as a release desktop states them.
The 3D battle models are a row there too, made from an X or Y chosen in a
fourth slot on the Cartridges face (rom-xy; Play does not need it) by the
desktop's own fill (battle3dcompose.c and mmo/xymodel/, built into the app).
Window scale, fullscreen, Discord, the feed trio, theme, the key map and the
debug rows are the desktop's alone. It asks for the same three cartridges through the system document
picker, one slot at a time, and cuts each into the app's own directory for
the boot and for the soundtrack composer. Its front door is the desktop's:
a PLAY face (PLAY, the offline game; SAVED GAMES; PLAY ONLINE), and behind
PLAY ONLINE the login face with the take-my-save-online box while an offline
save is newer than the server's copy, and BACK.
It plays slot 1 and draws no chooser for the others (`FDL_SLOT`), which is
the folder every version of the app has played.
The steps the desktop takes after a session (closing the offline record,
adopting an exported image, saying that the server took a save) happen at
the next front door there, because on the device the game and the door are
one process and the game ends it.

**`slot` is which saved game, and it is the front door's, not the game's.**
An install holds four (`MMO_LAUNCH_SLOTS`), each a whole save folder: slot 1
is `save/`, the folder every install already has and the only one an older
launcher knows about, and the rest are `save/slot2` and up. The lock that
stops two launchers playing one file is named from the folder, so two slots
are two locks and a session in one does not refuse a session in the other.
Saved games... is where a slot is chosen, where the last ten images of it are
put back, and where one is carried out to a file or brought in from one --
one file holding the save, the report of what is in it and every session
record since the last export, so a game moved to another machine arrives with
the play behind it and can still be checked there. `--slot N`,
`--export-save FILE` and `--import-save FILE` are the same three without the
window.

`launcher.cfg`, 58 keys, eleven of them retired and four the handheld's own,
all fifteen read as nothing, named
at the end of this section — unknown key refused rather than dropped:
`user`, `rom`, `rom-hg`, `rom-bw`, `rom-xy`, `battle3d`, `slot`,
`audio-device`, `feed`, `feed-key`, `feed-url`, `feed-ca`, `scale`, `viewport`, `camera-distance`,
`render-scale`, `hd3d`, `hd3d-dynamic`, `pace`, `field-hz`, `light`, `lamps`,
`water`, `grade`, `clouds`, `textures`, `haze`, `outlines`, `view-depth`, `view-2d`, `layout`,
`filter`, `fit`, `fullscreen`, `dev-mods`, `audio`, `discord`, `music`, `sfx`, `sound`, `soundtrack`,
`soundfont`, `button-mode`, `mods`, `mods-dir`, `theme`, `bind`,
`ui-scale`, `touch`, `touch-alpha`, `touch-size`. The `feed` rows are the update
inventory: the directory of signed documents, the public key they verify
under, the URL (https, or plain http for a server on a laptop) a Play fetches
them (and stale files) from first, and `feed-ca`, a PEM file of certificates
trusted beside the compiled-in roots for an https channel under a private
authority. A release compiles the first three in and a player sets none of
them; each row overrides its compiled half for a tester -- all of it in
FEED.md. `dev-mods` (0 or 1, default 0, Graphics > "Developer
mods" in a development build only) is the gate on the development
first-person, free-movement and Quake mods: on, the front door passes
PLATREVAMP_DEV_MODS=1 and PLATREVAMP_DEBUG_MENU=1, so SELECT opens the debug
menu with its Mods row; off, nothing --
not the menu, not PLATREVAMP_MOVE3D / FIRSTPERSON / QUAKE -- turns one on. A
release build ignores the row.

`fit` defaults to integer: the picture at whole multiples, every DS pixel
the same size (the panel's Scaling row; aspect and stretch are the others).
`view-2d` (smooth text) and `textures` (smooth textures) default to nearest
and off and are debug-build rows: a release (RELEASE=1, no DEV_FEATURES)
shows them as the DS's pixels and launches them off whatever the file says
(mmo_launch_smoothing_allowed).

**The graphics rows a NEW install starts with come from the machine rather
than from this page.** A launch that finds no `launcher.cfg` at all asks the
front door's own GL context what draws here, counts the cores and measures the
display, and sets `hd3d`, `light`, `lamps` and `water` from those facts
(`launcher/host_rules.c`) before the window draws a frame; the line it writes
to `logs/platrevamp-launch.log` names every fact and what each one bought. A
machine with no GPU at all -- llvmpipe, SwiftShader, Windows' GDI fallback --
gets the engine's own rasterizer and the DS's lighting, which is both faster
there and the picture the game was drawn for; an integrated GPU keeps
per-pixel light and the map's lamps and loses the sun's shadow, which costs
more than the two of them together and is all fill rate; a card, or a name the
rules have never heard of, gets what every install used to get. Under four
cores nothing gets the shadow, because the engine bands the raster across a
pool of cores-minus-two. All four stay rows a player can move, an install that
already has a settings file keeps every row in it whoever chose them, and the
defaults named below are what the rules answer for a machine that says
nothing. scale is
auto (the default: a 16:9 size
from the display table) or 1–8. viewport is auto (default, PC_ASPECT=auto),
native, 16:9, 16:10, 4:3 or a width. auto follows the window's own shape as
the player drags it — the 3D camera re-tunes each frame, out to 32:9 (684
columns, the page's cap) and never taller than 4:3, because the DS's 192
rows are fixed; a window outside that range letterboxes under `fit aspect`
and fills under `fit stretch`. The field camera stands at **130** percent of
retail's per-map distance, in every session, and is no longer a setting: the
`camera-distance` row is retired and there is no panel row for it. It travels
as `PLATREVAMP_CAMERA_DISTANCE` into the patched `FieldCamera_Create`, which
scales every map's distance and slides the far plane by the same span. The
angles, fovs and near planes stay retail's and a cutscene's own absolute
camera still lands where it was authored. It is fixed because being a choice
went wrong twice: 200 outran the map blocks the field loads, and narrowing
the ceiling to 130 afterwards refused every config that still said 200,
which stopped the front door starting at all. hd3d is **sd**, **hd**
(default) or **ultra**, and is the one row that stopped being a number: sd is
the engine drawing at 2x and hd at 3x, travelling as PC_HD3D=2 and PC_HD3D=3.
The default is a NAMED step and never the handheld's
first one (owner, 2026-09-15): that front door offers AUTO and writes the word
into this same file, a desktop reads it as no choice at all and keeps the
default, so the level a session runs at is always one the file names.
**hd3d-dynamic** (PC_HD3D_DYNAMIC, on by default) is the row beside it: on,
the game may step the internal resolution down a notch at a time under a
scene the 3D layer cannot hold, and back up when there is room again; off,
the level above is the answer and a scene that cannot be drawn at it drops
pictures instead. It is a row because without one the level a player picks
is not always the level they get: a desktop asking for ULTRA walked down to
SD in twenty seconds and stayed there while holding sixty at every step, so
the steps bought nothing and spent the sharpness that had been asked for. The
console's own 1x is no longer on offer. It was the DS's resolution on a
screen many times its size, and every machine we ship to holds its frames a
step above it, so a config file still holding the old number is read and
moved up one, once: 1 becomes sd, 2 or more becomes hd, and the next save
writes the name. The port itself rasterizes to 4, and since the rasterizer
stopped smearing wide frames there the front door offers it as **ultra**
(PC_HD3D=4); a machine that cannot hold its frames at 4 drops pictures rather
than pacing, so the row is the player's to try. field-hz is 60 (default) or 30 (PC_FIELD_HZ):
the console's overworld ticks thirty times a second, its loop waiting two
vblanks a tick, so a 60 Hz panel shows every field picture twice; 60 ticks
the field once a vblank, each step halved and every counter gated so nothing
plays faster, while battles, menus and the title keep their 30. The engine's
own default stays 30, the console's, so the diff instrument keeps its oracle;
the front door states 60. light is full (default), soft or vanilla
(PC_GPU3D_LIGHT **and PC_GPU3D**: anything but vanilla asks for the gl
producer as well, since nothing else draws any of it — until 2026-09-14 the
row was stated and then drawn by the software rasterizer, which is a setting
that is not one; a machine that can give no context says so and stays soft,
which draws what vanilla would have): how the producer lights the 3D layer, the DS's own
per-vertex light, per pixel from the game's material and lights, or that plus
the sun's shadow from a 2048-square depth map. The sun rides the game's
clock, which is the server's world clock in a session: round from the east at
six through the south at noon to the west at eighteen, then the moon on the
same round with a fainter shadow, the shadow fading out through the hour after
each switch so its direction never jumps. It stays high the whole day, since
this is a town seen from above and a low sun laid every building's shadow
across the street: a wall's shadow is most of the wall's height at six and a
third at noon. Every polygon the game submits casts, on screen or just off it,
and a person's sprite casts standing up and facing the sun; the shadow falls
only on a map under the sky, never in a room, a cave, a battle or on the
title. On the desktop the shadow is crisp where it meets what casts it and
softer the further it falls -- a person's shadow sharp at the feet and soft
at the head (PC_GPU3D_SOFTSHADOW; on by default on the desktop, off on
Android, where the 3 by 3 window stays for the fill rate). From late afternoon to
dawn, people catch a rim of the sun's or a nearby lamp's light on the side
facing it and fall a little darker on the far side (PC_GPU3D_RIM, on with
lighting; 0 turns it off). Under the sky is the map's battle background, not only its type, so
the three lakes, Eterna Forest, Floaroma Meadow, Sendoff Spring, Spear Pillar
and Newmoon/Fullmoon have the sun, its shadows and the clouds like any route
(pc/src/pc_field_sky.c, the same table the grade reads).
(The game's own lights are a headlight and the SDK's defaults at every hour,
so the sun is the port's; PC_GPU3D_SUN fixes one.) Since 2026-09-14 the sun
also lights: outdoors every pixel is the DS's colour times ambient plus sun
by how the surface faces the sun and whether it is in shadow, held so the
game's own day and night colouring keeps its brightness and only the
direction is added. A wall toward the sun sits at the game's colour and a
wall away from it drops toward the ambient, a person standing in shade is
shaded, and the shade's tone is the same 0.62 by day and 0.80 by night the
shadow painted flat before. PC_GPU3D_DAYLIGHT=A,S scales the ambient and
sun columns for tuning; S above one is more contrast. By night the map's
lamps light it too: a street lamp is part of the map's own model under a
material named for what it is, the port watches those names as the map
draws, and every one whose pool reaches the screen becomes a pool of warm
light on the street,
fading in through the hour after eighteen and out through the hour after
five; a cave's stay on, and a lit window is a smaller glow on its own wall.
lamps, water, grade and clouds are the four switches under that row
(PC_GPU3D_LAMPS, PC_GPU3D_WATER, PC_GPU3D_GRADE, PC_GPU3D_CLOUDS, all on,
all nothing at vanilla): the newest things in the picture, kept as switches so a player
can put any of them back the way the DS drew it and look at the two side by
side. grade (the front door's Seasons) lays the season and the place over
the world's colour and never over the text or the menus: the server's
season by the Gen 5 monthly rule -- spring fresh, summer warm, autumn
golden, winter cool and pale -- under the sky, winter always in the snow, a
green-grey in a cave in every season, and nothing indoors; the place is the
map's own battle background, so a lake or Eterna Forest counts as sky. The
hour is not part of it, because the game already colours the hour itself.
PC_GPU3D_GRADE=T,G,S,L fixes the four numbers (temperature, tint,
saturation, lift) for tuning by eye.
view-depth (the front door's Smooth fades, 8 by default, 6 the DS's) keeps
two more bits a channel through the 2D engine's alpha blends, brightness
effects and MASTER_BRIGHT fades (PC_VIEW_DEPTH), and draws a screen fade by
the fade task's own 1/128ths, leaned across each step so it lands on every
value the game writes on the frame it writes it: a fade ramps every frame
or two instead of jumping sixteen times, and the fade's length is the
game's. A pixel no effect touches is the DS's own either way. The handheld
states eight like the desktop since 2026-10-22, and keep mode's combine
shader (pc_gpu3d_combine.h) composes eight too: the page's hd3d_mb carries
the fade's 1/128ths and the depth flag (pc_gpu2d_present_word), and
PC_GPU3D_KEEP_CHECK=1 with PC_GPU3D_ASYNC=0 measures the shader against the
CPU compose at zero differing pixels across a boot's fade, at six and at
eight, vanilla and full lighting (=2 prints a line a frame).
view-2d (the front door's Smooth text, smooth by default, nearest the old
blocks) matters only at an internal resolution above one: the 3D layer is
drawn at it and the 2D beside it was each native pixel copied s by s, so a
message box read in blocks four times coarser than the world. Smooth fills
each block by scale2x's corner rule generalised to the scale (PC_VIEW_2D,
pc/src/pc_view.c) -- no new colour, only the game's own pixels deciding --
so a letter's diagonal steps join up. The handheld's keep mode copies blocks
whatever this says. textures (the front door's Smooth textures, world by
default, off the DS's sampling) is the gl producer's and nothing at vanilla:
every textured polygon that is not a sprite samples trilinearly with the
driver's best anisotropy (PC_GPU3D_FILTER), its transparent texels coloured
from their neighbours first so a cutout has no dark halo, while sprites and
screen-facing quads stay nearest, pixel for pixel. outlines (ds by default,
thin the old one pixel) keeps the game's edge marking at the DS's width at
any 3D detail (PC_GPU3D_OUTLINE); one pixel was the DS's at native and a
hairline at ULTRA.
The names are a built-in table read off the picture in every Sinnoh town
(the game draws a bulb or a lit window as bright by night as by day, and
the port's survey tool stood in each town and measured it); PC_LAMPS_TRACE=2
lists a map's material names and a PC_LAMPS file adds tokens for one the
survey did not see, PC_GPU3D_LAMPS=0 turns the pools off. A lit lamp also
glows: a soft halo of its own colour round the bulb or the window, at the
weight its pool has, so it comes up at dusk, goes out by day, and is hidden
by a roof that hides the lamp (PC_GPU3D_GLOW, on with the lamps; 0 turns
the halo alone off, a number up to 4 sets its strength). The game's own
weather also lies on the ground under the sky: in rain every surface is
wetter and darker, the flat pools in puddles that take the sky's colour and
drops ring them and the water; in snow what faces up whitens; a sandstorm
tints the land; and in rain and snow the clouds close in. It follows the
field's weather id, so a clear map never has any of it (PC_GPU3D_WEATHER,
on with lighting; 0 turns it off). The wind the clouds drift on moves the
trees: a crown leans down the wind and back, about a sixth of a tile at
its top while its foot and its baked shadow stay put, in gusts that run
across the map, and tall grass ripples a texel at a time as each gust
passes (PC_GPU3D_WIND, on with lighting; 0 keeps them still).
The water foams: a pale line breathes in and out along every shore and
cliff foot with a broken trail behind it, and where the ground lies close
under the surface the sun throws moving lines of light on it (PC_GPU3D_FOAM,
on with the water; 0 turns both off). Lake Acuity's lake, the cave and
x-variant puddles and the plain water materials are now water too, so they
have the glint, the sky and the shore as well.
PC_LAMPS_TRACE on
its own reports, every 300 of the game's frames, how many lamps the frame
found, how many reached the screen, how many were held alight after the
game stopped submitting them, how many the table gained and lost, how many
of the ones it gained stood within reach of a lamp it was already holding
(a near miss, which is a lamp it failed to recognise and so lit twice), the
furthest one it did recognise moved, and the same counts for the shadow
casters -- which is how a report of lamps or shadows popping is turned into
a number in one run.
**A lamp outlives the frame that submitted it**: the game stops drawing a
lamp's post a chunk at a time as the camera slides, and a lamp dropped for
that reason was still lighting the street, so one holds its brightness for
two seconds after it goes and then fades over one, and fades up rather than
snapping on when it arrives. It is found again by where it stands on the
ground rather than by the corner the frame drew, so the post losing its top
chunk does not make it a second lamp. The water (the
sea, a lake, a puddle, a waterfall, by their material names) sparkles on
its own brightest ripples by the sun's height, leans toward the hour's sky
and softens at its edge where the ground under it is near; PC_GPU3D_WATER=0
puts the DS's water back. Outdoors, clouds (the front door's Cloud shadows)
drift over the ground and roofs on a slow wind, each taking part of the
sun off the patch under it; they are laid in the world, so they stay put
under a walking player, and PC_GPU3D_CLOUDS=C,S sets the share of the sky
covered and how much sun a cloud takes (default 0.45,0.45). All of it is the gl producer's and only the gl
producer's, which the row asks for on every host it can be had on: the
handheld's keep mode, a Linux desktop through EGL, and a Windows desktop
through WGL since 2026-09-15. A machine whose driver will not give a
context says so on stderr and stays soft, which draws what vanilla would
have drawn. layout is fill (default), smart, stacked or
wide. In every layout the second screen draws as nothing while the game
would show the Poketch on it; bag, battle
and the lobby put the second screen in a band of its own. An existing
`launcher.cfg` is not rewritten when compiled defaults change — delete it
or edit it. render-scale defaults to 2 and filter to linear. `music` and `sfx` are 0–100 (default 100) and travel as
`PLATREVAMP_MUSIC` / `PLATREVAMP_SFX`. What the mixer puts out is **not a setting**: every session on every platform
mixes at 48,000 samples a second with cubic interpolation between a channel's
samples, stated as `PC_AUDIO_RATE=48000` and `PC_AUDIO_INTERP=cubic`, so the
window opens its device at that rate and plays the stream as it is. The
console's own 32,728 Hz sample-and-hold is the stream the engine's oracle
measures, and its grain (images sitting around -33 dB above 16 kHz, which the
interpolation takes 10 to 15 dB further down) is nobody's preference; there
was a `sound ds|hd` row and a Mixer control until 2026-09-07, and the key is
now read and ignored so a config written while it existed still starts the
front door. The next save writes the file without the row. The instruments are
still the cartridge's 8-bit and 4-bit waves at 10 to 16 kHz: the mixer removes
the hold's images above them, it does not add what the samples never had. `soundtrack` is platinum (default), heartgold
or blackwhite: whose TRACKS Sinnoh plays, instruments included. `soundfont`
would pin the INSTRUMENTS away from their own soundtrack and is **held at
follow**: that pass does not play correctly yet, so the front door has no row
for it and the key is read and ignored, which keeps a config written while the
choice existed from stopping the front door. The next save writes the file
without the row. Any
pair other than platinum-with-platinum names a composed package
(sound_<tracks>_<font>; `make -C mmo soundtrack` composes all eight from
the player's own cartridges, mmo/data/SOUNDTRACKS mapping the tracks and
mmo/data/SOUNDFONTS the instruments), appended to `PC_MODS` so its one claim
replaces the sound archive; naming a pair that is not composed refuses at
Play, by name, because the claim walk would fall back to Platinum without
saying so. Sound effects stay Platinum's; the beeps and jingles that live
inside the music banks follow the font, which is the point. Both are rows
on the launcher's Settings face — and a pair that is not composed yet is
COMPOSED AT PLAY, in the launcher, from the player's own cartridges: the
Heart Gold or Black/White image is found beside the Platinum one (the ROM
row's folder, scanned by header code) or named outright by `rom-hg` /
`rom-bw`, the composed package lands in the install's mods folder stamped
with the tables' own hash, and a missing cartridge refuses by slot name
with the face still standing. `make -C mmo soundtrack` remains the dev
door onto the same engine, and tests/soundtrack_test.sh holds the two
implementations to identical rendering, sequence by sequence. A `mods-dir`
row whose folder is not there any more reads as unset -- the install's own
mods folder -- rather than taking Play with it: old installs wrote their
own absolute path into the row and deleting one left it behind. `battle3d`
(0 by default; the Settings face's "3D battle models" box, the menu's
3D BATTLERS row) draws battlers as their Pokemon X/Y models, which Play
composes once, in the launcher, out of the decrypted X or Y image `rom-xy`
names into the "xymodels" package (docs/XYMODELS.md); off, the package is
not named even if it is on disk. The row is
kept, since a folder on an unplugged drive comes back. `discord` is 0 or 1 (default 1) and travels
as `PLATREVAMP_DISCORD`: the game's own connection to a Discord running on the
same machine, showing the location and the character name while a session is
in the world and clearing when it is not. The game opens nothing without it,
which is why every headless run and the whole suite are silent. The
application id is not a setting — it is the game's identity, compiled in
beside the button that opens https://mmods.net/ (`mmo/include/presence.h`) —
and where the socket is can be overridden with `PLATREVAMP_DISCORD_IPC`, which is
how a WSL session reaches the Discord running on the Windows side. That
override is a development build's: a release searches the host's own temporary
directories and nothing else, so a player never points the game at a socket.

**A card that never appears is diagnosed from the game log**, not from
guesswork, because the four causes look identical from outside: the setting is
off, no Discord was found, one was found and is listening, or a card went out
and Discord did not show it to anybody. The log beside the install says which —
`discord presence off (launcher setting)`, `discord not found`, `discord is
listening`, `discord card sent: <place> / <name>` — and it stays silent when
the name is unset, so a headless run and the suite print none of it. The last
of the four is the one the log cannot help with: an activity handed over is out
of this program's hands, and whether anybody else sees it is then Discord's own
per-account activity-privacy setting and whether the two accounts share a
server or a friendship.

Every one of those names is put in the game's environment on every launch,
including where the value is the one the game would hold anyway. An omitted
name is not the default — it is whatever the environment already said, so a
`PC_HD3D` exported for one debugging run would go on deciding the internal
resolution for every launch after it and a panel back at 1 could not take it
back. The game also names what it was handed in its opening lines
(`platrevamp: host display — hd3d …`), so a setting that seems to be doing
nothing is a question the log answers rather than a guess. There is no
session row at all any more: WHICH server this client dials is compiled
into it (mmo/docs/PLAY.md, "the server is part of the build") and WHETHER to
dial it is not a question either, because the party, position and flags
this client draws are the server's and there is no game here without them.
Every plan emits `PLATREVAMP_SESSION=1` and `PC_SAVE=none`. There is no
character row either: WHO a session plays is asked once, in the engine's own
character list, where the row can be read beside the others, made or
deleted. A name typed into the front door a week earlier is a second answer
to that question and the two disagree the moment a character is renamed, so
no plan emits `PLATREVAMP_CHARACTER` and the picker always opens. `world` went
with it — a boot that skipped the title into a local field is a measurement
seam, not a preference, and it keeps its environment variable
(`PLATREVAMP_BOOT_WORLD`) and `mmo/play.sh`. `bind` went the same way once and
came back live at the owner's ask (2026-08-24), on the terms that kept it out:
it holds the window's own --bind string, written by the launcher's Controls
panel, only what differs from the window's defaults — never a second table
(see The key map, above). `server`, `gameport`, `session`,
`save`, `character`, `world`, `pass`, `soundfont`, `camera-distance`,
`pace` and `haze` are the eleven retired keys (`haze` was a distance haze,
taken out because a camera that looks nearly straight down shows no
distance to haze): still
accepted, read as nothing (`pass` is also scrubbed from the file on read,
since the client signs in with a token now), so a `launcher.cfg` written
before any of those changes still opens rather than stopping the front
door on an unknown key. The last four are the app's own rows -- the shim's
UI scale and the three that describe a pad drawn on glass -- which have no
question to answer on a desktop but are written into this same file by the
handheld's front door, since either file is meant to read as the other
(mmo/docs/ANDROID.md). Refusing them made a `launcher.cfg` carried off a device
fail to open here at all, which is the refusal doing the opposite of its
job: it is there to catch a typo, and a row belonging to the other end of
the same file is not one. `pace` went on 2026-09-14 and is the one worth a
sentence: the mixer makes one frame of audio per emulated frame and the
ring is a second long, so a run above the console's rate overruns it and
the sound breaks up — which the port's own help for that flag says in those
words. That makes it a development flag, not a choice to put in front of a
player, and the suite and `PC_PACE` still reach it. A player
who wants the pokeplatinum port's own single-player boot has the port's own
front door for it (`mmo/play.sh`), which is where it always ran.
`tests/settings_test.sh` reads the pin the build used out of
`build/gen/endpoint_pin.h` and holds three things: that the address is not
printable in the built client, that the root public key the build pinned is
the one the client's own bytes carry, and that the client's usage offers no
way to be pointed anywhere else. The key is the other half of "which server":
a client accepts a ServerHello signed by one keypair and no other, the servers
generate theirs per machine, and a build that dials the right address with the
wrong key fails at the last line of the handshake with everything else right
(mmo/docs/PACKAGE.md, "Which server a zip dials"). `rom` is
the Platinum image or the folder that holds it, with the Heart Gold and
Black backups beside it under any names (the header code says which is
which; `rom-hg` / `rom-bw` name them elsewhere), and Play refuses until all
three are there; the CARTRIDGES row
opens a file manager rather than a typed field. `mods` is the runtime package list (PC_MODS);
empty (the default) loads none. `mods-dir` is the folder those packages
live in (PC_MODS_DIR); when unset the front door adopts a mods/ folder next
to the ROM if it exists, otherwise the mods/ next to the launcher (this
tree's mmo/mods). Listing the compile-time plugin in `mods` is a boot
error on the engine. `theme` is the retail client's own art for the
window's in-game UI — an extracted client's `data/themes/default`, passed
to the window as its theme flag; empty (the default) leaves the window checking
`PLATREVAMP_THEME` and a `theme/` folder beside itself, and drawing its
primitive look when nothing answers (mmo/docs/UI.md, "The art"). The PNGs are
retail's and never ship with this client.

## Profiles, which retail does not have either

Retail keeps no second settings set. What it keeps is a **saved-account list**,
in its own `savedcredentials.properties`: `client.saved_credentials.usernames`
and `.keys` are two comma-joined parallel lists, `.lastusername` names the one to
offer first, and a row survives only while both halves are non-empty. The `keys`
half is base64 of a byte array whose contents this reading does not establish —
it is not the password in clear, and it is not established to be the password at
all.

We keep one account (`user`, `pass`) in `launcher.cfg`. Matching retail means a
list, a last-used, and a decision about what the stored half of a credential is;
that last part is the reason it is not done here, because inventing the answer
would be shipping a secret format nothing can check.
