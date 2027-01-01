#!/usr/bin/env python3
"""Development tool for GTA VI mods (ViceHook).

Everything only reads and changes nothing in the game's folder, except "console", which writes a line in the console
of the running game's ViceHook (it can call natives and reload plugins: use it only with the user's permission).

  python gta6dev.py native PLAYER_PED          search natives by name, namespace or id
  python gta6dev.py native health --conf verified --ns ENTITY -n 30
  python gta6dev.py native indicator light --why   also what each name's meaning rests on
  python gta6dev.py sdk menuItemAdd            search ViceHook's functions (main.h)
  python gta6dev.py docs follow car            the sections of the docs and the notebook that talk about it
  python gta6dev.py docs follow car --show 1   the first of them, whole (some docs are too long to read whole)
  python gta6dev.py log 80 --filter Kerosene   last lines of ViceHook.log
  python gta6dev.py log --which console        ViceConsole.log (also: reshade, shvi)
  python gta6dev.py status                     ViceHook version, loaded plugins and errors
  python gta6dev.py console where              one line to the running game's console (help lists them)
  python gta6dev.py console find WEATHER

Paths (can be changed with environment variables):
  GTA6_MODS_DIR   the game's mods folder    (else ModDev/mods-folder.txt, else it looks for ViceHook.dll. A layer you
                  unpack where you like, such as vodka-continued, has to be written in mods-folder.txt)
  GTA6_SDK_DIR    ViceHook SDK              (default ../sdk/vicehook-0.37.0)
  GTA6_NATIVES    natives table             (default ../nativedb/natives-1794606036.json)
"""
import argparse
import json
import os
import re
import sys
import threading
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent


def find_mods():
    """Mods folder: environment variable, mods-folder.txt, or that of each known layer that has ViceHook.dll."""
    if os.environ.get("GTA6_MODS_DIR"):
        return Path(os.environ["GTA6_MODS_DIR"]), []
    noted = ROOT / "mods-folder.txt"
    if noted.exists():
        text = noted.read_text(encoding="utf-8-sig").strip().strip('"')
        if text:
            return Path(text), []
    local = Path(os.environ.get("LOCALAPPDATA") or ".")
    layers = [local / layer / "mods" for layer in ("VODKA", "victory", "darner", "larp")]
    found = [d for d in layers if (d / "ViceHook.dll").exists()]
    return (found or layers)[0], found


MODS, MODS_FOUND = find_mods()
SDK = Path(os.environ.get("GTA6_SDK_DIR") or ROOT / "sdk" / "vicehook-0.37.0")
NATIVES = Path(os.environ.get("GTA6_NATIVES") or ROOT / "nativedb" / "natives-1794606036.json")
NEW_NAMES = ROOT / "nativedb" / "native-names.json"  # names ViceHook gave natives that had none, with the evidence

LOGS = {
    "vicehook": MODS / "ViceHook.log",
    "console": MODS / "ViceConsole.log",
    "reshade": MODS.parent / "ReShade.log",
    "shvi": MODS / "shvi" / "shvi.log",
}
# How well each name has been checked, from most to least reliable.
CONF_ORDER = ["verified-high", "verified-medium", "verified-descriptive", "verified-deny", "inferred-high",
              "corroborated", "inferred-medium", "inferred-descriptive", "guide", "guide-order-conflict", "unnamed"]


def wrappers():
    """(id, name) -> line of natives.h (the real C++ signature that compiles). Under "" the first one of that id."""
    by_id = {}
    header = SDK / "inc" / "natives.h"
    if not header.exists():
        return by_id
    namespace = ""
    for line in header.read_text(encoding="utf-8", errors="replace").splitlines():
        m = re.match(r"namespace (\w+) \{", line)
        if m:
            namespace = m.group(1)
            continue
        m = re.search(r"static inline (.+?) (\w+)\((.*?)\) \{.*?(0x[0-9A-Fa-f]{16})ull", line)
        if m:
            signature = f"{m.group(1)} {namespace}::{m.group(2)}({m.group(3)})"
            by_id[m.group(4).upper(), m.group(2)] = signature  # an id can be there under an old name too
            by_id.setdefault((m.group(4).upper(), ""), signature)
    return by_id


def all_natives():
    """(name, native) of the table, with the newer names of native-names.json put over it."""
    table = json.loads(NATIVES.read_text(encoding="utf-8"))["natives"]
    newer = {}
    if NEW_NAMES.exists():
        newer = {n["id"].upper(): n for n in json.loads(NEW_NAMES.read_text(encoding="utf-8"))["names"]}
    for name, n in table.items():
        new = newer.get(n["id"].upper())
        yield (new["name"], {**n, **new, "old": name}) if new else (name, n)


def cmd_native(a):
    if not NATIVES.exists():
        sys.exit(f"Can't find the natives table: {NATIVES}")
    signatures = wrappers()
    words = [w.lower() for w in a.text]
    found, named, total = [], 0, 0
    for name, n in all_natives():
        total += 1
        named += n.get("confidence", "unnamed") != "unnamed"
        by_name = f"{n.get('namespace', '')}::{name} {n['id']} {n.get('old', '')}".lower()
        if not all(w in by_name or w in n.get("about", "").lower() for w in words):
            continue
        if a.ns and n.get("namespace", "").lower() != a.ns.lower():
            continue
        if a.conf and not n.get("confidence", "").startswith(a.conf):
            continue
        found.append((not all(w in by_name for w in words), name, n))

    def order(hit):
        only_about, name, n = hit
        conf = n.get("confidence", "unnamed")
        return (only_about, CONF_ORDER.index(conf) if conf in CONF_ORDER else 99, name)

    found.sort(key=order)
    for _, name, n in found[:a.n]:
        ident = "0x" + n["id"][2:].upper()
        signature = signatures.get((ident.upper(), name)) or signatures.get((ident.upper(), ""))
        if not signature:
            ret = n.get("ret") or "void"
            signature = f"{ret} {n.get('namespace', '?')}::{name}({', '.join(n.get('params', []))})  (no wrapper in natives.h)"
        warning = "  [deny: ViceHook won't call it]" if n.get("deny") else ""
        print(f"{signature}\n    id {ident}  cells {n.get('args')}  confidence {n.get('confidence')}{warning}")
        if n.get("about"):
            print(f"    {n['about']}")
        for e in n.get("evidence", []) if a.why else []:
            print(f"    - {e.get('kind')}: {e.get('text')}")
    rest = len(found) - a.n
    print(f"-- {len(found)} found" + (f", {rest} not shown (use -n)" if rest > 0 else ""))
    if not found:
        print(f"   Only {named:,} of the {total:,} natives have a name. Try another word, search by id, or look in the SDK "
              "(sdk) and the documents (docs).")


def sections():
    """Every section of the documents and the notebook: (file, line, title, text)."""
    for path in sorted([*(ROOT / "notebook").rglob("*.md"), *(ROOT / "docs").rglob("*.md")]):
        title, start, text, fenced = path.stem, 1, [], False
        for i, line in enumerate(path.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
            fenced ^= line.lstrip().startswith("```")
            if re.match(r"#{1,4} ", line) and not fenced:
                if text:
                    yield path, start, title, text
                title, start, text = line.lstrip("# "), i, []
            text.append(line)
        yield path, start, title, text


def cmd_docs(a):
    words = [w.lower() for w in a.text]
    everything = [(*s, "\n".join(s[3]).lower()) for s in sections()]
    # The sections with every word or, if none has them all, those with the most.
    most = max(sum(w in s[4] for w in words) for s in everything)
    hits = []
    for path, line, title, text, body in everything:
        if not most or sum(w in body for w in words) < most:
            continue
        # A word in the title counts most; after it, how often the words come up for the section's length.
        score = sum(20 * (w in title.lower()) + 100 * body.count(w) / (len(body) + 400) for w in words)
        score += 2 * ("notebook" in path.parts)
        hits.append((score, path, line, title, text))
    hits.sort(key=lambda h: -h[0])
    if a.show:
        if a.show > len(hits):
            sys.exit(f"There are only {len(hits)} sections about that")
        _, path, line, _, text = hits[a.show - 1]
        print(f"=== {path.relative_to(ROOT).as_posix()}:{line} ===")
        print("\n".join(text[:a.lines]))
        if len(text) > a.lines:
            print(f"-- {len(text) - a.lines} more lines (--lines)")
        return
    for k, (_, path, line, title, text) in enumerate(hits[:a.n], 1):
        print(f"{k}. {path.relative_to(ROOT).as_posix()}:{line}  {title}")
        about = [x.strip() for x in text if any(w in x.lower() for w in words) and not x.startswith("#")]
        for x in about[:2]:
            print("     " + (x if len(x) < 200 else x[:200] + "..."))
    if 0 < most < len(words):
        print(f"-- no section has all those words: these have {most} of them")
    print(f"-- {len(hits)} sections found" + (": read one with --show NUMBER" if hits else ". Try fewer words"))


def cmd_sdk(a):
    header = SDK / "inc" / "main.h"
    if not header.exists():
        sys.exit(f"Can't find {header}")
    lines = header.read_text(encoding="utf-8", errors="replace").splitlines()
    pattern = a.text.lower()
    shown = 0
    for i, line in enumerate(lines):
        if pattern in line.lower() and ("VH_API" in line or "typedef" in line or "#define" in line):
            j = i
            while j > 0 and lines[j - 1].lstrip().startswith("//") and i - j < a.context:
                j -= 1
            print(f"main.h:{i + 1}")
            for k in range(j, i + 1):
                print("  " + lines[k])
            shown += 1
            if shown >= a.n:
                break
    print(f"-- {shown} shown from {header}")


def tail(path, n, text_filter):
    if not path.exists():
        return None
    lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    if text_filter:
        lines = [l for l in lines if text_filter.lower() in l.lower()]
    return lines[-n:]


def cmd_log(a):
    path = LOGS[a.which]
    lines = tail(path, a.n, a.filter)
    if lines is None:
        sys.exit(f"{path} doesn't exist")
    print(f"=== {path} ===")
    print("\n".join(lines))


def cmd_status(a):
    print(f"Mods folder: {MODS}  ({'exists' if MODS.exists() else 'DOES NOT EXIST'})")
    if len(MODS_FOUND) > 1:
        print("CAREFUL, several folders have ViceHook.dll: " + ", ".join(map(str, MODS_FOUND)))
        print("Write the one you use in ModDev/mods-folder.txt")
    elif not (MODS / "ViceHook.dll").exists():
        print("ViceHook.dll isn't there. Write the right folder in ModDev/mods-folder.txt")
    print(f"SDK:         {SDK}")
    path = LOGS["vicehook"]
    if not path.exists():
        print("There is no ViceHook.log: ViceHook hasn't started here yet.")
        return
    text = path.read_text(encoding="utf-8", errors="replace").splitlines()
    for pattern in (r"ViceHook \d", r"game image at", r"natives bound", r"plugin .* loaded", r"VISE plugin",
                    r"script ticks"):
        hits = [l for l in text if re.search(pattern, l)]
        for l in (hits[-1:] if pattern == r"script ticks" else hits):
            print("  " + l)
    warning = re.compile(r"fail|error|missing|crash|exception|not found|refused|unbound", re.I)
    # counters such as "refused=0 list_failures=0" aren't warnings
    bad = [l for l in text if warning.search(re.sub(r"\w+=\d+", "", l))]
    print(f"Lines with warnings or errors: {len(bad)}")
    for l in bad[-a.n:]:
        print("  " + l)
    if MODS.exists():
        asi = sorted(p.name for p in MODS.iterdir() if p.suffix.lower() in (".asi", ".dll"))
        print(".asi and .dll files in mods: " + ", ".join(asi))


def pipe(line, wait=60.0):
    """One line to \\\\.\\pipe\\ViceHook and its answer (JSON on one line). Like ViceHook's tools/live.py."""
    path = "\\\\.\\pipe\\ViceHook"
    t0 = time.time()
    while True:
        try:
            f = open(path, "r+b", buffering=0)
            break
        except OSError as e:
            if time.time() - t0 > 5:
                return None, str(e)
            time.sleep(0.1)
    result = {}

    def read():
        buf = b""
        try:
            while not buf.endswith(b"\n"):
                chunk = f.read(4096)
                if not chunk:
                    break
                buf += chunk
        except OSError as e:
            result["error"] = str(e)
        result["line"] = buf.decode("utf-8", "replace").strip()

    try:
        f.write((line + "\n").encode("utf-8"))
        thread = threading.Thread(target=read, daemon=True)
        thread.start()
        thread.join(wait)
        if thread.is_alive():
            return None, f"no answer in {wait:.0f} s"
        if result.get("line"):
            return result["line"], None
        return None, result.get("error", "the pipe closed without answering")
    finally:
        try:
            f.close()
        except OSError:
            pass


def cmd_console(a):
    line = " ".join(a.line)
    answer, error = pipe(line, a.wait)
    if error:
        print(f"No answer from the game: {error}")
        print("The game has to be open, inside a save, and ViceHook.ini needs [pipe] on = 1.")
        print("ViceHook.log should say: pipe: listening on ...")
        sys.exit(2)
    try:
        data = json.loads(answer)
    except ValueError:
        print(answer)
        return
    for l in data.get("lines", []):
        print(l)
    if not data.get("ok", True):
        print("-- the console gave an error")
        sys.exit(1)


def main():
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="command", required=True)
    s = sub.add_parser("native", help="search the game's natives")
    s.add_argument("text", nargs="+", help="words of the name, the namespace or the id")
    s.add_argument("--ns", help="only this namespace (ENTITY, PED, VEHICLE...)")
    s.add_argument("--conf", help="only this confidence or its prefix (verified, corroborated, guide...)")
    s.add_argument("--why", action="store_true", help="what the name rests on")
    s.add_argument("-n", type=int, default=15)
    s.set_defaults(f=cmd_native)
    s = sub.add_parser("docs", help="search the documents and the notebook")
    s.add_argument("text", nargs="+")
    s.add_argument("--show", type=int, help="print this result whole")
    s.add_argument("--lines", type=int, default=120, help="lines of it to print at most")
    s.add_argument("-n", type=int, default=8)
    s.set_defaults(f=cmd_docs)
    s = sub.add_parser("sdk", help="search the functions ViceHook gives plugins")
    s.add_argument("text")
    s.add_argument("-n", type=int, default=8)
    s.add_argument("--context", type=int, default=12, help="comment lines shown above")
    s.set_defaults(f=cmd_sdk)
    s = sub.add_parser("log", help="last lines of one of the game's logs")
    s.add_argument("n", nargs="?", type=int, default=50)
    s.add_argument("--filter", help="only lines with this text")
    s.add_argument("--which", choices=sorted(LOGS), default="vicehook")
    s.set_defaults(f=cmd_log)
    s = sub.add_parser("status", help="summary of the last start")
    s.add_argument("-n", type=int, default=15)
    s.set_defaults(f=cmd_status)
    s = sub.add_parser("console", help="write a line in the running game's ViceHook console")
    s.add_argument("line", nargs="+")
    s.add_argument("--wait", type=float, default=60.0, help="seconds to wait for the answer")
    s.set_defaults(f=cmd_console)
    a = p.parse_args()
    a.f(a)


if __name__ == "__main__":
    main()
