# Contributing

You don't need to know C++ to help. Please write in English.

| You have | Where it goes |
|---|---|
| A function you tested in the game (also when it does **not** work) | `kit/ModDev/notebook/functions.md` |
| A ped model or outfit that loads | `kit/ModDev/notebook/characters.md` |
| A crash and its cause | `kit/ModDev/notebook/faults.md` |
| Something the made-up game does and the real one doesn't | `kit/ModDev/tools/fakegame/fakegame.cpp` |
| An agent that does something badly | Open an issue: what you asked, what it did, what you expected |
| A better instruction for an agent | `agents/mod-*.md` |

1. Open an issue first for big changes. Small ones can go straight to a pull request.
2. Keep each pull request to one subject.
3. For notebook entries say the date, your layer (VODKA, larp...), the ViceHook version, how you checked it, and the level: tested in the game, tested in the made-up game, probable or discarded.
4. For agent changes, say what you asked the agent before and after, and what changed.
5. Check it locally: `claude plugin validate .`, `python .github/scripts/check.py` and `python kit/ModDev/tools/build.py kit/ModDev/template`.

**Not accepted:** anything for online play or for getting around protections; game files, code or audio; binaries
(`.asi`, `.dll`, `.exe`); keys, personal paths or personal data; edits to the third-party material in `kit/ModDev/sdk`,
`docs` and `nativedb` (send those to their own projects, see [THIRD_PARTY.md](THIRD_PARTY.md)).

By contributing you agree that your contribution is under this repository's licence, GPL-3.0-or-later.
