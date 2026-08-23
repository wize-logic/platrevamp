# The UI layer: building window UI that owes nothing to the DS

The DS gave every screen of UI a second LCD to live on. A windowed client
has one surface, and modern UI — a chat box, a hotbar, a friends flyout, a
minimap — belongs to the window, not to a 256x192 screen the engine
composes. This page is the toolkit for that: where the layer sits, what an
element is, which primitives it draws with, how it gets data and sends
commands, and the checklist for adding one. The chat box
(`viewer/view_ui_chat.c`) is the worked example; read it beside this page.

**The rule going forward: new UI goes on this layer.** Not on the Poketch —
the poketch mods are gone, the device runs vanilla, and the window hides
the second screen entirely whenever the guest would show the Poketch on it
— not painted onto the guest's framebuffer, and not as a panel over a DS
band (the host panel that once did that is deleted; its five widget
screens return as elements here, drawn from the same snapshot fields that
still ride the page).

## Where the layer sits

The window (`viewer/viewer.c`) presents each frame in this order: the world
screen, the nameplates, the guest's second screen (drawn as nothing while
it would be the Poketch), the status caption, **then the UI layer** — so an
element is never painted under anything. Events run the other way: the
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
offers events front to back, so the last element added is the topmost.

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
| the chat box's own layout and hit test | |

An element follows the same split: its geometry goes in `view_ui.c` (or its
own SDL-free file) with checks in the suite, its `draw`/`event` in an SDL
file. A rectangle the pointer must land in is arithmetic the suite holds,
not a picture somebody eyeballs.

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
echo — and the window answers on a 64-slot command ring (`view_hud_push`;
`PLATREVAMP_HUD_CMD_COMPOSE` and `_SCROLL` are the live kinds, `_APP` and
`_PANEL` died with the panel and stay defined only so the page's version
holds), which `platrevamp_boot.c`'s `apply_hud_cmds` consumes in the guest.
Typed characters ride their own `.text` page; an element that wants a line
of text asks with `CMD_COMPOSE 1` and the guest opens its field
(`chatwin`/`osk`), echoing the line back in the next snapshots.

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
2. **Layout SDL-free**: placement/hit arithmetic in `view_ui.c` (or your
   own SDL-free file added to `TESTOBJ`), placed against `f->canvas` with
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

Keys already spoken for: Esc (window / cancel field), F10 (UI canvas), F11
(fullscreen), F12 (screenshot), Tab (held, fast-forward), Enter
(chat / Start), Backspace (Select), the letter keys (the pad map), and
every key while `f->typing` is set. A new chord picks something else.

## What this replaced, for the record

Chat used to be a tab of a host panel over the Poketch band, and the band
itself used to be six platrevamp apps re-pointed onto the guest's device — so
chat lived and died with the second screen: gone in battle
(`lower == GUEST`), gone in menus, gone in every layout but fill. All of
that is deleted. The box on this layer is up whenever the session is —
battle, bag, all four layouts — the guest's device runs vanilla and is
never shown (the window draws nothing where the Poketch would be,
`tests/poketch_test.sh` pins it), and FRIENDS/GUILD/MAP/PARTY/NET wait on
the page as snapshot fields for the elements that will draw them here.
The default walking picture is the world, the chat box, and nothing else.
Headless behaviour keeps the console's own screens: no window, no page,
the vanilla watch on the lower LCD and the guest's own log painted over it
(`platrevamp_chat.c`), which is what the shell tests read.
