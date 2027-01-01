# Making .asi mods for GTA VI (ViceHook and Kerosene)

Rules and tools for making GTA VI mods. Talk to the user in their language, without jargon. Paths in this file are
relative to `ModDev`; commands are typed from the folder that contains it, with `/`, which works in PowerShell and in
Git Bash.

## What is needed

- Game: Xbox Series build 1.0.2.1 (`game_scarlett_master.exe`, PE timestamp 1794606036), offline story mode only, on a
  layer such as vodka-continued, VODKA, VIctory, darner or larp. With another build the natives table is no good.
- **ViceHook** 0.37.0 or newer in the mods folder, and **Kerosene** 0.13.5 or newer for the menu (0.15.0 for what its
  guide marks as API 1.4).
- To build: Windows, Visual Studio 2022 with C++, CMake 3.21 and Python 3.8. Building and testing also works on Linux, with
  `g++-mingw-w64-x86-64-posix` and `wine64`.
- The **mods folder** is the one that holds `ViceHook.dll`; on VODKA, `%LOCALAPPDATA%\VODKA\mods`. vodka-continued is
  unpacked wherever the user likes, so the tools can't find it: write its `mods` folder in `mods-folder.txt`.

What was seen in the game was seen on VODKA with ViceHook 0.27 to 0.29 and Kerosene 0.14. On another layer or version, check it.

## What is in this folder

| Folder | What it is |
|---|---|
| `sdk/vicehook-0.37.0/` | SDK: `inc/` (headers), `lib/ViceHook.lib`, `sim/` (simulator), `compat/`, `abi/` |
| `sdk/kerosene-addon-1.4/` | `kerosene_addon.h`: the interface for having a page in the Kerosene menu |
| `nativedb/` | Natives table: 6,829, of which more than half have a name or a description of what they do |
| `tools/gta6dev.py` | Search natives, SDK functions and documents, read the logs, write to the game's console |
| `tools/build.py` | Builds a mod and tests it in a made-up game (`tools/fakegame/`), with no game open |
| `tools/model_key.py` | A model's 64-bit key from its name |
| `tools/capture_game.ps1` | Screenshot of the game's window (brings it to the front) |
| `template/` | Example mod. The starting point of every mod |
| `docs/` | Official ViceHook 0.37.0 documentation and `KEROSENE-ADDONS.md`. Long: search it, don't read it whole |
| `notebook/` | What is discovered along the way. Read before starting, written when something is found |

Official sources: ViceHook at `https://github.com/0x000NULL/vicehook` and Kerosene at
`https://github.com/ACDevkit/Kerosene`. Don't download SDKs or binaries from anywhere else.

## How the team works

These are the `gta6-mod-team:mod-...` agents. `/gta6-mod-team:create-mod` calls the ones a mod needs, in order.

| Agent | What for | When |
|---|---|---|
| `mod-designer` | Turns the idea into a plan | Every new mod |
| `mod-programmer` | Writes the mod, its menu page and its tests, and leaves it passing them | Every mod |
| `mod-reviewer` | Reads someone else's code and tries to break it. Never reviews its own | Every mod |
| `mod-tester` | Tests the mod in the real game and leaves everything as it was | When the user gives the game for it |
| `mod-diagnostics` | Finds the cause when the game closes or a mod doesn't load | A fault |
| `mod-function-finder` | Says which function does a thing and how sure it is | A question, or more than three unknowns in a plan |
| `mod-researcher` | Works out a function nobody has tested | The main part of a mod hangs on it |
| `mod-kerosene-menu` | Several pages, drawing on screen, or a page that is confusing | A page the programmer can't just write |
| `mod-writer` | Story, characters, dialogue and structure | Mission mods |
| `mod-mission-programmer` | Phases, objectives, markers, failure and progress. Instead of the programmer | Mission mods |
| `mod-characters-voice` | Looks, clothes, voices, gestures and subtitles | Mods with characters that talk |

A loose question or a two-line change doesn't need the team: do it yourself.

### Get on with it: what to decide alone and what to ask

The user wants a mod that works, not questions. Keep going until it is done or there is truly nothing left to do without
them.

- **Decide alone everything that can be changed later**: names, keys, distances, prices, which of two ways to build it, how
  to read an unclear idea. Take the likeliest, write it under "Assumptions" in `PLAN.md` or "Decided without asking" in
  `MOD.md`, and go on. Nobody approves the plan before the code.
- **Only these need the user**: installing something in the game, or opening or using the game; deleting or overwriting
  something of theirs; publishing; dropping the main part of their idea. If you need one of them, finish everything else
  first and ask for it once, at the end.
- **Test instead of asking or supposing.** `build.py` answers in seconds. When it fails, find the cause, fix it and run it
  again, as many times as it takes. Never weaken or delete a test so that it passes.
- **A function nobody has tested doesn't stop the work.** Look for a verified one or an SDK function. If there is none, use
  it with a check of its result, a log line and something sensible to do when it fails, and put it in the list below.
- **What only the real game can show** goes in `MOD.md`, under "To see in the game", as "I do X, Y must happen", so that one
  game session checks all of it. Don't open the game for one thing at a time.
- **The same fault three times** after three different fixes: stop, and say what is known, what was tried and what you would
  do next.
- **Search, don't read whole.** `gta6dev.py docs <words>` finds the section. `KEROSENE-ADDONS.md` alone is 3,000 lines.
- **Say only what you checked now.** "Passes the made-up game" is not "works in the game".

An agent can't talk to the user: what needs the user goes back to whoever called it, with a recommendation.

### When a mod is finished

Its `MOD.md` has these three lines done:

1. **Builds and passes `build.cmd`**, with the exact result (x of y tests), and its `tests.txt` has a test for every promise of
   the plan.
2. **Reviewed** by `mod-reviewer`, which didn't write the code, with "Can go to the tester".
3. **Tested in the game** by `mod-tester`, option by option, with a screenshot of its page.

Without the third it is "ready to try in the game", not finished, and the user is told so. What the reviewer or the tester
finds goes back to the programmer and through both again.

Every mod has its `MOD.md` (copied from `template/MOD.md`): what it does, where it is in the menu, keys, what it changes
in the game, files it installs and how to remove it. It is what the user reads.

## Rules that are never skipped

1. **Don't install anything in the game unless the user asks.** Building and testing in the made-up game is fine. Copy to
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
  `verified`, say so and have a way out if it does nothing.
- `*-descriptive` names (`VI_...`) say what the code does, in ViceHook's words: `native <words> --why` shows what that rests on.
- Look first at the SDK's functions (`main.h`): spawning cars and peds, who is near (`worldGetNear`), what is in the way
  (`raycast`), money, outfits, weapons, HUD, phone, sound, saving and markers are already done there.
- The spawn functions load the model themselves: no `REQUEST_MODEL`, which can't even take a 64-bit key from `natives.h`.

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
- Everything that changes the game sits behind a toggle that starts off, and is undone in `kerosene_addon_shutdown`, on
  `KEROSENE_EVENT_EFFECTS_OFF` (Settings > Turn Everything Off) and in an `unloadHandlerRegister` handler: on a reload
  Kerosene doesn't call the first one.
- In the log Kerosene writes `addon <id> <version> (<file>.asi): loaded, N page(s)`. If it says `rejected`, `faulted` or
  `returned N`, the table in `docs/KEROSENE-ADDONS.md` ("If an addon doesn't show up") says why. After a `reload` it
  takes a second to list it again.
- The template also keeps the ViceHook page and its key handler as a fallback for when Kerosene isn't there. The options are
  written once, in the `OPTIONS` list.

The full guide is `docs/KEROSENE-ADDONS.md`. The template asks for addon interface 1.3 (Kerosene 0.13.5). A mod that uses
something marked API 1.4 sets `abi_minor` to 4 and checks it with `KEROSENE_API_HAS`.

## Workflow

Search for a native, a function or a section of the documents and the notebook:

```
python ModDev/tools/gta6dev.py native health --conf verified
python ModDev/tools/gta6dev.py native vehicle door --ns VEHICLE -n 30
python ModDev/tools/gta6dev.py sdk spawnVehicle
python ModDev/tools/gta6dev.py docs follow car
```

Make a mod: copy `template/` to `ModDev/<name>/` (without `build/` or any `.before-*`), change `MyPlugin` in
`CMakeLists.txt` and `install.ps1`, change `MOD_ID` and `MOD_NAME` in `src/plugin.cpp` and write the code there. In `tests.txt`
write what the mod must do, one test for each promise of the plan.

Build and test without opening the game (it doesn't touch the game's folder):

```
python ModDev/tools/build.py ModDev/<name>
python ModDev/tools/build.py ModDev/<name> --test follows -v
```

It builds with warnings as errors, checks the entry points Kerosene looks for, and plays the mod in a made-up game:
characters, cars, fights, money, the Kerosene page, its keys and its exits. Seven tests come with every mod (freezes, crashes,
what is left behind, wrong calls); the rest are the mod's own. `tools/fakegame/README.md` lists what a test can say.
`build.cmd`, in each mod, does the same with a double click. It proves the mod's logic, not that the real game obeys.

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
