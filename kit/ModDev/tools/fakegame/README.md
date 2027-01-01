# The made-up game

`build.py` builds a mod and plays it here, in seconds and with no game open. It is the ViceHook simulator plus a small
world with characters, cars, fights and money, and a stand-in Kerosene that has the mod's page, its keys and its exits.

```
python ModDev/tools/build.py ModDev/<mod>                 build, automatic tests and the mod's tests.txt
python ModDev/tools/build.py ModDev/<mod> --test follows  only the tests with "follows" in their name
python ModDev/tools/build.py ModDev/<mod> --test follows -v     with everything that happened, second by second
```

**What it proves:** that the mod asks for the right things at the right time, reacts to what happens to the player, cleans
up, and doesn't freeze or crash. **What it can't prove:** that the real game obeys, how it looks, or how it feels. The world
copies what the notebook saw in the game (an order given in the frame a character is created is lost, and its health drops
by itself after 7 s) and guesses the rest. A function it doesn't know answers 0.

## Automatic tests: every mod, with nothing written

| Test | What it does |
|---|---|
| `auto idle` | Nothing turned on for 15 s: the mod must not change the game |
| `auto rows` | Every row, both ends of every number, every option of every list and every key |
| `auto effects-off`, `auto mod-off`, `auto reload` | Everything on, then that exit: nothing may be left behind |
| `auto life` | Everything on, and the player drives, loses the character, travels 2 km, dies and comes back |
| `auto vicehook` | Without Kerosene: each option of the ViceHook page |

A `FAULT` fails the test: a crash, a freeze, a function called from where it isn't allowed, a badly passed pointer, degrees,
a 32-bit model key, a key that is taken, characters, cars, markers or sounds left behind. A `WARN` doesn't fail it: read it
and decide.

## tests.txt: what this mod must do

In the mod's folder. Each `test:` starts a fresh game: the player on foot at ground level, 130 of health, 1,000 in the wallet,
the mod just loaded. The lines after it are steps, one each. Quotes go around texts with spaces; a text can't have quotes inside, so expect the
piece without them. `#` is a comment.

```
test: he follows you and gets in the car
row "Bodyguard" on
wait 10
check peds 1
walk 40
wait 8
check near 8
car
wait 12
check in-car
```

| Step | What it does |
|---|---|
| `row "Label"`, `row "Label" VALUE` | Uses a row of the mod's page: a button, `on` or `off`, a number, or a list's option |
| `key B`, `key F7`, `key 0x70` | Presses a key. Kerosene's hotkeys and ViceHook's key handler both get it |
| `menu "Page/Item"` | Uses a row of the ViceHook page |
| `info` | Reads the live text rows (`add_info`) into the transcript |
| `wait 5` | 5 seconds go by |
| `walk 40`, `drive 200`, `teleport 2000` | The player moves that many metres. After a teleport the ground takes 1.5 s to load |
| `car`, `foot` | The player gets in a new car, as the driver, or out of it |
| `ground 3` | Height of the ground and of the player |
| `health 50`, `money 2`, `wanted 2` | Sets it |
| `die`, `revive` | The player dies, or comes back |
| `mission on`, `mission off` | A story mission starts or ends: Kerosene's events, and `getFlowState` with `ticking` FALSE meanwhile |
| `stranger`, `stranger attacks`, `stranger attacks-him` | Someone appears 5 m away, and attacks the player or the mod's character |
| `hit`, `kill`, `lose` | The player hits or kills the mod's nearest character, or the game takes it away |
| `aim`, `aim gun`, `aim off` | The player aims, with bare hands or with a gun, or stops |
| `greet`, `antagonize` | Uses the game's own prompts on the mod's nearest character. It fails if he is over 5 m away, if the player has a gun out, or if he was told to ignore what happens around him. How the game's functions tell of it is a guess |
| `labels off` | ViceHook refuses to change the game's texts |
| `file "voices/a.wav"`, `file "progress.txt" "text"` | Writes a file in the mod's data folder |
| `effects-off`, `mod-off`, `mod-on` | Turn Everything Off; the mod off or on in Kerosene |
| `reload` | Insert: the unload handlers run and the mod starts again from nothing. Kerosene doesn't call `kerosene_addon_shutdown` here |
| `no-kerosene` | From here on, as if Kerosene weren't installed |
| `mark` | `expect` looks only at what comes after this |
| `expect "text"`, `expect-not "text"` | The transcript has, or hasn't, that text: `toast: `, `subtitle: `, `objective: `, `sound: `, `log: `, `native NAME(` |
| `check peds 1` | Also `cars`, `objects`, `markers`, `sounds`, `objective`, `labels` (game texts changed): only what the mod made. Also, `money`, `health`, `wanted` |
| `check clean` | Nothing of the mod is left in the world |
| `check near 8`, `check far 30` | The mod's nearest character is at most, or more than, that far |
| `check in-car`, `check on-foot` | Is that character in the player's car |
| `check doing following` | `idle`, `"going to"`, `"going to a place"`, `following`, `fighting`, `wandering`, `fleeing`, `"getting in"`, `scenario` |
| `check row "Label" on` | The value a row has now |

If the mod needs something the made-up game lacks, test what you can and write the rest in `MOD.md` under "To see in the
game". Adding a function to the world is a line in `fillWorld()`, in `fakegame.cpp`: copy what was seen in the game, not what
would be handy.
