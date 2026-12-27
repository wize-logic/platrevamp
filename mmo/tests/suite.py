#!/usr/bin/env python3
"""suite.py -- run the client gate, skipping what nothing has touched.

    suite.py --root R --build B --engine E --target T --testbin X --trace F
             [--all] [--only a,b] [--dry-run] [-j N]

Every test in SUITE below is run under strace once, which records every file it
opened, every path it looked for, and every program it ran. When it passes, a
stamp keeps the content hash of each of those. The next `make test` reruns a
test only when one of its recorded inputs changed -- a source it compiled, a
page it reads, the engine file it diffs against, the binary it booted, the ROM,
a directory listing it globbed -- so nothing is hand-listed and nothing can go
stale the way a hand-kept dependency list does.

What is never cached, because the trace cannot see what it depends on:
  * a run that printed SKIP (the next run might have what this one lacked);
  * a run that connected to a live server (2106, 7777, 7778): its answer
    depends on the server's code, which is another process;
  * a run whose trace could not be read completely.
Without strace, or with SUITE_TRACE=0, every test runs and nothing is stamped.

Tests run in parallel, longest first by their last recorded time, and the
trace decides who may share the machine: two tests never overlap when either
wrote a path the other read or wrote, or both bound one port. A test with no
trace yet, one that talked to a server, or one listed in SERIAL runs alone. The
first run on a machine is therefore serial; the ones after it are not.

`--all` reruns everything and refreshes every stamp. `--dry-run` prints what
would run and why.
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import stat as S
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

# name -> argv after the script. {root} {build} {engine} {target} {trace} {testbin}
# Order is the old Makefile order; it is the serial order and the tie-break.
SUITE = [
    ("unit",               ["{testbin}"]),
    ("own",                ["{root}/tests/own_test.sh", "{engine}"]),
    ("ds_usage",           ["{root}/tests/ds_usage_test.sh", "{root}", "{engine}"]),
    ("realbin",            ["{root}/tests/realbin_test.sh", "{target}", "{trace}"]),
    ("ci",                 ["{root}/tests/ci_test.sh", "{root}/ci.sh",
                            "{root}/../.github/workflows/client.yml", "{root}/../start-server.sh"]),
    ("package",            ["{root}/tests/package_test.sh", "{root}"]),
    ("onebin",             ["{root}/tests/onebin_test.sh", "{root}", "{build}"]),
    ("viewer",             ["{root}/tests/viewer_test.sh", "{root}", "{build}"]),
    ("modelkit",           ["{root}/tests/modelkit_test.sh", "{root}", "{build}"]),
    ("crowd",              ["{root}/tests/crowd_test.sh", "{root}", "{build}", "{engine}"]),
    ("heap",               ["{root}/tests/heap_test.sh", "{root}", "{build}", "{engine}"]),
    ("name",               ["{root}/tests/name_test.sh", "{root}", "{build}", "{engine}"]),
    ("label",              ["{root}/tests/label_test.sh", "{root}", "{build}", "{engine}"]),
    ("ceiling",            ["{root}/tests/ceiling_test.sh", "{root}", "{build}", "{engine}"]),
    ("charmap",            ["{root}/tests/charmap_test.sh", "{root}", "{engine}"]),
    ("pincheck",           ["{root}/tests/pincheck_test.sh", "{root}", "{engine}"]),
    ("world",              ["{root}/tests/world_test.sh", "{root}", "{engine}"]),
    ("idmap_gen",          ["{root}/tests/idmap_gen_test.sh", "{root}", "{engine}"]),
    ("text_gen",           ["{root}/tests/text_gen_test.sh", "{root}", "{engine}"]),
    ("display_gen",        ["{root}/tests/display_gen_test.sh", "{root}", "{engine}"]),
    ("osk_gen",            ["{root}/tests/osk_gen_test.sh", "{root}", "{engine}"]),
    ("sprite_gen",         ["{root}/tests/sprite_gen_test.sh", "{root}", "{engine}"]),
    ("sprite_oracle",      ["{root}/tests/sprite_oracle_test.sh", "{root}", "{build}", "{engine}"]),
    ("settings",           ["{root}/tests/settings_test.sh", "{root}", "{build}", "{engine}"]),
    ("update",             ["{root}/tests/update_test.sh", "{root}", "{build}"]),
    ("battle_seam",        ["{root}/tests/battle_seam_test.sh", "{root}", "{build}", "{engine}"]),
    ("boot",               ["{root}/tests/boot_test.sh", "{root}", "{build}", "{engine}"]),
    ("play",               ["{root}/tests/play_test.sh", "{root}", "{build}"]),
    ("offline",            ["{root}/tests/offline_test.sh", "{root}", "{build}", "{engine}"]),
    ("contest",            ["{root}/tests/contest_test.sh", "{root}", "{build}"]),
    ("duel_leave",         ["{root}/tests/duel_leave_test.sh", "{root}", "{build}", "{engine}"]),
    ("playthrough",        ["{root}/tests/playthrough_test.sh", "{root}", "{build}"]),
    ("datacheck",          ["{root}/tests/datacheck_test.sh", "{root}", "{engine}"]),
    ("tablediff",          ["{root}/tests/tablediff_test.sh", "{root}", "{engine}"]),
    ("surfaces",           ["{root}/tests/surfaces_test.sh", "{root}"]),
    ("modwarn",            ["{root}/tests/modwarn_test.sh", "{root}", "{engine}"]),
    ("pvp",                ["{root}/tests/pvp_test.sh", "{root}"]),
    ("battle_cmd",         ["{root}/tests/battle_cmd_test.sh", "{root}", "{engine}"]),
    ("anim",               ["{root}/tests/anim_test.sh", "{root}", "{engine}"]),
    ("battle_lab",         ["{root}/tests/battle_lab_test.sh", "{root}", "{build}", "{engine}"]),
    ("widgets",            ["{root}/tests/widgets_test.sh", "{root}", "{engine}"]),
    ("poketch",            ["{root}/tests/poketch_test.sh", "{root}", "{build}", "{engine}"]),
    ("wide_margin",        ["{root}/tests/wide_margin_test.sh", "{root}", "{build}", "{engine}"]),
    ("font",               ["{root}/tests/font_test.sh", "{root}", "{build}", "{engine}"]),
    ("camera",             ["{root}/tests/camera_test.sh", "{root}", "{build}", "{engine}"]),
    ("pace",               ["{root}/tests/pace_test.sh", "{root}", "{build}", "{engine}"]),
    ("sound",              ["{root}/tests/sound_test.sh", "{root}", "{build}", "{engine}"]),
    ("soundtrack",         ["{root}/tests/soundtrack_test.sh", "{root}", "{build}", "{engine}"]),
    ("viewpage",           ["{root}/tests/viewpage_test.sh", "{root}", "{build}", "{engine}"]),
    ("inproc_view",        ["{root}/tests/inproc_view_test.sh", "{root}", "{build}", "{engine}"]),
    ("own_frames",         ["{root}/tests/own_frames_test.sh", "{root}", "{build}", "{engine}"]),
    ("threads",            ["{root}/tests/threads_test.sh", "{root}", "{build}", "{engine}"]),
    ("crowd_perf",         ["{root}/tests/crowd_perf_test.sh", "{root}", "{build}", "{engine}"]),
    ("screenshot",         ["{root}/tests/screenshot_test.sh", "{root}", "{build}", "{engine}"]),
    ("mapformat",          ["{root}/tests/mapformat_test.sh", "{root}", "{engine}"]),
    ("overlay",            ["{root}/tests/overlay_test.sh", "{root}", "{build}", "{engine}"]),
    ("billboard",          ["{root}/tests/billboard_test.sh", "{root}", "{build}", "{engine}"]),
    ("follower_field",     ["{root}/tests/follower_field_test.sh", "{root}", "{build}", "{engine}"]),
    ("import",             ["{root}/tests/import_test.sh", "{root}", "{build}", "{engine}"]),
    ("xymodel",            ["{root}/tests/xymodel_test.sh", "{root}", "{build}"]),
    ("windows",            ["{root}/tests/windows_test.sh", "{root}", "{engine}"]),
    ("windev",             ["{root}/tests/windev_test.sh", "{root}"]),
    ("arm",                ["{root}/tests/arm_test.sh", "{root}", "{engine}"]),
]

# Run alone, never beside another test. The five log in with the shared dev
# accounts (one session per account) or drive the live servers; the timing
# tests measure wall-clock pacing and would measure their neighbours instead.
SERIAL = {"play", "offline", "contest", "duel_leave", "playthrough", "pace",
          "crowd_perf"}

# Traced once, then watched by folder. A compile probes every -I directory for
# every #include, so modwarn's 79 compiles make 1.6 million failed opens and run
# 13x slower under strace. After one trace the runner keeps the folders its
# inputs live in, runs the test untraced, and stamps every file in those folders
# -- a superset of what it read, so a header newly included from one of them is
# still seen. ALL=1 traces it again, which picks up a folder it never touched.
COARSE = {"modwarn"}

# Inputs a test depends on through less than their bytes. pincheck's
# tools/engine_surface.sh reads a mod source only for its `#include "..."`
# lines and asks of a mod patch only whether it exists (the engine's own
# pc/patches it reads whole), so an edit to a mod's code or to one of its
# hunks -- the commonest edits there are -- no longer reruns its six minutes.
# (test, path relative to the repo, what of the file counts)
VIEWS = [
    ("pincheck", r"mmo/mods/platrevamp/src/[^/]+\.c$", "includes"),
    ("pincheck", r"mmo/mods/platrevamp/patches/.+\.patch$", "exists"),
]
INCLUDE_LINE = re.compile(rb'^#include "([^"]*)"', re.M)

LIVE_PORTS = {2106, 7777, 7778}
# Bump when what a trace counts as an input changes; every stamp then lapses.
STAMP_VERSION = 2

# Paths that are never inputs: the system, scratch, caches, and git's own
# bookkeeping (a commit rewrites the index without changing any file).
IGNORE_PREFIXES = ("/proc/", "/sys/", "/dev/", "/run/", "/tmp/", "/var/", "/usr/",
                   "/lib/", "/lib32/", "/lib64/", "/bin/", "/sbin/", "/etc/",
                   "/opt/", "/snap/", "/home/linuxbrew/")
IGNORE_PARTS = ("/.git/objects/", "/.git/index", "/.git/logs/", "/.git/modules/",
                "/__pycache__/", "/.cache/", "/.gradle/", "/.lock", ".git/ORIG_HEAD",
                ".git/FETCH_HEAD")

print_lock = threading.Lock()


def say(*a):
    with print_lock:
        print(*a, flush=True)


# ---------------------------------------------------------------- hashing

class Hasher:
    """Content hashes, memoized on (size, mtime, inode) across runs."""

    def __init__(self, path: Path):
        self.path = path
        self.lock = threading.Lock()
        try:
            self.memo = json.loads(path.read_text())
        except (OSError, ValueError):
            self.memo = {}

    def file(self, p: str) -> str:
        try:
            st = os.stat(p)
        except OSError:
            return "absent"
        if S.S_ISDIR(st.st_mode):
            key = ["dir", st.st_mtime_ns, st.st_ino]
            with self.lock:
                hit = self.memo.get(p)
            if hit and hit[:3] == key:
                return hit[3]
            names = listing(p)
            if names is None:
                return "unreadable-dir"
            d = "dir:" + hashlib.sha1("\n".join(names).encode()).hexdigest()
            with self.lock:
                self.memo[p] = key + [d]
            return d
        if not S.S_ISREG(st.st_mode):
            return "special"
        key = [st.st_size, st.st_mtime_ns, st.st_ino]
        with self.lock:
            hit = self.memo.get(p)
        if hit and hit[:3] == key:
            return hit[3]
        h = hashlib.sha1()
        try:
            with open(p, "rb") as f:
                for chunk in iter(lambda: f.read(1 << 20), b""):
                    h.update(chunk)
        except OSError:
            return "unreadable"
        d = h.hexdigest()
        with self.lock:
            self.memo[p] = key + [d]
        return d

    def view(self, p: str, kind: str) -> str:
        """What of a file a test reads, for VIEWS: its include lines in
        order (engine_surface.sh's own sed), or only that it exists."""
        if not os.path.isfile(p):
            return self.file(p)
        if kind == "exists":
            return "exists"
        try:
            with open(p, "rb") as f:
                incs = INCLUDE_LINE.findall(f.read())
        except OSError:
            return "unreadable"
        return "includes:" + hashlib.sha1(b"\n".join(incs)).hexdigest()

    def save(self):
        tmp = self.path.with_suffix(".tmp")
        tmp.write_text(json.dumps(self.memo))
        tmp.replace(self.path)


def listing(d: str):
    """A folder's names as a test can depend on them. Inside a git work tree
    that is what git tracks or would track -- build output, logs and generated
    files appearing are not a change -- and elsewhere the plain listing."""
    try:
        r = subprocess.run(["git", "-C", d, "ls-files", "--cached", "--others",
                            "--exclude-standard", "--full-name", "-z", "--", "."],
                           capture_output=True, timeout=60)
        top = subprocess.run(["git", "-C", d, "rev-parse", "--show-toplevel"],
                             capture_output=True, text=True, timeout=60)
    except (OSError, subprocess.TimeoutExpired):
        r = top = None
    if r is not None and r.returncode == 0 and top.returncode == 0:
        prefix = os.path.relpath(d, top.stdout.strip())
        prefix = "" if prefix == "." else prefix + "/"
        names = set()
        for f in r.stdout.decode(errors="replace").split("\0"):
            if f.startswith(prefix) and len(f) > len(prefix):
                names.add(f[len(prefix):].split("/", 1)[0])
        return sorted(names)
    try:
        return sorted(os.listdir(d))
    except OSError:
        return None


def ignored(p: str, extra: tuple) -> bool:
    if not p.startswith("/"):
        return True
    if p.startswith(IGNORE_PREFIXES) or p.startswith(extra):
        return True
    if (p + "/").startswith(IGNORE_PREFIXES) or (p + "/").startswith(extra):
        return True
    return any(part in p for part in IGNORE_PARTS)


# ---------------------------------------------------------------- strace

STRACE_CALLS = ("openat,open,creat,execve,execveat,chdir,fchdir,clone,clone3,fork,vfork,"
                "stat,lstat,newfstatat,statx,access,faccessat,faccessat2,readlink,readlinkat,"
                "connect,bind")

LINE = re.compile(r"^(\d+)\s+(.*)$")
CALL = re.compile(r"^(\w+)\((.*)\)\s+=\s+(-?\d+|\?)(?:<([^>]*)>)?(.*)$", re.S)
QSTR = re.compile(r'"((?:[^"\\]|\\.)*)"')
FDPATH = re.compile(r"^(-?\d+|AT_FDCWD)(?:<([^>]*)>)?(?:\(deleted\))?$")


def unescape(s: str) -> str:
    try:
        return s.encode("latin-1", "backslashreplace").decode("unicode_escape").encode(
            "latin-1").decode("utf-8", "replace")
    except Exception:
        return s


def split_args(a: str):
    out, depth, cur, q = [], 0, "", False
    i = 0
    while i < len(a):
        c = a[i]
        if q:
            cur += c
            if c == "\\" and i + 1 < len(a):
                cur += a[i + 1]
                i += 1
            elif c == '"':
                q = False
        elif c == '"':
            q = True
            cur += c
        elif c in "{[(":
            depth += 1
            cur += c
        elif c in "}])":
            depth -= 1
            cur += c
        elif c == "," and depth == 0:
            out.append(cur.strip())
            cur = ""
        else:
            cur += c
        i += 1
    if cur.strip():
        out.append(cur.strip())
    return out


def parse_trace(path: Path, start_cwd: str):
    """-> dict(reads, absent, made, touched, ports, live, ok). Paths are absolute.

    reads: opened or stat'ed without writing; absent: looked for and not there;
    made: created, truncated or opened write-only (an output, not an input);
    touched: opened read-write in place (an input AND a write); ports: bound.
    """
    pending, events, order = {}, {}, []
    res = dict(reads=set(), absent=set(), made=set(), touched=set(), ports=set(),
               live=False, ok=True)
    try:
        text = path.read_text(errors="replace")
    except OSError:
        res["ok"] = False
        return res
    for raw in text.splitlines():
        m = LINE.match(raw)
        if not m:
            continue
        pid, rest = int(m.group(1)), m.group(2)
        if rest.endswith("<unfinished ...>"):
            pending[pid] = rest[: -len("<unfinished ...>")].rstrip()
            continue
        if rest.startswith("<..."):
            r = re.match(r"<\.\.\. \w+ resumed>\s?(.*)$", rest)
            if not r or pid not in pending:
                continue
            rest = pending.pop(pid) + r.group(1)
        if rest.startswith(("+++", "---")):
            continue
        c = CALL.match(rest)
        if not c:
            continue
        if pid not in events:
            events[pid] = []
            order.append(pid)
        events[pid].append((c.group(1), split_args(c.group(2)), c.group(3), c.group(4) or "",
                            c.group(5) or ""))
    if not order:
        res["ok"] = False
        return res

    cwd0 = {order[0]: start_cwd}
    done = set()

    def resolve(cwd, dirarg, name):
        if name.startswith("/"):
            return os.path.normpath(name)
        if dirarg is None or dirarg == "AT_FDCWD":
            base = cwd
        else:
            fm = FDPATH.match(dirarg)
            base = fm.group(2) if fm and fm.group(2) else None
        if base is None:
            return None
        return os.path.normpath(os.path.join(base, name))

    def walk(pid):
        done.add(pid)
        cwd = cwd0.get(pid)
        for name, args, ret, retpath, tail in events.get(pid, []):
            okret = ret != "?" and not ret.startswith("-")
            if name in ("clone", "clone3", "fork", "vfork"):
                if okret and int(ret) > 0:
                    cwd0[int(ret)] = cwd
                continue
            if name == "chdir":
                if okret and args:
                    q = QSTR.match(args[0])
                    cwd = resolve(cwd, None, unescape(q.group(1))) if (q and cwd) else None
                continue
            if name == "fchdir":
                if okret and args:
                    fm = FDPATH.match(args[0])
                    cwd = fm.group(2) if fm and fm.group(2) else None
                continue
            if name in ("connect", "bind"):
                for port in re.findall(r"sin6?_port=htons\((\d+)\)", ",".join(args)):
                    if name == "connect" and okret and int(port) in LIVE_PORTS:
                        res["live"] = True
                    if name == "bind" and okret and int(port) != 0:
                        res["ports"].add(int(port))
                continue
            dirarg, pathq = None, None
            if name in ("openat", "newfstatat", "faccessat", "faccessat2", "readlinkat",
                        "statx", "execveat"):
                if len(args) >= 2:
                    dirarg, pathq = args[0], args[1]
            elif args:
                pathq = args[0]
            q = QSTR.match(pathq or "")
            if not q:
                continue
            raw = unescape(q.group(1))
            if name in ("openat", "open") and okret and retpath:
                p = retpath.removesuffix(" (deleted)")
            else:
                p = resolve(cwd, dirarg, raw)
                if p is None and raw == "":
                    continue  # a stat of an open fd: the open already counted
                if p is None:
                    res["ok"] = False
                    if os.environ.get("SUITE_DEBUG"):
                        print("suite: unplaced %d %s(%s)" % (pid, name, ", ".join(args)[:200]),
                              file=sys.stderr)
                    continue
            flags = ""
            if name == "openat" and len(args) > 2:
                flags = args[2]
            elif name == "open" and len(args) > 1:
                flags = args[1]
            made = name == "creat" or any(f in flags for f in ("O_WRONLY", "O_CREAT", "O_TRUNC"))
            if not okret:
                if not made and ("ENOENT" in tail or "ENOTDIR" in tail):
                    res["absent"].add(p)
                continue
            if made:
                res["made"].add(p)
            else:
                res["reads"].add(p)
                if "O_RDWR" in flags:
                    res["touched"].add(p)

    # A child's lines can come before its parent's clone return, so keep
    # walking until no process is left whose starting directory is known.
    progress = True
    while progress:
        progress = False
        for pid in order:
            if pid not in done and pid in cwd0:
                walk(pid)
                progress = True
    # A process whose parent's clone line never resolved: its relative paths
    # cannot be placed (walk marks the trace incomplete), its absolute ones count.
    for pid in order:
        if pid not in done:
            cwd0[pid] = None
            walk(pid)
    res["reads"] -= res["made"]
    res["absent"] -= res["reads"] | res["made"]
    return res


# ---------------------------------------------------------------- runner

def env_key():
    keep = {k: v for k, v in os.environ.items()
            if k.startswith(("PLATREVAMP_", "PC_", "ENGINE", "DECOMP", "SUITE_"))
            and k not in ("SUITE_TRACE",)}
    return hashlib.sha1(json.dumps(sorted(keep.items())).encode()).hexdigest()


def main():
    ap = argparse.ArgumentParser()
    for a in ("root", "build", "engine", "target", "testbin", "trace"):
        ap.add_argument("--" + a, required=True)
    ap.add_argument("--all", action="store_true")
    ap.add_argument("--only", default="")
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("-j", "--jobs", type=int, default=0)
    o = ap.parse_args()

    root = os.path.realpath(o.root)
    repo = os.path.dirname(root)
    build = os.path.realpath(o.build)
    state = Path(build) / "suite"
    stamps = state / "stamps"
    stamps.mkdir(parents=True, exist_ok=True)
    hasher = Hasher(state / "hashes.json")
    try:
        times = json.loads((state / "times.json").read_text())
    except (OSError, ValueError):
        times = {}

    # A test script nobody registered would never run, and nothing would say so.
    registered = {os.path.basename(a) for _, argv in SUITE for a in argv[:1]}
    stray = sorted(f for f in os.listdir(os.path.join(root, "tests"))
                   if f.endswith("_test.sh") and f not in registered)
    if stray:
        sys.exit("suite: tests/%s %s not in SUITE in tests/suite.py; add %s there"
                 % (", tests/".join(stray), "is" if len(stray) == 1 else "are",
                    "it" if len(stray) == 1 else "them"))

    fmt = dict(root=root, build=build, engine=o.engine, target=o.target,
               testbin=o.testbin, trace=o.trace)
    tests = [(n, [a.format(**fmt) for a in argv]) for n, argv in SUITE]
    if o.only:
        want = set(o.only.replace(",", " ").split())
        unknown = want - {n for n, _ in tests}
        if unknown:
            sys.exit("suite: no test named " + ", ".join(sorted(unknown)))
        tests = [t for t in tests if t[0] in want]

    trace_on = os.environ.get("SUITE_TRACE", "1") != "0" and shutil.which("strace")
    ekey = env_key()
    extra_ignore = (str(state) + "/",)
    anchors = (repo + "/", os.path.realpath(o.engine) + "/")
    decomp_dir = os.environ.get("DECOMP_DIR") or os.path.join(repo, "decomp")
    watch_roots = anchors + (os.path.realpath(decomp_dir) + "/",)

    def folder_inputs(dirs):
        """Every file directly in each folder, plus the folder's own listing."""
        out = {}
        for d in dirs:
            out[d] = hasher.file(d)
            try:
                names = os.listdir(d)
            except OSError:
                continue
            for n in names:
                x = os.path.join(d, n)
                if ignored(x, extra_ignore) or x.endswith(".log") or not os.path.isfile(x):
                    continue
                out[x] = hasher.file(x)
        return out

    def fp(name, p):
        """An input's fingerprint for this test: its VIEWS entry, or its bytes."""
        if p.startswith(repo + "/"):
            rel = p[len(repo) + 1:]
            for t, rx, kind in VIEWS:
                if t == name and re.match(rx, rel):
                    return hasher.view(p, kind)
        return hasher.file(p)

    def stale(name, argv):
        """None when the stamp still holds, else the reason to run."""
        if o.all:
            return "--all"
        if not trace_on:
            return "no strace"
        try:
            st = json.loads((stamps / (name + ".json")).read_text())
        except (OSError, ValueError):
            return "never passed here"
        if st.get("v") != STAMP_VERSION:
            return "the stamp format changed"
        if st.get("argv") != argv:
            return "its arguments changed"
        if st.get("env") != ekey:
            return "the environment changed"
        upgraded = False
        for p, h in st["inputs"].items():
            v = fp(name, p)
            if v == h:
                continue
            if hasher.file(p) != h:
                return "changed: " + os.path.relpath(p, repo) if p.startswith(repo) else "changed: " + p
            # A stamp from before this input had a view holds its bytes'
            # hash; they still match, so the view is what it would hold.
            st["inputs"][p] = v
            upgraded = True
        if upgraded:
            (stamps / (name + ".json")).write_text(json.dumps(st, indent=0))
        return None

    plan = []
    for name, argv in tests:
        why = stale(name, argv)
        plan.append((name, argv, why))

    torun = [(n, a, w) for n, a, w in plan if w]
    say("suite: %d of %d to run%s" % (len(torun), len(plan),
                                      "" if trace_on else " (no strace: every test, nothing stamped)"))
    for n, a, w in plan:
        say("  %-15s %s" % (n, ("run   " + w) if w else "cached"))
    if o.dry_run:
        hasher.save()
        return 0

    jobs = o.jobs or max(1, min(8, (os.cpu_count() or 2) // 3))
    results, lock = {}, threading.Lock()
    try:
        profile = json.loads((state / "profile.json").read_text())
    except (OSError, ValueError):
        profile = {}

    def run(name, argv, why):
        t0 = time.time()
        tmpdir = tempfile.mkdtemp(prefix="suite-%s-" % name)
        log = Path(tmpdir) / "out.log"
        tr = Path(tmpdir) / "strace.log"
        coarse_dirs = None
        if name in COARSE and trace_on and not o.all:
            try:
                coarse_dirs = json.loads((stamps / (name + ".json")).read_text()).get("dirs")
            except (OSError, ValueError):
                coarse_dirs = None
        traced = trace_on and not coarse_dirs
        cmd = argv
        if traced:
            cmd = ["strace", "-f", "-qq", "--seccomp-bpf", "-y", "-s", "4096",
                   "-e", "trace=" + STRACE_CALLS, "-e", "signal=none", "-o", str(tr), "--"] + argv
        # A test that runs its own pool (modwarn's compiles) gets half the
        # cores when others run beside it, so the machine keeps its two.
        env = dict(os.environ)
        if jobs > 1:
            env.setdefault("MODWARN_JOBS", str(max(2, ((os.cpu_count() or 4) - 2) // 2)))
        with open(log, "wb") as out:
            rc = subprocess.call(cmd, stdout=out, stderr=subprocess.STDOUT, cwd=root,
                                 stdin=subprocess.DEVNULL, env=env)
        dt = time.time() - t0
        text = log.read_text(errors="replace")
        with print_lock:
            sys.stdout.write("\n== %s (%s, %.0fs) ==\n" % (name, "ok" if rc == 0 else "FAILED rc=%d" % rc, dt))
            sys.stdout.write(text)
            sys.stdout.flush()
        note = ""
        skipped = re.search(r"\bSKIP\b", text) is not None
        if coarse_dirs and rc == 0 and not skipped:
            stamp = dict(v=STAMP_VERSION, argv=argv, env=ekey, dirs=coarse_dirs,
                         passed=time.strftime("%Y-%m-%d %H:%M"), seconds=round(dt, 1),
                         inputs=folder_inputs(coarse_dirs))
            (stamps / (name + ".json")).write_text(json.dumps(stamp, indent=0))
            note = "stamped untraced over %d files in %d folders" % (len(stamp["inputs"]), len(coarse_dirs))
        elif traced:
            t = parse_trace(tr, root)
            keep = lambda ps: sorted(x for x in ps if not ignored(x, extra_ignore))
            with lock:
                profile[name] = dict(ok=t["ok"], made=keep(t["made"] | t["touched"]),
                                     reads=keep(t["reads"]), ports=sorted(t["ports"]),
                                     live=t["live"])
            if rc != 0:
                pass
            elif not t["ok"]:
                note = "not stamped: trace incomplete"
            elif t["live"]:
                note = "not stamped: talked to a live server"
            elif skipped:
                note = "not stamped: something SKIPped"
            else:
                # A directory's listing is an input only where nothing writes:
                # never inside the build tree (every run adds logs and objects
                # there) and never a folder this test itself wrote into. The
                # files read inside either are still inputs one by one.
                wrote_into = {os.path.dirname(x) for x in t["made"]}
                inputs = {}
                for x in keep(t["reads"] | t["absent"]):
                    if x.startswith(build + "/") and x.endswith(".log"):
                        continue  # a log is what a run leaves, never what it needs
                    h = hasher.file(x)
                    if h == "absent" and x.startswith(build + "/"):
                        continue  # a build output is covered by what makes it
                    if h.startswith("dir:") and (x == build or x.startswith(build + "/")
                                                 or x in wrote_into
                                                 or any(a.startswith(x + "/") for a in anchors)):
                        continue  # ...nor a folder above the repo or the engine
                    inputs[x] = fp(name, x)
                stamp = dict(v=STAMP_VERSION, argv=argv, env=ekey,
                             passed=time.strftime("%Y-%m-%d %H:%M"), seconds=round(dt, 1),
                             inputs=inputs)
                if name in COARSE:
                    # Only folders in the trees a test is about -- the repo and
                    # the decompilations -- never $HOME or a tool's own config.
                    dirs = sorted(d for d in {os.path.dirname(x) for x, h in inputs.items()
                                              if not h.startswith("dir:")}
                                  - {build, os.path.join(build, "logs")}
                                  if any((d + "/").startswith(a) for a in watch_roots))
                    stamp["dirs"] = dirs
                    stamp["inputs"] = folder_inputs(dirs)
                (stamps / (name + ".json")).write_text(json.dumps(stamp, indent=0))
                note = "stamped over %d inputs" % len(stamp["inputs"])
        if rc != 0:
            try:
                (stamps / (name + ".json")).unlink()
            except OSError:
                pass
        shutil.rmtree(tmpdir, ignore_errors=True)
        with lock:
            results[name] = (rc, dt, note, skipped)
            if rc == 0:
                times[name] = round(dt, 1)

    # Who may run beside whom, from what each test was seen to do last time: two
    # tests clash when either one wrote a path the other read or wrote, or both
    # bound the same port. A test with no record yet, a SERIAL one, or one that
    # talked to a live server runs alone.
    def alone(n):
        pr = profile.get(n)
        return (jobs <= 1 or not trace_on or n in SERIAL or pr is None
                or not pr.get("ok") or pr.get("live"))

    def clash(a, b):
        pa, pb = profile[a], profile[b]
        ma, mb = set(pa["made"]), set(pb["made"])
        return bool(ma & (mb | set(pb["reads"])) or mb & set(pa["reads"])
                    or set(pa["ports"]) & set(pb["ports"]))

    queue = sorted(torun, key=lambda t: (alone(t[0]), -times.get(t[0], 60)))
    running, cv = set(), threading.Condition()
    t0 = time.time()

    def worker():
        while True:
            with cv:
                while True:
                    if not queue:
                        return
                    pick = None
                    for t in queue:
                        n = t[0]
                        if alone(n):
                            if not running:
                                pick = t
                            break  # an exclusive test waits for the pool to drain
                        if not any(alone(r) or clash(n, r) for r in running):
                            pick = t
                            break
                    if pick:
                        queue.remove(pick)
                        running.add(pick[0])
                        break
                    cv.wait()
            try:
                run(*pick)
            finally:
                with cv:
                    running.discard(pick[0])
                    cv.notify_all()

    threads = [threading.Thread(target=worker) for _ in range(max(1, jobs))]
    for th in threads:
        th.start()
    for th in threads:
        th.join()

    (state / "profile.json").write_text(json.dumps(profile, indent=0, sort_keys=True))
    hasher.save()
    (state / "times.json").write_text(json.dumps(times, indent=0, sort_keys=True))
    failed = [n for n, r in results.items() if r[0] != 0]
    partial = [n for n, r in results.items() if r[0] == 0 and r[3]]
    # A SKIP is counted, because a pass that checked nothing reads as a pass:
    # "partly" is a test that said SKIP about some or all of what it checks.
    say("\nsuite: %d run, %d cached, %d failed, %d skipped something, %.0fs wall" % (
        len(results), len(plan) - len(torun), len(failed), len(partial), time.time() - t0))
    for n, _, _ in torun:
        rc, dt, note, skipped = results[n]
        verdict = "FAIL" if rc != 0 else "partly" if skipped else "ok"
        say("  %-15s %-6s %6.0fs  %s" % (n, verdict, dt, note))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
