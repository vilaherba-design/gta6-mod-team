// Mod template (.asi) for GTA VI: ViceHook, with its own page in the Kerosene menu.
//
// It does two things, to show what almost every mod needs:
//   - A "My plugin" page in the Kerosene menu (F4 > Addons) with its options.
//   - A key (P by default) that shows your position. It can be changed on that same page.
//     (Don't use F1 to F12: on VODKA with Kerosene they are all taken. See ModDev/CLAUDE.md.)
//
// The mod has two front doors that use the same functions:
//   - Kerosene (kerosene_addon_*): the one seen in the game.
//   - ViceHook (scriptMain): a fallback for when Kerosene isn't there.
//
// Built against the ViceHook 0.37.0 SDK. It asks Kerosene only for addon interface 1.3 (0.13.5 or newer).
#include <cstdio>
#include "natives.h"         // ViceHook SDK: the natives, and main.h (notices, log, menu, keys)
#include "kerosene_addon.h"  // Kerosene's addon interface: just this header, nothing to link

#define MOD_ID "moddev.myplugin"  // unique per mod and forever: Kerosene saves its settings under this name
#define MOD_NAME "My plugin"
#define MOD_VERSION "1.0"

static HMODULE g_module;
static const DWORD POSITION_KEY = 'P';
static volatile bool g_wantsPosition;
static const KeroseneApiV1* volatile g_kerosene;  // not null while Kerosene is running this mod

// ---------- What the mod does ----------
// These functions run on the script thread: natives can be called here, but not WAIT.

static void notice(const char* text) {
    const KeroseneApiV1* k = g_kerosene;
    if (k) k->notify(k->context, text);
    else showNotification(text);
}

static void healMe() {
    Ped me = PLAYER::PLAYER_PED_ID();
    ENTITY::SET_ENTITY_HEALTH(me, ENTITY::GET_ENTITY_MAX_HEALTH(me, FALSE), Entity{}, FALSE, FALSE);
    notice("My plugin: healed");
}

static void showPosition() {
    Ped me = PLAYER::PLAYER_PED_ID();
    Vector3 p = ENTITY::GET_ENTITY_COORDS(me, FALSE);
    char text[96];
    snprintf(text, sizeof text, "[MyPlugin] position %.1f %.1f %.1f", p.x, p.y, p.z);
    logLine(text);
    notice(text);
}

// The menu options. Each row of this list appears on the Kerosene page and on the ViceHook one.
struct Option {
    const char* name;
    const char* help;
    void (*run)();
};
static const Option OPTIONS[] = {
    {"Heal me", "Gives you back all your health.", healMe},
    {"Show position", "Shows where you are and writes it in ViceHook.log.", showPosition},
};

// ---------- Door 1: Kerosene ----------
// Kerosene calls these functions from its menu. They have to return at once: anything that must wait for the game
// (loading a model, spawning a car) goes in a job with post_job, which may use WAIT.

static void KEROSENE_CALL onSelectInKerosene(void* option) { static_cast<const Option*>(option)->run(); }

static void KEROSENE_CALL onKeyInKerosene(void*, KeroHotkey, uint32_t event) {
    if (event == KEROSENE_HOTKEY_DOWN) showPosition();
}

KEROSENE_ADDON_MANIFEST(MOD_ID, MOD_NAME, MOD_VERSION, 3);

extern "C" {
KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_info(KeroseneAddonInfoV1* out) {
    out->abi_major = KEROSENE_ADDON_ABI_MAJOR;
    out->abi_minor = 3;  // 1.3 is the one that brings keys: Kerosene 0.13.5 or newer
    snprintf(out->id, sizeof out->id, "%s", MOD_ID);
    snprintf(out->name, sizeof out->name, "%s", MOD_NAME);
    snprintf(out->version, sizeof out->version, "%s", MOD_VERSION);
    return KEROSENE_OK;
}

KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_init(const KeroseneApiV1* api) {
    if (api->abi_major != KEROSENE_ADDON_ABI_MAJOR || !KEROSENE_API_HAS(api, add_hotkey_row)) return KEROSENE_UNSUPPORTED_ABI;
    void* c = api->context;

    // The first page the mod makes is its entry under "Addons".
    const KeroMenu page = api->menu_create(c, MOD_NAME);
    for (const Option& o : OPTIONS)
        api->add_action(c, page, o.name, o.help, onSelectInKerosene, const_cast<Option*>(&o));

    // The key is requested from Kerosene: that way it can't clash with another, and the user can change it in the menu.
    KeroHotkeyDescV1 key = {sizeof key};
    key.id = "position";
    key.name = "Show position key";
    key.description = "Shows where you are without opening the menu.";
    key.key = POSITION_KEY;
    key.callback = onKeyInKerosene;
    const KeroHotkey hotkey = api->register_hotkey(c, &key);
    if (hotkey) api->add_hotkey_row(c, page, hotkey);

    g_kerosene = api;
    logLine("[MyPlugin] page made in the Kerosene menu");
    return KEROSENE_OK;
}

// The user turned the mod off: undo here whatever the mod changed in the game. Write that as one function, and call it from
// KEROSENE_EVENT_EFFECTS_OFF and from unloadHandlerRegister too: on a reload (Insert) Kerosene doesn't call this one.
KEROSENE_EXPORT void KEROSENE_CALL kerosene_addon_shutdown(void) { g_kerosene = nullptr; }
}

// ---------- Door 2: ViceHook ----------
// A fallback for when Kerosene isn't there.

static void onSelectInViceHook(int, int, int, void* option) { static_cast<const Option*>(option)->run(); }

// The key handler can NOT call natives: it only notes what has to be done, and the loop does it.
static void onKey(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL wasDown, BOOL isUp) {
    if (g_kerosene) return;  // with Kerosene, the key is Kerosene's
    if (key == POSITION_KEY && !isUp && !wasDown) g_wantsPosition = true;
}

static void scriptMain() {
    const int page = menuPageAdd(g_module, MOD_NAME);
    for (const Option& o : OPTIONS) {
        VhMenuItem row{sizeof(VhMenuItem)};
        row.kind = VH_ITEM_ACTION;
        row.label = o.name;
        row.callback = onSelectInViceHook;
        row.ctx = const_cast<Option*>(&o);
        menuItemAdd(page, &row);
    }
    logLine("[MyPlugin] loaded");

    for (;;) {
        if (g_wantsPosition) {
            g_wantsPosition = false;
            showPosition();
        }
        WAIT(0);  // required on every turn: gives the frame back to the game
    }
}

// DllMain only registers. Never call Kerosene from here.
BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        scriptRegister(module, scriptMain);
        keyboardHandlerRegister(onKey);
    } else if (reason == DLL_PROCESS_DETACH) {
        keyboardHandlerUnregister(onKey);
        scriptUnregister(module);  // its ViceHook menu page goes with it
    }
    return TRUE;
}
