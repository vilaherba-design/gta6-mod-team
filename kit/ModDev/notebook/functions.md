# Tested functions

`me` is the player's character in the console. G = tested in the game. P = probable. X = discarded.

## Player and entities
| Function | What was checked | Level |
|---|---|---|
| `PLAYER::PLAYER_PED_ID()` | The character the player controls | G |
| `ENTITY::GET_ENTITY_COORDS(ped, FALSE)` | Position | G |
| `ENTITY::SET_ENTITY_COORDS(ped, x y z, false, false, false, false, 0)` | Takes it to the point. The fall can cost health. A ped sitting in a scenario loses the scenario | G |
| `ENTITY::GET_ENTITY_HEADING` / `SET_ENTITY_HEADING(ped, heading)` | In radians. The camera doesn't follow. Forward is (-sin h, cos h) | G |
| `ENTITY::GET_ENTITY_HEALTH(ped)`, `GET_ENTITY_MAX_HEALTH(ped, FALSE)` | Not GTA V's scale: 130 at most for the player, 150 for a pedestrian | G |
| `ENTITY::SET_ENTITY_HEALTH(ped, health, Entity{}, FALSE, FALSE)` | Sets the health | G |
| `ENTITY::DOES_ENTITY_EXIST`, `IS_ENTITY_VISIBLE`, `GET_ENTITY_MODEL` | What the name says | G |
| `ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&ped))` | Takes a **pointer**. Don't call it from the console | P |
| `ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&ped)` | Also a pointer. Releases it without a fault | P |
| `ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY` | Better than watching for a drop in health, which can happen by itself. Clear with `CLEAR_ENTITY_LAST_DAMAGE_ENTITY` | P |
| `HAS_COLLISION_LOADED_AROUND_POSITION(pos)` | Wait until it is true for 1 s before creating someone far away: otherwise they stay in the air | G |

## Spawning (SDK)
| Function | What was checked | Level |
|---|---|---|
| `spawnPed(key, ...)` | Creates the character in about 0.2 s | G |
| `spawnObject(key, pos, &obj)` | Waits a few frames: only from the script loop. A cup `0x0694ACCDBCE5DD69` placed at ground level stays upright | G |
| `giveWeapon(ped, 0x98E79C22)` + `SET_CURRENT_PED_WEAPON(ped, key, TRUE, 0, FALSE, FALSE, 0)` | Kitchen knife in the hand. Fists: `0x5595784F` | G |
| `worldGetAll(VH_WORLD_PEDS, list, cap)` | Every character. Filter by distance yourself | G |
| `PED::GET_PED_NEARBY_PEDS` | Gave nothing useful | X |
| `worldGetNear(VH_WORLD_PEDS, &pos, radius, list, cap)` | The nearest first. In the SDK since 0.32; the filter by distance is done for you | P |

## Orders to characters
| Function | What was checked | Level |
|---|---|---|
| `TASK::TASK_WANDER_STANDARD(ped, 10.0, 10)` | Walks around by itself | G |
| `TASK::TASK_GO_TO_ENTITY(ped, target, -1, 2.0, 1.0)` | Walks there and stops 2 m away. Duration, distance, speed | G |
| `TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY(ped, who, 0,-2,0, 1.0, -1, 2.0, TRUE, FALSE, FALSE, FALSE, FALSE)` | Follows 2 m behind | G |
| `TASK::TASK_TURN_PED_TO_FACE_ENTITY(ped, other, -1, 0.0, 0.0, 0.0)` | Faces the other with the whole body and keeps turning as it moves | G |
| `TASK::TASK_COMBAT_PED(ped, target, 0, 0, 0, 0)` | Attacks. With a knife it takes 35 per hit: kills the player in about 6 s | G |
| `PED::IS_PED_IN_COMBAT(ped, target)`, `IS_PED_IN_MELEE_COMBAT(ped)` | True during the fight | G |
| `TASK::CLEAR_PED_TASKS(ped, TRUE, TRUE)` | Stops whatever it is doing. On a sitting ped, followed by `TASK_GO_TO_ENTITY`, it stands up with its animation | G |
| `TASK::TASK_START_SCENARIO_IN_PLACE_HASH(ped, 0x007211B5, -1, TRUE, 0, heading, FALSE)` | Sits with the back against the wall. Right after creation it is sometimes not accepted: repeat until `PED_HAS_USE_SCENARIO_TASK(ped)` is true | G |
| `PED::IS_PED_USING_ANY_SCENARIO` | False even when sitting. Use `IS_PED_USING_SCENARIO_HASH` | X |
| `TASK::_0x794E332BFAC1C285` to look with the head only | Twists the body | X |
| `SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(ped, TRUE)` | Doesn't react by itself, but the game's greet and antagonize prompts turn grey | G |

## Face, gestures and camera
| Function | What was checked | Level |
|---|---|---|
| Clips in `gameplay@gestures@amb@male@common@standing` | Seen on other characters. Not with a weapon in the hand | G |
| `PED::PLAY_FACIAL_ANIM(ped, joaat(clip), joaat(dict))` | Dictionary `face@face_human@gen_male@moods@layering`; `gm_talking_02_m` moves the mouth. Order: clip, dictionary | G |
| `CAM::GET_GAMEPLAY_CAM_ROT(2)`, `GET_GAMEPLAY_CAM_COORD()` | Radians (pitch, 0, heading) and position | G |
| `CREATE_CAMERA_WITH_PARAMS`, `POINT_CAM_AT_ENTITY`, `SET_CAM_ACTIVE`, `RENDER_SCRIPT_CAMS` | Your own camera. Remove it with `RENDER_SCRIPT_CAMS` set to false and `DESTROY_CAM` | G |

## Screen, sound and pad
| Function | What was checked | Level |
|---|---|---|
| `showNotification(text)` and Kerosene's `notify` | Notice in the corner | G |
| `hudSubtitle(text, ms)` / `hudSubtitleClear` | The game's subtitle, accents included | G |
| `drawRect` + `drawText` | Your own drawing. A wide text spills over its background: measure it | G |
| `hudPromptFor` | Returns an id, but isn't visible while the game shows its greet and antagonize prompts | X |
| `textLabelSet` / `textLabelClear` | Changes the game's texts. Greet `0x914B67CF`, antagonize `0x395900D7`. Always give them back | G |
| `audioPlayAt(L"path.wav", pos, range, volume, FALSE)` | Fades with distance. Doesn't split left and right, and on 5.1 doesn't use the centre speaker | G |
| `audioPlaying(id)` | 1 while it sounds: good for chaining lines | G |
| `getPadState` | Reads the pad, including the console's `pad` | G |

## Police
| Function | What was checked | Level |
|---|---|---|
| `PLAYER::GET_PLAYER_WANTED_LEVEL(ped)`, `CLEAR_PLAYER_WANTED_LEVEL(ped)` | They take the character, not a player number | G |
| `PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(ped, 1)` | Raises the wanted level at once | G |
