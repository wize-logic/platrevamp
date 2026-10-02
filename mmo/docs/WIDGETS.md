# Engine widgets, and which ones have to be new

<!-- origin: engine | WIDGETS.md — the constructors and the field layouts
     are include/field_message.h, include/menu.h, include/list_menu.h,
     include/yes_no_touch_menu.h, include/render_window.h, src/field_message.c
     and src/scrcmd.c; Gx0's theme name is the retail client's -->

The server raises a box. The engine already draws three of them. This
page is that list, so a later generic UI layer inherits constructors
rather than a feeling.

`ENGINE_LIMITS.md` used to say the message box was the one reusable
surface and everything else was new client UI. That was a feeling.
The field script VM already calls `FieldMessage_*` for a line of text
and `Menu_MakeYesNoChoice` for yes/no. A type-5 / type-0x23 / type-0x31
packet is those same two widgets, plus `Menu_New` for a short species
list or a text list.
The fused object names them as undefined symbols and the engine
supplies the definitions.

## How this was measured

* **The message box** is `OpenMessageBox` in `src/overlay005/script_message.c`.
  It calls `FieldMessage_AddWindow` then `FieldMessage_DrawWindow` on
  `BG_LAYER_MAIN_3`. `FieldMessage_AddWindow` is `Window_Add` at tile
  **(2, 19)** sized **27×4** (`MESSAGE_WINDOW_TILE_W` /
  `MESSAGE_WINDOW_TILE_H` in `include/render_window.h`). Print is
  `FieldMessage_Print` → `Text_AddPrinterWithParams` with `FONT_MESSAGE`.
* **The yes/no** is `ScrCmd_ShowYesNoMenu` in `src/scrcmd.c`. It loads
  the standard-window tiles at `1024 - (18 + 12) - 9` / palette **11**
  and calls `Menu_MakeYesNoChoice` with `sYesNoWindowTemplate`: layer
  MAIN_3, **(25, 13)**, **6×4**, `FIELD_MESSAGE_PALETTE_INDEX`, base
  tile `0x21F`. `Menu_MakeYesNoChoice` itself loads Yes/No from
  `TEXT_BANK_MENU_ENTRIES`; engine `MENU_YES` is **0**, No is
  `MENU_CANCEL`, and B is cancel. The wire treats 1 as yes; the fused
  path converts.
* **The short choice list** is `Menu_New` / `Menu_NewAndCopyToVRAM`
  (`include/menu.h`). It is a fixed grid. A type-0x23 tail is a handful
  of species ids, so this is the widget, not `ListMenu_New`.
* **The join list** is `ListMenu_New` (`include/list_menu.h`). The
  communication club paints it at **(1, 2)** sized **20×10** with a
  trainer card at **(23, 2)** **8×4** and the same field message
  box. `platrevamp_union.c` is that list, fed from the link, because
  `CommClub_StartBattleClient` boots the radio.
* **The fused object** `mods/platrevamp/src/platrevamp_dialog.o` carries
  undefined references to `FieldMessage_AddWindow`,
  `FieldMessage_DrawWindow`, `FieldMessage_Print`,
  `FieldMessage_FinishedPrinting`, `Menu_MakeYesNoChoice`,
  `Menu_NewAndCopyToVRAM` and `Window_DrawStandardFrame`. Our
  yes/no template is the same six numbers as `scrcmd.c`. Our frame
  tile and palette are the same `1024 - (18 + 12) - 9` / 11. The
  heap is `HEAP_ID_FIELD2`; `src/field_map_change.c` uses FIELD2
  for the same widget, the field-script command uses FIELD1.
  `platrevamp_union.o` adds `ListMenu_New`.

`tests/widgets_test.sh` re-reads the constructors out of those
headers and the calls out of `platrevamp_dialog.c` and
`platrevamp_union.c`, so a rename or a home-grown box fails until
this page moves.

## Seated — reuse these

| widget | engine | our call | packet |
|---|---|---|---|
| message box | `FieldMessage_AddWindow` / `DrawWindow` / `Print` | `platrevamp_dialog.c` | s2c 0x21 type 3/4 |
| yes/no | `Menu_MakeYesNoChoice` | `start_yesno` | s2c 0x21 type 5 |
| short choice | `Menu_NewAndCopyToVRAM` | `start_menu` / `platrevamp_player.c` | s2c 0x21 type 0x23 / 0x31; A on a remote player |
| scrollable list | `ListMenu_New` | `platrevamp_union.c` | s2c 0xD0 (the link) |

The bag and the shop are already engine screens (`Shop_Start`, the
bag overlay). They are not this page's subject; they are not new
either. The communication club's join list is the link window;
`CommClub_StartBattleClient` is not called.

## Exists, unused by a server box

| widget | engine | why it is unused |
|---|---|---|
| signpost box | `FieldMessage_AddSignpostWindow` | needs a sign type the 0x21 packet does not carry; type 3 still uses the standard box |
| touch yes/no | `YesNoTouchMenu_New` | a different polarity (`YES` is 1, `NO` is 2) and a different screen; field scripts do not call it |

A visible extra cancel row on the species menu is also unused. Retail
`X50` draws count+1 as a button; engine `Menu` already maps B to
`MENU_CANCEL`, and the fused path already sends count+1 for that.

## Has to be new

| surface | why |
|---|---|
| `Gx0` / `instance-window` | retail's objective tracker (s2c 0xD3 / 0xD4). Theme name `instance-window`, string 7900, 550×370. The engine has no list of id / value / count. **Built**, on the window's UI layer (`viewer/view_ui_wins.c`), from the triples the `.hud` page now carries |
| chat log | the engine never had one. Built as `src/chatwin.c`; windowed, the window's own box draws it over the picture (`viewer/view_ui_chat.c`, mmo/docs/UI.md) and chatwin stays the headless guest's |
| the HUD bar, its popups and the party strip | retail's in-game furniture (`f/x71`, `f/NA0`, `f/Qc`). The engine's start menu is a seven-row list on a DS screen, not a ten-button strip with popups over a window. **Built** as `viewer/view_ui_bar.c` and `viewer/view_ui_party.c` |
| UTF-16 text field | the engine naming screen is 20 charcodes, and CreateCharacter is 32. Built as `src/entry.c` / `src/osk.c`, for the creator name, a chat line and the search box. The grid is the naming screen's, re-hosted; the overlay is not launched |
| chat line | **not** new: it is that same field (`src/chatwin.c` / `src/entry.c` / `src/osk.c`). The line is 64 UTF-16 units, not the overlay's 19 |
| nameplate | the engine never labelled an overworld body. Projected by `platrevamp_label.c` and painted by the window, in window pixels, off the `.hud` page — the guest surface is only painted when no window is attached, because from `--hd3d 2` the port re-composes the panel and discards host-surface paint over the world |

Friends, guilds, matchmaking and the GTL are new for the same reason
`Gx0` is: the engine has no widget that is that screen. Friends and the
team window are **built** beside the instance window, on the same layer
and out of the same page (`viewer/view_ui_wins.c`, mmo/docs/UI.md) — as is
retail's whole in-game HUD, whose bar routes Bag, Trainer, Pokedex, Party
and Settings back into the engine's own screens rather than growing host
copies of them (`mods/platrevamp/src/platrevamp_apps.c`). The GTL is **built**
(`mods/platrevamp/src/platrevamp_gtl.c`): the bar's Trade button and `/gtl`
open a guest-side list of the shelf — browse, buy with a second press,
take back — with `/sell` and `/sellitem` as the listing verbs, because
the chat line is the typing surface a price needs. Matchmaking is still
a later surface and the bar prints retail's own "not available" line for
it. Mail is the engine letter. The link is the club list. Do not invent
one of those here.

## The kit

The seated four used to be four screens: `platrevamp_dialog.c` drew the
message box, the yes/no and the short choice, `platrevamp_union.c` drew
the list, and every HUD packet outside dialog drew nothing at all
because there was nowhere to put it that was not a fifth file.

`mmo/include/widget.h` is the description those screens share — a
rectangle in tiles, some rows, and which part takes the input — and
`mmo/src/widget.c` compiles a held UI store into one. The compilers
are per packet shape (`mmo_screen_from_option_list`,
`_list_window`, `_name_choices`, `_confirm`, `_menu_prompt`), so a
packet nobody draws yet is a new compiler and not a new screen.
That half is portable, is in `make test`, and never touches the
engine.

`mods/platrevamp/src/platrevamp_widget.c` is the renderer. It walks a
description and never learns which opcode produced it: a `MESSAGE`
part is `FieldMessage_*`, a `GRID` is `Menu_NewAndCopyToVRAM` over a
framed `Window_Add`, and a `LIST` is `ListMenu_New` with `maxDisplay`
below `count`, which is the engine's own scroll model.
`PLATREVAMP_WIDGET=1` arms it, `=list` and `=confirm` pick the stand-in
a boot with no session draws.

Three things it does not do, each on purpose:

* **A pick is printed, not sent.** No c2s opcode has been measured as
  the answer to any of these, and a reply frame is exactly the kind of
  guess that is expensive to find later.
* **`YESNO` and `FIELD` are described and refused out loud.** The
  two-choice prompt is already drawn from the packet that means one
  (the dialog box's type 5) and typing is the text field's own screen;
  neither gets a second implementation here.
* **`Menu_Free`, not `Menu_DestroyForExit`.** That one frees the
  window pointer and the choice list as well, which is right for
  `platrevamp_dialog.c` (its window is `Window_New`) and a heap
  corruption here, where the window is a field of the screen. B on
  the grid segfaulted until it was measured.
