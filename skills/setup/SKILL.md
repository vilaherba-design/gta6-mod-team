---
name: setup
description: "Sets up a folder for making GTA VI mods: copies the ModDev kit (SDK, template, documentation, notebook) and checks that everything needed is there. Use the first time, or when an agent says the ModDev folder is missing."
---
Set up the working folder. Answer in the user's language, without jargon.

1. The destination is the open project's folder. If that is the game's folder, the mods folder or the whole home folder, propose a new one and wait for the answer.
2. If `ModDev` already exists, never touch the `notebook` or the user's mods. Copy what is missing. What is older than the kit's (`sdk`, `docs`, `nativedb`, `tools`, `template`, `CLAUDE.md`) is renamed to `<name>.before-update` and replaced; if the user changed one of those files, say so and ask first. Mods made with the old template keep working: to test them with `build.py`, give them the new `build.cmd` and a `tests.txt`, and change the SDK's folder in their `CMakeLists.txt`.
3. If it doesn't exist, copy all of `${CLAUDE_PLUGIN_ROOT}/kit/ModDev` to `ModDev`.
4. Check, without installing anything: `python --version` (3.8 or newer), `cmake --version` (3.21 or newer) and Visual Studio 2022 with "Desktop development with C++" (`vswhere.exe`, in `%ProgramFiles(x86)%\Microsoft Visual Studio\Installer`).
5. Run `python ModDev/tools/gta6dev.py status`. If it doesn't find the mods folder, or finds several, ask which one is in use and write that path, alone, in `ModDev/mods-folder.txt`. The right folder is the one that holds `ViceHook.dll`. vodka-continued is never found by itself.
6. Check that the kit works: `python ModDev/tools/gta6dev.py native PLAYER_PED_ID` and, if Visual Studio and CMake are there, `python ModDev/tools/build.py ModDev/template` (it doesn't touch the game). The template is not installed.
7. If ViceHook or Kerosene is missing, give their official addresses, which are in `ModDev/CLAUDE.md`. Don't download or install them without permission.
8. Offer, once, to let the team work without a permission prompt at every step. With the user's yes, add to `.claude/settings.json` in the project, keeping what it has:

```json
{"permissions": {"allow": [
  "Bash(python ModDev/tools/build.py *)",
  "Bash(python ModDev/tools/gta6dev.py native *)", "Bash(python ModDev/tools/gta6dev.py sdk *)",
  "Bash(python ModDev/tools/gta6dev.py docs *)", "Bash(python ModDev/tools/gta6dev.py log *)",
  "Bash(python ModDev/tools/gta6dev.py status *)"]}}
```

   Say what it means: Claude builds and runs the mods it writes on this computer without asking. Installing a mod and writing in the running game's console still ask. Where commands run in PowerShell, the same lines with `PowerShell(...)`.

Finish with a short list: what is ready, what is missing and how to fix it. Then tell the user they can describe their idea or use `/gta6-mod-team:create-mod`.
