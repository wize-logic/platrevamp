# The UI layer: building window UI that owes nothing to the DS

The DS gave every screen of UI a second LCD to live on. A windowed client
has one surface, and modern UI — a chat box, a HUD bar, a party strip, a
friends window — belongs to the window, not to a 256x192 screen the engine
composes. This page is the toolkit for that: where the layer sits, what an
element is, which primitives it draws with, how it gets data and sends
commands, and the checklist for adding one. The chat box
(`viewer/view_ui_chat.c`) is the worked example; read it beside this page.

**What is on the layer now is the retail client's in-game UI**, rebuilt:
the HUD bar and its popups (`view_ui_bar.c`), the party strip
(`view_ui_party.c`), the four frames a HUD entry raises
(`view_ui_wins.c`), and the chat box. Their geometry, their labels and
every retail number behind them are one SDL-free file,
`viewer/view_ui_game.c`, which `tests/view_ui_test.c` holds. See "The
retail in-game UI" below.

**The rule going forward: new UI goes on this layer.** Not on the Poketch —
the poketch mods are gone, the device is vanilla and the story's to switch
on, and by default the window hides the second screen entirely for the
whole of a settled field, whether the device or its unavailable
placeholder is on it — not painted onto the guest's framebuffer, and not
as a panel over a DS band (the host panel that once did that is deleted;
its five widget screens return as elements here, drawn from the same
snapshot fields that still ride the page). The bar's Poketch button (K)
asks for that screen back, and what comes back is the game's own device in
its own band, not a replacement for it.

## Where the layer sits

The window (`viewer/viewer.c`) presents each frame in this order: the world
screen, the nameplates, the guest's second screen (drawn as nothing while
it would be the Poketch, unless the bar's Poketch toggle is on), **then the
UI layer** — so an element is never
painted under anything. (The session-state caption that used to sit between
them is gone: the launcher reads the page while a session comes up, and a
session that dies takes its process with it, which the message screen
reports.) Events run the other way: the
typed-line page first (`view_input.c`, so a chat line is never a chord),
**then the UI layer**, then the window's own keys, and last the pad/pen
publish. An event an element claims is consumed — that claim is what makes
a click on the top screen a click at all instead of a discarded pixel.

The pointer works the same way: every frame, if any element says it owns
the pointer (`owns_pointer`), the publish sends no pen to the guest. A
click on the chat box is never also a tap on the touch screen, even in the
Underground, where the two screens are swapped and the world rect *is* the
touch screen.

## The canvas: one screen, the other, or both

Elements do not place themselves against the window. They place themselves
against `frame->canvas`, and the player decides what the canvas is:

| `--ui-screen` | canvas | F10 cycles |
|---|---|---|
| `both` (default) | the whole window | both → top → bottom → both |
| `top` | the rect the world screen was drawn into | |
| `bottom` | the rect the second screen was drawn into | |

`view_ui_canvas()` resolves the mode each frame from the same
`platrevamp_view_screen_rects` geometry the present uses, so the canvas
follows every layout (fill, smart, stacked, wide), every drag of the
window, and the screen swap. A screen nothing was presented on falls back
to the whole window rather than a sliver. An element written against the
canvas gets all of this without knowing any of it.

## What an element is

`view_ui_draw.h` — three verbs and a state pointer:

```c
struct view_ui_element {
    const char *name;
    void *state;
    void (*draw)(void *state, SDL_Renderer *ren, struct view_ui_gpu *g,
                 const struct view_ui_frame *f);
    int (*event)(void *state, const SDL_Event *ev,
                 const struct view_ui_frame *f);   /* nonzero: consumed */
    int (*owns_pointer)(void *state, const struct view_ui_frame *f,
                        int mx, int my);           /* nonzero: no pen here */
};
```

Elements register once at startup (`view_ui_layer_add` in `viewer.c`'s
`main`). The layer draws them back to front in registration order and
offers events front to back, so the last element added is the topmost. The
order is `party`, `chat`, `wins`, `bar`: a frame dragged over the chat box
is above it, and the bar and its popup are above everything, which is where
a control strip belongs.

`struct view_ui_frame` is everything an element may know about the window:
`win_w`/`win_h`, `canvas` (place against this), `world` and `touch` (where
the two screens landed, for an element that annotates the picture the way
the nameplates do), and `typing` (a text field owns the keyboard — never
claim Enter while it is set).

## The split: layout is arithmetic, drawing is SDL

The window is a native 64-bit SDL program; the test suite is -m32 and has
no display. Every module here is split so the part that decides *where
things are and what a click means* is SDL-free and held by the suite, and
only the part that puts pixels behind it touches SDL:

| SDL-free (`view_ui.c`, tests in `tests/view_ui_test.c`) | SDL (`view_ui_draw.c`) |
|---|---|
| `view_ui_canvas` — mode → canvas rect | `view_ui_gpu` — the one glyph cache (DejaVu via FreeType, ASCII 32..127) |
| `view_ui_place` — hang a rect from a canvas corner, clamped inside | `view_ui_font_ready` — (re)load it at a pixel size |
| `view_ui_hit` — point in rect | `view_ui_fill` / `view_ui_border` / `view_ui_text` / `view_ui_text_width` |
| `view_ui_text_px` — type size for a canvas (16px at 1080, 12..20) | `view_ui_alpha` — the layer-wide fade multiplier |
| `view_ui_wrap` — break a line at spaces, cut a too-wide word | `view_ui_measure_gpu` — `view_ui_wrap`'s measure over the glyph cache |
| `view_ui_fade` — the alpha ramp (snap first, then step) | the element registry (`view_ui_layer_*`) |
| the chat box's own layout and hit test | `view_ui_panel` / `view_ui_clip_push` / `view_ui_text_in` — the three every element repeats |
| **`view_ui_game.c`** — retail's bar, popups, frame chrome, the frames' tabs, columns and player menu, party strip and every label on them | |
| **`view_ui_theme.c`** — retail's theme: the region table (which texels of which sheet), the patch-grid arithmetic, and the PNG reader the sheets come through | `view_ui_theme_up` / `view_ui_th` — the sheets as textures and the cell blit (fall back to the primitives when no theme is up) |

An element follows the same split: its geometry goes in `view_ui.c` (or its
own SDL-free file) with checks in the suite, its `draw`/`event` in an SDL
file. A rectangle the pointer must land in is arithmetic the suite holds,
not a picture somebody eyeballs.

## The art: ours by default, retail's when a player has it

**The window is themed on every platform with nothing to install.**
`view_ui_skin.c` paints this client's own art into the same four sheets the
region table was measured against: the same sizes, the same cells, the same
nine-patch splits, the same tints, our pixels. `view_ui_theme_up` reads a
theme off disk if there is one and calls the painter if there is not, so
nothing below that line can tell the two apart, and an Android package with
an empty external directory, a fresh download, a headless pin and a
developer's play.sh all draw the same window.

The theme PNGs are retail's and never enter this tree. A player who has an
extracted client can still put retail's own pixels over retail's own
geometry, and that wins where it is given: `--theme DIR`, `PLATREVAMP_THEME`, a
`theme/` folder beside the program, or `theme` in launcher.cfg, where DIR is
`data/themes/default`. That path also lends the glyph cache retail's face
(res/fonts/NotoSansCJK-Medium.ttc); without it the platform's own is used.
A theme root that is simply absent is silent, because that is the ordinary
case now. One that is present and will not load still says so on stderr.

`view_ui_theme.c` holds the ported *numbers*: which sheet each surface is cut
from, every cell's xywh, the nine-patch splits and the tints (`origin:
retail`, gfx.xml / gfx_ui.xml), plus the PNG reader (this client's own
deflate.h under a filter pass) and `view_ui_theme_source`, which is the same
grid read backwards so the painter knows where to put things. All SDL-free
and held by the suite. An element still calls `view_ui_th(...)` first and
paints its flat primitives only when that returns 0, which now means only
when the sheets could not be allocated at all.

## The palette and the manners

Colours are the launcher's logingui palette, named in `view_ui.h`:
`VIEW_UI_COL_GROUND` (18,22,28) for grounds, `_FIELD` for input rows,
`_LINE` (74,85,96) for borders, `_TEXT`, `_DIM`, `_ACCENT` (129,221,241)
for the active thing. Chat lines colour by wire type through
`view_ui_chat_colour`.

Manners, so ten elements still read as one program:

- **Translucent and quiet by default.** Ramp with `view_ui_fade`: ~88 alpha
  idle, ~208 when the pointer is on the element or it is being interacted
  with, and near-invisible (~48) when the guest's own words are over the
  world (`snap.guest_busy`) — a host box across a dialog is two programs
  talking at once. Set `view_ui_alpha()` before painting, back to 255 after
  (the layer also resets it).
- **Clip to your own rect** (`SDL_RenderSetClipRect`, restore what was
  there) so a long string is cut at your edge, not drawn across the world.
- **Whole rows.** Size a text body from the row count
  (`rows * line_h`), never the other way, so no row is half-visible.
- **Scale from the canvas** via `view_ui_text_px`, not from constants: the
  same element must read at 856x480 and at 4K.

## Data in, commands out: the hud page

Host UI draws state the *game* owns. The bus is the `.hud` shared page
(`include/hud_channel.h`): the guest publishes a seqlocked snapshot every
frame — chat lines, party, friends, guild, map, net, plates, the compose
echo and its whisper target, the instance window's objective rows — and the
window answers on a 64-slot command ring (`view_hud_push`;
`PLATREVAMP_HUD_CMD_COMPOSE`, `_SCROLL`, `_SCREEN` and `_PLAYER` are the live
kinds, `_APP` and `_PANEL` died with the panel and stay defined only so the
page's version holds), which `platrevamp_boot.c`'s `apply_hud_cmds` consumes
in the guest. `_PLAYER` carries a verb and a name (the name rides the
`cmd_name` slot the command itself lands in) and runs the guest's own
player-action layer (`platrevamp_player.c`) — the same switch a tap on a
player in the world runs, so Whisper, Trade, Challenge, Invite to Link,
Add/Remove Friend and Block are one implementation with two front doors.
Copy Name never crosses the page: the clipboard is the host's.
Typed characters ride their own `.text` page; an element that wants a line
of text asks with `CMD_COMPOSE 1` and the guest opens its field
(`chatwin`/`osk`), echoing the line back in the next snapshots.

The party strip needs a maximum HP and a status, and the wire carries
neither: a party record is level, nature, IVs, EVs and the current HP. Both
are read back out of the engine's *own* seated party
(`Pokemon_GetValue(..., MON_DATA_MAX_HP)`) in `platrevamp_hud.c`, which is the
only side that has them, and published as `party[].max_hp` / `.status`. A
slot the seat has not reached publishes a zero maximum, which the strip
draws as a full bar rather than an empty one.

An element that needs data the snapshot does not carry extends
`platrevamp_hud_snap` — fixed-width fields only (the game is -m32, the window
64-bit), **bump `PLATREVAMP_HUD_VERSION`**, update `tests/hud_channel_test.c`
(it pins the layout field by field), and fill the field in
`platrevamp_hud.c`'s publish. A window that meets the wrong version says so
and presents guest pixels — never a skewed read. The frame page
(`view_channel.h`) is closed: nothing is ever added there.

## Adding an element, start to finish

1. **State + verbs**: `viewer/view_ui_<name>.c/.h`, holding
   `struct view_ui_<name>` and a `view_ui_<name>_element()` that fills the
   three verbs. Gate everything on the page being live
   (`hud->any`) — a headless run, a screenshot pin and a window with no
   game must all draw nothing.
2. **Layout SDL-free**: placement/hit arithmetic in `view_ui.c`,
   `view_ui_game.c` (retail's in-game UI lives there) or your own SDL-free
   file added to `TESTOBJ`, placed against `f->canvas` with
   `view_ui_place`.
3. **Register it**: `view_ui_layer_add` in `viewer.c`'s `main`, after the
   elements it should draw above.
4. **Wire the build**: the new `.c`/`.h` into `VIEWSRC`/`VIEWHDR` in
   `mmo/Makefile` (Makefile.win includes it, so Windows follows).
5. **Hold it**: checks in `tests/view_ui_test.c` for the geometry and the
   hit test, over a range of sizes; a new snapshot field gets its pin in
   `tests/hud_channel_test.c`.
6. **Say it**: keys and behaviour in the `usage()` text and in
   [PLAY.md](PLAY.md); a new setting in [SETTINGS.md](SETTINGS.md).

Keys already spoken for: Esc (a popup, then the frontmost frame, then the
window / cancel field), F8 and F9 (the world's clock forward and back, a
development build's), F10 (UI canvas), F11 (fullscreen), F12
(screenshot), Enter (chat / Start), Backspace (Select), Z X S A Q W (the
pad map), B C D G H I N P V (the HUD bar and its popups, on 31914's own
defaults), K (the Poketch) and M (the Pokegear, both ours), O (fold the
party strip), and every key
while `f->typing` is set. A new chord picks something else.

## The retail in-game UI

The layer's job as of this build is to be PokeMMO 31914's in-game UI, and
`viewer/view_ui_game.c` is where every number in it comes from. That file
carries the `origin: retail` marker and the derivation; the short version:

| surface | retail | ours |
|---|---|---|
| the HUD bar | `f/x71`: bottom right, 630x42, ten `f/HU` buttons of textWidth + 35 floored at 66 by 32, gap 5, border 7 | `view_ui_bar.c` over `view_ui_bar_place` |
| its ten labels and their order | strings 1100, 1101, 1126, 1161, 1 (a dex the en table has no string for), 1471, 8034, 2353, 1116, 1102 | `bar_items[]`, in that order |
| its keys | `config/main.properties` `client.controls.gdx.*`, libGDX key codes: B bag, C trainer, N codex, D gamemenu, V friendlist, G team, I incubator, P tradelink, H faq | the `key` field of each item; K (the Poketch) and M (the Pokegear) are ours, on letters 31914 leaves free |
| the three popups | `f/NA0.VD` (Community, five entries with `f/ON0.Ml0`'s submenu as its fifth row), `.M0` (PvP; its fifth entry is behind a feature flag and absent from a default session), `f/x71.r81` (Menu) | `menus[]` |
| the frame chrome | `init.xml` `resizableframe`: 30px title bar, title inset 11, close button 24 in from the right at y 6 | `view_ui_frame_place` |
| four frame sizes | `f/NA0.Kq` 470x320, `.oI1` 485x300, `f/Gx0` 550x370 | `wins[]` |
| the mailbox | `f/kW0` the box and `f/rQ0` the screen: two boxes, a `Cp0(10, 8)` pager (ten rows, eight page buttons), Sender / Subject / Date columns, a Recipient / Subject / Body form that becomes `f/Ap1`, strings 5827..5848, string 5903 before a send, and an answer per result byte (5800 + `sj1.Y90`) | `view_ui_mail.c` |
| the social window's insides | `f/OA0` ("social-window", string 1649): tabs Friends List / Block List (1650, 1660), Add Friend and Block rows (1653, 1665), Player Name / Last Online / Block Date columns (1651, 1659, 1662) | `view_ui_win_body_place`, `view_ui_win_columns` |
| the player menu on a row | `ON0.YC1` (strings 2250–2261), the entries the guest's action layer serves, in its order; a row click raises it at the pointer the way `f/tJ` does | `view_ui_player_place`, `player_items[]` |
| the removal confirm | string 1654, over `ui-popup-warning` | `view_ui_player_confirm_text`, `view_ui_confirm_place` |
| the party strip | `f/NA0` places `f/Qc` at width - w, height / 2 - h / 2; `party.xml` slots are 34x34 with green / orange / red / fainted purple | `view_ui_partybar_place`, `view_ui_hp_colour` |
| the chat colours | `chat.xml` maps each class to a font, `fonts.xml` tints it | `view_ui_chat_colour` |
| the chat channel tabs | `config/main.properties`: `client.ui.chat.tab.names` Local;Global;Trade;Whispers;Battle, `client.ui.chat.tab.hidden_chat_types` the wire types each tab hides, Local the active default | `chat_tabs[]`, `view_ui_chat_tab_shows` |
| the tab as the send channel | `chat.xml` `bottom`'s channel picker follows the active tab | `view_ui_chat_tab_send_type`, `PLATREVAMP_HUD_CMD_CHANNEL` |

Five things are deliberately **not** retail's:

* **The art is ours; only retail's copy of it ships separately.** The
  window is themed out of the box on every platform because it paints its
  own art into retail's measurements (see "The art" above). The theme PNGs
  themselves stay retail's, loaded at runtime by a player who has an
  extracted client. The icon reel is still unused: a button is its label
  either way, which is what retail's small HUD does by dropping the label
  and keeping the icon, inverted.
* **The pixels scale.** Retail's UI is fixed-pixel — 630x42 is 630x42 on a
  4K monitor. Every retail number here is written at retail's own 12px font
  size and carried across with `view_ui_scale()`, so the proportions hold
  at 856x480 and at 4K. Where ten full labels will not fit beside the chat
  box the bar prints short forms (`view_ui_bar_label`), which is what
  retail's small HUD does by dropping the label and keeping the icon.
* **The party strip is as long as the party.** Retail always builds six
  slots and draws the empty ones as empty boxes, because its slots are
  where a monster is dragged to reorder the party. This strip is a display
  — a click on it opens the engine's party screen, which is the half that
  can act on a monster — so five blank rectangles down the edge of the
  window would be five rectangles that do nothing.
* **Two buttons are ours, and they name the game's own devices.** The
  Poketch (K) and, in a working build, the Pokegear (M) sit between Gift
  Shop and Menu. Neither is a screen this layer draws: the Pokegear asks
  the guest to open its own, and the Poketch asks for nothing at all — the
  device is already running on the game's lower screen and the button only
  says whether this window draws that screen. 31914 has no equivalent
  because 31914 has no second screen to have an opinion about.
* **A surface with no server on this side says so, in retail's own
  sentence.** Gift Shop is 31914 string 3017 verbatim, Egg Incubators is
  101802, and the rest take 3017's sentence with their own name as its
  subject. That is retail behaviour, not a placeholder: 31914 prints
  exactly those lines when a feature is off.

### What is still retail's and is not here yet

The bar, the popups, the party strip and the four frames — tabs, columns,
acting rows, the player menu and its confirm — are the walking-around UI.
Three parts of 31914's in-game furniture are not:

* **The rest of the chat frame's chrome.** The channel tabs are here now —
  retail's five with retail's filters, across the top of the box, filtering
  window-side because the whole log is in the snapshot — and each tab is
  also the channel a composed line goes out on
  (`view_ui_chat_tab_send_type`, told to the guest with
  `PLATREVAMP_HUD_CMD_CHANNEL` ahead of every compose): Local is the map,
  Global and Trade the whole server, Whispers a reply to the last
  correspondent, Battle the current battle. The input line's channel
  prefix (`[Trade]` and the rest) is drawn from `snap.send_type` — the
  guest's word on where the line will actually go — not from the window's
  tab, so it changes when the guest takes the switch and can never promise
  a channel the send will not use. Still retail's and not ours:
  the lock and hide buttons, and a channel picker separate from the tab
  (`chat.xml`, `bottom`'s first control).
* **The item hotbar.** `client.controls.gdx.hotbar1..9` binds nine item
  slots, and `client.hotbar.item_id1..9` remembers what is in them. It
  needs a binding store and a use-item command from the window.
* **The frames with no server on this side**: matchmaking, the
  tournament screens, the gift shop and customization. Those are the
  entries the bar refuses out loud. The GTL left this list on 2026-08-24:
  its button pushes `PLATREVAMP_HUD_SCREEN_GTL` and the guest's own list
  screen (`mods/platrevamp/src/platrevamp_gtl.c`) answers. Mail left it on
  2026-08-26: the Mail button raises `VIEW_UI_WIN_MAIL`, whose body is
  `view_ui_mail.c` and whose verbs are `PLATREVAMP_HUD_CMD_MAIL`. The
  engine's own mail app is still the second screen there -- the letter on
  stationery -- but it opens only when the reader asks for it.

### Which buttons are the engine's screens

Five of retail's entries name a screen the pokeplatinum port already draws
better than a host copy would: Bag, Trainer, Pokedex, Party and Settings.
A sixth is ours and HeartGold's: the Pokegear button (M) pushes
`PLATREVAMP_HUD_SCREEN_POKEGEAR`, and the guest opens HeartGold's device,
derived from its decompilation onto this engine
(`mods/platrevamp/src/platrevamp_pokegear*.c`), drawing from the archives the
`hgss` package carries; without that package the guest refuses and says
why in its log. A working build's screen: a release is a Sinnoh client and
builds no Pokegear button (`mmo/Makefile`, `DEV_FEATURES`), the way it opens
the trainer card outright instead of asking which region's.
Those push `PLATREVAMP_HUD_CMD_SCREEN` with an `PLATREVAMP_HUD_SCREEN_*`, and
`mods/platrevamp/src/platrevamp_apps.c` opens the engine's own on the next
settled field. That file is **not** the start menu: it opens the app and
lets the field resume, and it does not consume the app's result the way
`StartMenu_Exit*` does — choosing Summary inside the party menu closes it
rather than opening the summary. A screen this save cannot open yet is
refused on both sides: the guest declines (a fresh character has no dex,
and an empty party menu is a segfault, not an empty screen), and the
window draws the button with retail's disabled art off the page's
`has_dex` / `party_n` and answers a press with the sentence. The engine's
own start menu still exists (`PLATREVAMP_HUD_SCREEN_START`), but in a
windowed session X on the settled field opens nothing — every screen it
offered is on this bar, and two UIs over one keypress is the panel mistake
again. Inside an engine screen X keeps whatever that screen makes of it,
and a headless run keeps the console's own menu, which is its only UI.

## What this replaced, for the record

Chat used to be a tab of a host panel over the Poketch band, and the band
itself used to be six platrevamp apps re-pointed onto the guest's device — so
chat lived and died with the second screen: gone in battle
(`lower == GUEST`), gone in menus, gone in every layout but fill. All of
that is deleted. The box on this layer is up whenever the session is —
battle, bag, all four layouts — the guest's device runs vanilla and is
shown only when the player asks for it (the window draws nothing where the
Poketch would be until the bar's Poketch button or K says otherwise;
`tests/poketch_test.sh` pins both halves), and FRIENDS/GUILD/MAP/PARTY/NET wait on
the page as snapshot fields for the elements that will draw them here.
The default walking picture is the world, the chat box, and nothing else.
Headless behaviour keeps the console's own screens: no window, no page,
the vanilla watch on the lower LCD and the guest's own log painted over it
(`platrevamp_chat.c`), which is what the shell tests read.
