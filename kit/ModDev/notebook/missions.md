# What a mission mod can do today

**Tested in the game:** creating characters; having them walk, go to someone, follow, turn towards someone and fight, with
fists or a knife; seating them against a wall and having them stand up; gestures and mouth movement; objects on the
ground; subtitles; voices from files; knowing if the player dies or is wanted, and clearing the wanted level; changing the
text of the greet and antagonize prompts and using them as answers; progress in the mod's own file.

**There is an SDK function, untested here:** outfits (`spawnPedOutfit`, `outfitSave`, `outfitApply`), map markers
(`mapMarkerAdd`, `mapMarkerAddForEntity`) and objective text (`hudObjective`).

**Untested:** going to exact coordinates, fighting with firearms, getting in a car and driving, fleeing, relationships
between groups, scenes with several actors, and having characters say the game's own lines.

**Doesn't work:** your own prompts with `hudPromptFor` while the game shows its own; looking with the head only.

## Worth knowing before programming one

Tested only in the made-up game, unless noted.

- **Two clocks**: one for the scene, which stops with the police or a fight, and one for the talk, which doesn't. The scene
  goes on where it was, repeating the line that was cut.
- **A mission can be turned off while `spawnPed` or `giveWeapon` waits.** Keep a number that goes up with each cleanup and
  compare it afterwards: if it changed, delete who has just been made.
- **Reading the answer of the greet and antagonize prompts**: `GET_IS_PED_RESPONDING_TO_POSITIVE_INTERACTION(ped, player)` and
  `..._NEGATIVE_...`. Probable: not seen in the game.
- **Without the prompts**, a yes or no can be answered with the feet: staying still or walking on.
