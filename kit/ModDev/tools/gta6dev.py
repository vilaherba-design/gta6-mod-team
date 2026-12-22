#!/usr/bin/env python3
"""Development tool for GTA VI mods (ViceHook).

Everything only reads and changes nothing in the game's folder, except "console", which writes a line in the console
of the running game's ViceHook (it can call natives and reload plugins: use it only with the user's permission).

  python gta6dev.py native PLAYER_PED          search natives by name, namespace or id
  python gta6dev.py native health --conf verified --ns ENTITY -n 30
  python gta6dev.py sdk menuItemAdd            search ViceHook's functions (main.h)
  python gta6dev.py log 80 --filter Kerosene   last lines of ViceHook.log
  python gta6dev.py log --which console        ViceConsole.log (also: reshade, shvi)
  python gta6dev.py status                     ViceHook version, loaded plugins and errors
  python gta6dev.py console where              one line to the running game's console (help lists them)
  python gta6dev.py console find WEATHER

Paths (can be changed with environment variables):
  GTA6_MODS_DIR   the game's mods folder    (else ModDev/mods-folder.txt, else it looks for ViceHook.dll)
  GTA6_SDK_DIR    ViceHook SDK              (default ../sdk/vicehook-0.27.0)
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
SDK = Path(os.environ.get("GTA6_SDK_DIR") or ROOT / "sdk" / "vicehook-0.27.0")
NATIVES = Path(os.environ.get("GTA6_NATIVES") or ROOT / "nativedb" / "natives-1794606036.json")

LOGS = {
    "vicehook": MODS / "ViceHook.log",
    "console": MODS / "ViceConsole.log",
    "reshade": MODS.parent / "ReShade.log",
    "shvi": MODS / "shvi" / "shvi.log",
}
# How well each name has been checked, from most to least reliable.
CONF_ORDER = ["verified-high", "verified-medium", "verified-descriptive", "verified-deny", "inferred-high",
              "corroborated", "inferred-medium", "guide", "guide-order-conflict", "unnamed"]


def wrappers():
    """id -> line of natives.h (the real C++ signature that compiles)."""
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
            by_id[m.group(4).upper()] = f"{m.group(1)} {namespace}::{m.group(2)}({m.group(3)})"
    return by_id


def cmd_native(a):
    if not NATIVES.exists():
        sys.exit(f"Can't find the natives table: {NATIVES}")
    table = json.loads(NATIVES.read_text(encoding="utf-8"))["natives"]
    signatures = wrappers()
    words = [w.lower() for w in a.text]
    found = []
    for name, n in table.items():
        where = f"{n.get('namespace', '')}::{name} {n['id']}".lower()
        if not all(w in where for w in words):
            continue
        if a.ns and n.get("namespace", "").lower() != a.ns.lower():
            continue
        if a.conf and not n.get("confidence", "").startswith(a.conf):
            continue
        found.append((name, n))

    def order(pair):
        name, n = pair
        conf = n.get("confidence", "unnamed")
        return (CONF_ORDER.index(conf) if conf in CONF_ORDER else 99, name)

    found.sort(key=order)
    for name, n in found[:a.n]:
        ident = "0x" + n["id"][2:].upper()
        signature = signatures.get(ident.upper())
        if not signature:
            ret = n.get("ret") or "void"
            signature = f"{ret} {n.get('namespace', '?')}::{name}({', '.join(n.get('params', []))})  (no wrapper in natives.h)"
        warning = "  [deny: ViceHook won't call it]" if n.get("deny") else ""
        print(f"{signature}\n    id {ident}  cells {n.get('args')}  confidence {n.get('confidence')}{warning}")
    rest = len(found) - a.n
    print(f"-- {len(found)} found" + (f", {rest} not shown (use -n)" if rest > 0 else ""))
    if not found:
        print("   Only 2,053 of the 6,829 natives have a name. Try another word, or search by id.")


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
    s.add_argument("-n", type=int, default=15)
    s.set_defaults(f=cmd_native)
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
