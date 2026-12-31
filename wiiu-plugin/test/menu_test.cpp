// PC test of src/slot_menu.cpp with a made-up settings library:
// g++ -std=c++20 -I../src -I<wups>/include -I<wut>/include menu_test.cpp ../src/slot_menu.cpp slots.o
#include "slot_menu.h"
#include "c2w_patch.h"
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include <wups/config_api.h>
#include <wups/storage.h>
struct Item { WUPSConfigAPIItemOptionsV2 o; };
static std::vector<std::string> cats; static std::vector<uint32_t> parent;
static std::vector<bool> gone; /* attached to another: the handle is no good any more */
static std::vector<std::pair<std::pair<uint32_t, std::string>, Item>> added;
static std::map<std::string, Item> items; /* by "page/page/name" */
static std::vector<uint8_t> stored; static int bad, stores;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); bad++; } } while (0)
static std::string path(uint32_t h) { return h == 0 ? "" : path(parent[h]) + cats[h] + "/"; }
static uint32_t num(WUPSConfigCategoryHandle h) { return (uint32_t)(uintptr_t)h.handle; }
extern "C" {
void c2w_default_slots(struct slots *s) { *s = slots; }
WUPSConfigAPIStatus WUPSConfigAPI_Category_CreateEx(WUPSConfigAPICreateCategoryOptions o, WUPSConfigCategoryHandle *out)
{ cats.push_back(o.data.v1.name); parent.push_back(~0u); gone.push_back(false); out->handle = (decltype(out->handle))(uintptr_t)(cats.size() - 1); return WUPSCONFIG_API_RESULT_SUCCESS; }
WUPSConfigAPIStatus WUPSConfigAPI_Category_Destroy(WUPSConfigCategoryHandle) { return WUPSCONFIG_API_RESULT_SUCCESS; }
WUPSConfigAPIStatus WUPSConfigAPI_Category_AddCategory(WUPSConfigCategoryHandle p, WUPSConfigCategoryHandle c) { if (gone[num(p)] || gone[num(c)]) { CHECK(!"attached too early"); return WUPSCONFIG_API_RESULT_INVALID_ARGUMENT; } parent[num(c)] = num(p); gone[num(c)] = true; return WUPSCONFIG_API_RESULT_SUCCESS; }
static std::vector<Item> made;
WUPSConfigAPIStatus WUPSConfigAPI_Item_CreateEx(WUPSConfigAPICreateItemOptions o, WUPSConfigItemHandle *out)
{ CHECK(o.version == WUPS_API_ITEM_OPTION_VERSION_V2); made.push_back({ o.data.v2 }); out->handle = (void *)(uintptr_t)made.size(); return WUPSCONFIG_API_RESULT_SUCCESS; }
WUPSConfigAPIStatus WUPSConfigAPI_Item_Destroy(WUPSConfigItemHandle) { CHECK(!"destroyed"); return WUPSCONFIG_API_RESULT_SUCCESS; }
WUPSConfigAPIStatus WUPSConfigAPI_Category_AddItem(WUPSConfigCategoryHandle c, WUPSConfigItemHandle i)
{ if (gone[num(c)]) { CHECK(!"attached too early"); return WUPSCONFIG_API_RESULT_INVALID_ARGUMENT; } const Item &m = made[(uintptr_t)i.handle - 1]; added.push_back({ { num(c), m.o.displayName }, m }); return WUPSCONFIG_API_RESULT_SUCCESS; }
WUPSStorageError WUPSStorageAPI_StoreItem(wups_storage_item, const char *, WUPSStorageItemType, void *d, uint32_t n) { stored.assign((uint8_t *)d, (uint8_t *)d + n); stores++; return WUPS_STORAGE_ERROR_SUCCESS; }
WUPSStorageError WUPSStorageAPI_GetItem(wups_storage_item, const char *, WUPSStorageItemType, void *d, uint32_t max, uint32_t *n)
{ if (stored.empty()) return WUPS_STORAGE_ERROR_NOT_FOUND; if (stored.size() > max) return WUPS_STORAGE_ERROR_BUFFER_TOO_SMALL; memcpy(d, stored.data(), stored.size()); if (n) *n = stored.size(); return WUPS_STORAGE_ERROR_SUCCESS; }
}
static void open_menu()
{
    items.clear(); added.clear(); cats = { "" }; parent = { 0 }; gone = { false };
    WUPSConfigCategoryHandle r{}; slots_menu_opened(); slots_add_gamepad_to_menu(r); slots_add_default_to_menu(r); slots_add_to_menu(r);
    for (size_t c = 1; c < cats.size(); c++) CHECK(parent[c] != ~0u); /* none left out */
    for (auto &a : added) { const std::string k = path(a.first.first) + a.first.second; CHECK(!items.count(k)); items[k] = a.second; }
}
static std::string shown(const std::string &k, bool sel = false)
{
    char b[64] = "";
    if (!items.count(k)) { printf("FAIL: no item %s\n", k.c_str()); bad++; return ""; }
    const auto &o = items[k].o;
    CHECK((sel ? o.callbacks.getCurrentValueSelectedDisplay : o.callbacks.getCurrentValueDisplay)(o.context, b, sizeof(b)) == 0);
    return b;
}
static void press(const std::string &k, WUPS_CONFIG_SIMPLE_INPUT b)
{
    WUPSConfigSimplePadData p{}; p.buttons_d = p.buttons_h = b;
    if (items.count(k)) items[k].o.callbacks.onInput(items[k].o.context, p); else { printf("FAIL: no item %s\n", k.c_str()); bad++; }
}
/* every choice, as one sees it: from end to end, or round */
static std::vector<std::string> all(const std::string &k)
{
    std::vector<std::string> v;
    if (k.find("Button Mapping") != std::string::npos) {
        const std::string from = shown(k);
        do { v.push_back(shown(k)); press(k, WUPS_CONFIG_BUTTON_RIGHT); } while (shown(k) != from && v.size() < 99);
        press(k, WUPS_CONFIG_BUTTON_LEFT); CHECK(shown(k) == v.back()); press(k, WUPS_CONFIG_BUTTON_RIGHT);
        CHECK(shown(k, true) == "< " + from + " >");
        return v;
    }
    for (int i = 0; i < 60; i++) press(k, WUPS_CONFIG_BUTTON_LEFT);
    CHECK(shown(k, true).rfind("  ", 0) == 0);
    for (v.push_back(shown(k)); ; v.push_back(shown(k))) { press(k, WUPS_CONFIG_BUTTON_RIGHT); if (shown(k) == v.back()) break; }
    CHECK(shown(k, true).rfind("< ", 0) == 0 && shown(k, true).find(">") == std::string::npos);
    return v;
}
static void set(const std::string &k, const char *to) { if (k.find("Button Mapping") == std::string::npos) all(k); for (int i = 0; i < 60 && shown(k) != to; i++) press(k, WUPS_CONFIG_BUTTON_LEFT); if (shown(k) != to) { printf("FAIL: no %s in %s\n", to, k.c_str()); bad++; } }
#define PAGE "Customize Controls/"
#define XP PAGE "R3 + X/"
int main()
{
    const struct slots *s = slots_now();
    slots_load(); CHECK(!memcmp(s, &slots, sizeof(slots)));
    open_menu(); printf("%zu items on %zu pages\n", items.size(), cats.size() - 1);
    CHECK(items.size() == 4 + SLOT_COUNT * (7 + KEY_COUNT));
    CHECK(!slots_menu_closed() && !stores);
    /* every item, each of its values: one byte each, there the next time; its default back */
    int n = 0; std::map<size_t, std::string> bytes;
    std::vector<std::string> keys; for (auto &kv : items) keys.push_back(kv.first);
    for (auto &k : keys) {
        if (k.find("Reset") != std::string::npos) continue;
        stored.clear(); slots_load(); open_menu();
        const std::string def = shown(k); size_t at = 0;
        const std::vector<std::string> v = all(k);
        CHECK(v.size() >= 2);
        for (auto &to : v) {
            stored.clear(); slots_load(); open_menu(); set(k, to.c_str());
            CHECK(slots_menu_closed() == (to != def));
            int diff = 0; for (size_t b = 0; b < sizeof(slots); b++) if (((uint8_t *)s)[b] != ((uint8_t *)&slots)[b]) diff++, at = b;
            CHECK(to == def ? diff == 0 : diff == 1 || (diff == 2 && k.find("Pointer Behavior") != std::string::npos));
            const struct slots was = *s; slots_load(); CHECK(!memcmp(s, &was, sizeof(was)));
            open_menu(); const std::string &now = k; CHECK(shown(now) == to); items[now].o.callbacks.restoreDefault(items[now].o.context); CHECK(shown(now) == def); n++;
        }
        CHECK(!bytes.count(at)); bytes[at] = k;
    }
    printf("%d values, each kept\n", n);
    /* the pointer: three choices for two bytes */
    {
        const std::string k = PAGE "R3 + right/Pointer Behavior"; const struct slot *r = &s->slot[SLOT_RIGHT];
        static const struct { const char *name; int stays, hid; } w[] = { { "Snap to center", 0, 0 }, { "Free aim", 1, 0 }, { "Disabled", 0, 1 } };
        stored.clear(); slots_load(); open_menu(); CHECK(shown(k) == "Disabled" && shown(PAGE "R3 + down/Pointer Behavior") == "Free aim" && shown(PAGE "R3 + up/Pointer Behavior") == "Snap to center");
        for (auto &x : w) { open_menu(); set(k, x.name); slots_menu_closed(); CHECK(r->pointer_stays == x.stays && r->pointer_hidden == x.hid); }
        CHECK(all(k).size() == 3);
    }
    /* the buttons follow the attachment at once, each with its own set, remembered */
    stored.clear(); slots_load(); open_menu();
    set(XP "Button Mapping/ZR", "Shake Nunchuk"); CHECK(all(XP "Button Mapping/A").size() == DO_COUNT - 2);
    set(XP "Button Mapping/ZR", "Shake Nunchuk"); set(XP "Button Mapping/A", "C");
    set(XP "Attachment", "Classic Controller"); CHECK(shown(XP "Button Mapping/ZR") == "ZR" && shown(XP "Button Mapping/A") == "A");
    { auto v = all(XP "Button Mapping/L"); CHECK(v.size() == DO_CLASSIC_COUNT); for (auto &x : v) CHECK(x != "C" && x != "Z" && x.find("hake") == std::string::npos && x.find("Aim") == std::string::npos); } set(XP "Button Mapping/L", "L");
    set(XP "Attachment", "None"); CHECK(shown(XP "Button Mapping/A") == "2" && shown(XP "Button Mapping/B") == "1");
    { auto v = all(XP "Button Mapping/L"); CHECK(v.size() == DO_COUNT - 7); for (auto &x : v) CHECK(x != "C" && x != "Z" && x.find("Nunchuk") == std::string::npos); printf("  none:"); for (auto &x : v) printf(" %s,", x.c_str()); puts(""); } set(XP "Button Mapping/L", "A");
    set(XP "Attachment", "Nunchuk"); CHECK(shown(XP "Button Mapping/ZR") == "Shake Nunchuk" && shown(XP "Button Mapping/A") == "C");
    { /* held: after half a second, ten a second */
        const std::string k = XP "Pointer Height (taps of R3 + ZL/ZR)"; WUPSConfigSimplePadData p{}; const auto &o = items[k].o;
        CHECK(shown(k) == "5 down"); press(k, WUPS_CONFIG_BUTTON_RIGHT); CHECK(shown(k) == "6 down");
        p.buttons_h = WUPS_CONFIG_BUTTON_RIGHT; for (int i = 0; i < 29; i++) o.callbacks.onInput(o.context, p);
        CHECK(shown(k) == "6 down");
        for (int i = 0; i < 13; i++) o.callbacks.onInput(o.context, p);
        CHECK(shown(k) == "9 down");
    }
    set(XP "Pointer Height (taps of R3 + ZL/ZR)", "7 up"); set(XP "Aim Sensitivity", "200%"); set(XP "Aim Limit (up / down)", "50%"); set("Default mode", "R3 + left");
    set(PAGE "R3 + left/Attachment", "Classic Controller");
    CHECK(slots_menu_closed() && s->slot[SLOT_X].buttons[ATTACHED_NUNCHUK][KEY_ZR] == DO_SHAKE_NUNCHUK && s->slot[SLOT_X].height == -7 && s->slot[SLOT_X].speed == 8 && s->slot[SLOT_X].reach_y == 50 && s->start == SLOT_LEFT && s->slot[SLOT_LEFT].attached == ATTACHED_CLASSIC);
    open_menu(); for (size_t c = 1; c < cats.size(); c++) if (cats[c].find("R3") == 0) printf("  %s\n", cats[c].c_str());
    /* reset: at once, that one alone */
#define XC PAGE "R3 + X/"
    CHECK(shown(XC "Reset This Layout") == "changed" && shown(XC "Reset This Layout", true) == "press A");
    press(XC "Reset This Layout", WUPS_CONFIG_BUTTON_A); CHECK(shown(XC "Reset This Layout", true) == "nothing changed" && shown(XC "Button Mapping/ZR") == "A" && shown(XC "Aim Sensitivity") == "100%");
    CHECK(slots_menu_closed() && !memcmp(&s->slot[SLOT_X], &slots.slot[SLOT_X], sizeof(struct slot)) && s->slot[SLOT_LEFT].attached == ATTACHED_CLASSIC);
    CHECK(!slots_menu_closed());
    /* a game's own mode: on as it comes, and stored when off */
    open_menu(); CHECK(shown("Save mode per game") == "enabled" && !s->one_mode);
    set("Save mode per game", "disabled"); CHECK(slots_menu_closed() && s->one_mode == 1);
    slots_load(); open_menu(); CHECK(shown("Save mode per game") == "disabled" && s->start == SLOT_LEFT);
    const std::vector<uint8_t> good = stored;
    /* nonsense stored: as they come */
    for (size_t b = 0; b < sizeof(slots); b++) {
        stored = good; stored[b] = 0xEE; slots_load();
        const bool height = b >= 12 && (b - 12) % sizeof(struct slot) == 3; /* (-18: means something) */
        if (!height) CHECK(!memcmp(s, &slots, sizeof(slots)));
    }
    for (size_t k = 0; k < good.size(); k++) { stored = good; stored.resize(k); slots_load(); CHECK(!memcmp(s, &slots, sizeof(slots))); }
    stored = good; stored.push_back(0); slots_load(); CHECK(!memcmp(s, &slots, sizeof(slots)));
    printf(bad ? "%d BAD\n" : "menu test PASSED\n", bad);
    return bad != 0;
}
