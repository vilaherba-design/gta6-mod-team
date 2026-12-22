---
name: setup
description: "Sets up a folder for making GTA VI mods: copies the ModDev kit (SDK, template, documentation, notebook) and checks that everything needed is there. Use the first time, or when an agent says the ModDev folder is missing."
---
Set up the working folder. Answer in the user's language, without jargon.

1. The destination is the open project's folder. If that is the game's folder, the mods folder or the whole home folder, propose a new one and wait for the answer.
2. If `ModDev` already exists, don't overwrite it: say which kit files are missing and copy only those. Never touch the `notebook` or the user's mods.
3. If it doesn't exist, copy all of `${CLAUDE_PLUGIN_ROOT}/kit/ModDev` to `ModDev`.
4. Check, without installing anything: `python --version` (3.8 or newer), `cmake --version` (3.21 or newer) and Visual Studio 2022 with "Desktop development with C++" (`vswhere.exe`, in `%ProgramFiles(x86)%\Microsoft Visual Studio\Installer`).
5. Run `python ModDev/tools/gta6dev.py status`. If it doesn't find the mods folder, or finds several, ask which one is in use and write that path, alone, in `ModDev/mods-folder.txt`. The right folder is the one that holds `ViceHook.dll`.
6. Check that the kit works: `python ModDev/tools/gta6dev.py native PLAYER_PED_ID` and, if Visual Studio and CMake are there, `ModDev/template/build.cmd` (it doesn't touch the game). The template is not installed.
7. If ViceHook or Kerosene is missing, give their official addresses, which are in `ModDev/CLAUDE.md`. Don't download or install them without permission.

Finish with a short list: what is ready, what is missing and how to fix it. Then tell the user they can describe their idea or use `/gta6-mod-team:create-mod`.
