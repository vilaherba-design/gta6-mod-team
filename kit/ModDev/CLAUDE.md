# Making .asi mods for GTA VI (ViceHook and Kerosene)

Rules and tools for making GTA VI mods. Talk to the user in their language, without jargon. Paths in this file are
relative to `ModDev`; commands are typed from the folder that contains it, with `/`, which works in PowerShell and in
Git Bash.

## What is needed

- Game: Xbox Series build 1.0.2.1 (`game_scarlett_master.exe`, PE timestamp 1794606036), offline story mode only, on a
  layer such as VODKA, VIctory, darner or larp. With another build the natives table is no good.
- **ViceHook** 0.27.0 or newer in the mods folder, and **Kerosene** 0.13.5 or newer for the menu.
- To build: Windows, Visual Studio 2022 with C++, CMake 3.21 and Python 3.8.
- The **mods folder** is the one that holds `ViceHook.dll`; on VODKA, `%LOCALAPPDATA%\VODKA\mods`. If the tools don't
  find it, write its path in `mods-folder.txt`.

What follows was checked on VODKA with ViceHook 0.27.0 and Kerosene 0.14.1. On another layer or version, check it.

## What is in this folder

| Folder | What it is |
|---|---|
| `sdk/vicehook-0.27.0/` | SDK: `inc/` (headers), `lib/ViceHook.lib`, `sim/` (simulator), `compat/`, `abi/` |
| `sdk/kerosene-addon-1.3/` | `kerosene_addon.h`: the interface for having a page in the Kerosene menu |
| `nativedb/natives-1794606036.json` | Natives table: 6,829, of which 2,053 have a name |
| `tools/gta6dev.py` | Search natives and SDK functions, read the logs, write to the game's console |
| `tools/model_key.py` | A model's 64-bit key from its name |
| `tools/capture_game.ps1` | Screenshot of the game's window (brings it to the front) |
| `template/` | Example mod. The starting point of every mod |
| `docs/` | Official ViceHook 0.27.0 documentation and `KEROSENE-ADDONS.md` |
| `notebook/` | What is discovered along the way. Read before starting, written when something is found |

Official sources: ViceHook at `https://github.com/0x000NULL/vicehook` and Kerosene at
`https://github.com/ACDevkit/Kerosene`. Don't download SDKs or binaries from anywhere else.

## The team

These are the `gta6-mod-team:mod-...` agents. Each one reads this file and the notebook before starting.
`/gta6-mod-team:create-mod` uses them in order.

| Agent | What for |
|---|---|
| `mod-designer` | Turns the idea into a plan: what it does, Kerosene page, keys, functions, risks |
| `mod-function-finder` | Says which function does each thing and whether it is verified |
| `mod-researcher` | Works out unnamed or unverified functions and writes them in the notebook |
| `mod-programmer` | Writes the mod from the template and leaves it building and passing the simulator |
| `mod-kerosene-menu` | The mod's page in Kerosene: rows, keys, notices, saved values |
| `mod-reviewer` | Reads someone else's code before the test. Never reviews its own |
| `mod-tester` | Tests the mod in the game through the pipe and leaves everything as it was |
| `mod-diagnostics` | Finds the cause when the game closes or a mod doesn't load |
| `mod-writer` | Mission mods: story, characters, dialogue and structure |
| `mod-mission-programmer` | Mission mods: phases, objectives, markers, failure, progress, characters |
| `mod-characters-voice` | Mission mods: characters' looks and clothes, voices and subtitles |

A loose question or a two-line change doesn't need the team: do it yourself. The team is for really making or changing
a mod.

### Quality control: when a mod is finished

Order of work: the user's idea, the designer's plan (the user sees it before any code is written), programmer,
reviewer, tester. In a mission mod the writer goes before the designer, and the mission programmer and the character
and voice specialist work alongside the programmer.

A mod is only finished when its `MOD.md` has these three lines done:

1. **Builds and passes the simulator**: `build.cmd` with the exact result (PASS x of y).
2. **Reviewed** by `mod-reviewer`, which didn't write the code, with "Can go to the tester".
3. **Tested in the game** by `mod-tester`, option by option, with a screenshot of its page.

If the in-game test is missing because the user hasn't asked for it, the mod is "ready to test", not finished, and the
user is told so. Whatever the reviewer or the tester finds goes back to the programmer and through both again.

Every mod has its `MOD.md` (copied from `template/MOD.md`): what it does, where it is in the menu, keys, what it changes
in the game, files it installs and how to remove it. It is what the user reads.

## Rules that are never skipped

1. **Don't install anything in the game unless the user asks.** Building and testing in the simulator is fine. Copy to
   the mods folder only when told to, with the mod's `install.ps1` (it keeps a copy of what was there).
2. **Copy before touching** any file that already exists, with the suffix `.before-<reason>`.
3. **Offline story mode only.** No getting around protections and no touching online play.
4. Before a test that moves the character or presses keys in the game, warn the user and wait for their "ready".
5. Each mod in its own folder: `ModDev/<mod-name>/`, copied from `template/`.

## What this game is like inside (it is NOT GTA V)

- **Entities are 16 bytes**, not an `int`. Use `Entity`, `Ped`, `Vehicle`, `Object` from `types.h`. "None" is all
  zeros: check with `.valid()`, never with `0` or `-1`.
- **A `Vector3` takes two cells** (16 bytes: x, y, z and a fourth gap).
- **Natives have no name hash.** Each has a 64-bit id of this build only. Call them through their wrapper in `natives.h`
  (`ENTITY::GET_ENTITY_COORDS(...)`), never with GTA V hashes.
- **Headings are in radians** and model keys are 64 bits.
- **There are no drawing natives and no array of globals.** To draw on screen use ViceHook's overlay (`drawText`,
  `drawRect`, `drawImage`, `showNotification`). There is no ImGui in this SDK.
- **Buffers aligned to 16** when a native writes through a pointer: `alignas(16) float normal[4];`. Otherwise it can
  fail with 0xC0000005.
- **Each name's confidence matters.** `verified-*` was tested in the game. `corroborated` and `inferred-*` fit the code
  but weren't tested. `guide` is an unchecked third-party name. `Any` arguments are unknown. With a native that isn't
  `verified`, try it in the simulator first and say so.
- Only 2,053 natives have a name. If what you want isn't there, look first at the SDK's functions (`main.h`): spawning
  cars and peds, money, outfits, weapons, HUD, phone, sound, saving and markers are already done there.

## A plugin's rules

- `DllMain` only registers: `scriptRegister(module, scriptMain)` on load and `scriptUnregister(module)` on exit.
- The script is an endless loop that calls `WAIT(0)` on every turn. Without `WAIT` the game freezes, and after 30 seconds
  without a frame it closes. Never `Sleep` or `std::this_thread::sleep_for` in the script.
- Natives are only called from the script loop or a menu function. **Never from the key handler**: set a flag there and
  let the loop do the work.
- If the plugin starts its own threads, it stops them in `DLL_PROCESS_DETACH`. If it changed something in the game, it
  undoes it in an `unloadHandlerRegister()` handler.
- Build with `/W4 /WX`: warnings are errors. Don't silence them, fix them.
- The SDK you build with must be the same version as the installed `ViceHook.dll`, or older. If the user updates
  ViceHook and you need the new SDK, take it from that tag of the repository to `sdk/vicehook-<version>/`.

## Keys already taken

**On VODKA with Kerosene, none of F1 to F12 is free:**

- Kerosene: F1 Spooner mode, F2 ghost spectator, F3 clean capture, F4 menu, F11 noclip, F12 first person. With the menu
  open it also uses the arrows, the numpad, Enter and Backspace.
- VODKA: F5 to F10. Another layer may use others.
- ViceHook: Insert reloads the plugins and `` ` `` opens its console.
- The game: W A S D, Q, E, R, F, G, H, C, V, X, N, I J K L, Tab, Space, Shift, Ctrl, Alt, Caps Lock, Esc, Enter,
  Backspace and the arrows.

For a mod use an unassigned letter (B, M, O, P, T, U, Y, Z) or a number, and check it first with `console key <key>`,
watching the log for anything else that reacts. The template uses P.

## The mod's options in the Kerosene menu

The user controls mods from the Kerosene menu (F4). Kerosene does **not** show ViceHook menu pages (`menuPageAdd`): under
**F4 > Addons** it only lists mods that speak its own interface. The template already does.

- The mod includes `kerosene_addon.h` and exports `kerosene_addon_info` (who it is) and `kerosene_addon_init` (makes its
  page). It links nothing from Kerosene. The first page it makes is its entry under Addons.
- The mod's `id` (`MOD_ID` in the template) is unique and never changes: Kerosene saves its settings under it, and two
  mods with the same id don't load together.
- Rows: `add_action` (button), `add_toggle`, `add_int` and `add_float` (numbers), `add_list`, `add_link` (another page),
  `add_info` (live text), `add_header` (title). `item_set_saved` keeps the value between sessions. Kerosene keeps each
  value and calls the mod's function when it changes.
- Functions Kerosene calls may use natives but **must return at once and never call `WAIT`**. Anything that has to wait
  for the game (loading a model, spawning a car) goes in a job with `post_job`.
- The key is requested with `register_hotkey`, not by reading the keyboard: Kerosene gives it only if it is free, the
  user can change it on the mod's page (`add_hotkey_row`) or in Settings > Hotkeys > Addon Hotkeys, and it does nothing
  while the menu is open.
- Everything that changes the game sits behind a toggle that starts off, and is undone in `kerosene_addon_shutdown` and
  on `KEROSENE_EVENT_EFFECTS_OFF` (Settings > Turn Everything Off).
- In the log Kerosene writes `addon <id> <version> (<file>.asi): loaded, N page(s)`. If it says `rejected`, `faulted` or
  `returned N`, the table in `docs/KEROSENE-ADDONS.md` ("If an addon doesn't show up") says why. After a `reload` it
  takes a second to list it again.
- The template also keeps the ViceHook page and its key handler as a fallback: that is what the simulator tests (it
  doesn't know Kerosene) and what works without Kerosene. The options are written once, in the `OPTIONS` list.

The full guide is `docs/KEROSENE-ADDONS.md`. It needs Kerosene 0.13.5 or newer (addon interface 1.3).

## Workflow

Search for a native or a function:

```
python ModDev/tools/gta6dev.py native health --conf verified
python ModDev/tools/gta6dev.py native vehicle door --ns VEHICLE -n 30
python ModDev/tools/gta6dev.py sdk spawnVehicle
```

Make a mod: copy `template/` to `ModDev/<name>/` (without `build/` or any `.before-*`), change `MyPlugin` in
`CMakeLists.txt`, `build.cmd` and `install.ps1`, change `MOD_ID` and `MOD_NAME` in `src/plugin.cpp` and write the code there.

Build and test without opening the game (it builds, passes the simulator, checks that the `.asi` has the entry points
Kerosene looks for, and doesn't touch the game):

```
powershell -ExecutionPolicy Bypass -Command "& ./ModDev/template/build.cmd"
```

Inside it is `cmake -S . -B build -G "Visual Studio 17 2022" -A x64`, `cmake --build build --config Release` and then
`build\vhsim\vhsim.exe` with its `--expect`. Add to each mod's `build.cmd` the checks it needs (`--select "Page/Option"`,
`--key P`, `--result NATIVE=value`, `--expect "text"`). The simulator checks what the plugin asks for, not what the game
would do. Its options are in `sdk/vicehook-0.27.0/sim/README.md`.

Install, only when the user asks, with the mod's own script:

```
powershell -ExecutionPolicy Bypass -File ModDev/<name>/install.ps1
```

With the game open there is no need to restart it: after copying the `.asi`, the user presses **Insert** and ViceHook
reloads every plugin.

Check after each start or reload:

```
python ModDev/tools/gta6dev.py status
python ModDev/tools/gta6dev.py log 80 --filter MyPlugin
```

The log is `ViceHook.log`, in the mods folder. Look for `plugin <name>.asi loaded` and for no `missing native` lines.
Write to the log with `logLine("[ModName] ...")` so it can be filtered.

## Talking to the running game

This is optional and turned on with the user's permission: in the mods folder, `ViceHook.ini` with a `[pipe]` section and
`on = 1`, then restart the game. If the file already exists, add only that. With the game open and inside a save,
ViceHook listens on `\\.\pipe\ViceHook` and only accepts programs of the same Windows user.

```
python ModDev/tools/gta6dev.py console where
python ModDev/tools/gta6dev.py console find WEATHER
python ModDev/tools/gta6dev.py console GET_ENTITY_COORDS me false
python ModDev/tools/gta6dev.py console reload
```

`help` lists the commands and `docs/CONSOLE.md` explains them. Reading (`find`, `info`, `where`, `log`, querying a native)
can be done without asking. Anything that changes the session (teleporting, spawning, changing the time, `reload`) only
when the user asks for it or knows it will happen. If `ViceHook.log` doesn't say `pipe: listening on`, the game wasn't
restarted after making the `.ini`.

### Testing a mod without touching the keyboard

ViceHook handles the console's `pad` and `key` commands whether or not the game is in front, so there is no need to take
control of the screen.

1. Open the game, only if the user asks, with their layer's launcher.
2. Get past the title screen (it waits for a button): `console pad CONNECT` and then `console pad A`. Until the save has
   loaded, the other commands answer "not run": wait for `plugin scripts run in game script thread` in the log.
3. Press a key for the plugins: `console key P`. The game doesn't get it, only the plugins do (Kerosene too). To use the
   Kerosene menu: `key F4` opens it, and `key UP`, `key DOWN`, `key ENTER` and `key BACK` move around. "Addons" is the
   second to last entry of the main menu (check with a screenshot where the cursor is). When done, `key BACK` to the main
   menu and `key F4` to close it.
4. See what is drawn: `console overlayshot` saves `ViceOverlay.png` in the mods folder (menus and notices, without the
   game behind). Delete it when done.
5. After building and installing again: `console reload` reloads every plugin in a second.
6. Close the game only if you opened it.

While the game's window isn't in front, ViceHook doesn't show the overlay on screen, but `overlayshot` does capture it.
