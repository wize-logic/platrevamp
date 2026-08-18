#!/usr/bin/env python3
"""script_cov.py — how much of the script command set this tree has actually used.

The engine's pc/tests/pc_scrcov.py reports which field-script opcodes a port
run executed. That VM is cut on a session: the server runs the cutscene, so a
fused boot's engine coverage is zero by design. This survey measures the half
that replaced it.

    script_cov.py --repo DIR [--engine DIR]          print the survey
    script_cov.py --repo DIR [--engine DIR] --facts  one `name value` a line
    script_cov.py --repo DIR [--engine DIR] --check  assert the trees parse

The engine numbers come from the same two files pc_scrcov.py reads
(include/data/scripts/scrcmd.h and frscrcmd.h, plus the committed
pc/tests/script-coverage.txt baseline). The names are those headers' own
ScriptCommand rows, in dispatch order. A table restated here would mislabel
every command after an upstream insertion.

The server numbers come from ScriptContext's public methods and from every
ctx.NAME( call under server.game/.../script/generated/. A seated Sinnoh
script is one living in generated/sinnoh/.
"""

from __future__ import annotations

import argparse
import os
import re
import sys

ROW = re.compile(r"^ScriptCommand\(\s*([A-Za-z0-9_]+)\s*,\s*([A-Za-z0-9_]+)\s*\)")
# Same test pc_scrcov.py uses. The CONSTANT is not the test: ten real commands
# carry an _UNUSED suffix on their name and they dispatch.
PLACEHOLDER = re.compile(r"^ScrCmd_Unused_[0-9A-Fa-f]+$")

PUB_FUN = re.compile(r"^  (?:suspend )?fun ([A-Za-z0-9_]+)\(")
CTX_CALL = re.compile(r"\bctx\.([A-Za-z0-9_]+)\s*\(")
SCRIPT_OBJ = re.compile(r"^(?:internal\s+)?object\s+\w+\s*:\s*Script\b", re.M)
SINNOH_KEY = re.compile(r'"([^"]+)"\s+to\s+')

CTX_REL = os.path.join(
    "server.game",
    "src",
    "main",
    "kotlin",
    "de",
    "fiereu",
    "platrevamp",
    "server",
    "game",
    "script",
    "ScriptContext.kt",
)
GEN_REL = os.path.join(
    "server.game",
    "src",
    "main",
    "kotlin",
    "de",
    "fiereu",
    "platrevamp",
    "server",
    "game",
    "script",
    "generated",
)


class Failure(Exception):
    pass


def repo_root(path):
    return os.path.abspath(path)


def ctx_path(repo):
    return os.path.join(repo, CTX_REL)


def gen_dir(repo):
    return os.path.join(repo, GEN_REL)


def public_methods(path):
    """ScriptContext methods a generated script is allowed to call."""
    if not os.path.isfile(path):
        raise Failure("no ScriptContext at %s" % path)
    out = []
    for line in open(path, encoding="utf-8"):
        if line.startswith("  internal ") or line.startswith("  private "):
            continue
        m = PUB_FUN.match(line)
        if m:
            out.append(m.group(1))
    if not out:
        raise Failure("%s carries no public fun rows" % path)
    return out


def walk_generated(path):
    """[(region, filepath, text)] for every generated script file."""
    if not os.path.isdir(path):
        raise Failure("no generated scripts at %s" % path)
    out = []
    for dirpath, _, fnames in os.walk(path):
        for fn in fnames:
            if not fn.endswith(".kt") or fn == "GeneratedScripts.kt":
                continue
            fp = os.path.join(dirpath, fn)
            rel = os.path.relpath(fp, path)
            region = rel.split(os.sep, 1)[0] if os.sep in rel else "root"
            out.append((region, fp, open(fp, encoding="utf-8").read()))
    if not out:
        raise Failure("%s holds no generated script files" % path)
    return out


def calls_in(text):
    return {m.group(1) for m in CTX_CALL.finditer(text)}


def measure_server(repo):
    methods = public_methods(ctx_path(repo))
    files = walk_generated(gen_dir(repo))
    by_region = {}
    all_calls = set()
    n_scripts = 0
    n_sinnoh_scripts = 0
    sinnoh_calls = set()
    for region, fp, text in files:
        used = calls_in(text)
        all_calls.update(used)
        by_region.setdefault(region, set()).update(used)
        n_obj = len(SCRIPT_OBJ.findall(text))
        n_scripts += n_obj
        if region == "sinnoh":
            sinnoh_calls.update(used)
            n_sinnoh_scripts += len(SINNOH_KEY.findall(text))
    unknown = sorted(all_calls - set(methods))
    if unknown:
        raise Failure(
            "generated scripts call ctx methods ScriptContext does not "
            "expose: %s" % ", ".join(unknown)
        )
    unused = [m for m in methods if m not in all_calls]
    seated = [m for m in methods if m in sinnoh_calls]
    return {
        "primitives": methods,
        "generated_used": sorted(all_calls),
        "unused": unused,
        "seated": seated,
        "by_region": {k: sorted(v) for k, v in sorted(by_region.items())},
        "generated_files": len(files),
        "generated_scripts": n_scripts,
        "sinnoh_scripts": n_sinnoh_scripts,
    }


def engine_table(path):
    """[(constant, handler, is_placeholder)] in dispatch order."""
    out = []
    with open(path, encoding="utf-8") as f:
        for line in f:
            m = ROW.match(line.strip())
            if m:
                out.append(
                    (m.group(1), m.group(2), bool(PLACEHOLDER.match(m.group(2))))
                )
    if not out:
        raise Failure("%s carries no ScriptCommand rows" % path)
    return out


def engine_baseline(path):
    """{engine: set(constant)} from pc_scrcov.py's committed baseline."""
    have = {}
    with open(path, encoding="utf-8") as f:
        for line in f:
            cols = line.split("#", 1)[0].split()
            if len(cols) == 3:
                have.setdefault(cols[1], set()).add(cols[2])
    return have


def measure_engine(engine):
    headers = {
        "field": os.path.join(engine, "include", "data", "scripts", "scrcmd.h"),
        "frontier": os.path.join(engine, "include", "data", "scripts", "frscrcmd.h"),
    }
    baseline = os.path.join(engine, "pc", "tests", "script-coverage.txt")
    missing = [p for p in list(headers.values()) + [baseline] if not os.path.isfile(p)]
    if missing:
        return None
    tables = {name: engine_table(path) for name, path in headers.items()}
    base = engine_baseline(baseline)
    out = {}
    for name, rows in tables.items():
        real = [r[0] for r in rows if not r[2]]
        ran = base.get(name, set())
        out[name] = {
            "slots": len(rows),
            "real": len(real),
            "baseline": len(ran),
        }
    scripts_dir = os.path.join(engine, "res", "field", "scripts")
    n_s = 0
    if os.path.isdir(scripts_dir):
        n_s = sum(1 for n in os.listdir(scripts_dir) if n.endswith(".s"))
    out["field_scripts"] = n_s
    return out


def facts_of(server, engine):
    facts = {
        "primitives": len(server["primitives"]),
        "generated_used": len(server["generated_used"]),
        "unused": len(server["unused"]),
        "seated": len(server["seated"]),
        "generated_files": server["generated_files"],
        "generated_scripts": server["generated_scripts"],
        "sinnoh_scripts": server["sinnoh_scripts"],
        "unused_names": ",".join(server["unused"]),
        "seated_names": ",".join(server["seated"]),
        "hoenn_used": len(server["by_region"].get("hoenn", [])),
        "kanto_used": len(server["by_region"].get("kanto", [])),
        "sinnoh_used": len(server["by_region"].get("sinnoh", [])),
    }
    if engine:
        facts["field_real"] = engine["field"]["real"]
        facts["field_slots"] = engine["field"]["slots"]
        facts["field_baseline"] = engine["field"]["baseline"]
        facts["frontier_real"] = engine["frontier"]["real"]
        facts["frontier_slots"] = engine["frontier"]["slots"]
        facts["frontier_baseline"] = engine["frontier"]["baseline"]
        facts["field_scripts"] = engine["field_scripts"]
    return facts


def print_survey(server, engine):
    print("script coverage")
    print(
        "  server    %d of %d primitives seated on Sinnoh (%s)"
        % (
            len(server["seated"]),
            len(server["primitives"]),
            ", ".join(server["seated"]) or "none",
        )
    )
    print(
        "            %d of %d called by the generated corpus; never: %s"
        % (
            len(server["generated_used"]),
            len(server["primitives"]),
            ", ".join(server["unused"]) or "none",
        )
    )
    print(
        "            %d generated file(s), %d Script object(s), %d seated Sinnoh script(s)"
        % (
            server["generated_files"],
            server["generated_scripts"],
            server["sinnoh_scripts"],
        )
    )
    for region, names in server["by_region"].items():
        print("            %s %d" % (region, len(names)))
    if engine is None:
        print("  engine    SKIP (no scrcmd headers or coverage baseline)")
        return
    print(
        "  field     %d of %d real commands in the engine suite baseline (%d table slot(s), %d .s file(s))"
        % (
            engine["field"]["baseline"],
            engine["field"]["real"],
            engine["field"]["slots"],
            engine["field_scripts"],
        )
    )
    print(
        "  frontier  %d of %d real commands in the engine suite baseline (%d table slot(s))"
        % (
            engine["frontier"]["baseline"],
            engine["frontier"]["real"],
            engine["frontier"]["slots"],
        )
    )


def print_facts(facts):
    for k in sorted(facts):
        print("%s %s" % (k, facts[k]))


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--repo", required=True, help="PlatRevamp repository root")
    ap.add_argument("--engine", default="", help="pokeplatinum checkout")
    ap.add_argument("--facts", action="store_true")
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args()

    repo = repo_root(args.repo)
    try:
        server = measure_server(repo)
        engine = measure_engine(args.engine) if args.engine else None
    except Failure as e:
        print("script_cov: %s" % e, file=sys.stderr)
        return 1

    if args.check:
        # The trees parsed and the generated corpus only calls public methods.
        # A seated count of zero would still be a measurement; it is not an
        # error here. The page check is what requires the numbers to be said.
        return 0

    facts = facts_of(server, engine)
    if args.facts:
        print_facts(facts)
        return 0

    print_survey(server, engine)
    return 0


if __name__ == "__main__":
    sys.exit(main())
