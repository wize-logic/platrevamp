# The competitive group, and the rules behind it

<!-- origin: retail | PVP.md — the queue, format, clause and outcome tables are
     the retail client's own enums, every name is its string table, and both
     opcode columns are its dispatch tables; see ORIGINS.md -->

Retail's competitive half is one window with five tabs, a round-based queue
behind it, a rating per queue, a live-battle list you can spectate, a
tournament system, and a per-species tiering browser. This repository already
carries the whole wire for it and answers none of it.

This page is the rules half of that, the way [BATTLE.md](BATTLE.md) is the
presentation half: what a queue is, what a format decides, what the twelve
clauses are, and what the server may answer when a party is refused. It is a
contract, not a description. `tests/pvp_test.sh` reads the opcode table back
out of `GameProtocol.kt` and fails when the two disagree.

The page came first so that what is built is measured rather than remembered.
What is built against it so far is the team check: the nine clauses that are a
query over a party, the tiering ceiling, and the eighteen sentences a signup may
be refused with. Nothing pairs anybody yet.

## How this was measured

* **The enums** are the retail client's own classes. Each row below names the
  class it came from. A field this page does not name is a field the client
  reads and carries without using, and those are listed rather than guessed at.
* **The names** are string ids in the client's own table, resolved against the
  English one. An id is quoted next to every name so a reader can check it.
* **The opcodes** are two dispatch tables. The c2s side is a class-to-opcode
  map the client builds at startup. The s2c side is a 239-entry factory table
  keyed by opcode, and it is the only place the client statically names one;
  earlier work here used a live capture, which cannot be repeated against
  servers that no longer accept this revision.
* **A reading is marked as one.** Where a field's meaning is inferred from
  which rows carry which value rather than from a use, the paragraph says so.

## The queues

`w9` is twenty entries: ten formats, each present twice, once unranked and once
ranked. Its constructor is
`(group, nameId, format, ranked, order, enabled, ownParty, byte)`.

| order | queue | wire | name ids | group | enabled | own party |
|---|---|---|---|---|---|---|
| 0 | Over Used | 0 / 1 | 5751 / 5761 | standing | yes | yes |
| 1 | Under Used | 4 / 5 | 5752 / 5762 | standing | yes | yes |
| 2 | Never Used | 6 / 7 | 5753 / 5763 | standing | yes | yes |
| 3 | Doubles (Official) | 10 / 11 | 5758 / 5766 | standing | yes | yes |
| 4 | Doubles | 2 / 3 | 5756 / 5764 | standing | no | yes |
| 5 | Randoms | 8 / 9 | 5757 / 5765 | standing | yes | **no** |
| 6 | Randoms (Halloween) | 12 / 13 | 5759 / 5767 | seasonal | no | no |
| 7 | Randoms (Xmas) | 14 / 15 | 5754 / 5768 | seasonal | no | no |
| 8 | Randoms (event) | 16 / 17 | 7200 / 7250 | seasonal | no | no |
| 9 | Randoms (LNY) | 18 / 19 | 7201 / 7251 | seasonal | no | no |

The second of each pair is the ranked one, and its string is the unranked name
with " (Ranked)" appended. **Order and wire byte are not the same number.** The
wire byte is the enum's own ordinal, which is construction order; `order` is a
separate field the window sorts its tabs by. Reading either as the other puts
Doubles where Under Used should be.

**`enabled` is a default, not a fact.** The field is mutable and s2c `0x47`
writes it, alongside a long the client stores per queue. So the set of queues a
player sees, and when each next runs, is the server's answer and not the
client's table.

**`group` and `own party` are readings.** The group field is two opaque
singletons; the six standing queues take one and the four seasonal Randoms take
the other, and nothing else in the client distinguishes them. The own-party
field is false for every Randoms queue and true for every other, and Randoms is
the only queue family the rental offer on s2c `0x71` could be for, so the
reading is that a Randoms queue hands you a team instead of taking yours.

**One byte is carried and not named.** It is 9 for every queue but Randoms,
which is 4. Carry it; do not name it.

## The formats

`Zj1` is nineteen formats, and a format is the join table the rest hangs off.
Each one names, in order:

| what | class | values |
|---|---|---|
| the battle | `oD1` | Single Battle (100), Double Battle 6v6 (101), Multi Battle (102), Multi Battle PvP (103), Triple Battle (104), Single Battle Ranked (105), Double Battle Ranked (106), Rotation Battle (107), Double Battle Official (108) |
| an eight-valued enum | `my` | carried, not used by any screen this page found |
| the kind | `jh` | SINGLE (5540), DOUBLE (5541), MULTI (5542), MULTI Co-op (5543), and a fifth with no name |
| the series | `Bn0` | Normal (115), Best of 3 (117), Best of 5 (118), Best of 7 (119) |
| the check group | `ED1` | which of sixteen groups a party is checked against |
| the timer | `COM5` | No Timer (129), Normal Timer (130), Doubles (Official) Timer (131) |
| the clauses | `gU[]` | the list below, per format |

**The series carries its own win count.** `Bn0`'s second field is 0, 2, 3, 4
against Normal, Best of 3, Best of 5, Best of 7, which is the number of wins
that takes the set. That is a reading, and it is the only reading those four
numbers support.

**A level rule sits beside the format, not inside it.** Its long names are Auto
Level (5550), Level 50 (5551) and Level 100 (5552); its short forms are LV. 50
(5571) and LV. 100 (5572). Two of its descriptions carry a pairing rule worth
reading twice: *"Team sizes are automatically matched to your opponent"*
(5560..5562). Six monsters queued against three does not refuse. The larger
side is trimmed.

**`ED1` does two jobs.** Sixteen entries, ordinal as the bit index, in this
construction order: Ubers (5750), Over Used (5751), Under Used (5752), Never
Used (5753), Unlimited (5797), Untiered (5755), Randoms (5757), Doubles (5756),
Doubles Official (5758), Rotation (107), Triple (104), Randoms Halloween
(5759), Randoms Xmas (5754), Unlimited again (5797), Randoms event (7200),
Randoms LNY (7201). A format names one of them as what its parties are checked
against; a **species** carries a sixteen-bit mask over the subset that is
actually a tier, and the client takes the lowest bit set as the primary. So the
species tiers proper are the first six, and the rest are the check groups the
per-queue formats point at.

## The clauses

`gU` is thirteen, and this is all of them. A clause's ordinal is its wire byte,
its name is string `5700 + n` and its description `5720 + n`.

| n | clause | what it does | enforced by |
|---|---|---|---|
| 0 | Evasion | evasion-raising moves have no effect; two moves are banned outright | the battle |
| 1 | Sleep | one sleep per side per battle; one move is exempt | the battle |
| 2 | OHKO | one-hit-knockout moves have no effect | the battle |
| 3 | Unique Species | no two of the same species | the team check |
| 4 | Unique Item | no two of the same held item | the team check |
| 5 | Unique Evo. Tree | no two from one evolution line | the team check |
| 6 | No Summoned | no rental monsters in the party | the team check |
| 7 | `{n}`+ OT | at least n originally caught by the player | the team check |
| 8 | Only One Summoned | one rental across all of the player's parties | the team check |
| 9 | `{n}` monsters | exact party size | the team check |
| 10 | Min. Lv. `{n}` | | the team check |
| 11 | Max. Lv. `{n}` | | the team check |
| 12 | Open Team Sheet | the opponent sees the party's abilities, moves and items | team preview |

The last column is the load-bearing one. Nine are a query over a party and
belong to the server. Three are rules a running fight has to obey, which puts
them in the engine's own battle script and makes them a mod patch rather than a
service. The thirteenth is neither: it is a disclosure rule, and the only thing
that can honour it is the team-preview screen.

**A clause knows whether it takes a number.** Its third field is true for
exactly 7, 9, 10 and 11, and those are exactly the four whose names carry a
`{n}` substitution. Four for four, so the reading is safe.

Two of the battle clauses name specific content in their descriptions: the
Evasion clause bans two named moves outright, and the Sleep clause exempts one.
Those three move ids are content this repository has to fill in, because the
strings carry them as substitutions rather than as names.

## The signup answers

`PA0` is eighteen codes. This is the whole vocabulary a signup may be refused
with, and the sentences are retail's own.

| code | string | |
|---|---|---|
| 0 | | accepted |
| 1 | 5600 | already registered |
| 2 | 5601 | a party member is at an invalid level |
| 3 | 5602 | the party is too small or too large |
| 4 | 5603 | unknown error |
| 5 | 5604 | violates the `{clause}` clause, and the packet carries which |
| 6 | 5605 | one of the party is banned from matchmaking |
| 7 | 5606 | the requested tournament was not valid |
| 8 | 5607 | not a participant in that tournament |
| 9 | 5608 | does not meet the signup requirements |
| 10 | 5611 | not enough Battle Points |
| 11 | 5609 | violates the tiering, or matches a ban |
| 12 | 5610 | the storyline is not complete |
| 13 | 5611 / 5612 / 5608 | Battle Points, money, or requirements |
| 14 | 5622 | currently busy, try again later |
| 15 | 5624 | needs `{n}` badges, and the packet carries the number |
| 16 | 5635 | a storyline team while the current region is incomplete |
| 17 | 6078 | restricted from matchmaking for unfair play |

Code 5 is the only one that carries a clause, and codes 15 and 17 are the only
ones that carry a number into the sentence.

## The round

Retail does not pair continuously. It runs rounds, and its own strings say so:

| string | |
|---|---|
| 5502 / 5513 / 5514 | Round starts in `{n}` second(s) / minute(s) / hour(s) |
| 5503 | Creating matches... |
| 5506 | No suitable match could be found for this round |
| 5580 | You were busy during this round |
| 5581 | You or your current party is no longer eligible |
| 5508 | In queue... (`{n}`s) |
| 5522 | Participants are selected on first come, first served basis |
| 5523 | Only one signup can be open at once |
| 5520 | Ranked matchmaking has a signup fee of `{n}` BP. It will only be consumed if you are selected as a participant |
| 5509 / 5510 | stats of this match will / will not be recorded |
| 5495 / 5496 | Preseason, Season #`{n}` |

A round-based queue is far less work than continuous rating-based pairing, and
it is what the specification does.

## The wire

Every packet below is already bound in `GameProtocol.kt` and every layout is
byte-correct. Eight of them used to carry a name from the group they collided
with rather than the group they belong to, which is the trap this page was
written to close; they are named for what they are now, and the table of what
they were called is below.

| dir | op | retail | our binding | what it is |
|---|---|---|---|---|
| s2c | 47 | `RE0` | `MatchmakingWindowPacket` | open or close the matchmaking window: tournaments, or queue availability with each one's bans and suspect list, plus the player's parties |
| c2s | 47 | `zr0` | `LeaveMatchmakingQueuePacket` | empty: withdraw the standing signup |
| c2s | 48 | `WR0` | `MatchmakingSignupPacket` | **sign up**: either a tournament id, or a list of (queue, party slot) |
| s2c | 48 | `w` | `MatchmakingSignupResultPacket` | the signup answer: the queues entered, a `PA0` code, an optional clause |
| c2s | 49 | `zx` | `JoinMatchmakingQueuePacket` | empty |
| s2c | 49 | `Se` | `MatchmakingSignupClearedPacket` | the signup was cleared |
| c2s | 4A | `Sx0` | `BattleTierSelectPacket` | (party slot, queue): ask for that queue's ladder |
| s2c | 4A | `sa0` | `BattleRatingBulkPacket` | the player's rating per (party slot, queue) |
| c2s | 4B | `UW` | `BattleChatMessagePacket` (see below) | (category, name filter): ask for the live-battle list |
| s2c | 4B | `OT0` | `BattleRatingUpdatePacket` | one rating, after a match |
| c2s | 4C | `sz0` | `MatchmakingActionPacket` | 0 select queue, 1 select target, 2 teleport |
| s2c | 4C | `su0` | `MatchmakingLadderPagePacket` | one queue's ladder page |
| s2c | 4E | `Kv0` | `MatchmakingBattleListPacket` | the live-battle list, two trainers a row, and the multi-queue board |
| c2s | 34 | `oH0` | `SpectateRequestPacket` | spectate that entity |
| c2s | 6C | `ny1` | `MatchmakingLanguagePrefsPacket` | the language filter on pairing |
| s2c | 71 | `zS` | `MatchmakingRentalsPacket` | the rental offer: mode 2 previews, mode 0 whole records |
| c2s | 75 | `xU1` | `TourneyRegistrationPacket` | (tournament, active, tab) |
| s2c | 75 | `Oa1` | `TournamentPagePacket` | a page of whole tournaments |
| s2c | 78 | `sp1` | `TournamentEntrantCountPacket` | one tournament's entrant count |
| s2c | 7B | `jo1` | `TournamentMatchupsPacket` | that tournament's bracket |
| c2s | C1 | `bE0` | `TournamentRegistrationPacket` | register or withdraw |
| c2s | 44 | `pY0` | `TournamentTeleportAcceptPacket` | accept the teleport to the venue |
| s2c | A4 | `ZT1` | `HighScoreBoardPacket` | a score board |

**c2s 4B is a collision, not just a name.** Retail's `UW` on that slot is the
live-battle list request. This server puts in-battle chat there, which retail
does not send at all: its battle screen speaks 0A, 32, 35, 36, 37, 38 and 6A
and none of them is 4B, and a battle line reaches its Battle tab as an ordinary
chat message of the battle type. So the slot cannot hold both, and the two
cannot be reconciled by a rename. Our chat has to move to the chat channel
before the live-battle list can be built, and until it does this row is a
divergence rather than a misnomer. It belongs on
[DIVERGENCE.md](DIVERGENCE.md) the day the chat moves, and not before: today
there is no second answer to record, only a slot spent on the wrong thing.

**s2c F0 is not in this group.** `QueuePositionPacket` prints string 1076,
"Current Queue Position:", for the login queue. Do not wire it here.

### What these were called until now

Eight of the group were bound under a name from the group they collided with:
the window that opens matchmaking was a battle screen, the signup was an action
submit, a ladder page was a move-target list. Six of the eight were recorded
nowhere at all. They are renamed, and this is the mapping, because old notes,
old captures and old commits use the left column.

| op | was | is |
|---|---|---|
| s2c 47 | `BattleScreenOpenPacket` | `MatchmakingWindowPacket` |
| c2s 48 | `BattleActionSubmitPacket` | `MatchmakingSignupPacket` |
| s2c 48 | `BattleActionResultPacket` | `MatchmakingSignupResultPacket` |
| s2c 49 | `BattleMoveSelectionCancelPacket` | `MatchmakingSignupClearedPacket` |
| s2c 4C | `BattleMoveTargetsPacket` | `MatchmakingLadderPagePacket` |
| s2c 4E | `BattleMoveListPacket` | `MatchmakingBattleListPacket` |
| s2c 75 | `MatchmakingSideTeamPacket` | `TournamentPagePacket` |
| s2c 78 | `MatchmakingMemberProgressPacket` | `TournamentEntrantCountPacket` |

The six that moved out of the battle package moved into `packets/matchmaking/`
with the two tournament ones, so the group is one directory rather than three.
The tournament record on s2c 47 and s2c 75 is the same layout read twice, and
is now one codec.

**One of the renames fixed a live defect.** The signup answer read its trailing
clause byte when the outcome was 0, which is the accepted outcome; retail reads
it when the outcome is 5, which is the violated-clause one. So an accepted
signup consumed a byte that was not sent and a refused one dropped the clause
it was refused for. Corrected with the rename.

## What this page cannot see

* **The tier table itself.** Which species sits in which of the fifteen groups
  is server-side in retail and appears nowhere in its client. Nothing in this
  repository can generate one either, because the generators read the decomps
  and the decomps have no notion of a competitive tier. It has to be authored,
  and it is the one part of this that is a balance artefact rather than a port.
* **The ban and suspect lists.** They arrive on s2c `0x47` in three record
  shapes, and this page has walked the shapes but not what any live server put
  in them.
* **What the live-battle rows carry in their two integers.** The window prints
  one as a rating and one as a duration; nothing establishes which is which.
* **The eight-valued enum on a format**, and the byte on a queue. Both are read
  and carried by the client and used by no screen this page found.
* **The rental offer's three bytes after its mode.** Unnamed since the group
  was first decoded, and still unnamed.
