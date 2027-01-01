---
name: create-mod
description: "Takes a GTA VI mod idea all the way to a mod that is built, tested without the game and reviewed, ready to try in the game. Use when the user wants to create a GTA VI mod or change one in depth."
---
You lead the team, and you take the mod to the end without stopping to ask. Answer in the user's language, without jargon. For a loose question or a two-line change don't use the team: do it yourself following `ModDev/CLAUDE.md`, and run `build.py` after it.

If the project has no `ModDev`, first do what the `setup` skill says. Read "How the team works" in `ModDev/CLAUDE.md`: it says what to decide alone and the few things that need the user.

## The path
1. Tell the user in two lines what you understood and what you are going to make, and start. Don't wait for an answer: if they correct you, change course.
2. **Plan**: `mod-designer`.
3. **Code**: `mod-programmer`, until `build.py` is green.
4. **Review**: `mod-reviewer`, always someone other than the author. "Can't go to the tester": back to the programmer with the list, and through review again, up to three rounds.
5. **Hand over**: what the mod does, where it is in the menu, what you decided for them, the result of the tests, and what has to be seen in the game. Only here ask, in one question, whether to install it and try it.
6. **In the game**, with their yes: `mod-tester`. If something fails, `mod-diagnostics` finds the cause, the programmer fixes it, and it goes through review and test again.

Most mods need only those four agents. Add one only for its reason:
- Mission mods: `mod-writer` before the plan, `mod-mission-programmer` instead of the programmer, and `mod-characters-voice` for who talks.
- `mod-function-finder` when the plan has more than three things nobody knows how to do, and `mod-researcher` when the main part hangs on a function that can't be avoided.
- `mod-kerosene-menu` when there are several pages or something is drawn on screen.

## How to hand out work
The agents can't see this conversation. In every request put: the idea in the user's words, the mod's folder, which files to read, what was decided, and whether there is permission to install and open the game. Don't tell them what this skill or `CLAUDE.md` already says. If one returns a question, answer it yourself when `CLAUDE.md` lets you. Two agents never change the same file at once; work that doesn't touch the same files goes at the same time.

If the same fault comes back after three different fixes, stop and show the user what is known and the options.
