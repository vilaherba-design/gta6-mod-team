# Faults seen and their cause

| What you see | Cause | Fix |
|---|---|---|
| The mod's page registers but doesn't show in Kerosene | It was a ViceHook page (`menuPageAdd`) | Export `kerosene_addon_info` and `kerosene_addon_init` |
| One of the mod's keys triggers something else | F1 to F12 are taken on VODKA with Kerosene | A free letter, requested with `register_hotkey` |
| `console ...` answers "not run: no script ran it within 10 s" | The game is on the title screen or paused | `pad CONNECT` and `pad A`, and wait for the save to load |
| A character stands instead of sitting | The order was given in the frame it was created | Repeat every 250 ms, 3 s at most, checking |
| A character appears in the air | It was created before the ground loaded | Wait for the collision to load |
| The mod thinks a character was hit when nobody touched it | Its health dropped by itself about 7 s after creation | Look at who did the damage, not only at the health |
| A punch doesn't count | Another mod brings the damage to 0 | Don't require a drop in health |
| The mod reacts to clicks in another window | `getMouseState` reads the mouse even when the game isn't in front | Check that the game has the focus |
| Test characters that won't go away | They are mission entities | Kerosene's clear-area option |
| Progress is lost when the mod is turned off halfway | The cleanup didn't save | Save inside the cleanup function |
| The weapon hangs loose in the hand | A gesture opened the fingers | No gestures with a weapon |
