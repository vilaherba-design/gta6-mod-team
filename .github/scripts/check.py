"""Checks the repository: agents, manifests, tools, binaries and personal paths."""
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
problems = []

for f in (ROOT / ".claude-plugin").glob("*.json"):
    json.loads(f.read_text(encoding="utf-8"))

agents = sorted((ROOT / "agents").glob("*.md"))
for f in agents:
    text = f.read_text(encoding="utf-8")
    m = re.match(r"---\n(.*?)\n---\n", text, re.S)
    if not m:
        problems.append(f"{f.name}: no frontmatter")
        continue
    if f"name: {f.stem}\n" not in m[1] + "\n":
        problems.append(f"{f.name}: the name doesn't match the file")
    if "description:" not in m[1]:
        problems.append(f"{f.name}: no description")
    for phrase in ("ModDev/CLAUDE.md", "Offline story mode only", "**Status**"):
        if phrase not in text:
            problems.append(f"{f.name}: missing '{phrase}'")

# The SDK folders change name with each version: no instruction may name one that isn't there.
kit = ROOT / "kit/ModDev"
for f in [*agents, *(ROOT / "skills").rglob("*.md"), kit / "CLAUDE.md", *(kit / "template").rglob("*.*"), *(kit / "tools").rglob("*.*")]:
    if "build" in f.relative_to(ROOT).parts or not f.is_file():
        continue
    for folder in re.findall(r"(?:vicehook|kerosene-addon)-\d[\d.]*\d", f.read_text(encoding="utf-8", errors="replace")):
        if not (kit / "sdk" / folder).is_dir():
            problems.append(f"{f.relative_to(ROOT)}: names {folder}, which isn't in the kit")

tracked = subprocess.run(["git", "ls-files", "-z"], cwd=ROOT, capture_output=True, check=True).stdout.decode().split("\0")
personal = re.compile(r"[A-Za-z]:[\\/]+Users[\\/]+(?!you\b|name\b|<)\w+|/home/(?!you\b)\w+/", re.I)
for name in filter(None, tracked):
    f = ROOT / name
    if f.suffix.lower() in (".asi", ".dll", ".exe", ".rpf"):
        problems.append(f"{name}: binaries are not accepted")
    if f.suffix.lower() in (".md", ".py", ".ps1", ".cmd", ".cpp", ".txt", ".json", ".yml"):
        for n, line in enumerate(f.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
            if personal.search(line):
                problems.append(f"{name}:{n}: personal path")

r = subprocess.run([sys.executable, str(ROOT / "kit/ModDev/tools/gta6dev.py"), "native", "PLAYER_PED_ID"],
                   capture_output=True)
if r.returncode or b"PLAYER::PLAYER_PED_ID" not in r.stdout:
    problems.append("gta6dev.py doesn't find PLAYER_PED_ID")

print("\n".join(problems) or f"All good: {len(agents)} agents")
sys.exit(bool(problems))
