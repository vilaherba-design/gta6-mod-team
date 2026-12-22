---
name: create-mod
description: "Takes a GTA VI mod idea from the plan to the in-game test, sharing the work among the team's agents in order. Use when the user wants to create a GTA VI mod or change one in depth."
---
You lead the team. Answer in the user's language, without jargon. For a loose question or a two-line change don't use the team: do it yourself following `ModDev/CLAUDE.md`.

If the project has no `ModDev`, first do what the `setup` skill says.

## Order
1. **Story** (mission mods only): `mod-writer`.
2. **Plan**: `mod-designer`. If functions are missing, `mod-function-finder`, and `mod-researcher` if they aren't verified.
3. **The user sees the plan**, summed up in a few lines, and approves it. No code before that.
4. **Code**: `mod-programmer`. For missions, `mod-characters-voice` prepares the scene tables and `mod-mission-programmer` the logic. `mod-kerosene-menu` if the page is more than four buttons. Two agents never change the same file at once.
5. **Review**: `mod-reviewer`, always someone other than the author. If it says the mod can't go on, it goes back to the programmer with the list.
6. **In-game test**: `mod-tester`, only with the user's yes. Without it, the mod is "ready to test", not finished.
7. **If something fails**: `mod-diagnostics` finds the cause, the programmer fixes it, and it goes through review and test again.

## How to hand out work
The agents can't see this conversation. In every request put: the idea in the user's words, the mod's folder, which files to read, what was decided, and whether there is permission to install and open the game. The agents can't ask the user: if they return a question, ask it yourself.

If the same fault comes back three times, stop and show the user what is known and the options.

At the end, say what the mod does, where it is in the menu, how to remove it, and what was tested in the game and what wasn't.
