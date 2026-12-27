#!/usr/bin/env python3
"""ref_frames.py -- does the game still draw what it drew?

    ref_frames.py record [STATION ...]    keep what this build draws
    ref_frames.py check  [STATION ...]    compare a build with what was kept
    ref_frames.py threads [STATION ...]   compare a build with itself, drawing
                                          on one thread and on eight
    ref_frames.py scenes [STATION ...]    compare engine/own's 2D renderer with
                                          the DS one, inside a build
    ref_frames.py calls  [STATION ...]    draw what the game asked engine/own
                                          for beside each DS frame, and say
                                          what it was not told
    ref_frames.py own    [STATION ...]    both of those in one run
        --binary GAME   the build (default mmo/build/fused/pokeplatinum)
        --engine DIR    the engine (default engine/)
        -j N            stations at once (default all cores but four)

A station is one of the engine's own (engine/pc/tests/corpus): a save minted
from a text recipe and a script of buttons, which draw the same frames every
time. `new-game` has no save: title, intro, naming, field and first battle.

record runs each station twice, refuses one whose runs disagree, and keeps, in
mmo/refframes:

    digests/<station>   a digest of both screens for every frame
    frames/<station>/   a picture every 300 frames, to look at
    pokeplatinum        the game that drew them

check exits 1 if any frame's digest moved, and has both games draw the first
one that did, into mmo/build/refframes/diff. A picture that was meant to change
is recorded again.

mmo/refframes holds the cartridge's art: it is gitignored and must stay so.
"""
import argparse
import hashlib
import os
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

MMO = Path(__file__).resolve().parent.parent
REF = MMO / "refframes"
WORK = MMO / "build/refframes"
RUNS = 2
STEP = 300
SCENE_FRAMES = 5000
SCENE_STATIONS = ["jubilife", "battle-wild", "menu-bag", "menu-trainer-card", "poketch-dotart"]
LONGEST = 27168  # frames of one station: new-game's, about two minutes
NEW_GAME = {"input": "pc/replays/new-game.txt", "frames": "27168"}
# The longest first, so none is left running alone at the end.
STATIONS = """contest-cool new-game jubilife hearthome clock-night hm-surf
    battle-wild battle-trainer evo-level ug-enter rod-old
    menu-bag menu-party menu-pokedex menu-box menu-trainer-card menu-options
    menu-journal menu-mail poketch-calculator poketch-dotart poketch-party
    poffin-cook""".split()


class Game:
    """One build, run from a view of the engine that looks like its own tree."""

    def __init__(self, name, binary, engine):
        self.view = WORK / name
        subprocess.run(["sh", MMO / "tools/port_root.sh", engine, self.view, binary.resolve()],
                       check=True, stdout=subprocess.DEVNULL)

    def corpus(self):
        # Imported from the view: its ROOT, binary and ROM are the view's.
        for m in ("pc_corpus", "pc_lab", "pc_save"):
            sys.modules.pop(m, None)
        sys.path.insert(0, str(self.view / "pc/tests"))
        try:
            import pc_corpus
        finally:
            sys.path.pop(0)
        return pc_corpus

    def ready(self):
        self.pc = self.corpus()
        return self

    def draw(self, station, dump, out, last=LONGEST, threads=1):
        """Run a station, pictures into `out`; the digest of each frame, in order."""
        return self.run(station, dump, out, last, threads)[0]

    def run(self, station, dump, out, last=LONGEST, threads=1, extra={}):
        """The same, with what the game said on its way."""
        rom = str(self.view / "build/rom/pokeplatinum.us.nds")
        # One thread by default: many stations at once make up the time, and
        # what more threads draw is `threads`' question.
        env = {"PC_ROM": rom, "PLATREVAMP_PLAYTIME": "0", "PC_THREADS": str(threads), "PATH": "/usr/bin:/bin"}
        with tempfile.TemporaryDirectory(dir=WORK) as tmp:
            if station == "new-game":
                spec, sav = NEW_GAME, "none"
            else:
                spec = self.pc.read_spec(station)
                sav = str(Path(tmp) / (station + ".sav"))
                # Under a name of its own: the lab compiles to <view>/build/pc/lab/<name>.
                recipe = Path(tmp) / ("%s-%s.recipe" % (station, Path(tmp).name))
                shutil.copy(Path(self.pc.CORPUS) / (station + ".recipe"), recipe)
                self.pc.pc_lab.mint(str(recipe), sav, env=env)
            spec = dict(spec, frames=str(min(last, int(spec["frames"]))))
            _, why, said = self.pc.boot(sav, spec, str(out), env=dict(env, **extra), dump=dump)
        if why:
            raise SystemExit("ref_frames: %s: %s" % (station, why))
        rows = (line.split() for line in (out / "frames.txt").read_text().splitlines())
        return {int(r[0]): r[-1] for r in rows if r and r[0].isdigit()}, said


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def record(game, binary, rom, stations, pool):
    for d in ("digests", "frames"):
        (REF / d).mkdir(parents=True, exist_ok=True)

    def one(job):
        station, run = job
        out = WORK / "record" / ("%s-%d" % (station, run))
        shutil.rmtree(out, ignore_errors=True)
        out.mkdir(parents=True)
        return game.draw(station, "1:%d" % STEP, out)

    bad = 0
    drawn = list(pool.map(one, [(s, r) for s in stations for r in range(RUNS)]))
    for i, station in enumerate(stations):
        runs = drawn[i * RUNS:(i + 1) * RUNS]
        if any(r != runs[0] for r in runs):
            print("  FAIL %s does not draw the same twice; not kept" % station)
            bad += 1
            continue
        (REF / "digests" / station).write_text(
            "".join("%06d %s\n" % row for row in sorted(runs[0].items())))
        shutil.rmtree(REF / "frames" / station, ignore_errors=True)
        shutil.move(WORK / "record" / (station + "-0"), REF / "frames" / station)
        print("  kept %-20s%6d frames" % (station, len(runs[0])))
    shutil.copy2(binary, REF / "pokeplatinum")
    (REF / "rom.sha256").write_text(rom + "\n")
    shutil.rmtree(WORK / "record")
    return 1 if bad else 0


def check(game, engine, rom, stations, pool):
    if not (REF / "rom.sha256").is_file():
        print("ref_frames: nothing recorded yet (ref_frames.py record)")
        return 2
    if (REF / "rom.sha256").read_text().strip() != rom:
        print("ref_frames: the frames were recorded from another ROM; record again")
        return 2

    def one(station):
        with tempfile.TemporaryDirectory(dir=WORK) as tmp:
            return game.draw(station, "1:1000000", Path(tmp))

    diff = WORK / "diff"
    shutil.rmtree(diff, ignore_errors=True)
    old = None
    bad = 0
    for station, now in zip(stations, pool.map(one, stations)):
        path = REF / "digests" / station
        if not path.is_file():
            print("  FAIL %s was never recorded" % station)
            bad += 1
            continue
        want = {int(f): d for f, d in (line.split() for line in path.read_text().splitlines())}
        moved = [f for f in sorted(want.keys() | now.keys()) if want.get(f) != now.get(f)]
        if not moved:
            print("  ok   %-20s%6d frames" % (station, len(now)))
            continue
        bad += 1
        print("  FAIL %-20s%6d of %d frames, from %d" % (station, len(moved), len(want), moved[0]))
        old = old or Game("old", REF / "pokeplatinum", engine).ready()
        for side, g in (("before", old), ("after", game)):
            out = diff / station / side
            out.mkdir(parents=True)
            g.draw(station, "%d:1000000" % moved[0], out, last=moved[0])
            print("       %s %s" % (side, out / ("frame-%06d.png" % moved[0])))
    print("ref_frames: %s" % ("%d station(s) draw differently" % bad if bad else "every frame is the same"))
    return 1 if bad else 0


def threads(game, stations, pool):
    """Wipes rewrite registers on every row, which is where threads have differed."""
    def one(job):
        with tempfile.TemporaryDirectory(dir=WORK) as tmp:
            return game.draw(job[0], "1:1000000", Path(tmp), last=4700, threads=job[1])

    jobs = [(s, n) for s in stations for n in (1, 8)]
    drawn = dict(zip(jobs, pool.map(one, jobs)))
    bad = 0
    for s in stations:
        moved = [f for f, d in drawn[s, 1].items() if drawn[s, 8].get(f) != d]
        bad += bool(moved)
        print("  FAIL %s: %d frames, from %d" % (s, len(moved), moved[0]) if moved
              else "  ok   %-20s%6d frames, one thread and eight" % (s, len(drawn[s, 1])))
    return 1 if bad else 0


def scenes(game, stations, pool, checks):
    """PC_OWN_CHECK and PC_SCENE_CHECK (engine/own/compat/ds_check.c) compare."""
    def place(station, check):
        return WORK / check / station

    def one(station):
        for check in checks:
            shutil.rmtree(place(station, check), ignore_errors=True)
            place(station, check).mkdir(parents=True)
        with tempfile.TemporaryDirectory(dir=WORK) as tmp:
            return game.run(station, "1:1000000", Path(tmp), last=SCENE_FRAMES,
                            extra={"PC_" + c.upper().replace("-", "_"): str(place(station, c)) for c in checks})[1]

    bad = 0
    for station, log in zip(stations, pool.map(one, stations)):
        for check in checks:
            said = [line for line in log.splitlines() if line.startswith(check + ": ")]
            verdict = next((line for line in said if "WRONG" in line), check + ": it said nothing")
            ok = " 0 WRONG" in verdict
            bad += not ok
            print("  %s %-20s%s" % ("ok  " if ok else "FAIL", station, verdict))
            if not ok:
                print("\n".join("       " + line for line in said))
                print("       pictures in", place(station, check))
    return 1 if bad else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("mode", choices=("record", "check", "threads", "scenes", "calls", "own"))
    ap.add_argument("stations", nargs="*")
    ap.add_argument("--binary", type=Path, default=MMO / "build/fused/pokeplatinum")
    ap.add_argument("--engine", type=Path, default=MMO.parent / "engine")
    ap.add_argument("-j", type=int, default=max(1, (os.cpu_count() or 2) - 4))
    args = ap.parse_args()
    engine = args.engine.resolve()
    WORK.mkdir(parents=True, exist_ok=True)
    rom = digest(engine / "build/rom/pokeplatinum.us.nds")
    game = Game("view", args.binary, engine).ready()
    args.stations = args.stations or {
        "threads": ["battle-wild", "contest-cool"],
        "scenes": SCENE_STATIONS,
        "calls": SCENE_STATIONS,
        "own": SCENE_STATIONS,
    }.get(args.mode, STATIONS)
    with ThreadPoolExecutor(args.j) as pool:
        if args.mode == "threads":
            return threads(game, args.stations, pool)
        if args.mode == "scenes":
            return scenes(game, args.stations, pool, ["own-check"])
        if args.mode == "calls":
            return scenes(game, args.stations, pool, ["scene-check"])
        if args.mode == "own":
            return scenes(game, args.stations, pool, ["own-check", "scene-check"])
        if args.mode == "record":
            return record(game, args.binary, rom, args.stations, pool)
        return check(game, engine, rom, args.stations, pool)


if __name__ == "__main__":
    sys.exit(main())
