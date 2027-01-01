# gta6-mod-team

![Eleven cartoon robots, one per agent](assets/cover.png)

A Claude plugin with 11 AI agents that work together to make GTA VI mods: one plans, one codes, one reviews, one tests.
It includes the kit they need: the ViceHook SDK, a mod template, documentation, a notebook of findings from the game, and a
**made-up game** where they try every mod in seconds, with characters, cars, fights and the menu, before you open the real one.
It makes `.asi` mods for **offline story mode**, each with its own page in the Kerosene menu.

The agents answer in the language you write in.

## Install

**Claude Code (recommended, on Windows).** Type in Claude Code:

```
/plugin marketplace add vilaherba-design/gta6-mod-team
/plugin install gta6-mod-team@gta6-mods
```

Then restart it. To try a local copy without installing: `claude --plugin-dir path/to/gta6-mod-team`

**Claude app (Cowork).** Customize > Plugins > Add > Upload plugin, with a zip of this repository's files that has `.claude-plugin` at the top level.
Agents don't run in regular chat.

## Start

1. Open Claude in a new folder for your mods (not the game's folder).
2. Type `/gta6-mod-team:setup`. It copies the kit and tells you what is missing.
3. Tell it your idea: `/gta6-mod-team:create-mod I want a street vendor on the beach`

They don't stop to ask along the way: they choose, write down what they chose, and come back with a mod that is built, tested in
the made-up game and reviewed. They ask only before touching your game.

Most mods take four of them: designer, programmer, reviewer and tester. The others come in when a mod needs them.

You can also call one agent: "use mod-diagnostics, the game closes when loading".

## The agents

| Agent | What it does |
|---|---|
| `mod-designer` | Turns the idea into a plan |
| `mod-function-finder` | Finds the right game or SDK function |
| `mod-researcher` | Works out what unknown functions do |
| `mod-programmer` | Writes the mod and its tests, and builds it |
| `mod-kerosene-menu` | The mod's page in the menu |
| `mod-reviewer` | Tries to break it before the game test |
| `mod-tester` | Tests it in the game, only with your OK |
| `mod-diagnostics` | Finds why the game closes or a mod won't load |
| `mod-writer` | Story, characters and dialogue |
| `mod-mission-programmer` | Mission logic |
| `mod-characters-voice` | Looks, voices, gestures and subtitles |

## Requirements

- GTA VI Xbox Series build 1.0.2.1 on PC through a compatibility layer (findings come from VODKA)
- ViceHook 0.37 or newer and Kerosene 0.13.5 or newer
- To build: Windows, Visual Studio 2022 with C++, CMake 3.21 and Python 3.8 (or Linux, with MinGW-w64 and Wine)

The agents are told not to install anything or open the game unless you ask. No game files are included.
Passing the made-up game proves a mod's logic, not that the real game obeys: that takes a test in the game.

## Contributing

Notebook findings, new models, bug reports and better agents are all welcome. See [CONTRIBUTING.md](CONTRIBUTING.md).

## Licence

Our own part is GPL-3.0-or-later ([LICENSE](LICENSE)): if you share a changed version, share it open too. This includes
mods made from the template. Third-party material keeps its own licence ([THIRD_PARTY.md](THIRD_PARTY.md)).
Not affiliated with Rockstar Games, Take-Two or Anthropic.

LibertyCity author: [Pedro Towmson](https://libertycity.net/user/Pedro%20Towmson/)
