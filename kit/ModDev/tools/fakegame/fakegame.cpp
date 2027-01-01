// fakegame: tests a mod with no game. It is the SDK's plugin simulator (sim/vhsim.cpp, included as it is) plus what that
// one doesn't have: a small world where characters and cars exist, move, fight and die, and a stand-in Kerosene that shows
// the mod's page, its keys and its exits. It is built as ViceHook.dll and play.exe (play.cpp) drives it, one line at a time
// (fg_command). README.md lists the lines.
//
// The world is made up. It copies what this notebook saw in the game (lost orders, health that drops by itself, pointers)
// and guesses the rest: it proves the mod's logic, not the game.

// The simulator's versions of these get another name, and ours take their place.
#define scriptWait vendor_scriptWait
#define nativeCall vendor_nativeCall
#define spawnPed vendor_spawnPed
#define spawnPedOutfit vendor_spawnPedOutfit
#define spawnVehicle vendor_spawnVehicle
#define spawnObject vendor_spawnObject
#define giveWeapon vendor_giveWeapon
#define worldGetAll vendor_worldGetAll
#define worldGetNear vendor_worldGetNear
#define worldToScreen vendor_worldToScreen
#define raycast vendor_raycast
#define mapMarkerAdd vendor_mapMarkerAdd
#define mapMarkerAddForEntity vendor_mapMarkerAddForEntity
#define mapMarkerRemove vendor_mapMarkerRemove
#define hudObjective vendor_hudObjective
#define hudObjectiveClear vendor_hudObjectiveClear
#define hudSubtitle vendor_hudSubtitle
#define hudSubtitleClear vendor_hudSubtitleClear
#define audioPlay vendor_audioPlay
#define audioPlayAt vendor_audioPlayAt
#define audioStop vendor_audioStop
#define audioPlaying vendor_audioPlaying
#define moneyGet vendor_moneyGet
#define moneyAdd vendor_moneyAdd
#define getFlowState vendor_getFlowState
#define keyIsDown vendor_keyIsDown
#define getPadState vendor_getPadState
#define textLabelSet vendor_textLabelSet
#define textLabelClear vendor_textLabelClear
#include "sim/vhsim.cpp"
#undef scriptWait
#undef nativeCall
#undef spawnPed
#undef spawnPedOutfit
#undef spawnVehicle
#undef spawnObject
#undef giveWeapon
#undef worldGetAll
#undef worldGetNear
#undef worldToScreen
#undef raycast
#undef mapMarkerAdd
#undef mapMarkerAddForEntity
#undef mapMarkerRemove
#undef hudObjective
#undef hudObjectiveClear
#undef hudSubtitle
#undef hudSubtitleClear
#undef audioPlay
#undef audioPlayAt
#undef audioStop
#undef audioPlaying
#undef moneyGet
#undef moneyAdd
#undef getFlowState
#undef keyIsDown
#undef getPadState
#undef textLabelSet
#undef textLabelClear

#include <algorithm>
#include <cctype>
#include <cmath>
#include <deque>
#include <functional>
#include <set>
#include <utility>

#include "kerosene_addon.h"

namespace {

// ---------- Faults and warnings ----------

int g_faults = 0, g_warnings = 0;
std::set<std::string> g_told;  // each one is told once

void fault(const std::string& what) {
    if (!g_told.insert(what).second) return;
    g_faults++;
    note("FAULT: " + what);
}
void warn(const std::string& what) {
    if (!g_told.insert(what).second) return;
    g_warnings++;
    note("WARN: " + what);
}

// Where the mod's code is running now.
enum Where { NOWHERE, SCRIPT, JOB, MENU, KEY, UNLOAD };
Where g_callback = NOWHERE;
void jobWorker();
Where where() {
    if (g_callback != NOWHERE) return g_callback;
    if (g_current && GetCurrentFiber() == g_current->fiber) return g_current->main == jobWorker ? JOB : SCRIPT;
    return NOWHERE;
}
const char* whereName(Where w) {
    switch (w) {
        case SCRIPT: return "the script loop";
        case JOB: return "a Kerosene job";
        case MENU: return "a menu or Kerosene callback";
        case KEY: return "the key handler";
        case UNLOAD: return "the unload handler";
        default: return "DllMain or a thread of its own";
    }
}
bool canWait() { return where() == SCRIPT || where() == JOB; }

// ---------- The world ----------

enum Kind { PED = 0, VEHICLE = 1, OBJECT = 2 };
enum Task { IDLE, GO_TO, FOLLOW, COMBAT, WANDER, FLEE, ENTER_CAR, SCENARIO, GO_COORD };
const char* const kTaskNames[] = {"idle", "going to", "following", "fighting", "wandering", "fleeing", "getting in", "scenario", "going to a place"};

struct Thing {
    int id = 0;
    Kind kind = PED;
    uint64_t model = 0;
    Vector3 pos;
    float heading = 0;
    int health = 150, maxHealth = 150;
    bool exists = true, mine = false, released = false, blocked = false;
    bool dropped = false;  // its health already dropped by itself
    ULONGLONG born = 0, lastHit = 0;
    Task task = IDLE;
    int target = 0, seat = 0, car = 0;
    float stopAt = 2, speed = 1;
    Vector3 place;
    uint32_t weapon = 0;
    std::set<int> hurtBy;
    int reply = 0;  // 1 he was greeted, -1 antagonized, until replyEnds
    ULONGLONG replyEnds = 0;
    Entity handle() const {
        Entity e;
        e.a = 0xE700000000000000ull | (static_cast<uint64_t>(id) << 20) | 0x5A5A5;
        e.b = 0x00A1000000000000ull | static_cast<uint64_t>(id) * 7919;
        return e;
    }
};
std::deque<Thing> g_things;  // [0] is the player
int64_t g_money = 1000;
int g_wanted = 0;
bool g_mission = false;
ULONGLONG g_groundAt = 0;  // when the ground around the player has loaded
float g_ground = 30;
std::set<int> g_markers, g_sounds, g_subtitles;
std::map<int, ULONGLONG> g_soundEnd;
bool g_objective = false;
bool g_aiming = false, g_labelsOn = true;
std::map<uint32_t, std::string> g_labels;  // the game texts the mod has changed
int g_nextId = 1;

Thing& player() { return g_things[0]; }
Thing* byId(int id) { return id > 0 && id <= static_cast<int>(g_things.size()) ? &g_things[id - 1] : nullptr; }
Thing* find(const Entity& e) {
    for (Thing& t : g_things)
        if (t.handle() == e) return &t;
    return nullptr;
}
std::string who(const Thing& t) {
    if (t.id == 1) return "the player";
    return std::string(t.mine ? "the mod's " : "") + (t.kind == PED ? "ped " : t.kind == VEHICLE ? "car " : "object ") + std::to_string(t.id);
}
Thing& make(Kind kind, uint64_t model, Vector3 pos, float heading, bool mine) {
    Thing t;
    t.id = static_cast<int>(g_things.size()) + 1;
    t.kind = kind, t.model = model, t.pos = pos, t.heading = heading, t.mine = mine, t.born = g_now;
    if (kind == VEHICLE) t.health = t.maxHealth = 1000;
    g_things.push_back(t);
    return g_things.back();
}
float flat(const Vector3& a, const Vector3& b) { return std::hypot(a.x - b.x, a.y - b.y); }
float dist(const Vector3& a, const Vector3& b) { return std::hypot(flat(a, b), a.z - b.z); }
bool alive(const Thing* t) { return t && t->exists && t->health > 0; }

void hurt(Thing& t, int amount, int by) {
    if (!alive(&t)) return;
    t.health = std::max(0, t.health - amount);
    if (by) t.hurtBy.insert(by);
    if (!t.health) note("world: " + who(t) + " dies");
}
void sendEvent(uint32_t type, const void* data = nullptr, uint32_t size = 0);

bool stepTo(Thing& t, const Vector3& to, float stop, float metresPerSecond) {
    const float d = flat(t.pos, to);
    if (d <= stop) return true;
    const float step = std::min(metresPerSecond * 0.033f, d - stop);
    t.pos.x += (to.x - t.pos.x) / d * step;
    t.pos.y += (to.y - t.pos.y) / d * step;
    t.heading = std::atan2(-(to.x - t.pos.x), to.y - t.pos.y);
    return false;
}
void setCar(Thing& ped, int car, int seat) {
    ped.car = car, ped.seat = seat;
    if (car) ped.pos = byId(car)->pos;
}
bool seatFree(int car, int seat) {
    for (const Thing& t : g_things)
        if (t.exists && t.kind == PED && t.car == car && t.seat == seat) return false;
    return true;
}

void worldTick() {
    for (size_t i = 1; i < g_things.size(); i++) {
        Thing& t = g_things[i];
        if (!t.exists || t.kind != PED) continue;
        if (t.car && byId(t.car)) { t.pos = byId(t.car)->pos; }
        if (!alive(&t)) continue;
        // Seen in the game: a new character's health drops by itself some seconds after it is created.
        if (t.mine && !t.dropped && g_now - t.born > 7000) {
            t.dropped = true;
            if (t.health > 100) {
                t.health -= 50;
                note("world: the health of " + who(t) + " drops by itself to " + std::to_string(t.health) + " (it happens in the game)");
            }
        }
        Thing* target = byId(t.target);
        const float pace = t.speed >= 2 ? 4.5f : 1.6f;
        switch (t.task) {
            case GO_TO: if (target && target->exists) stepTo(t, target->pos, t.stopAt, pace); break;
            case FOLLOW: if (target && target->exists && !t.car) stepTo(t, target->pos, t.stopAt, pace); break;
            case GO_COORD: stepTo(t, t.place, 0.5f, pace); break;
            case WANDER: t.pos.x += 1.6f * 0.033f; break;
            case FLEE: t.pos.x += 4.5f * 0.033f; break;
            case COMBAT:
                if (!alive(target)) { t.task = IDLE; break; }
                if (t.car) break;
                if (stepTo(t, target->pos, 1.2f, 4.5f) && g_now - t.lastHit > 1500) {
                    t.lastHit = g_now;
                    hurt(*target, t.weapon ? 35 : 10, t.id);
                }
                break;
            case ENTER_CAR:
                if (!target || !target->exists) { t.task = IDLE; break; }
                if (stepTo(t, target->pos, 1.5f, pace)) {
                    if (seatFree(target->id, t.seat)) {
                        setCar(t, target->id, t.seat);
                        note("world: " + who(t) + " gets in car " + std::to_string(t.car) + ", seat " + std::to_string(t.seat));
                    }
                    t.task = IDLE;
                }
                break;
            default: break;
        }
    }
    if (player().car) byId(player().car)->pos = player().pos;
}

// ---------- Natives with an effect in the world ----------

float asFloat(uint64_t c) { float f; memcpy(&f, &c, 4); return f; }
Entity argEntity(size_t i) {
    Entity e;
    if (i + 1 < g_args.size()) e.a = g_args[i], e.b = g_args[i + 1];
    return e;
}
Vector3 argVector(size_t i) {
    Vector3 v;
    if (i + 1 < g_args.size()) memcpy(&v, &g_args[i], sizeof v);
    return v;
}
uint64_t arg(size_t i) { return i < g_args.size() ? g_args[i] : 0; }
template <typename T> void give(const T& v) { memset(g_ret, 0, sizeof g_ret); memcpy(g_ret, &v, sizeof v); }

bool readable(uint64_t p, size_t n) { return p > 0xFFFFFFFFull && !IsBadReadPtr(reinterpret_cast<void*>(p), n); }
// A pointer a native reads or writes through: it must be a real address, aligned to 16.
void* pointer(size_t i, const char* native, size_t size) {
    const uint64_t p = arg(i);
    for (const Thing& t : g_things)
        if (p && p == t.handle().a) { fault(std::string(native) + " was given the entity, and it takes a pointer to it: the game would close (0xC0000005)"); return nullptr; }
    if (!readable(p, size)) { fault(std::string(native) + " was given something that isn't a pointer: the game would close (0xC0000005)"); return nullptr; }
    if (p & 15) fault(std::string(native) + " was given a pointer that isn't aligned to 16: use alignas(16)");
    return reinterpret_cast<void*>(p);
}
void checkHeading(float h, const char* what) {
    if (std::fabs(h) > 12.7f) fault(std::string(what) + " was given the heading " + std::to_string(h) + ": headings are in radians");
}
bool checkModel(uint64_t key, const char* what) {
    if (key >> 32) return true;
    fault(std::string(what) + " was given a 32-bit model key: keys are 64 bits, no model would load");
    return false;
}

using Native = std::function<void()>;
std::map<std::string, Native> g_world;

// An order to a character. Seen in the game: one given as the character is created is often lost.
Thing* order(Task task, size_t targetArg = 99) {
    Thing* t = find(argEntity(0));
    if (!alive(t) || t->kind != PED) return nullptr;
    if (t->id != 1 && g_now - t->born < 100) {
        note("world: the order is lost (" + who(*t) + " was created just now; it happens in the game)");
        return nullptr;
    }
    t->task = task;
    if (targetArg != 99) {
        Thing* x = find(argEntity(targetArg));
        t->target = x ? x->id : 0;
    }
    return t;
}

void fillWorld() {
    auto& w = g_world;
    auto value = [](const char* name, std::function<int(Thing&)> f) {
        g_world[name] = [f] { Thing* t = find(argEntity(0)); give<int>(t && t->exists ? f(*t) : 0); };
    };
    w["PLAYER_PED_ID"] = [] { give(player().handle()); };
    w["GET_PLAYER_PED"] = w["PLAYER_PED_ID"];
    w["GET_ENTITY_COORDS"] = [] { Thing* t = find(argEntity(0)); give(t && t->exists ? t->pos : Vector3{}); };
    w["GET_ENTITY_HEADING"] = [] { Thing* t = find(argEntity(0)); give(t && t->exists ? t->heading : 0.0f); };
    w["SET_ENTITY_HEADING"] = [] { checkHeading(asFloat(arg(2)), "SET_ENTITY_HEADING"); if (Thing* t = find(argEntity(0))) t->heading = asFloat(arg(2)); };
    w["SET_ENTITY_COORDS"] = [] { if (Thing* t = find(argEntity(0))) t->pos = argVector(2), t->car = 0; };
    w["SET_ENTITY_COORDS_NO_OFFSET"] = w["SET_ENTITY_COORDS"];
    value("GET_ENTITY_HEALTH", [](Thing& t) { return t.health; });
    value("GET_ENTITY_MAX_HEALTH", [](Thing& t) { return t.maxHealth; });
    w["SET_ENTITY_HEALTH"] = [] { if (Thing* t = find(argEntity(0))) t->health = std::min(t->maxHealth, static_cast<int>(arg(2))); };
    value("DOES_ENTITY_EXIST", [](Thing&) { return 1; });
    value("IS_ENTITY_VISIBLE", [](Thing&) { return 1; });
    value("IS_ENTITY_DEAD", [](Thing& t) { return t.health <= 0; });
    value("IS_PED_DEAD_OR_DYING", [](Thing& t) { return t.health <= 0; });
    value("IS_ENTITY_A_PED", [](Thing& t) { return t.kind == PED; });
    value("IS_ENTITY_A_VEHICLE", [](Thing& t) { return t.kind == VEHICLE; });
    w["GET_ENTITY_MODEL"] = [] { Thing* t = find(argEntity(0)); give<uint64_t>(t && t->exists ? t->model : 0); };
    w["DELETE_ENTITY"] = [] {
        auto* e = static_cast<Entity*>(pointer(0, "DELETE_ENTITY", sizeof(Entity)));
        Thing* t = e ? find(*e) : nullptr;
        if (t && t->exists) t->exists = false, note("world: " + who(*t) + " is deleted");
    };
    w["DELETE_PED"] = w["DELETE_VEHICLE"] = w["DELETE_OBJECT"] = w["DELETE_ENTITY"];
    w["SET_PED_AS_NO_LONGER_NEEDED"] = [] {
        auto* e = static_cast<Entity*>(pointer(0, "SET_..._AS_NO_LONGER_NEEDED", sizeof(Entity)));
        Thing* t = e ? find(*e) : nullptr;
        if (t && t->exists && !t->released) t->released = true, note("world: " + who(*t) + " is left to the game");
    };
    w["SET_VEHICLE_AS_NO_LONGER_NEEDED"] = w["SET_OBJECT_AS_NO_LONGER_NEEDED"] = w["SET_ENTITY_AS_NO_LONGER_NEEDED"] = w["SET_PED_AS_NO_LONGER_NEEDED"];
    value("HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", [](Thing& t) { Thing* by = find(argEntity(2)); return by && t.hurtBy.count(by->id) ? 1 : 0; });
    w["CLEAR_ENTITY_LAST_DAMAGE_ENTITY"] = [] { if (Thing* t = find(argEntity(0))) t->hurtBy.clear(); };
    w["SET_BLOCKING_OF_NON_TEMPORARY_EVENTS"] = [] { if (Thing* t = find(argEntity(0))) t->blocked = arg(2) != 0; };
    w["SET_CURRENT_PED_WEAPON"] = [] { if (Thing* t = find(argEntity(0))) t->weapon = static_cast<uint32_t>(arg(2)) == 0x5595784F ? 0 : static_cast<uint32_t>(arg(2)); };

    w["TASK_GO_TO_ENTITY"] = [] { if (Thing* t = order(GO_TO, 2)) t->stopAt = asFloat(arg(5)), t->speed = asFloat(arg(6)); };
    w["TASK_FOLLOW_TO_OFFSET_OF_ENTITY"] = [] { if (Thing* t = order(FOLLOW, 2)) t->stopAt = std::max(1.0f, asFloat(arg(8))), t->speed = asFloat(arg(6)); };
    w["TASK_COMBAT_PED"] = [] { order(COMBAT, 2); };
    w["TASK_WANDER_STANDARD"] = [] { order(WANDER); };
    w["TASK_SMART_FLEE_PED"] = w["TASK_FLEE_PED"] = [] { order(FLEE, 2); };
    w["TASK_STAND_STILL"] = [] { order(IDLE); };
    // Seen in the game: he turns with the whole body.
    w["TASK_TURN_PED_TO_FACE_ENTITY"] = [] {
        Thing* t = order(IDLE);
        Thing* to = find(argEntity(2));
        if (t && to) t->heading = std::atan2(-(to->pos.x - t->pos.x), to->pos.y - t->pos.y);
    };
    w["TASK_GO_STRAIGHT_TO_COORD"] = [] { if (Thing* t = order(GO_COORD)) t->place = Vector3{asFloat(arg(2)), asFloat(arg(3)), asFloat(arg(4))}, t->speed = asFloat(arg(5)); };
    w["CLEAR_PED_TASKS"] = w["CLEAR_PED_TASKS_IMMEDIATELY"] = [] { if (Thing* t = find(argEntity(0))) t->task = IDLE; };
    w["TASK_START_SCENARIO_IN_PLACE_HASH"] = [] { order(SCENARIO); };
    value("PED_HAS_USE_SCENARIO_TASK", [](Thing& t) { return t.task == SCENARIO; });
    value("IS_PED_USING_SCENARIO_HASH", [](Thing& t) { return t.task == SCENARIO; });
    value("IS_PED_IN_COMBAT", [](Thing& t) {
        Thing* x = find(argEntity(2));
        return t.health > 0 && t.task == COMBAT && (!x || t.target == x->id);
    });
    // A guess: how these two answer hasn't been seen in the game. "greet" and "antagonize" make them true for 2 s.
    value("GET_IS_PED_RESPONDING_TO_POSITIVE_INTERACTION", [](Thing& t) { return t.reply > 0 && g_now < t.replyEnds; });
    value("GET_IS_PED_RESPONDING_TO_NEGATIVE_INTERACTION", [](Thing& t) { return t.reply < 0 && g_now < t.replyEnds; });
    // VI_IS_PED_AIMING and VI_IS_PED_AIMING_WEAPON: the simulator calls the VI_ natives by their id.
    w["_0x4A3021953243129D"] = w["_0xFD2A24DE2B008690"] = [] { Thing* t = find(argEntity(0)); give<int>(t && t->id == 1 && g_aiming); };
    w["GET_CURRENT_PED_WEAPON"] = [] {
        Thing* t = find(argEntity(0));
        auto* key = static_cast<uint32_t*>(pointer(2, "GET_CURRENT_PED_WEAPON", 16));
        if (key) *key = t && t->weapon ? t->weapon : 0x5595784F;
        give<int>(t && key);
    };
    value("IS_PED_IN_MELEE_COMBAT", [](Thing& t) { return t.task == COMBAT; });
    value("IS_PED_WALKING", [](Thing& t) { return t.task != IDLE && t.task != SCENARIO; });
    value("IS_PED_STILL", [](Thing& t) { return t.task == IDLE || t.task == SCENARIO; });

    auto carOf = [] { Thing* t = find(argEntity(0)); Thing* c = t && t->exists ? byId(t->car) : nullptr; give(c ? c->handle() : Entity{}); };
    w["GET_VEHICLE_PED_IS_USING"] = w["GET_VEHICLE_PED_IS_IN"] = w["GET_VEHICLE_PED_IS_ENTERING"] = carOf;
    value("IS_PED_IN_ANY_VEHICLE", [](Thing& t) { return t.car != 0; });
    value("IS_PED_SITTING_IN_ANY_VEHICLE", [](Thing& t) { return t.car != 0; });
    value("IS_PED_IN_VEHICLE", [](Thing& t) { Thing* c = find(argEntity(2)); return c && t.car == c->id; });
    value("IS_PED_SITTING_IN_VEHICLE", [](Thing& t) { Thing* c = find(argEntity(2)); return c && t.car == c->id; });
    value("IS_VEHICLE_SEAT_FREE", [](Thing& t) { const int s = static_cast<int>(arg(2)); return s >= -1 && s < 3 && seatFree(t.id, s); });
    w["GET_PED_IN_VEHICLE_SEAT"] = [] {
        Thing* c = find(argEntity(0));
        give(Entity{});
        if (c) for (const Thing& t : g_things) if (t.exists && t.kind == PED && t.car == c->id && t.seat == static_cast<int>(arg(2))) give(t.handle());
    };
    w["TASK_ENTER_VEHICLE"] = [] { if (Thing* t = order(ENTER_CAR, 2)) t->seat = static_cast<int>(arg(5)), t->speed = asFloat(arg(6)); };
    w["SET_PED_INTO_VEHICLE"] = w["TASK_WARP_PED_INTO_VEHICLE"] = [] {
        Thing *t = find(argEntity(0)), *c = find(argEntity(2));
        const int seat = static_cast<int>(arg(4));
        if (alive(t) && c && c->exists && seatFree(c->id, seat)) setCar(*t, c->id, seat), t->task = IDLE;
    };
    w["TASK_LEAVE_ANY_VEHICLE"] = w["TASK_LEAVE_VEHICLE"] = [] { if (Thing* t = order(IDLE)) t->car = 0; };

    w["GET_PLAYER_WANTED_LEVEL"] = [] { give(g_wanted); };
    w["CLEAR_PLAYER_WANTED_LEVEL"] = [] { g_wanted = 0; };
    w["VI_RAISE_PLAYER_WANTED_LEVEL"] = [] { g_wanted = std::max(g_wanted, static_cast<int>(arg(2))); };
    w["IS_PLAYER_DEAD"] = [] { give<int>(player().health <= 0); };
    w["GET_MISSION_FLAG"] = [] { give<int>(g_mission); };

    w["HAS_COLLISION_LOADED_AROUND_POSITION"] = w["HAS_COLLISION_LOADED_AROUND_ENTITY"] = [] { give<int>(g_now >= g_groundAt); };
    w["GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD"] = [] {
        auto* z = static_cast<float*>(pointer(2, "GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD", 16));
        auto* n = static_cast<float*>(pointer(3, "GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD", 16));
        give<int>(g_now >= g_groundAt && z && n);
        if (z) *z = g_ground;
        if (n) n[0] = n[1] = 0, n[2] = 1;
    };
    // natives.h passes these a 32-bit name, and model keys are 64 bits.
    w["REQUEST_MODEL"] = w["HAS_MODEL_LOADED"] = [] { warn("REQUEST_MODEL and HAS_MODEL_LOADED don't take a 64-bit model key: leave them out, the spawn calls load the model"); give<int>(1); };
    for (const char* loaded : {"HAS_ANIM_DICT_LOADED", "HAS_ANIM_SET_LOADED", "HAS_NAMED_PTFX_ASSET_LOADED", "HAS_CLIP_SET_LOADED"}) w[loaded] = [] { give<int>(1); };
}

// Checks any native's arguments and how often it is called.
struct Repeat { ULONGLONG last = 0; int run = 0; };
std::map<std::string, Repeat> g_repeats;
std::set<std::string> g_changes;  // what the mod did to the game since the last "mark"

bool changesGame(const std::string& n) {
    for (const char* p : {"SET_", "TASK_", "DELETE_", "CLEAR_", "ADD_", "CREATE_", "REMOVE_", "GIVE_", "PLAY_", "START_", "STOP_", "APPLY_", "VI_SET_", "VI_RAISE_", "FREEZE_"})
        if (n.rfind(p, 0) == 0) return n.find("SHAPE_TEST") == std::string::npos;
    return false;
}

void checkNative(const std::string& name) {
    const Where w = where();
    if (w == KEY || w == NOWHERE) fault(name + " called from " + whereName(w) + ": natives only run in the script loop, a menu function or a job");
    for (size_t i = 0; i < g_args.size(); i++) {
        for (const Thing& t : g_things) {
            const Entity h = t.handle();
            if (g_args[i] != h.a) continue;
            const bool whole = i + 1 < g_args.size() && g_args[i + 1] == h.b;
            if (!whole) { if (name != "DELETE_ENTITY" && name.find("NO_LONGER_NEEDED") == std::string::npos) fault(name + " was given half an entity: an entity is two cells"); }
            else if (!t.exists && name != "DOES_ENTITY_EXIST") warn(name + " was called with an entity that no longer exists: check DOES_ENTITY_EXIST first");
        }
    }
    if (!changesGame(name)) return;
    g_changes.insert(name);
    if (name.rfind("TASK_", 0) == 0) {
        std::string id = name;
        for (size_t i = 0; i < 2 && i < g_args.size(); i++) id += "," + std::to_string(g_args[i]);
        Repeat& r = g_repeats[id];
        if (g_now == r.last) return;
        r.run = g_now - r.last <= 33 ? r.run + 1 : 1, r.last = g_now;
        if (r.run > 30) warn(name + " is given every frame: give an order once, and again only if it didn't take");
    }
}

std::deque<ULONGLONG> g_notices;
void noticed() {
    g_notices.push_back(g_now);
    while (!g_notices.empty() && g_now - g_notices.front() > 5000) g_notices.pop_front();
    if (g_notices.size() > 10) warn("more than 10 notices in 5 seconds");
}

BOOL spawned(Kind kind, uint64_t model, Vector3 pos, float heading, Entity* out, const char* what) {
    if (out) *out = Entity{};
    if (!canWait()) { fault(std::string(what) + " called from " + whereName(where()) + ": it waits, so only the script loop or a job can call it"); return FALSE; }
    if (!checkModel(model, what)) return FALSE;
    checkHeading(heading, what);
    if (!std::isfinite(pos.x + pos.y + pos.z) || std::fabs(pos.x) > 20000 || std::fabs(pos.y) > 20000)
        fault(std::string(what) + " was given a place that isn't on the map: is it reading memory that is gone?");
    for (int i = 0; i < 6; i++) vendor_scriptWait(0);
    if (g_now < g_groundAt) warn(std::string(what) + " ran before the ground had loaded: in the game it would stay in the air");
    Thing& t = make(kind, model, pos, heading, true);
    g_changes.insert(what);
    note("world: " + who(t) + " created " + std::to_string(static_cast<int>(dist(pos, player().pos))) + " m from the player");
    int n = 0;
    for (const Thing& x : g_things) n += x.mine && x.exists && !x.released;
    if (n > 20) fault("the mod has more than 20 things in the world at once: is it creating them every frame?");
    if (out) *out = t.handle();
    return TRUE;
}

// ---------- The stand-in Kerosene ----------

enum RowKind { ACTION, TOGGLE, INT, FLOAT, LIST, LINK, INFO, HEADER, TEXT, HOTKEY };
struct Row {
    uint32_t menu = 0;
    std::string label, help;
    RowKind kind = ACTION;
    double value = 0, low = 0, high = 0, step = 1;
    std::vector<std::string> options;
    void* fn = nullptr;
    void* user = nullptr;
    bool gone = false, visible = true;
};
struct Hotkey { std::string id, name; uint32_t key = 0, flags = 0; KeroHotkeyFn fn = nullptr; void* user = nullptr; bool on = true; };
struct Sub { uint32_t type; KeroEventFn fn; void* user; bool on = true; };
struct Job { KeroJobFn fn; void* user; };
struct Hud { KeroHudDescV1 desc; bool visible = true, gone = false; };

std::vector<std::string> g_menus;
std::vector<Row> g_rows;
std::vector<Hotkey> g_hotkeys;
std::vector<Sub> g_subs;
std::vector<Hud> g_huds;
std::deque<Job> g_jobs;
KeroTickFn g_tickFn = nullptr;
void* g_tickUser = nullptr;
bool g_addonOn = false, g_drawing = false;
std::string g_dataDir;
int g_pressedKey = 0;

// Runs one of the mod's functions as Kerosene does: on its own fiber, where waiting isn't allowed.
template <typename F> void callback(F f, Where w = MENU) {
    const Where before = g_callback;
    g_callback = w;
    f();
    g_callback = before;
}
void jobWorker() {
    for (;;) {
        if (!g_jobs.empty()) {
            const Job j = g_jobs.front();
            g_jobs.pop_front();
            j.fn(j.user);
        }
        vendor_scriptWait(0);
    }
}
void sendEvent(uint32_t type, const void* data, uint32_t size) {
    const KeroEventV1 e = {sizeof e, type, g_now / 1000.0, data, size};
    for (size_t i = 0; i < g_subs.size(); i++)
        if (g_subs[i].on && g_subs[i].type == type) callback([&] { g_subs[i].fn(g_subs[i].user, &e); });
}

const std::set<int>& takenKeys() {
    static std::set<int> k;
    if (k.empty()) {
        for (int i = VK_F1; i <= VK_F12; i++) k.insert(i);
        for (char c : std::string("WASDQERFGHCVXNIJKL")) k.insert(c);
        for (int c : {VK_INSERT, VK_OEM_3, VK_TAB, VK_SPACE, VK_SHIFT, VK_CONTROL, VK_MENU, VK_CAPITAL, VK_ESCAPE, VK_RETURN, VK_BACK, VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT}) k.insert(c);
    }
    return k;
}
std::string keyName(int vk) {
    if (vk >= VK_F1 && vk <= VK_F24) return "F" + std::to_string(vk - VK_F1 + 1);
    if (vk > 32 && vk < 127 && isalnum(vk)) return std::string(1, static_cast<char>(vk));
    return vk ? "key " + std::to_string(vk) : "";
}
// A text that names a key goes wrong as soon as the user changes the key.
void checkText(const char* text, const char* where_) {
    if (!text) return;
    std::string low;
    for (const char* p = text; *p; p++) low += static_cast<char>(tolower(static_cast<unsigned char>(*p)));
    for (const char* word : {"press ", "pulsa ", "tecla ", "key "}) {
        const size_t at = low.find(word);
        if (at == std::string::npos) continue;
        const char* k = text + at + strlen(word);
        const bool f = (*k == 'F') && isdigit(static_cast<unsigned char>(k[1]));
        const bool letter = isupper(static_cast<unsigned char>(*k)) && !isalnum(static_cast<unsigned char>(k[1])) && !(static_cast<unsigned char>(k[1]) & 0x80);
        if (f || letter) warn(std::string("a fixed key is written in ") + where_ + " (\"" + text + "\"): the user can change it, read its name with hotkey_get_info");
    }
}

Row* row(KeroItem i) { return i >= 1 && i <= g_rows.size() && !g_rows[i - 1].gone ? &g_rows[i - 1] : nullptr; }
KeroItem addRow(KeroMenu menu, const char* label, const char* help, RowKind kind, double value, double low, double high, double step, void* fn, void* user) {
    if (!menu || menu > g_menus.size()) { fault(std::string("the row \"") + (label ? label : "") + "\" is on a page that doesn't exist"); return 0; }
    Row r;
    r.menu = menu, r.label = label ? label : "", r.help = help ? help : "", r.kind = kind, r.value = value, r.low = low, r.high = high, r.step = step, r.fn = fn, r.user = user;
    checkText(label, "a row"), checkText(help, "a row's help");
    if (kind != HEADER && kind != LINK && r.help.empty()) warn("the row \"" + r.label + "\" has no help line");
    if ((kind == INT || kind == FLOAT) && (low >= high || value < low || value > high || step <= 0)) fault("the row \"" + r.label + "\" has a wrong range or starting value");
    for (const Row& x : g_rows) if (!x.gone && x.menu == menu && x.label == r.label && kind != HEADER) warn("two rows of a page are called \"" + r.label + "\": saved values would mix");
    g_rows.push_back(r);
    return static_cast<KeroItem>(g_rows.size());
}

#define K(ret) static ret KEROSENE_CALL
K(int32_t) k_register_tick(void*, KeroTickFn fn, void* user) { g_tickFn = fn, g_tickUser = user; return 0; }
K(int32_t) k_post_job(void*, const char* label, KeroJobFn fn, void* user) {
    if (g_jobs.size() >= 8) { warn("more than 8 jobs waiting: post_job said KEROSENE_QUEUE_FULL"); return KEROSENE_QUEUE_FULL; }
    // The mod's stack is gone when the job runs.
    MEMORY_BASIC_INFORMATION m, here;
    int local = 0;
    if (user && VirtualQuery(user, &m, sizeof m) && VirtualQuery(&local, &here, sizeof here) && m.AllocationBase == here.AllocationBase)
        fault(std::string("the job \"") + (label ? label : "") + "\" gets a pointer to a local variable, which is gone when the job runs");
    g_jobs.push_back({fn, user});
    return 0;
}
K(KeroMenu) k_menu_create(void*, const char* title) { g_menus.push_back(title ? title : ""); note("kerosene: page \"" + g_menus.back() + "\""); return static_cast<KeroMenu>(g_menus.size()); }
K(KeroItem) k_add_action(void*, KeroMenu m, const char* l, const char* d, KeroActionFn fn, void* u) { return addRow(m, l, d, ACTION, 0, 0, 0, 0, reinterpret_cast<void*>(fn), u); }
K(KeroItem) k_add_toggle(void*, KeroMenu m, const char* l, const char* d, int32_t v, KeroToggleFn fn, void* u) { return addRow(m, l, d, TOGGLE, v, 0, 1, 1, reinterpret_cast<void*>(fn), u); }
K(KeroItem) k_add_int(void*, KeroMenu m, const char* l, const char* d, int32_t v, int32_t lo, int32_t hi, int32_t st, const char*, KeroIntFn fn, void* u) { return addRow(m, l, d, INT, v, lo, hi, st, reinterpret_cast<void*>(fn), u); }
K(KeroItem) k_add_float(void*, KeroMenu m, const char* l, const char* d, float v, float lo, float hi, float st, const char*, KeroFloatFn fn, void* u) { return addRow(m, l, d, FLOAT, v, lo, hi, st, reinterpret_cast<void*>(fn), u); }
K(KeroItem) k_add_list(void*, KeroMenu m, const char* l, const char* d, const char* const* o, uint32_t n, int32_t v, KeroIntFn fn, void* u) {
    const KeroItem i = addRow(m, l, d, LIST, v, 0, n ? n - 1 : 0, 1, reinterpret_cast<void*>(fn), u);
    if (i) for (uint32_t k = 0; k < n; k++) g_rows[i - 1].options.push_back(o[k]);
    return i;
}
K(KeroItem) k_add_link(void*, KeroMenu m, const char* l, const char* d, KeroMenu) { return addRow(m, l, d, LINK, 0, 0, 0, 0, nullptr, nullptr); }
K(KeroItem) k_add_info(void*, KeroMenu m, const char* l, const char* d, KeroTextFn fn, void* u) { return addRow(m, l, d, INFO, 0, 0, 0, 0, reinterpret_cast<void*>(fn), u); }
K(KeroItem) k_add_header(void*, KeroMenu m, const char* l) { return addRow(m, l, "", HEADER, 0, 0, 0, 0, nullptr, nullptr); }
K(KeroItem) k_add_text_input(void*, KeroMenu m, const char* l, const char* d, const char*, const char*, KeroStringFn fn, void* u) { return addRow(m, l, d, TEXT, 0, 0, 0, 0, reinterpret_cast<void*>(fn), u); }
int32_t setRow(KeroItem i, double v) { Row* r = row(i); if (!r) return KEROSENE_BAD_HANDLE; r->value = r->kind == TOGGLE ? (v != 0) : std::min(r->high, std::max(r->low, v)); return 0; }
K(int32_t) k_item_set_toggle(void*, KeroItem i, int32_t v) { return setRow(i, v); }
K(int32_t) k_item_set_int(void*, KeroItem i, int32_t v) { return setRow(i, v); }
K(int32_t) k_item_set_float(void*, KeroItem i, float v) { return setRow(i, v); }
K(int32_t) k_item_set_list(void*, KeroItem i, int32_t v) { return setRow(i, v); }
K(int32_t) k_item_set_label(void*, KeroItem i, const char* l) { Row* r = row(i); if (!r) return KEROSENE_BAD_HANDLE; r->label = l ? l : ""; return 0; }
K(int32_t) k_item_set_visible(void*, KeroItem i, int32_t v) { Row* r = row(i); if (!r) return KEROSENE_BAD_HANDLE; r->visible = v != 0; return 0; }
K(int32_t) k_item_remove(void*, KeroItem i) { Row* r = row(i); if (!r) return KEROSENE_BAD_HANDLE; r->gone = true; return 0; }
K(int32_t) k_menu_clear(void*, KeroMenu m) { for (Row& r : g_rows) if (r.menu == m) r.gone = true; return 0; }
K(void) k_notify(void*, const char* t) { note(std::string("toast: ") + (t ? t : "")); noticed(); }
K(void) k_log(void*, int32_t, const char* t) { note(std::string("log: ") + (t ? t : "")); }
K(int32_t) k_subscribe(void*, uint32_t type, KeroEventFn fn, void* u) { g_subs.push_back({type, fn, u}); return static_cast<int32_t>(g_subs.size()); }
K(int32_t) k_unsubscribe(void*, int32_t h) { if (h < 1 || h > static_cast<int32_t>(g_subs.size())) return KEROSENE_BAD_HANDLE; g_subs[h - 1].on = false; return 0; }
K(int32_t) k_get_data_dir(void*, char* out, uint32_t cap) { if (g_dataDir.size() + 1 > cap) return KEROSENE_LIMIT; memcpy(out, g_dataDir.c_str(), g_dataDir.size() + 1); return 0; }
K(int32_t) k_spawn_ped(void*, uint64_t m, float x, float y, float z, float h, uint64_t out[2]) {
    if (where() != JOB) { fault("Kerosene's spawn_ped called outside a job: it answers KEROSENE_NOT_IN_JOB"); return KEROSENE_NOT_IN_JOB; }
    Entity e; if (!spawned(PED, m, Vector3{x, y, z}, h, &e, "spawn_ped")) return KEROSENE_ERROR; out[0] = e.a, out[1] = e.b; return 0;
}
K(int32_t) k_spawn_vehicle(void*, uint64_t m, float x, float y, float z, float h, uint64_t out[2]) {
    if (where() != JOB) { fault("Kerosene's spawn_vehicle called outside a job: it answers KEROSENE_NOT_IN_JOB"); return KEROSENE_NOT_IN_JOB; }
    Entity e; if (!spawned(VEHICLE, m, Vector3{x, y, z}, h, &e, "spawn_vehicle")) return KEROSENE_ERROR; out[0] = e.a, out[1] = e.b; return 0;
}
K(int32_t) k_spawn_object(void*, uint64_t m, float x, float y, float z, float h, uint64_t out[2]) {
    if (where() != JOB) { fault("Kerosene's spawn_object called outside a job: it answers KEROSENE_NOT_IN_JOB"); return KEROSENE_NOT_IN_JOB; }
    Entity e; if (!spawned(OBJECT, m, Vector3{x, y, z}, h, &e, "spawn_object")) return KEROSENE_ERROR; out[0] = e.a, out[1] = e.b; return 0;
}
K(int32_t) k_delete_spawned(void*, const uint64_t h[2]) {
    Entity e; e.a = h[0], e.b = h[1];
    Thing* t = find(e);
    if (!t || !t->exists) return KEROSENE_BAD_HANDLE;
    t->exists = false; note("world: " + who(*t) + " is deleted"); return 0;
}
// Not the game's hash (tools/model_key.py has it): any 64-bit key does here.
K(uint64_t) k_model_key(void*, const char* n) { uint64_t h = 0xCBF29CE484222325ull; for (; n && *n; n++) h = (h ^ static_cast<unsigned char>(*n)) * 0x100000001B3ull; return h | (1ull << 62); }
K(int32_t) k_get_player_position(void*, float out[4]) { out[0] = player().pos.x, out[1] = player().pos.y, out[2] = player().pos.z, out[3] = player().heading; return 0; }
K(KeroHud) k_hud_create(void*, const KeroHudDescV1* d) { if (!d || !d->id || !d->draw) { fault("hud_create with a description that is missing its id or its draw function"); return 0; } g_huds.push_back({*d}); return static_cast<KeroHud>(g_huds.size()); }
K(int32_t) k_hud_remove(void*, KeroHud h) { if (h < 1 || h > g_huds.size()) return KEROSENE_BAD_HANDLE; g_huds[h - 1].gone = true; return 0; }
K(int32_t) k_hud_set_visible(void*, KeroHud h, int32_t v) { if (h < 1 || h > g_huds.size()) return KEROSENE_BAD_HANDLE; g_huds[h - 1].visible = v != 0; return 0; }
K(void) k_draw_text(void*, float, float, const char* t, float, uint32_t, uint32_t) { if (g_drawing) note(std::string("text: ") + (t ? t : "")); else warn("draw_text called outside the widget's draw function: it draws nothing"); }
K(void) k_draw_text_ex(void*, float, float, const char* t, const KeroTextStyleV1*) { if (g_drawing) note(std::string("text: ") + (t ? t : "")); }
K(float) k_measure_text(void*, const char* t, const KeroTextStyleV1*, float* h) { if (h) *h = 24; return t ? 12.0f * strlen(t) : 0; }
K(int32_t) k_world_to_screen(void*, const float[3], float out[2]) { out[0] = 960, out[1] = 540; return 0; }
K(KeroHotkey) k_register_hotkey(void*, const KeroHotkeyDescV1* d) {
    if (!d || !d->id || !d->name) { fault("register_hotkey without an id or a name"); return 0; }
    Hotkey h;
    h.id = d->id, h.name = d->name, h.key = d->key, h.flags = d->flags, h.fn = d->callback, h.user = d->user;
    checkText(d->description, "a hotkey's help");
    if (!d->mods && takenKeys().count(static_cast<int>(d->key))) { fault("the key " + keyName(d->key) + " is taken: \"" + h.name + "\" would start with no key"); h.key = 0; }
    g_hotkeys.push_back(h);
    return static_cast<KeroHotkey>(g_hotkeys.size());
}
K(KeroItem) k_add_hotkey_row(void*, KeroMenu m, KeroHotkey h) { return h < 1 || h > g_hotkeys.size() ? 0 : addRow(m, g_hotkeys[h - 1].name.c_str(), "hotkey", HOTKEY, 0, 0, 0, 0, nullptr, nullptr); }
K(int32_t) k_hotkey_get_info(void*, KeroHotkey h, KeroHotkeyInfoV1* out) {
    if (h < 1 || h > g_hotkeys.size()) return KEROSENE_BAD_HANDLE;
    const uint32_t size = out->size;
    memset(out, 0, sizeof *out);
    out->size = size, out->key = g_hotkeys[h - 1].key, out->enabled = g_hotkeys[h - 1].on;
    snprintf(out->key_text, sizeof out->key_text, "%s", keyName(out->key).c_str());
    return 0;
}
K(int32_t) k_hotkey_set_enabled(void*, KeroHotkey h, int32_t v) { if (h < 1 || h > g_hotkeys.size()) return KEROSENE_BAD_HANDLE; g_hotkeys[h - 1].on = v != 0; return 0; }
K(uint32_t) k_hotkey_state(void*, KeroHotkey h) { return h >= 1 && h <= g_hotkeys.size() && g_pressedKey && static_cast<int>(g_hotkeys[h - 1].key) == g_pressedKey ? KEROSENE_INPUT_DOWN | KEROSENE_INPUT_PRESSED : 0; }
K(uint32_t) k_key_state(void*, uint32_t vk) { return g_pressedKey && static_cast<int>(vk) == g_pressedKey ? KEROSENE_INPUT_DOWN | KEROSENE_INPUT_PRESSED : 0; }
K(int32_t) k_has_feature(void*, const char*, char* why, uint32_t cap) { if (why && cap) *why = 0; return KEROSENE_FEATURE_YES; }
#undef K

// Every other function of Kerosene's table: it does nothing, and the transcript says it was called. kero_names.inc is
// made from kerosene_addon.h by tools/build.py: {name, what the function returns}.
struct KeroName { const char* name; uint64_t gives; };
const KeroName kKeroNames[] = {
#include "kero_names.inc"
};
constexpr size_t kKeroCount = sizeof(kKeroNames) / sizeof(kKeroNames[0]);
template <size_t N> uint64_t KEROSENE_CALL keroStub() { note(std::string("kerosene ") + kKeroNames[N].name); return kKeroNames[N].gives; }
template <size_t... N> void fillStubs(void** table, std::index_sequence<N...>) { ((table[N] = reinterpret_cast<void*>(&keroStub<N>)), ...); }

KeroseneApiV1 g_api;
void fillApi() {
    memset(&g_api, 0, sizeof g_api);
    static_assert(offsetof(KeroseneApiV1, register_tick) + kKeroCount * sizeof(void*) == sizeof(KeroseneApiV1), "kero_names.inc doesn't match kerosene_addon.h");
    fillStubs(reinterpret_cast<void**>(reinterpret_cast<char*>(&g_api) + offsetof(KeroseneApiV1, register_tick)), std::make_index_sequence<kKeroCount>{});
    g_api.size = sizeof g_api, g_api.abi_major = KEROSENE_ADDON_ABI_MAJOR, g_api.abi_minor = KEROSENE_ADDON_ABI_MINOR;
    g_api.kerosene_minor = 15, g_api.kerosene_version = "0.15.0-fakegame", g_api.game_build = 1794606036u, g_api.context = &g_api;
#define S(f) g_api.f = k_##f
    S(register_tick); S(post_job); S(menu_create); S(add_action); S(add_toggle); S(add_int); S(add_float); S(add_list); S(add_link); S(add_info); S(add_header);
    S(add_text_input); S(item_set_toggle); S(item_set_int); S(item_set_float); S(item_set_list); S(item_set_label); S(item_set_visible); S(item_remove); S(menu_clear);
    S(notify); S(log); S(subscribe); S(unsubscribe); S(get_data_dir); S(spawn_ped); S(spawn_vehicle); S(spawn_object); S(delete_spawned); S(model_key);
    S(get_player_position); S(hud_create); S(hud_remove); S(hud_set_visible); S(draw_text); S(draw_text_ex); S(measure_text); S(world_to_screen);
    S(register_hotkey); S(add_hotkey_row); S(hotkey_get_info); S(hotkey_set_enabled); S(hotkey_state); S(key_state); S(has_feature);
#undef S
}

// ---------- The mod ----------

HMODULE g_mod = nullptr;
std::string g_path;

// The mod's clock is the simulated one, and its Sleep is a fault.
ULONGLONG WINAPI fakeTick64() { return 1000000 + g_now; }
DWORD WINAPI fakeTick() { return static_cast<DWORD>(1000000 + g_now); }
BOOL WINAPI fakeCounter(LARGE_INTEGER* out) { LARGE_INTEGER f; QueryPerformanceFrequency(&f); out->QuadPart = static_cast<LONGLONG>((1000000 + g_now) * (f.QuadPart / 1000.0)); return TRUE; }
void WINAPI fakeSleep(DWORD) { fault("Sleep called: it stops the game. Use WAIT"); }
DWORD g_gameThread = 0;
void (WINAPI* g_realSleep)(DWORD) = nullptr;
void WINAPI sleepOnlyOffThread(DWORD ms) { if (GetCurrentThreadId() == g_gameThread) fakeSleep(ms); else g_realSleep(ms); }

void patchImports(HMODULE m) {
    auto base = reinterpret_cast<char*>(m);
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const DWORD at = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    if (!at) return;
    for (auto d = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + at); d->Name; d++) {
        if (!d->OriginalFirstThunk) continue;
        auto names = reinterpret_cast<IMAGE_THUNK_DATA*>(base + d->OriginalFirstThunk);
        auto slots = reinterpret_cast<IMAGE_THUNK_DATA*>(base + d->FirstThunk);
        for (; names->u1.AddressOfData; names++, slots++) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            const char* n = reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData)->Name;
            void* to = !strcmp(n, "GetTickCount64") ? reinterpret_cast<void*>(fakeTick64) : !strcmp(n, "GetTickCount") ? reinterpret_cast<void*>(fakeTick)
                     : !strcmp(n, "QueryPerformanceCounter") ? reinterpret_cast<void*>(fakeCounter) : !strcmp(n, "Sleep") ? reinterpret_cast<void*>(sleepOnlyOffThread) : nullptr;
            if (!to) continue;
            DWORD was;
            if (VirtualProtect(slots, sizeof *slots, PAGE_READWRITE, &was)) {
                slots->u1.Function = reinterpret_cast<ULONG_PTR>(to);
                VirtualProtect(slots, sizeof *slots, was, &was);
            }
        }
    }
}

std::vector<ULONGLONG> g_times;  // when each line of the transcript was written
volatile LONG g_beat = 0;  // one per tick: play.exe's watchdog looks at it

void tick() {
    InterlockedIncrement(&g_beat);
    if (g_addonOn && g_tickFn) callback([] { g_tickFn(g_tickUser, 0.033); });
    sim_tick();
    worldTick();
    g_times.resize(g_lines.size(), g_now - 33);
    if (g_addonOn && (g_now / 33) % 30 == 0)
        for (size_t i = 0; i < g_huds.size(); i++) {
            if (g_huds[i].gone || !g_huds[i].visible) continue;
            KeroHudFrameV1 f = {};
            f.size = sizeof f, f.hud = static_cast<KeroHud>(i + 1), f.width = g_huds[i].desc.width, f.height = g_huds[i].desc.height, f.scale = 1, f.window_width = 1920, f.window_height = 1080, f.time = g_now / 1000.0, f.dt = 1;
            g_drawing = true;
            callback([&] { g_huds[i].desc.draw(g_huds[i].desc.user, &f); });
            g_drawing = false;
        }
}
void run(double seconds) { for (int i = static_cast<int>(seconds * 1000 / 33) + 1; i > 0; i--) tick(); }

void clearAddon() { g_tickFn = nullptr, g_menus.clear(), g_rows.clear(), g_hotkeys.clear(), g_subs.clear(), g_huds.clear(), g_jobs.clear(); }
bool addonOn() {
    if (g_addonOn) return true;
    auto info = reinterpret_cast<KeroseneAddonInfoFn>(reinterpret_cast<void*>(GetProcAddress(g_mod, "kerosene_addon_info")));
    auto init = reinterpret_cast<KeroseneAddonInitFn>(reinterpret_cast<void*>(GetProcAddress(g_mod, "kerosene_addon_init")));
    if (!info || !init) { fault("the mod doesn't export kerosene_addon_info and kerosene_addon_init: Kerosene wouldn't list it"); return false; }
    KeroseneAddonInfoV1 i = {};
    i.size = sizeof i;
    int32_t a = -1, b = -1;
    callback([&] { a = info(&i); });
    if (a != KEROSENE_OK) { fault("kerosene_addon_info returned " + std::to_string(a)); return false; }
    if (!i.id[0] || !i.name[0]) fault("kerosene_addon_info leaves the id or the name empty");
    clearAddon();
    g_addonOn = true;
    callback([&] { b = init(&g_api); });
    if (b != KEROSENE_OK) { fault("kerosene_addon_init returned " + std::to_string(b)); g_addonOn = false; return false; }
    if (g_menus.empty()) fault("kerosene_addon_init makes no page: the mod wouldn't show under Addons");
    note(std::string("kerosene: addon ") + i.id + " " + i.version + " loaded, " + std::to_string(g_menus.size()) + " page(s)");
    return true;
}
void addonOff() {
    if (!g_addonOn) return;
    auto off = reinterpret_cast<KeroseneAddonShutdownFn>(reinterpret_cast<void*>(GetProcAddress(g_mod, "kerosene_addon_shutdown")));
    if (off) callback([&] { off(); });
    g_addonOn = false;
    clearAddon();
}
bool loadMod() {
    g_mod = LoadLibraryA(g_path.c_str());
    if (!g_mod) { note("FAULT: the mod didn't load (Windows error " + std::to_string(GetLastError()) + ")"); g_faults++; return false; }
    patchImports(g_mod);
    return true;
}

// What ViceHook does on Insert: the unload handlers, DllMain's detach, and the mod again from the start. Kerosene does
// NOT call kerosene_addon_shutdown here (docs/KEROSENE-ADDONS.md): a mod that only cleans up there leaves things behind.
void reloadMod() {
    callback([] { for (auto u : g_unloads) u(); }, UNLOAD);
    const bool addon = g_addonOn;
    g_addonOn = false;
    g_unloads.clear(), clearAddon();
    for (Script* s : g_scripts) if (s->module == g_mod || s->main == jobWorker) s->done = true;  // a job halfway dies with the mod
    for (size_t i = 0; i < g_pages.size();) if (g_pages[i].module == g_mod) g_pages.erase(g_pages.begin() + i); else i++;
    FreeLibrary(g_mod);
    for (auto& k : g_keys)
        if (k) fault("the mod leaves its key handler behind on a reload: keyboardHandlerUnregister in DLL_PROCESS_DETACH"), k = nullptr;
    note("vicehook: the mod is reloaded");
    scriptRegister(nullptr, jobWorker);
    if (!loadMod()) return;
    run(0.1);
    if (addon) addonOn();
}

bool matches(const Row& r, const std::string& name) { return !r.gone && (_stricmp(r.label.c_str(), name.c_str()) == 0); }
void useRow(Row& r, double v) {
    const double before = r.value;
    if (r.kind != ACTION) r.value = r.kind == TOGGLE ? (v != 0) : v;
    char shown[96];
    snprintf(shown, sizeof shown, r.kind == ACTION ? "" : " = %g", r.value);
    note("row \"" + r.label + "\"" + shown);
    if (!r.fn || (r.kind != ACTION && r.value == before)) return;
    void* const fn = r.fn;
    void* const user = r.user;
    const double now = r.value;
    const RowKind kind = r.kind;
    callback([&] {
        if (kind == ACTION) reinterpret_cast<KeroActionFn>(fn)(user);
        else if (kind == TOGGLE) reinterpret_cast<KeroToggleFn>(fn)(user, static_cast<int32_t>(now));
        else if (kind == INT || kind == LIST) reinterpret_cast<KeroIntFn>(fn)(user, static_cast<int32_t>(now));
        else if (kind == FLOAT) reinterpret_cast<KeroFloatFn>(fn)(user, static_cast<float>(now));
    });
}
void readInfo() {
    for (size_t i = 0; i < g_rows.size(); i++)
        if (!g_rows[i].gone && g_rows[i].kind == INFO && g_rows[i].fn) {
            char text[KEROSENE_MAX_TEXT] = "";
            callback([&] { reinterpret_cast<KeroTextFn>(g_rows[i].fn)(g_rows[i].user, text, sizeof text); });
            note("info \"" + g_rows[i].label + "\": " + text);
        }
}
void pressKey(int vk) {
    note("key " + keyName(vk));
    g_pressedKey = vk;
    if (g_addonOn)
        for (size_t i = 0; i < g_hotkeys.size(); i++) {
            const Hotkey h = g_hotkeys[i];
            if (!h.on || !h.fn || static_cast<int>(h.key) != vk) continue;
            if ((h.flags & KEROSENE_HOTKEY_ON_FOOT && player().car) || (h.flags & KEROSENE_HOTKEY_IN_VEHICLE && !player().car)) continue;
            callback([&] { h.fn(h.user, static_cast<KeroHotkey>(i + 1), KEROSENE_HOTKEY_DOWN); });
        }
    for (auto k : g_keys) if (k) callback([&] { k(static_cast<DWORD>(vk), 1, 0, FALSE, FALSE, FALSE, FALSE); }, KEY);
    tick();
    g_pressedKey = 0;
    for (auto k : g_keys) if (k) callback([&] { k(static_cast<DWORD>(vk), 1, 0, FALSE, FALSE, TRUE, TRUE); }, KEY);
}

int mine(Kind k) { int n = 0; for (const Thing& t : g_things) n += t.exists && t.mine && !t.released && t.kind == k; return n; }
Thing* nearestMine() {
    Thing* best = nullptr;
    for (Thing& t : g_things)
        if (t.exists && t.mine && t.kind == PED && (!best || dist(t.pos, player().pos) < dist(best->pos, player().pos))) best = &t;
    return best;
}
std::string leftovers() {
    std::string s;
    auto add = [&](int n, const char* what) { if (n) s += (s.empty() ? "" : ", ") + std::to_string(n) + " " + what; };
    add(mine(PED), "characters"), add(mine(VEHICLE), "cars"), add(mine(OBJECT), "objects"), add(static_cast<int>(g_markers.size()), "map markers");
    add(static_cast<int>(g_sounds.size()), "sounds"), add(g_objective, "objective on screen"), add(static_cast<int>(g_labels.size()), "changed game texts");
    return s;
}

// ---------- The automatic tests: any mod, with nothing written for it ----------

void everythingOn() {
    for (size_t i = 0; i < g_rows.size(); i++) if (!g_rows[i].gone && g_rows[i].kind == TOGGLE) useRow(g_rows[i], 1), run(1);
    for (size_t i = 0; i < g_rows.size(); i++) if (!g_rows[i].gone && g_rows[i].kind == ACTION) useRow(g_rows[i], 0), run(1);
}
bool autoTest(const std::string& what) {
    if (what == "idle") {
        g_changes.clear();
        run(15);
        readInfo();
        std::string s;
        for (const std::string& c : g_changes) s += (s.empty() ? "" : ", ") + c;
        if (!s.empty()) fault("the mod changes the game with nothing turned on: " + s);
    } else if (what == "rows") {
        for (size_t i = 0; i < g_rows.size(); i++) {
            if (g_rows[i].gone) continue;
            const RowKind k = g_rows[i].kind;
            if (k == ACTION) useRow(g_rows[i], 0), run(2);
            if (k == TOGGLE) useRow(g_rows[i], !g_rows[i].value), run(3);
            if (k == INT || k == FLOAT) for (double v : {g_rows[i].low, g_rows[i].high}) useRow(g_rows[i], v), run(3);
            if (k == LIST) for (size_t o = 0; i < g_rows.size() && o < g_rows[i].options.size(); o++) useRow(g_rows[i], static_cast<double>(o)), run(1);
        }
        for (size_t i = 0; i < g_hotkeys.size(); i++) if (g_hotkeys[i].key) pressKey(g_hotkeys[i].key), run(2);
        readInfo();
        run(20);
    } else if (what == "effects-off" || what == "mod-off" || what == "reload") {
        everythingOn();
        run(6);
        note("--- " + what);
        if (what == "effects-off") sendEvent(KEROSENE_EVENT_EFFECTS_OFF);
        if (what == "mod-off") addonOff();
        if (what == "reload") reloadMod();
        g_changes.clear();
        run(8);
        const std::string left = leftovers();
        if (!left.empty()) fault("after \"" + what + "\" the mod leaves behind: " + left);
    } else if (what == "life") {  // what happens to a player while everything is on
        everythingOn();
        run(3);
        Thing& car = make(VEHICLE, 0x7000000000000001ull, player().pos, 0, false);
        player().car = car.id, player().seat = -1;
        run(6);
        player().car = 0;
        run(3);
        if (Thing* t = nearestMine()) t->exists = false, note("world: the game takes away " + who(*t));
        run(3);
        player().pos.x += 2000, g_groundAt = g_now + 1500;
        run(6);
        hurt(player(), 9999, 0);
        sendEvent(KEROSENE_EVENT_PLAYER_DIED);
        run(5);
        player().health = player().maxHealth, player().pos.x -= 1000, g_groundAt = g_now + 1500;
        sendEvent(KEROSENE_EVENT_PLAYER_SPAWNED);
        run(6);
    } else if (what == "vicehook") {  // the mod without Kerosene: its page in ViceHook's own menu
        addonOff();
        run(1);
        const size_t pages = g_pages.size();
        for (size_t p = 0; p < pages; p++)
            for (size_t i = 0; i < g_pages[p].items.size(); i++) {
                const std::string path = g_pages[p].title + "/" + g_pages[p].items[i].label;
                callback([&] { sim_select(path.c_str()); });
                run(2);
            }
        run(10);
    } else return false;
    return true;
}

// ---------- One line of a test ----------

std::vector<std::string> words(const char* line) {
    std::vector<std::string> out;
    for (const char* p = line; *p;) {
        while (isspace(static_cast<unsigned char>(*p))) p++;
        if (!*p) break;
        std::string w;
        if (*p == '"') {
            for (p++; *p && *p != '"'; p++) w += *p;
            if (*p) p++;
        } else
            while (*p && !isspace(static_cast<unsigned char>(*p))) w += *p++;
        out.push_back(w);
    }
    return out;
}
size_t g_mark = 0;
std::string g_error;

int failed(const std::string& why) { g_error = why; return 1; }
int command(const char* line) {
    const auto w = words(line);
    if (w.empty() || w[0][0] == '#') return 0;
    const std::string& c = w[0];
    const std::string a = w.size() > 1 ? w[1] : "";
    const double n = atof(a.c_str());
    Thing* const his = nearestMine();
    if (c == "wait") run(n);
    else if (c == "auto") { if (!autoTest(a)) return 2; }
    else if (c == "row") {
        for (size_t i = 0; i < g_rows.size(); i++) {
            Row& r = g_rows[i];
            if (!matches(r, a)) continue;
            double v = r.kind == TOGGLE ? !r.value : r.value;
            if (w.size() > 2) {
                v = w[2] == "on" ? 1 : w[2] == "off" ? 0 : atof(w[2].c_str());
                for (size_t o = 0; o < r.options.size(); o++) if (!_stricmp(r.options[o].c_str(), w[2].c_str())) v = static_cast<double>(o);
            }
            if ((r.kind == INT || r.kind == FLOAT) && (v < r.low || v > r.high)) return failed("the row \"" + a + "\" doesn't allow " + w[2]);
            useRow(r, v);
            tick();
            return 0;
        }
        return failed("the mod has no row \"" + a + "\"");
    } else if (c == "key") pressKey(a.size() == 1 ? toupper(static_cast<unsigned char>(a[0])) : toupper(a[0]) == 'F' ? VK_F1 + atoi(a.c_str() + 1) - 1 : static_cast<int>(strtol(a.c_str(), nullptr, 0)));
    else if (c == "info") readInfo();
    else if (c == "effects-off") sendEvent(KEROSENE_EVENT_EFFECTS_OFF), tick();
    else if (c == "mod-off") addonOff(), tick();
    else if (c == "mod-on") addonOn(), tick();
    else if (c == "no-kerosene") addonOff(), g_mark = g_lines.size();
    else if (c == "menu") { bool ok = false; callback([&] { ok = sim_select(a.c_str()); }); tick(); if (!ok) return failed("there is no ViceHook menu item \"" + a + "\""); }
    else if (c == "reload") reloadMod(), run(0.5);
    else if (c == "walk") { for (int i = static_cast<int>(n / 0.05) + 1; i > 0; i--) { player().pos.y += 0.05f; tick(); } }
    else if (c == "teleport") player().pos.x += static_cast<float>(n), g_groundAt = g_now + 1500, tick();
    else if (c == "ground") g_ground = static_cast<float>(n), player().pos.z = g_ground;
    else if (c == "car") {
        Thing& car = make(VEHICLE, 0x7000000000000001ull, player().pos, 0, false);
        player().car = car.id, player().seat = -1;
        sendEvent(KEROSENE_EVENT_VEHICLE_ENTERED);
        tick();
    } else if (c == "foot") player().car = 0, sendEvent(KEROSENE_EVENT_VEHICLE_EXITED), tick();
    else if (c == "drive") { for (int i = static_cast<int>(n / 0.5) + 1; i > 0; i--) { player().pos.y += 0.5f; if (player().car) byId(player().car)->pos = player().pos; tick(); } }
    else if (c == "die") hurt(player(), 9999, 0), sendEvent(KEROSENE_EVENT_PLAYER_DIED), tick();
    else if (c == "revive") player().health = player().maxHealth, sendEvent(KEROSENE_EVENT_PLAYER_SPAWNED), tick();
    else if (c == "health") player().health = static_cast<int>(n);
    else if (c == "money") g_money = static_cast<int64_t>(n);
    else if (c == "wanted") g_wanted = static_cast<int>(n), sendEvent(KEROSENE_EVENT_WANTED_CHANGED), tick();
    else if (c == "mission") g_mission = a == "on", sendEvent(g_mission ? KEROSENE_EVENT_MISSION_STARTED : KEROSENE_EVENT_MISSION_ENDED), tick();
    else if (c == "stranger") {
        Vector3 p = player().pos;
        p.x += 5;
        Thing& t = make(PED, 0x6000000000000001ull, p, 0, false);
        if (a == "attacks") t.task = COMBAT, t.target = 1;
        if (a == "attacks-him" && his) t.task = COMBAT, t.target = his->id;
        note("world: a stranger appears" + (a.empty() ? "" : " and " + a));
        tick();
    } else if (c == "hit") { if (!his) return failed("there is no character of the mod to hit"); hurt(*his, 10, 1), note("world: the player hits " + who(*his)), tick(); }
    else if (c == "kill") { if (!his) return failed("there is no character of the mod to kill"); hurt(*his, 9999, 1), tick(); }
    else if (c == "lose") { if (!his) return failed("there is no character of the mod"); his->exists = false, note("world: the game takes away " + who(*his)), tick(); }
    else if (c == "aim") {  // at whoever is near: with bare hands, with a gun, or not any more
        g_aiming = a != "off";
        player().weapon = a == "gun" ? 0x63701876 : 0;
        tick();
    } else if (c == "greet" || c == "antagonize") {  // the game's own prompts. Seen in the game: grey for someone told to ignore the world
        if (!his) return failed("there is no character of the mod");
        if (his->blocked || player().weapon || dist(his->pos, player().pos) > 5) return failed("the prompts are grey or don't show");
        his->reply = c == "greet" ? 1 : -1, his->replyEnds = g_now + 2000, note("world: the player answers " + who(*his) + " with " + c), tick();
    } else if (c == "labels") g_labelsOn = a != "off";
    else if (c == "file") {  // a file in the mod's data folder, with the text given
        std::string path = g_dataDir + "\\" + a;
        for (size_t i = g_dataDir.size() + 1; i < path.size(); i++) if (path[i] == '/') path[i] = '\\', CreateDirectoryA(path.substr(0, i).c_str(), nullptr);
        FILE* f = fopen(path.c_str(), "wb");
        if (!f) return failed("can't write " + path);
        if (w.size() > 2) fputs(w[2].c_str(), f);
        fclose(f);
    }
    else if (c == "mark") g_mark = g_lines.size();
    else if (c == "expect" || c == "expect-not") {
        bool found = false;
        for (size_t i = g_mark; i < g_lines.size() && !found; i++) found = g_lines[i].find(a) != std::string::npos;
        if (found != (c == "expect")) return failed(c == "expect" ? "nothing says \"" + a + "\"" : "something says \"" + a + "\"");
    } else if (c == "check") {
        const double want = w.size() > 2 ? atof(w[2].c_str()) : 0;
        double is = 0;
        if (a == "peds") is = mine(PED);
        else if (a == "cars") is = mine(VEHICLE);
        else if (a == "objects") is = mine(OBJECT);
        else if (a == "markers") is = static_cast<double>(g_markers.size());
        else if (a == "sounds") is = static_cast<double>(g_sounds.size());
        else if (a == "objective") is = g_objective;
        else if (a == "labels") is = static_cast<double>(g_labels.size());
        else if (a == "money") is = static_cast<double>(g_money);
        else if (a == "health") is = player().health;
        else if (a == "wanted") is = g_wanted;
        else if (a == "clean") { const std::string left = leftovers(); return left.empty() ? 0 : failed("the mod leaves behind: " + left); }
        else if (a == "near" || a == "far") {
            if (!his) return failed("there is no character of the mod");
            const float d = dist(his->pos, player().pos);
            return (d <= want) == (a == "near") ? 0 : failed("he is " + std::to_string(d) + " m from the player");
        } else if (a == "in-car") return his && player().car && his->car == player().car ? 0 : failed("he isn't in the player's car");
        else if (a == "on-foot") return his && !his->car ? 0 : failed("he isn't on foot");
        else if (a == "doing") return his && w.size() > 2 && w[2] == kTaskNames[his->task] ? 0 : failed(std::string("he is ") + (his ? kTaskNames[his->task] : "not there"));
        else if (a == "row") {
            for (const Row& r : g_rows) if (matches(r, w.size() > 2 ? w[2] : "")) { const double v = w.size() > 3 ? (w[3] == "on" ? 1 : w[3] == "off" ? 0 : atof(w[3].c_str())) : 0; return r.value == v ? 0 : failed("the row is at " + std::to_string(r.value)); }
            return failed("there is no such row");
        } else return 2;
        if (is != want) return failed(a + " is " + std::to_string(static_cast<long long>(is)));
    } else return 2;
    return 0;
}

}  // namespace

// ---------- ViceHook's functions that the world answers ----------

VH_API void scriptWait(DWORD ms) {
    if (!canWait()) { if (where() != NOWHERE) fault(std::string("WAIT called from ") + whereName(where()) + ": it must return at once. Use post_job or the script loop"); return; }
    vendor_scriptWait(ms);
}
VH_API uint64_t* nativeCall() {
    const char* full = nameOf(g_native);
    const char* colon = full ? strstr(full, "::") : nullptr;
    const std::string name = colon ? colon + 2 : full ? full : "a native without a name";
    checkNative(name);
    uint64_t* r = vendor_nativeCall();
    auto it = g_world.find(name);
    if (it != g_world.end() && !g_results.count(g_native)) it->second();
    return r;
}
VH_API BOOL spawnPed(uint64_t model, Vector3 pos, float heading, Ped* out) { return spawned(PED, model, pos, heading, out, "spawnPed"); }
VH_API BOOL spawnPedOutfit(uint64_t model, Vector3 pos, float heading, uint32_t, Ped* out) { return spawned(PED, model, pos, heading, out, "spawnPedOutfit"); }
VH_API BOOL spawnVehicle(uint64_t model, Vector3 pos, float heading, Vehicle* out) { return spawned(VEHICLE, model, pos, heading, out, "spawnVehicle"); }
VH_API BOOL spawnObject(uint64_t model, Vector3 pos, Object* out) { return spawned(OBJECT, model, pos, 0, out, "spawnObject"); }
VH_API BOOL giveWeapon(Ped ped, uint32_t weapon) {
    if (!canWait()) { fault(std::string("giveWeapon called from ") + whereName(where()) + ": it waits"); return FALSE; }
    Thing* t = find(ped);
    if (!alive(t)) return FALSE;
    t->weapon = weapon == 0x5595784F ? 0 : weapon;
    return TRUE;
}
VH_API int worldGetNear(int kind, const Vector3* pos, float radius, Entity* out, int cap) {
    std::vector<const Thing*> near_;
    for (const Thing& t : g_things) if (t.exists && t.kind == kind && dist(t.pos, *pos) <= radius) near_.push_back(&t);
    std::sort(near_.begin(), near_.end(), [&](const Thing* a, const Thing* b) { return dist(a->pos, *pos) < dist(b->pos, *pos); });
    for (int i = 0; i < cap && i < static_cast<int>(near_.size()); i++) out[i] = near_[i]->handle();
    return static_cast<int>(near_.size());
}
VH_API int worldGetAll(int kind, Entity* out, int cap) { const Vector3 p = player().pos; return worldGetNear(kind, &p, 1e9f, out, cap); }
VH_API BOOL worldToScreen(const Vector3*, float* x, float* y) { *x = *y = 0.5f; return TRUE; }
VH_API int raycast(const Vector3*, const Vector3*, int, Entity, int, VhRayHit* hit) { if (hit) memset(hit, 0, sizeof *hit); note("called raycast"); return 0; }
VH_API int mapMarkerAdd(Vector3, uint32_t) { g_markers.insert(g_nextId); note("world: map marker " + std::to_string(g_nextId)); return g_nextId++; }
VH_API int mapMarkerAddForEntity(Entity e, uint32_t) { if (!find(e)) return 0; g_markers.insert(g_nextId); note("world: map marker " + std::to_string(g_nextId)); return g_nextId++; }
VH_API BOOL mapMarkerRemove(int id) { return g_markers.erase(id) ? TRUE : FALSE; }
VH_API BOOL hudObjective(const char* t, int ms) { note(std::string("objective: ") + (t ? t : "")); g_objective = ms == 0; return TRUE; }
VH_API BOOL hudObjectiveClear() { g_objective = false; return TRUE; }
VH_API uint32_t hudSubtitle(const char* t, int) { note(std::string("subtitle: ") + (t ? t : "")); noticed(); return static_cast<uint32_t>(g_nextId++); }
VH_API BOOL hudSubtitleClear(uint32_t) { return TRUE; }
VH_API BOOL textLabelSet(uint32_t label, const char* text) {
    if (!g_labelsOn || !text) return FALSE;
    g_labels[label] = text;
    note(std::string("game text: ") + text);
    return TRUE;
}
VH_API void textLabelClear(uint32_t label) { g_labels.erase(label); }
// A sound lasts 2 seconds here, whatever its file; a looped one until it is stopped.
VH_API int audioPlay(const wchar_t* path, float, BOOL loop) {
    char p[MAX_PATH] = "";
    WideCharToMultiByte(CP_UTF8, 0, path ? path : L"", -1, p, sizeof p, nullptr, nullptr);
    note(std::string("sound: ") + p);
    if (loop) g_sounds.insert(g_nextId);
    g_soundEnd[g_nextId] = loop ? ~0ull : g_now + 2000;
    return g_nextId++;
}
VH_API int audioPlayAt(const wchar_t* path, Vector3, float, float volume, BOOL loop) { return audioPlay(path, volume, loop); }
VH_API BOOL audioStop(int id) { g_sounds.erase(id); return g_soundEnd.erase(id) ? TRUE : FALSE; }
VH_API int audioPlaying(int id) { auto it = g_soundEnd.find(id); return it != g_soundEnd.end() && g_now < it->second; }
VH_API int64_t moneyGet(int which) { return which == VH_MONEY_WALLET ? g_money : 0; }
VH_API BOOL moneyAdd(int which, int64_t amount) {
    if (which != VH_MONEY_WALLET || g_money + amount < 0) { note("world: moneyAdd refused"); return FALSE; }
    g_money += amount;
    g_changes.insert("moneyAdd");
    note("world: money " + std::to_string(amount) + ", now " + std::to_string(g_money));
    return TRUE;
}
// As main.h tells it: a mission in progress stops the ticking.
VH_API BOOL getFlowState(VhFlow* out) { memset(out, 0, sizeof *out); out->running = TRUE, out->ticking = !g_mission, out->activeNodes = 1; return TRUE; }
VH_API BOOL keyIsDown(int vk) { return vk > 0 && vk == g_pressedKey; }
VH_API BOOL getPadState(VhPad* out) { memset(out, 0, sizeof *out); return FALSE; }

// ---------- For play.exe ----------

extern "C" __declspec(dllexport) int fg_start(const char* path, const char* dataDir) {
    g_gameThread = GetCurrentThreadId();
    g_realSleep = Sleep;
    g_path = path, g_dataDir = dataDir;
    Thing& me = make(PED, 0x5000000000000001ull, Vector3{100, 200, g_ground}, 0, false);
    me.health = me.maxHealth = 130;
    fillWorld();
    fillApi();
    scriptRegister(nullptr, jobWorker);
    if (!loadMod()) return 2;
    run(0.1);
    addonOn();
    run(0.1);
    return 0;
}
extern "C" __declspec(dllexport) int fg_command(const char* line) { g_error.clear(); return command(line); }
extern "C" __declspec(dllexport) const char* fg_error() { return g_error.c_str(); }
// Line I of the transcript with its time, and entities by their name. Empty for a native that only reads, unless ALL.
extern "C" __declspec(dllexport) const char* fg_line(int i, int all) {
    static std::string s;
    s = g_lines[i];
    if (s.rfind("native ", 0) == 0) {
        const size_t colon = s.find("::");
        if (!all && !changesGame(s.substr(colon == std::string::npos ? 7 : colon + 2))) return "";
        for (const Thing& t : g_things) {
            const Entity h = t.handle();
            const std::string cells = std::to_string(static_cast<long long>(h.a)) + ", " + std::to_string(static_cast<long long>(h.b));
            for (size_t at; (at = s.find(cells)) != std::string::npos;) s.replace(at, cells.size(), t.id == 1 ? "player" : (t.kind == PED ? "ped " : t.kind == VEHICLE ? "car " : "object ") + std::to_string(t.id));
        }
    }
    char when[24];
    snprintf(when, sizeof when, "%6.1f  ", (static_cast<size_t>(i) < g_times.size() ? g_times[i] : g_now) / 1000.0);
    s = when + s;
    return s.c_str();
}
extern "C" __declspec(dllexport) int fg_faults() { return g_faults; }
extern "C" __declspec(dllexport) int fg_warnings() { return g_warnings; }
extern "C" __declspec(dllexport) long fg_beat() { return g_beat; }
extern "C" __declspec(dllexport) const char* fg_last_native() { const char* n = nameOf(g_native); return n ? n : "none"; }
