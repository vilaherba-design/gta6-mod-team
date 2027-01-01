#!/usr/bin/env python3
"""Builds a mod and tests it against the made-up game, with no game open. Copies nothing to the game.

  build.py MOD_FOLDER               build it, run the automatic tests and the ones in its tests.txt
  build.py MOD_FOLDER --test NAME   only the tests whose name has NAME in it
  build.py MOD_FOLDER -v            print each test's whole transcript too
  build.py MOD_FOLDER --no-tests    only build it

Windows: needs Visual Studio's C++ tools and CMake. Linux: g++-mingw-w64-x86-64-posix and wine.
What a test can say: tools/fakegame/README.md. Ends with 0 when it built, every test passed and nothing was a fault.
"""
import argparse
import concurrent.futures
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

TOOLS = Path(__file__).resolve().parent
MODDEV = TOOLS.parent
SDK = MODDEV / "sdk" / "vicehook-0.37.0"
KEROSENE = MODDEV / "sdk" / "kerosene-addon-1.4"
FAKE = TOOLS / "fakegame"
WINDOWS = os.name == "nt"
AUTO = {
    "idle": "nothing is turned on: the mod must not touch the game",
    "rows": "every row, option and key, one after another",
    "effects-off": "everything on, then Turn Everything Off",
    "mod-off": "everything on, then the mod is turned off in Kerosene",
    "reload": "everything on, then the mod is reloaded",
    "life": "everything on, and the player drives, travels far and dies",
    "vicehook": "without Kerosene: the page in ViceHook's own menu",
}
ENTRIES = ("kerosene_addon_info", "kerosene_addon_init", "kerosene_addon_manifest")
# MinGW's include of the SDK needs <cstdint>, and its entity types are copied with memcpy on purpose.
GXX = ["x86_64-w64-mingw32-g++-posix", "-std=c++17", "-O1", "-static", "-include", "cstdint",
       "-DNOMINMAX", "-DWIN32_LEAN_AND_MEAN", "-D_CRT_SECURE_NO_WARNINGS"]


def die(text):
    sys.exit(f"build.py: {text}")


def call(cmd):
    """Runs a compiler: its output is shown only when it fails."""
    try:
        r = subprocess.run([str(c) for c in cmd], capture_output=True, text=True, errors="replace")
    except FileNotFoundError:
        need = "CMake and Visual Studio's C++ tools" if WINDOWS else "apt install g++-mingw-w64-x86-64-posix wine64"
        die(f"{cmd[0]} isn't installed ({need})")
    if r.returncode:
        lines = (r.stdout + r.stderr).splitlines()
        wrong = [x for x in lines if re.search(r"error|warning", x, re.I)]
        print("\n".join((wrong or lines)[:40]))
        die("it doesn't compile")


def cmake(source, build, *defines):
    call(["cmake", "-S", source, "-B", build, "-G", "Visual Studio 17 2022", "-A", "x64", *defines])
    call(["cmake", "--build", build, "--config", "Release"])


def newer(target, sources):
    return target.exists() and all(s.stat().st_mtime <= target.stat().st_mtime for s in sources)


def write_if_new(path, text):
    if not path.exists() or path.read_text(encoding="utf-8") != text:
        path.write_text(text, encoding="utf-8")


def kero_names():
    """Kerosene's table of functions, in order, with what each gives when the made-up game doesn't know it."""
    text = (KEROSENE / "kerosene_addon.h").read_text(encoding="utf-8")
    table = text[text.index("int32_t(KEROSENE_CALL* register_tick)"):text.index("} KeroseneApiV1;")]
    found = re.findall(r"^\s*(.+?)\s*\(KEROSENE_CALL\s*\*\s*(\w+)\)", table, re.M)
    return "".join(f'{{"{name}", {1 if kind.startswith("Kero") else 0}}},\n' for kind, name in found)


def build_fake_game():
    out = FAKE / "build"
    out.mkdir(exist_ok=True)
    write_if_new(out / "kero_names.inc", kero_names())
    if WINDOWS:
        cmake(FAKE, out, f"-DVICEHOOK_SDK={SDK.as_posix()}", f"-DKEROSENE_ADDON={KEROSENE.as_posix()}")
        return out / "bin"
    include = ["-I", out, "-I", SDK, "-I", KEROSENE]
    made = [(out / "ViceHook.dll", FAKE / "fakegame.cpp", ["-shared"]), (out / "play.exe", FAKE / "play.cpp", [])]
    for target, source, extra in made:
        if not newer(target, [source, out / "kero_names.inc", Path(__file__)]):
            call([*GXX, *extra, *include, "-o", target, source])
    return out


def build_mod(mod, name):
    out = mod / "build" / "Release" / f"{name}.asi"
    if WINDOWS:
        cmake(mod, mod / "build")
    else:
        out.parent.mkdir(parents=True, exist_ok=True)
        sources = sorted((mod / "src").rglob("*.cpp"))
        call([*GXX, "-shared", "-Wall", "-Werror", "-Wno-class-memaccess", "-Wno-unknown-pragmas", "-o", out, *sources,
              "-I", SDK / "inc", "-I", KEROSENE, SDK / "lib" / "ViceHook.lib", "-lws2_32", "-lwinmm", "-lole32"])
    if not out.exists():
        die(f"{out} wasn't made: the name in CMakeLists.txt's add_library is the .asi's")
    data = out.read_bytes()
    missing = [e for e in ENTRIES if e.encode() not in data]
    if missing:
        die(f"the .asi lacks {', '.join(missing)}: Kerosene would not see the mod")
    return out


def read_tests(mod):
    """tests.txt: a line `test: what must happen` starts a test, and the lines after it are its steps."""
    tests, path = [(f"auto {k}", f"auto {k}\n", why) for k, why in AUTO.items()], mod / "tests.txt"
    if path.exists():
        for line in path.read_text(encoding="utf-8").splitlines():
            if line.lower().startswith("test:"):
                tests.append([line[5:].strip(), "", ""])
            elif line.strip() and not line.lstrip().startswith("#"):
                if not isinstance(tests[-1], list):
                    die("tests.txt must start with a line `test: what must happen`")
                tests[-1][1] += line.strip() + "\n"
    return tests


def run_test(n, test, play, asi, folder, verbose):
    script, data = folder / f"{n}.txt", folder / f"{n}-data"
    data.mkdir(parents=True)
    script.write_text(test[1], encoding="utf-8")
    cmd, env = [str(play), str(asi), str(script), str(data)], None
    if not WINDOWS:
        wine = shutil.which("wine64") or "/usr/lib/wine/wine64"
        drive = lambda p: "Z:" + str(p).replace("/", "\\")
        cmd = [wine, str(play), *map(drive, (asi, script, data))]
        prefix = os.environ.get("WINEPREFIX", str(Path.home() / ".wine-moddev"))
        # Only these variables: with a long environment of its own, wineserver can die.
        env = {"PATH": os.environ["PATH"], "HOME": str(Path.home()), "WINEPREFIX": prefix, "WINEDEBUG": "-all"}
    if verbose:
        cmd.append("-v")
    try:
        r = subprocess.run(cmd, capture_output=True, env=env, timeout=120, stdin=subprocess.DEVNULL)
        return r.returncode, r.stdout.decode("utf-8", "replace") + r.stderr.decode("utf-8", "replace")
    except subprocess.TimeoutExpired:
        return 3, "FAULT: the test took more than 2 minutes"


def main():
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("mod", type=Path)
    a.add_argument("--test", default="")
    a.add_argument("--no-tests", action="store_true")
    a.add_argument("-v", action="store_true")
    a = a.parse_args()
    mod = a.mod.resolve()
    lists = mod / "CMakeLists.txt"
    found = re.search(r"add_library\(\s*(\w+)\s+SHARED", lists.read_text(encoding="utf-8")) if lists.exists() else None
    if not found:
        die(f"{mod} isn't a mod made from ModDev/template")
    asi = build_mod(mod, found[1])
    print(f"Built: {asi}")
    if a.no_tests:
        return 0
    play = build_fake_game() / "play.exe"
    tests = [t for t in read_tests(mod) if a.test.lower() in t[0].lower()]
    if not tests:
        die(f"no test is called {a.test!r}")
    folder = mod / "build" / "tests"
    shutil.rmtree(folder, ignore_errors=True)
    bad, told = 0, set()
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count() or 2) as pool:
        # The first one alone: on Linux it starts wine for the others.
        first = run_test(0, tests[0], play, asi, folder, a.v)
        rest = [pool.submit(run_test, n, t, play, asi, folder, a.v) for n, t in enumerate(tests[1:], 1)]
        for test, (code, text) in zip(tests, [first, *(f.result() for f in rest)]):
            bad += code != 0
            # The same fault in several tests is shown in full once.
            lines = [x for x in text.splitlines() if a.v or not x.startswith(("FAULT", "WARN")) or x not in told]
            hidden = len(text.splitlines()) - len(lines)
            told.update(x for x in lines if x.startswith(("FAULT", "WARN")))
            print(("ok    " if code == 0 else "FAIL  ") + test[0] + (f" ({test[2]})" if code and test[2] else ""))
            for x in lines:
                print("      " + x)
            if hidden:
                print(f"      (and {hidden} already shown above)")
    own = sum(1 for t in tests if isinstance(t, list))
    print(f"\n{len(tests) - bad} of {len(tests)} tests passed ({own} of them from tests.txt).", end=" ")
    print("This proves the mod's logic, not the real game.")
    if not own and not a.test:
        print("The mod has no tests.txt: write there what it must do (tools/fakegame/README.md).")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
