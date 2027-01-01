# Facts about the game and the environment

Tested in the game on VODKA, December 2026, unless noted.

- Before a save has loaded, scripts don't run: the console only answers `pad` and `key`.
- `console key` reaches the plugins (Kerosene included) but not the game. `console pad` reaches both.
- Each `pad` command replaces the whole pad. 5000 ms at most per command.
- `console pad LY=1 4000` walks about 5.5 m. `console pad RX=1 900` turns the camera about 150 degrees.
- Punching through the console: `pad LY=1 600` and right away `pad RT 100`. Standing still it doesn't punch. `pad LT` aims and can draw the weapon.
- The console's `$n` results are kept between calls.
- Spawned characters disappear when the game is closed without saving. Those made with `console spawn` don't go away with
  distance: remove them with Kerosene's clear-area option in its World page.
- If the player dies, they reappear a few seconds later somewhere else.
- The game autosaves about once a minute.
- A model's key is MurmurHash3 x64_128 (seed 0, low 64 bits) of its lower-case name: `tools/model_key.py <name>`.
- Holding aim next to a pedestrian shows the greet and antagonize prompts; after a punch nearby they change to calm and
  provoke.
- Kerosene remembers the page and row where it was closed. The order of the addons can change after a `reload`.
- Through the console some fast menu presses get lost: leave 0.6 s between them.
- `console frameshot` doesn't work on VODKA. `overlayshot` captures menus and notices, not the subtitles or the game. For
  the whole game use `tools/capture_game.ps1`, which brings the game to the front.
- An installed fighting mod can bring the damage of the first punches down to 0.
- On a 5.1 output the game sends dialogue to the centre speaker, and `audioPlayAt` doesn't: a voice of your own sounds
  closer than the game's.
- A new character's health can also drop in the very frame it is created (150 to 129 was seen), not only after 7 s.
