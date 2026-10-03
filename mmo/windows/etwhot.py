#!/usr/bin/env python3
"""etwhot.py -- one process's CPU samples and stalls, out of `xperf -a dumper`.

    etwhot.py DUMP.txt PID [EXE] [--thread TID [--window MS] [--top N]
                                       [--from S] [--to S] [--match REGEX]]

Windows' tools resolve symbols from PDBs, and the game's are DWARF, so xperf
names every system module and leaves the program's own frames as bare
addresses. Those are resolved here with addr2line against the exe the process
ran (its image base is fixed: the link disables ASLR, so a sampled address IS
a link address). Two tables come out:

  * where the samples landed -- by function, the program's own resolved,
    everything else as xperf's Image!Function;
  * each thread's longest stretches OFF the CPU, from the context switches --
    a frame that missed its deadline because a thread waited is a wait here,
    with the reason Windows gave, which a sample profile can never show.
"""
import collections
import os
import re
import struct
import subprocess
import sys


def fields(line):
    return [f.strip() for f in line.split(",")]


def main():
    args = sys.argv[1:]
    focus, win_ms, top, t_from, t_to, match = None, 30, 10, None, None, None
    for flag in ("--thread", "--window", "--top", "--from", "--to", "--match"):
        if flag in args:
            i = args.index(flag)
            val = args[i + 1]
            del args[i:i + 2]
            if flag == "--thread":
                focus = val
            elif flag == "--window":
                win_ms = int(val)
            elif flag == "--match":
                match = re.compile(val)
            elif flag == "--from":
                t_from = float(val) * 1e6
            elif flag == "--to":
                t_to = float(val) * 1e6
            else:
                top = int(val)
    if len(args) < 2:
        sys.exit(__doc__)
    path, pid = args[0], args[1]
    exe = args[2] if len(args) > 2 and args[2] else ""
    want = f"({pid})"

    header = {}          # event name -> {field: index}
    samples = collections.Counter()
    by_func = collections.Counter()
    per_tid = collections.defaultdict(list)    # tid -> [(ts, pc)]
    modules = {}         # base -> (end, Windows path) of each image the process mapped
    xperf_fn = {}        # pc -> xperf's own Image!Function for it
    starts = {}          # tid -> the Image!0xaddr its thread started at
    nsamples = 0
    switches = collections.defaultdict(list)   # tid -> [(ts, in?, reason)]
    in_header = True
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            # xperf right-aligns the event name, so every line is indented.
            line = line.strip()
            if in_header:
                if line.startswith("EndHeader"):
                    in_header = False
                    continue
                parts = fields(line)
                if parts and parts[0]:
                    header[parts[0]] = {n: i for i, n in enumerate(parts)}
                continue
            if line.startswith(("I-Start,", "I-DCStart,", "I-End,", "I-DCEnd,")):
                h = header.get(line.split(",", 1)[0])
                p = fields(line)
                if h and want in p[h["Process Name ( PID)"]] and "FileName" in h:
                    modules[int(p[h["BaseAddr"]], 16)] = (int(p[h["EndAddr"]], 16),
                                                          p[h["FileName"]].strip('"'))
                continue
            if line.startswith("SampledProfile,"):
                h = header.get("SampledProfile")
                p = fields(line)
                if not h or want not in p[h.get("Process Name ( PID)", 2)]:
                    continue
                ts = int(p[h["TimeStamp"]])
                if (t_from is not None and ts < t_from) or (t_to is not None and ts > t_to):
                    continue
                nsamples += 1
                pc = p[h.get("PrgrmCtr", 4)]
                fn = p[h["Image!Function"]] if "Image!Function" in h else "?"
                samples[pc] += 1
                per_tid[p[h["ThreadID"]]].append((ts, pc))
                xperf_fn.setdefault(pc, fn)
                if "ThreadStartImage!Function" in h:
                    starts.setdefault(p[h["ThreadID"]], p[h["ThreadStartImage!Function"]])
                by_func[fn] += 1
            elif line.startswith("CSwitch,"):
                h = header.get("CSwitch")
                if not h:
                    continue
                p = fields(line)
                ts = int(p[h["TimeStamp"]])
                if (t_from is not None and ts < t_from) or (t_to is not None and ts > t_to):
                    continue
                if want in p[h["New Process Name ( PID)"]]:
                    switches[p[h["New TID"]]].append((ts, True, ""))
                if want in p[h["Old Process Name ( PID)"]]:
                    switches[p[h["Old TID"]]].append(
                        (ts, False, p[h.get("Wait Reason", 13)] + "/" + p[h.get("OldState", 12)]))

    if not nsamples and not switches:
        sys.exit(f"etwhot: nothing for pid {pid} in {path} -- was it running while wpr recorded?")

    # A thread is named by where it started: resolve those addresses too.
    start_pc = {tid: v.split("!", 1)[1] for tid, v in starts.items() if "!0x" in v}
    names = {}
    if exe and samples:
        names = resolve(exe, sorted(set(samples) | set(start_pc.values())))
    def thread_name(tid):
        pc = start_pc.get(tid)
        n = names.get(pc) if pc else None
        return (n.split(" (")[0] if n else starts.get(tid, "?"))[:40]
    # A system module's address, named by the export below it: no PDB is read
    # here, but which of msvcrt's functions a burst sat in (memcpy? malloc?)
    # is most of the question, and the export table answers it.
    names.update(resolve_exports(modules, [pc for pc in samples if not names.get(pc)]))

    # Every sample is re-keyed: the program's own by resolved function, and a
    # system module's (whose PDB nobody here reads) by module alone, so one
    # DLL's thousand distinct addresses are one row and not a thousand.
    by_func = collections.Counter()
    for pc, n in samples.items():
        fn = names.get(pc)
        if not fn:
            fn = xperf_fn.get(pc, "?")
            if "!0x" in fn:
                fn = fn.split("!", 1)[0] + " (no symbols)"
        by_func[fn] += n

    if focus is not None:
        ss = per_tid.get(focus, [])
        if match is not None:
            # Windows counted by the matching samples alone: where a thread
            # spent the most time in, say, the file system.
            ss = [x for x in ss if match.search(label(x[1], names, xperf_fn))]
        focus_windows(ss, focus, thread_name(focus),
                      win_ms, top, names, xperf_fn)
        # And when it was NOT running: a frame that took a second while the
        # thread was barely sampled spent that second waiting, and why is here.
        ev = sorted(switches.get(focus, []))
        out_at, why, waits = None, "", []
        for ts, came_in, reason in ev:
            if not came_in:
                out_at, why = ts, reason
            elif out_at is not None:
                if ts - out_at > 5000:
                    waits.append((out_at, (ts - out_at) / 1000.0, why))
                out_at = None
        print(f"\n  waits over 5 ms ({len(waits)}), the longest:")
        for at, ms, why in sorted(waits, key=lambda w: -w[1])[:20]:
            print(f"    at {at / 1e6:9.3f}s  {ms:8.2f} ms  {why}")
        return

    print(f"samples for pid {pid}: {nsamples} (1 ms each at wpr's default rate)")
    print("threads (samples, where each started) -- `--thread TID` looks at one:")
    for tid, ss in sorted(per_tid.items(), key=lambda kv: -len(kv[1]))[:12]:
        # What it mostly ran, among the functions that have names: a thread
        # started through the C runtime is otherwise anonymous.
        own = collections.Counter(label(pc, names, xperf_fn) for _, pc in ss)
        named = [f for f, _ in own.most_common(40) if "(no symbols)" not in f][:2]
        print(f"  tid {tid:>6} {len(ss):8d}  {thread_name(tid):<34} {', '.join(n.split(' (')[0] for n in named)}")
    print(f"{'%':>6} {'n':>7}  function")
    for fn, n in by_func.most_common(40):
        print(f"{100 * n / max(1, nsamples):6.2f} {n:7d}  {fn}")

    # A stutter is a burst, and a whole-trace profile averages it away. Per
    # thread, the 100 ms in which it was sampled most, and what it ran then:
    # a window or game thread busy for most of one is a frame that was late.
    WIN = 100000          # xperf timestamps are microseconds
    bursts = []
    for tid, ss in per_tid.items():
        ss.sort()
        best, lo, at = 0, 0, 0
        for hi in range(len(ss)):
            while ss[hi][0] - ss[lo][0] >= WIN:
                lo += 1
            if hi - lo + 1 > best:
                best, at = hi - lo + 1, lo
        bursts.append((best, tid, ss[at:at + best]))
    bursts.sort(reverse=True)
    print("\nbusiest 100 ms per thread (samples; at 1 ms a sample, 100 = never off the CPU):")
    for n, tid, window in bursts[:4]:
        if n < 20:
            break
        print(f"  tid {tid:>6}  {thread_name(tid)}  {n} samples from {window[0][0] / 1e6:.3f}s")
        fns = collections.Counter()
        for _, pc in window:
            fn = names.get(pc) or xperf_fn.get(pc, "?")
            fns[fn.split("!0x")[0] + " (no symbols)" if "!0x" in fn else fn] += 1
        for fn, k in fns.most_common(6):
            print(f"    {k:4d}  {fn}")

    if switches:
        print("\nlongest stretches off the CPU, per thread (ms, the reason it left):")
        rows = []
        for tid, ev in switches.items():
            ev.sort()
            out_at, why = None, ""
            for ts, came_in, reason in ev:
                if not came_in:
                    out_at, why = ts, reason
                elif out_at is not None:
                    rows.append(((ts - out_at) / 1000.0, tid, why, out_at))
                    out_at = None
        # Per thread, its three longest: a render thread parked on vsync every
        # frame would otherwise fill the whole table and hide the one wait
        # that matters on another thread.
        per = collections.defaultdict(list)
        for row in rows:
            per[row[1]].append(row)
        order = sorted(per, key=lambda t: max(r[0] for r in per[t]), reverse=True)
        for tid in order[:12]:
            waits = sorted(per[tid], reverse=True)
            print(f"  tid {tid:>6}  {thread_name(tid)}  ({len(waits)} waits)")
            for ms, _, why, at in waits[:3]:
                print(f"    {ms:9.2f} ms  {why:<28} at {at / 1e6:.3f}s")


def resolve(exe, pcs):
    """{pc: 'function (file:line)'} for every pc inside exe's image."""
    try:
        hdr = subprocess.run(["i686-w64-mingw32-objdump", "-p", exe],
                             capture_output=True, text=True, check=True).stdout
    except (OSError, subprocess.CalledProcessError):
        return {}
    base = size = None
    for line in hdr.splitlines():
        p = line.split()
        if len(p) >= 2 and p[0] == "ImageBase":
            base = int(p[1], 16)
        elif len(p) >= 2 and p[0] == "SizeOfImage":
            size = int(p[1], 16)
    if base is None or size is None:
        return {}
    inside = [pc for pc in pcs if base <= int(pc, 16) < base + size]
    if not inside:
        return {}
    r = subprocess.run(["i686-w64-mingw32-addr2line", "-f", "-s", "-e", exe] + inside,
                       capture_output=True, text=True)
    lines = r.stdout.splitlines()
    syms = symtab(exe)
    out = {}
    for i, pc in enumerate(inside):
        fn = lines[2 * i] if 2 * i < len(lines) else "?"
        loc = lines[2 * i + 1] if 2 * i + 1 < len(lines) else ""
        if fn == "??":
            # No DWARF there (raylib and SDL arrive as release archives):
            # the nearest symbol below the address is still a name.
            fn = nearest(syms, int(pc, 16)) or "??"
        out[pc] = fn if loc.startswith("??") else f"{fn} ({loc})"
    for pc in pcs:
        out.setdefault(pc, None)
    return out


def pe_exports(path):
    """Sorted (rva, name) of a PE file's named exports, or [] if unreadable."""
    try:
        with open(path, "rb") as f:
            data = f.read()
        pe = struct.unpack_from("<I", data, 0x3C)[0]
        if data[pe:pe + 4] != b"PE\0\0":
            return []
        opt = pe + 24
        magic = struct.unpack_from("<H", data, opt)[0]
        ddir = opt + (96 if magic == 0x10B else 112)
        exp_rva, exp_size = struct.unpack_from("<II", data, ddir)
        if exp_rva == 0:
            return []
        nsec = struct.unpack_from("<H", data, pe + 6)[0]
        sec = opt + struct.unpack_from("<H", data, pe + 20)[0]
        sections = [struct.unpack_from("<IIII", data, sec + 40 * i + 8)
                    for i in range(nsec)]  # vsize, va, rawsize, rawptr

        def off(rva):
            for vsize, va, rawsize, rawptr in sections:
                if va <= rva < va + max(vsize, rawsize):
                    return rawptr + rva - va
            return None

        e = off(exp_rva)
        nfun, nname, afun, aname, aord = struct.unpack_from("<IIIII", data, e + 20)
        out = []
        for i in range(nname):
            nrva = struct.unpack_from("<I", data, off(aname) + 4 * i)[0]
            ordn = struct.unpack_from("<H", data, off(aord) + 2 * i)[0]
            frva = struct.unpack_from("<I", data, off(afun) + 4 * ordn)[0]
            if exp_rva <= frva < exp_rva + exp_size:
                continue      # a forwarder, not code in this file
            no = off(nrva)
            name = data[no:data.index(b"\0", no)].decode("ascii", "replace")
            out.append((frva, name))
        return sorted(out)
    except (OSError, struct.error, ValueError, TypeError):
        return []


def resolve_exports(modules, pcs):
    """{pc: 'module!export+0x..'} for pcs inside a mapped system image."""
    out = {}
    cache = {}
    bases = sorted(modules)
    for pc in pcs:
        a = int(pc, 16)
        for base in bases:
            end, path = modules[base]
            if base <= a < end:
                break
        else:
            continue
        if path not in cache:
            local = path
            if len(path) > 2 and path[1] == ":":
                local = "/mnt/" + path[0].lower() + path[2:].replace("\\", "/")
            cache[path] = pe_exports(local) if os.path.exists(local) else []
        exps = cache[path]
        if not exps:
            continue
        rva = a - base
        lo, hi = 0, len(exps)
        while lo < hi:
            mid = (lo + hi) // 2
            if exps[mid][0] <= rva:
                lo = mid + 1
            else:
                hi = mid
        if lo:
            mod = path.replace("\\", "/").rsplit("/", 1)[-1]
            out[pc] = f"{mod}!{exps[lo - 1][1]}"
    return out


def label(pc, names, xperf_fn):
    fn = names.get(pc) or xperf_fn.get(pc, "?")
    return fn.split("!0x")[0] + " (no symbols)" if "!0x" in fn else fn


def focus_windows(ss, tid, tname, win_ms, top, names, xperf_fn):
    """One thread's TOP busiest non-overlapping windows of WIN_MS, each with
    what it ran. A late frame is a window this thread was on the CPU for most
    of; this lines up which code that was, frame by frame."""
    ss = sorted(ss)
    if not ss:
        sys.exit(f"etwhot: no samples on tid {tid}")
    win = win_ms * 1000
    counts = []
    lo = 0
    for hi in range(len(ss)):
        while ss[hi][0] - ss[lo][0] >= win:
            lo += 1
        counts.append((hi - lo + 1, lo, hi))
    counts.sort(reverse=True)
    taken = []
    for n, lo, hi in counts:
        a, b = ss[lo][0], ss[hi][0]
        if any(not (b < x or a > y) for x, y, _ in taken):
            continue
        taken.append((a, b, ss[lo:hi + 1]))
        if len(taken) >= top:
            break
    mean = len(ss) / max(1e-9, (ss[-1][0] - ss[0][0]) / win)
    print(f"tid {tid} {tname}: {len(ss)} samples, {mean:.1f} per {win_ms} ms on average")
    for a, b, window in taken:
        fns = collections.Counter(label(pc, names, xperf_fn) for _, pc in window)
        print(f"\n  {len(window)} samples in {win_ms} ms at {a / 1e6:.3f}s")
        for fn, k in fns.most_common(8):
            print(f"    {k:4d}  {fn}")


def symtab(exe):
    """Sorted (address, name) of the exe's text symbols."""
    try:
        r = subprocess.run(["i686-w64-mingw32-nm", "-n", "--defined-only", exe],
                           capture_output=True, text=True, check=True)
    except (OSError, subprocess.CalledProcessError):
        return []
    out = []
    for line in r.stdout.splitlines():
        p = line.split()
        if len(p) == 3 and p[1] in "tT":
            out.append((int(p[0], 16), p[2].lstrip("_")))
    return out


def nearest(syms, addr):
    lo, hi = 0, len(syms)
    while lo < hi:
        mid = (lo + hi) // 2
        if syms[mid][0] <= addr:
            lo = mid + 1
        else:
            hi = mid
    return syms[lo - 1][1] if lo else None


if __name__ == "__main__":
    main()
