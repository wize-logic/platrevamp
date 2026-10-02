# Scripted replays

Input scripts for `PC_INPUT=` (format: pc/src/pc_input.c).
Each was built frame-by-frame against the deterministic port -- the same
script always produces the same run, which is what makes these assets
rather than recordings.

| file | what it drives |
|---|---|
| `lab-continue.txt` | boot, take CONTINUE, and stop -- what every station's script starts with. |
| `lab-fieldmove.txt` (+ `-down`, `-left`, `-right`) | after CONTINUE: use whatever the player is facing, then walk through it. The direction in the name is the walk. |
| `lab-bike.txt`, `lab-bike-gear.txt` | ride the registered Bicycle for a fixed 72 frames. The pair differs by one B press, which changes gear. |
| `lab-menu-*.txt` | after CONTINUE: open the start menu with X and drive one screen with the keypad -- party and summary, the bag's eight pockets, the trainer card, the Pokedex, the options screen, teaching a TM, a Pokemon Centre PC, the journal, and mail with the easy-chat keyboard. Nothing is called from a hook; every one of these is buttons. |
| `lab-poketch-*.txt` | after CONTINUE: drive the lower screen with the pen. `tap` is the centre of the app; `calc`, `walk`, `dowse`, `calendar`, `color`, `alarm`, `kitchen`, `stopwatch` and `draw` are the scripts that have somewhere specific to land. |
| `lab-ug-enter.txt` | after CONTINUE: Y uses the registered Explorer Kit, then A walks the comms confirm and the forced save. The hole animation is on screen at frame 4900. |
| `lab-comm-gts.txt`, `lab-comm-union.txt`, `lab-comm-plaza.txt` | after CONTINUE: talk to the clerk the recipe faces. The door menu is left on screen; walking through starts WFC/WM. |
| `lab-comm-palpark.txt` | after CONTINUE: Enter at the Pal Park gate, then the empty-stock refusal. |
| `new-game.txt` | cold boot -> intro -> title -> New Game -> the Rowan tutorial and naming -> the bedroom (TV scene, Barry) -> downstairs, out to Route 201 and Lake Verity -> the starter -> the first rival battle -> home for the running shoes. 27,168 frames, ~3 minutes unpaced. |

Replay: `PC_SAVE=none PC_INPUT=pc/replays/new-game.txt PC_DUMP_FRAMES=/tmp/f PC_DUMP_FROM=27300 PC_FRAMES=27400 ./build/pc/pokeplatinum`

This one is not hand-scripted: it is a live session, played and recorded
through `pc/play.sh` on 2026-08-12 (every session records -- PC_RECORD_INPUT
writes what the port consumes, at the frame boundaries a replay applies, so
a recording IS a replay). It replaced the ~46,000-frame hand-built script,
whose history is in git if the old menu-mash flow is ever wanted back.

## Driving a menu from a script

Three things about the start menu are measured rather than obvious, and each
one cost a run that looked plausible and proved nothing.

**It remembers the cursor.** The second time a script opens it, the highlight
is where the last visit left it -- so a script that presses DOWN twice on the
way in must not press DOWN twice on the way back, or it lands two entries
further on. A trainer-card script that did exactly that opened the options
screen instead and pinned a picture of it.

**Its rows depend on the save.** `StartMenu_GetNormalHiddenOptions` hides
POKeMON until `VAR_PLAYER_STARTER` is set and POKeDEX until the dex is
obtained, so a recipe decides how far down the list every later press has to
count.

**A menu's own geography is measured the same way.** The party menu's slots
are two columns and DOWN from the top-right one is the CANCEL button, not the
third Pokemon; the bag's pockets step on LEFT and RIGHT and remember which one
was open. Dump frames and look before writing the presses down.
