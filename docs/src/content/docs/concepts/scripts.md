---
title: The script system
description: Why the client runs the game's own cutscenes now, and what the server keeps a record of.
---

Almost everything the overworld does when a player presses A is a **script**.
Until 2026-08-20 those scripts were Kotlin on this server — 1,262 generated
files rewriting three regions' own game scripts, keyed by decomp label. They are
gone. This page is what replaced them.

## The client runs them

The game client is the game's own code, built from a decompilation, so it
already carries the script VM the cartridge shipped with: an 840-slot dispatch
table and the 1,124 bytecode files that Sinnoh's scenes are written in. That VM
was gated off while the server drove cutscenes. It is on now, with or without a
server.

The reason is worth stating plainly, because the Kotlin corpus worked. What did
not work was *deriving* it. Every command needed a primitive on this side, and
every engine rule — how a movement type is reasserted each frame, how a spawn
row differs from a live position, what is findable while a field task is running
— had to be re-learned one bug at a time. The engine has none of those bugs,
because it is the thing those rules belong to.

## The server keeps the record

A scene is played on the client, so the server is told what it changed rather
than deciding it. Three opcodes carry that, none of them retail's:

| opcode | direction | what it says |
|---|---|---|
| `0xCB` | s2c, on join | the seat: every story flag and var this character holds, written into the engine's own `VarsFlags` block before the map loads |
| `0xCB` | c2s | the report: what the VM has written since the last one |
| `0xCC` | c2s | a warp the client took itself, and where it landed |
| `0xCD` | c2s, once | whether this client runs field scripts at all |

The client watches its own `VarsFlags` block with a shadow diff rather than
hooking the setters, because the engine hands out raw pointers into that block
and clears whole ranges with `memset`. Reports are coalesced to twice a second;
nothing waits on an answer, because the write has already happened.

Flags and vars are stored per character under `region/vm/flag/N` and
`region/vm/var/N` — the engine's own Platinum ids, kept in their own namespace
so they cannot collide with the named keys other progression uses. See
[Story flags and vars](../story-state/).

**This trusts the client.** A modified one can claim any flag or destination.
That is the accepted cost of running scenes locally, and the key shape is chosen
so a per-script effect manifest — derived from the same bytecode — can be held
against an arriving claim later.

## What the server still decides

Not everything in a scene is the scene. Anything that mints or spends state the
server owns stays here, with its own wire op:

- **Trainer battles.** The party is the server's, so the fight is.
  `TrainerSightService` builds its challenge inline and still runs it; the
  client's own sight check is deliberately off. A cutscene that calls
  `StartTrainerBattle` directly is **not** routed yet — that is known and open.
- **The party, the bag, money and badges.** Each has its own packet. Badges in
  particular live in `TrainerInfo`, not in the flag block, so they were never
  part of the seat.
- **Blackouts.** `BlackoutService` builds the whiteout inline.
- **`/story` jumps.** `SinnohCheckpoints` sets flags and warps directly.

## What is left of the old system

`Script`, `ScriptContext`, `ScriptRunner`, `ScriptRegistry` and the services
around them are still here — the machinery, not the scripts. Three callers build
scripts inline and run them (the three above). `ScriptRegistry.generated()`
returns an empty registry and says why.

There is one real gap. The story used to be walked end to end by a headless
client driving that corpus, twenty-one gates to the Hall of Fame. That client
has no engine and therefore no VM, so it can no longer reach a single scene, and
`tests/playthrough_test.sh` SKIPs. Replacing it means driving the real client
through the story and asserting on what it draws. Nothing does that yet.
