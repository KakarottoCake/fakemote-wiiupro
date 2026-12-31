#include "slot_menu.h"
#include "c2w_patch.h"
#include <cstdio>
#include <cstring>
#include <wups/config_api.h>
#include <wups/storage.h>

#define STORED "slots"
/* The pointer's middle: 0 to 767 in the camera's view, 307 as it comes, 16 a step */
#define HEIGHT_MIN (-19)
#define HEIGHT_MAX 28

/* As they come; as they are; and as the menu has them while it's open: its items change
 * those at once, so that the buttons can follow what's attached */
static struct slots stock, current, draft;

struct Choice {
    uint8_t value;
    const char *name;
};
#define COUNT(a) ((int)(sizeof(a) / sizeof(*(a))))

static const char *const slot_names[SLOT_COUNT] = { "A", "B", "X", "Y", "up", "down", "left", "right" };
static const uint8_t in_order[SLOT_COUNT] = { SLOT_RIGHT, SLOT_UP, SLOT_DOWN, SLOT_LEFT, SLOT_A, SLOT_B, SLOT_X, SLOT_Y };

static const char *const key_names[KEY_COUNT] = {
    "A", "B", "X", "Y", "L", "R", "ZL", "ZR", "+", "-", "Left stick click",
    "D-pad up", "D-pad down", "D-pad left", "D-pad right",
    "Left stick up", "Left stick down", "Left stick left", "Left stick right",
    "Right stick up", "Right stick down", "Right stick left", "Right stick right",
};
#define REMOTE \
    { DO_NOTHING, "nothing" }, { DO_A, "A" }, { DO_B, "B" }, { DO_1, "1" }, { DO_2, "2" }, { DO_PLUS, "+" }, \
    { DO_MINUS, "-" }, { DO_UP, "D-pad up" }, { DO_DOWN, "D-pad down" }, { DO_LEFT, "D-pad left" }, \
    { DO_RIGHT, "D-pad right" }
#define AIM \
    { DO_AIM_UP, "Aim up" }, { DO_AIM_DOWN, "Aim down" }, { DO_AIM_LEFT, "Aim left" }, { DO_AIM_RIGHT, "Aim right" }, \
    { DO_SHAKE, "Shake Remote" }, { DO_TILT, "Tilt with right stick" }, { DO_SHAKE_TILT, "Shake / tilt Remote" }
static const Choice with_nothing[] = {
    REMOTE, AIM, { DO_TILT_SIDE, "Tilt (sideways)" }, { DO_SHAKE_TILT_SIDE, "Shake / tilt (sideways)" },
};
static const Choice with_nunchuk[] = {
    REMOTE, { DO_C, "C" }, { DO_Z, "Z" }, { DO_STICK_UP, "Nunchuk stick up" }, { DO_STICK_DOWN, "Nunchuk stick down" },
    { DO_STICK_LEFT, "Nunchuk stick left" }, { DO_STICK_RIGHT, "Nunchuk stick right" }, AIM,
    { DO_SHAKE_NUNCHUK, "Shake Nunchuk" },
};
static const Choice with_classic[] = {
    { DO_CLASSIC_NOTHING, "nothing" }, { DO_CLASSIC_A, "A" }, { DO_CLASSIC_B, "B" }, { DO_CLASSIC_X, "X" },
    { DO_CLASSIC_Y, "Y" }, { DO_CLASSIC_PLUS, "+" }, { DO_CLASSIC_MINUS, "-" }, { DO_CLASSIC_UP, "D-pad up" },
    { DO_CLASSIC_DOWN, "D-pad down" }, { DO_CLASSIC_LEFT, "D-pad left" }, { DO_CLASSIC_RIGHT, "D-pad right" },
    { DO_CLASSIC_L, "L" }, { DO_CLASSIC_R, "R" }, { DO_CLASSIC_ZL, "ZL" }, { DO_CLASSIC_ZR, "ZR" },
    { DO_CLASSIC_LS_UP, "Left stick up" }, { DO_CLASSIC_LS_DOWN, "Left stick down" },
    { DO_CLASSIC_LS_LEFT, "Left stick left" }, { DO_CLASSIC_LS_RIGHT, "Left stick right" },
    { DO_CLASSIC_RS_UP, "Right stick up" }, { DO_CLASSIC_RS_DOWN, "Right stick down" },
    { DO_CLASSIC_RS_LEFT, "Right stick left" }, { DO_CLASSIC_RS_RIGHT, "Right stick right" },
};
static_assert(COUNT(with_nunchuk) == DO_COUNT - 2 && COUNT(with_nothing) == DO_COUNT - 7 && COUNT(with_classic) == DO_CLASSIC_COUNT);
static const Choice attachments[] = {
    { ATTACHED_CLASSIC, "Classic Controller" },
    { ATTACHED_NUNCHUK, "Nunchuk" },
    { ATTACHED_NOTHING, "None" },
};
/* (Disabled: off the screen; a tap of R3 still brings it, as it hides the others) */
enum { SNAPS, FREE, DISABLED };
static const Choice pointers[] = { { SNAPS, "Snap to center" }, { FREE, "Free aim" }, { DISABLED, "Disabled" } };
/* (In quarters) */
static const Choice speeds[] = { { 1, "25%" }, { 2, "50%" }, { 3, "75%" }, { 4, "100%" }, { 5, "125%" }, { 6, "150%" },
                                 { 7, "175%" }, { 8, "200%" }, { 10, "250%" }, { 12, "300%" } };
static const Choice reaches[] = { { 10, "10%" }, { 20, "20%" }, { 30, "30%" }, { 40, "40%" }, { 50, "50%" }, { 60, "60%" },
                                  { 70, "70%" }, { 80, "80%" }, { 90, "90%" }, { 100, "whole screen" } };
static const Choice starts[] = {
    { SLOT_RIGHT, "R3 + right" }, { SLOT_UP, "R3 + up" }, { SLOT_DOWN, "R3 + down" }, { SLOT_LEFT, "R3 + left" },
    { SLOT_A, "R3 + A" }, { SLOT_B, "R3 + B" }, { SLOT_X, "R3 + X" }, { SLOT_Y, "R3 + Y" },
};
static_assert(COUNT(starts) == SLOT_COUNT);
static const Choice gamepads[] = { { 0, "ProMote" }, { 1, "Nintendo's own support" } };
static const Choice one_modes[] = { { 0, "enabled" }, { 1, "disabled" } };
static const Choice wii_gamepads[] = { { 0, "ProMote" }, { 1, "off" } };

/* An item: which layout, and what of it */
enum { F_ATTACHED, F_POINTER, F_HEIGHT, F_SPEED, F_REACH_X, F_REACH_Y, F_RESET, F_START, F_GAMEPAD, F_WII_GAMEPAD, F_ONE_MODE, F_KEYS,
       F_COUNT = F_KEYS + (int)KEY_COUNT };
struct Item {
    uint8_t slot, field;
};
static Item items[SLOT_COUNT][F_COUNT];

static int index_of(const Choice *c, int n, int value)
{
    for (int i = 0; i < n; i++)
        if (c[i].value == value)
            return i;
    return -1;
}

static const Choice *buttons_for(int attached, int *n)
{
    *n = attached == ATTACHED_CLASSIC   ? COUNT(with_classic)
         : attached == ATTACHED_NUNCHUK ? COUNT(with_nunchuk)
                                        : COUNT(with_nothing);
    return attached == ATTACHED_CLASSIC ? with_classic : attached == ATTACHED_NUNCHUK ? with_nunchuk : with_nothing;
}

/* What an item is in s, with what it can be (a button: with what's attached in the menu
 * now). NULL: not one byte with a list (the pointer, the height, the reset) */
static uint8_t *choice_in(struct slots *s, const Item *item, const Choice **c, int *n)
{
    struct slot *slot = &s->slot[item->slot];
    const int attached = draft.slot[item->slot].attached;
#define IS(list, what) (*c = list, *n = COUNT(list), &(what))

    switch (item->field) {
    case F_ATTACHED: return IS(attachments, slot->attached);
    case F_SPEED: return IS(speeds, slot->speed);
    case F_REACH_X: return IS(reaches, slot->reach_x);
    case F_REACH_Y: return IS(reaches, slot->reach_y);
    case F_START: return IS(starts, s->start);
    case F_GAMEPAD: return IS(gamepads, s->gamepad_off);
    case F_WII_GAMEPAD: return IS(wii_gamepads, s->wii_gamepad_off);
    case F_ONE_MODE: return IS(one_modes, s->one_mode);
    case F_POINTER:
    case F_HEIGHT:
    case F_RESET: return nullptr;
    }
#undef IS
    *c = buttons_for(attached, n);
    return &slot->buttons[attached][item->field - F_KEYS];
}

static int pointer_of(const struct slot *slot)
{
    return slot->pointer_hidden ? DISABLED : slot->pointer_stays ? FREE : SNAPS;
}

static void set_pointer(struct slot *slot, int to)
{
    slot->pointer_hidden = to == DISABLED;
    slot->pointer_stays = to == FREE;
}

static bool is_stock(int i)
{
    return memcmp(&draft.slot[i], &stock.slot[i], sizeof(struct slot)) == 0;
}

static int32_t show(void *context, char *out, int32_t size, bool selected)
{
    const Item *item = (const Item *)context;
    const Choice *c;
    const int height = draft.slot[item->slot].height;
    char text[32];
    int n, is = 0;

    if (item->field == F_RESET) {
        snprintf(out, size, "%s", is_stock(item->slot) ? "nothing changed" : selected ? "press A" : "changed");
        return 0;
    }
    if (item->field == F_HEIGHT) {
        is = height - HEIGHT_MIN;
        n = HEIGHT_MAX - HEIGHT_MIN + 1;
        if (height == 0)
            snprintf(text, sizeof(text), "normal");
        else
            snprintf(text, sizeof(text), "%d %s", height < 0 ? -height : height, height < 0 ? "up" : "down");
    } else if (item->field == F_POINTER) {
        is = pointer_of(&draft.slot[item->slot]);
        n = COUNT(pointers);
        snprintf(text, sizeof(text), "%s", pointers[is].name);
    } else {
        const uint8_t *value = choice_in(&draft, item, &c, &n);

        is = index_of(c, n, *value);
        snprintf(text, sizeof(text), "%s", is < 0 ? "?" : c[is].name);
    }
    if (selected)
        snprintf(out, size, "%s%s%s", item->field >= F_KEYS || is > 0 ? "< " : "  ", text,
                 item->field >= F_KEYS || is < n - 1 ? " >" : "  ");
    else
        snprintf(out, size, "%s", text);
    return 0;
}

static int32_t display(void *context, char *out, int32_t size)
{
    return show(context, out, size, false);
}

static int32_t display_selected(void *context, char *out, int32_t size)
{
    return show(context, out, size, true);
}

static void to_default(void *context)
{
    const Item *item = (const Item *)context;
    const Choice *c;
    int n;

    if (item->field == F_HEIGHT)
        draft.slot[item->slot].height = stock.slot[item->slot].height;
    else if (item->field == F_POINTER)
        set_pointer(&draft.slot[item->slot], pointer_of(&stock.slot[item->slot]));
    else if (item->field != F_RESET)
        *choice_in(&draft, item, &c, &n) = *choice_in(&stock, item, &c, &n);
}

static void input(void *context, WUPSConfigSimplePadData pad)
{
    const Item *item = (const Item *)context;
    struct slot *slot = &draft.slot[item->slot];
    /* Held, it goes on: after half a second, ten a second */
    static int held;
    const int way = pad.buttons_h & WUPS_CONFIG_BUTTON_LEFT ? -1 : pad.buttons_h & WUPS_CONFIG_BUTTON_RIGHT ? 1 : 0;
    const bool pressed = pad.buttons_d & (WUPS_CONFIG_BUTTON_LEFT | WUPS_CONFIG_BUTTON_RIGHT);
    const Choice *c;
    int n, step;

    held = !way || pressed ? 0 : held + 1;
    step = pressed || (held >= 30 && held % 6 == 0) ? way : 0;
    if (item->field == F_RESET) {
        if (pad.buttons_d & WUPS_CONFIG_BUTTON_A)
            *slot = stock.slot[item->slot];
    } else if (item->field == F_HEIGHT) {
        if (slot->height + step >= HEIGHT_MIN && slot->height + step <= HEIGHT_MAX)
            slot->height += step;
    } else if (item->field == F_POINTER) {
        const int to = pointer_of(slot) + step;

        if (step && to >= 0 && to < COUNT(pointers))
            set_pointer(slot, to);
    } else if (step) {
        uint8_t *value = choice_in(&draft, item, &c, &n);
        int to = index_of(c, n, *value) + step;

        /* (The buttons' are many: round from either end) */
        if (item->field >= F_KEYS)
            to = (to + n) % n;
        if (to >= 0 && to < n)
            *value = c[to].value;
    }
}

static void nothing_to_do(void *) {}

static void add(WUPSConfigCategoryHandle cat, int i, int f, const char *name)
{
    WUPSConfigAPIItemOptionsV2 options = {};
    WUPSConfigItemHandle item;

    items[i][f] = { (uint8_t)i, (uint8_t)f };
    options.displayName = name;
    options.context = &items[i][f];
    options.callbacks.getCurrentValueDisplay = display;
    options.callbacks.getCurrentValueSelectedDisplay = display_selected;
    options.callbacks.restoreDefault = to_default;
    options.callbacks.onInput = input;
    options.callbacks.onCloseCallback = nothing_to_do;
    options.callbacks.onDelete = nothing_to_do;
    if (WUPSConfigAPI_Item_Create(options, &item) == WUPSCONFIG_API_RESULT_SUCCESS &&
        WUPSConfigAPI_Category_AddItem(cat, item) != WUPSCONFIG_API_RESULT_SUCCESS)
        WUPSConfigAPI_Item_Destroy(item);
}

/* What was stored: only what means something here */
static bool sound(const struct slots *s)
{
    if (s->magic != SLOTS_MAGIC || s->version != SLOTS_VERSION || s->start >= SLOT_COUNT || s->gamepad_off > 1 ||
        s->wii_gamepad_off > 1 || s->one_mode > 1)
        return false;
    for (const struct slot &slot : s->slot) {
        if (slot.attached >= ATTACHED_COUNT || slot.pointer_stays > 1 || slot.pointer_hidden > 1 ||
            slot.height < HEIGHT_MIN || slot.height > HEIGHT_MAX || index_of(speeds, COUNT(speeds), slot.speed) < 0 ||
            index_of(reaches, COUNT(reaches), slot.reach_x) < 0 || index_of(reaches, COUNT(reaches), slot.reach_y) < 0)
            return false;
        for (int a = 0; a < ATTACHED_COUNT; a++) {
            int n;
            const Choice *c = buttons_for(a, &n);

            for (const uint8_t what : slot.buttons[a])
                if (index_of(c, n, what) < 0)
                    return false;
        }
    }
    return true;
}

void slots_load(void)
{
    alignas(4) uint8_t b[sizeof(struct slots)];
    uint32_t size = 0;

    c2w_default_slots(&stock);
    current = stock;
    if (WUPSStorageAPI_GetItem(nullptr, STORED, WUPS_STORAGE_ITEM_BINARY, b, sizeof(b), &size) ==
        WUPS_STORAGE_ERROR_SUCCESS) {
        if (size == sizeof(current))
            memcpy(&current, b, size);
        if (!sound(&current))
            current = stock;
    }
    draft = current;
}

const struct slots *slots_now(void)
{
    return &current;
}

bool slots_menu_closed(void)
{
    if (memcmp(&draft, &current, sizeof(current)) == 0)
        return false;
    current = draft;
    WUPSStorageAPI_StoreItem(nullptr, STORED, WUPS_STORAGE_ITEM_BINARY, &current, sizeof(current));
    return true;
}

static bool new_page(const char *name, WUPSConfigCategoryHandle *out)
{
    WUPSConfigAPICreateCategoryOptionsV1 options = { .name = name };

    return WUPSConfigAPI_Category_Create(options, out) == WUPSCONFIG_API_RESULT_SUCCESS;
}

/* Only once it has everything on it: its handle is no good after this */
static void add_page(WUPSConfigCategoryHandle parent, WUPSConfigCategoryHandle cat)
{
    if (WUPSConfigAPI_Category_AddCategory(parent, cat) != WUPSCONFIG_API_RESULT_SUCCESS)
        WUPSConfigAPI_Category_Destroy(cat);
}

void slots_menu_opened(void)
{
    draft = current;
}

void slots_add_gamepad_to_menu(WUPSConfigCategoryHandle cat)
{
    add(cat, 0, F_GAMEPAD, "GamePad (Wii U Menu games)");
    add(cat, 0, F_WII_GAMEPAD, "GamePad (Wii mode)");
}

void slots_add_default_to_menu(WUPSConfigCategoryHandle cat)
{
    add(cat, 0, F_START, "Default mode");
    add(cat, 0, F_ONE_MODE, "Save mode per game");
}

void slots_add_to_menu(WUPSConfigCategoryHandle root)
{
    WUPSConfigCategoryHandle own, cat, keys;
    char name[16];

    if (!new_page("Customize Controls", &own))
        return;
    for (const int i : in_order) {
        snprintf(name, sizeof(name), "R3 + %s", slot_names[i]);
        if (!new_page(name, &cat))
            break;
        add(cat, i, F_ATTACHED, "Attachment");
        if (new_page("Button Mapping", &keys)) {
            for (int k = 0; k < KEY_COUNT; k++)
                add(keys, i, F_KEYS + k, key_names[k]);
            add_page(cat, keys);
        }
        add(cat, i, F_POINTER, "Pointer Behavior");
        add(cat, i, F_HEIGHT, "Pointer Height (taps of R3 + ZL/ZR)");
        add(cat, i, F_SPEED, "Aim Sensitivity");
        add(cat, i, F_REACH_X, "Aim Limit (left / right)");
        add(cat, i, F_REACH_Y, "Aim Limit (up / down)");
        add(cat, i, F_RESET, "Reset This Layout");
        add_page(own, cat);
    }
    add_page(root, own);
}
