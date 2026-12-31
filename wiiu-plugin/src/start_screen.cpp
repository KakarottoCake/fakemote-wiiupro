/* Before Wii mode the Wii U Menu asks where the picture goes ("TV only", "TV and GamePad"),
 * on the TV, to be answered with a Wii Remote. Here that's passed by, for "TV and GamePad" (with
 * no TV: the GamePad only; with no GamePad: TV only). With L held while starting it asks, and A
 * on the GamePad answers it.
 *
 * Passing it by: the menu (men.rpx) has a way of its own: with a word of its data 1, it sets "TV
 * and GamePad" and goes on. The start begins with CMPTAcctSetDrcCtrlEnabled(0); a little later in
 * the same function it looks at the word, and then calls CMPTAcctSetScreenType(3). The word is
 * 1 between the two calls only. Where the word is, the code itself says, and code that isn't as
 * known is left alone (then it asks). A Wii game started there goes by the same function, but
 * asks for the game's save data first (ACPGetTitleCmpTitleId): that takes it back, and it asks.
 * Then the menu has CMPTCheckScreenState look for the TV (-9: there's none), and looks for the
 * GamePad itself, unless its own number for the screen, in the start's object, is "TV only".
 *
 * Answering: the question is an object of the menu's, and its answer a word there: each frame the
 * menu looks whether one of its buttons was pressed and puts that one's number in the word (1:
 * TV only, 2: TV and GamePad, 3: back), and goes on once there is one. A puts the 2 there; all
 * the rest is the menu's. (B on the GamePad goes back, that's the menu's own. TV only: the
 * GamePad is off then.) Where it is: the start's function has its object in r31. What's found is
 * looked at closely, and left alone if it isn't as known (then a Wii Remote answers, as ever).
 *
 * Nothing of the menu's code is changed. */
#include "start_screen.h"
#include "message.h"
#include <coreinit/alarm.h>
#include <coreinit/memorymap.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <cstdint>
#include <cstring>
#include <vpad/input.h>
#include <wups.h>

/* In the start's object, what it shows, and in that, the question's two parts */
#define START_PAGE   0x18
#define START_SCREEN 0x2C /* 1: TV only, 2: TV and GamePad */
#define PAGE_ASKED   0x58
#define ASKED_ANSWER 0x18 /* 0: not answered */
#define ASKED_TV     0x28 /* what's on the TV: the question */
#define ASKED_DRC    0x2C /* and on the GamePad */
/* In one of those */
#define PART_FLAGS   0x50 /* bit 0: it's all there, and takes a press */
#define PART_PRESSED 0xF0
#define PRESSED_FN   0x8C /* (in its table of functions: tells what was pressed) */
#define TV_AND_GAMEPAD 2
#define NO_TV (-9)

#define LONGEST ((OSTime)OSSecondsToTicks(180))

static volatile uint32_t start; /* the start's object, while it may ask */
static OSTime ends;
static uint32_t held;
static bool told; /* that A answers */

static bool in_data(uint32_t a) { return a >= 0x10000000 && a < 0x50000000 && !(a & 3) && OSIsAddressValid(a); }
static bool in_code(uint32_t a) { return a >= 0x02000100 && a < 0x10000000 && !(a & 3) && OSIsAddressValid(a); }
static uint32_t at(uint32_t a) { return *(const volatile uint32_t *)a; }
/* The address that's there. 0: there's none */
static uint32_t data_at(uint32_t a)
{
    const uint32_t v = in_data(a) ? at(a) : 0;

    return in_data(v) ? v : 0;
}

/* Is that one of its tables of functions? */
static bool is_table(uint32_t a) { return in_data(a) && in_data(a + 0xC) && in_code(at(a + 0xC)); }

/* The start's object (two tables), as it is when the call comes: all just set to 0 */
static bool is_start(uint32_t o)
{
    return in_data(o) && in_data(o + 0x5C) && is_table(at(o)) && is_table(at(o + 8)) && !(at(o + 0x14) >> 16) &&
           !at(o + 0x28) && !at(o + 0x2C) && !at(o + 0x34) && !at(o + 0x38);
}

/* r31 as the menu's function had it: still there, or put away by one of those called since (another
 * plugin may be between the menu and this one) */
static uint32_t find_start(uint32_t r31, uint32_t sp)
{
    const uint32_t first = sp;

    if (is_start(r31))
        return r31;
    for (int i = 0; i < 12; i++) {
        const uint32_t up = at(sp);

        if (up <= sp || up - sp > 0x4000 || (up & 3))
            return 0;
        const uint32_t back = at(up + 4);
        /* (The menu's function goes on there with "lbz r7, 0x30(r31)". Plugins'
         * code isn't among the menu's: past it) */
        if (in_code(back) && at(back) == 0x88FF0030) {
            for (uint32_t a = first; a < up; a += 4)
                if (is_start(at(a)))
                    return at(a);
            return 0;
        }
        sp = up;
    }
    return 0;
}

/* Is it one of the question's parts: does the function that tells what was pressed do so? */
static bool is_part(uint32_t part)
{
    const uint32_t table = part ? data_at(part) : 0;
    const uint32_t f = table && in_data(table + PRESSED_FN) ? at(table + PRESSED_FN) : 0;

    return in_code(f) && at(f) == 0x7C0802A6 /* mflr r0 */ && at(f + 0x44) == 0x38600000 /* li r3, 0 */ &&
           at(f + 0x4C) == (0x807F0000 | PART_PRESSED) /* lwz r3, 0xf0(r31) */ && in_data(part + PART_PRESSED);
}

/* The question's part on the TV, if it's there now and takes an answer. 0: it doesn't */
static uint32_t question(void)
{
    const uint32_t page = data_at(start + START_PAGE), asked = page ? data_at(page + PAGE_ASKED) : 0;
    const uint32_t tv = asked ? data_at(asked + ASKED_TV) : 0, drc = asked ? data_at(asked + ASKED_DRC) : 0;

    return is_part(tv) && is_part(drc) && !at(asked + ASKED_ANSWER) && (at(tv + PART_FLAGS) & 1) &&
           !at(tv + PART_PRESSED) && !at(drc + PART_PRESSED) ? tv : 0;
}

DECL_FUNCTION(int32_t, VPADRead, VPADChan chan, VPADStatus *status, uint32_t count, VPADReadError *error)
{
    const int32_t n = real_VPADRead(chan, status, count, error);

    if (start && n > 0 && chan == VPAD_CHAN_0 && status) {
        const uint32_t now = status[0].hold, before = held;

        held = now;
        if (OSGetTime() > ends)
            start = 0;
        else if ((now & ~before & VPAD_BUTTON_A) || !told) {
            const uint32_t tv = question();

            if (tv && !told) {
                message("ProMote: press A on the GamePad to choose \"TV and GamePad\"", 10, false, false);
                told = true;
            }
            if (tv && (now & ~before & VPAD_BUTTON_A))
                *(volatile uint32_t *)(tv + PART_PRESSED) = TV_AND_GAMEPAD;
        }
    }
    return n;
}

/* Passing it by */
static volatile uint32_t *volatile word; /* while it's changed */
static uint32_t word_was;
static OSAlarm too_long;

static void take_back(void)
{
    volatile uint32_t *w = __atomic_exchange_n(&word, nullptr, __ATOMIC_SEQ_CST);

    if (w)
        *w = word_was;
}

/* The two calls come in one go, unless the start stops between them, with a message, say */
static void on_too_long(OSAlarm *, OSContext *)
{
    take_back();
}

/* Where the "bl" there goes to. 0: it's none */
static uint32_t called(uint32_t a)
{
    const uint32_t w = at(a);
    uint32_t to;

    if ((w & 0xFC000003) != 0x48000001)
        return 0;
    to = a + ((int32_t)(w << 6) >> 6 & ~3);
    return in_code(to) ? to : 0;
}

/* The word, if the start's function goes on at "back" */
static volatile uint32_t *find_word(uint32_t back)
{
    uint32_t to, look, manager;

    if (!in_code(back) || at(back) != 0x88FF0030 /* lbz r7, 0x30(r31): a Wii game? */ ||
        (at(back - 0x38) & 0xFFFF0000) != 0x3FC00000 /* lis r30 */ ||
        (at(back - 0x30) & 0xFFFF0000) != 0x847E0000 /* lwzu r3, x(r30): the menu's manager */ ||
        !(to = called(back + 0xF8)) || !(look = called(to + 0x14)) || at(to + 0x18) != 0x2C030000 /* cmpwi r3, 0 */ ||
        (at(look + 0xC) & 0xFFFF0000) != 0x3FE00000 /* lis r31 */ ||
        (at(look + 0x14) & 0xFFFF0000) != 0x859F0000 /* lwzu r12, x(r31) */ ||
        at(look + 0x2C) != 0x800C0088 /* lwz r0, 0x88(r12) */ || at(look + 0x30) != 0x680C0001 /* xori r12, r0, 1 */)
        return nullptr;
    manager = (at(back - 0x38) << 16) + (int16_t)at(back - 0x30);
    if (manager != (at(look + 0xC) << 16) + (int16_t)at(look + 0x14) || !in_data(manager))
        return nullptr;
    manager = at(manager);
    return in_data(manager) ? (volatile uint32_t *)(manager + 0x88) : nullptr;
}

/* Up the callers (another plugin may be between the menu and this one) */
static volatile uint32_t *find_word_up(uint32_t sp)
{
    for (int i = 0; i < 12; i++) {
        const uint32_t up = at(sp);

        if (up <= sp || up - sp > 0x4000 || (up & 3))
            return nullptr;
        if (volatile uint32_t *w = find_word(at(up + 4)))
            return w;
        sp = up;
    }
    return nullptr;
}

static enum { NO_L, L_HELD, NO_GAMEPAD } gamepad;
static bool passed;     /* by the way above: the check comes next */
static uint32_t object; /* the start's, then */

static void look_at_gamepad(void)
{
    VPADStatus status;
    VPADReadError error = VPAD_READ_UNINITIALIZED;

    /* (The menu has just read it: the next one comes within 5 ms) */
    for (int i = 0; i < 10; i++) {
        memset(&status, 0, sizeof(status));
        if (real_VPADRead(VPAD_CHAN_0, &status, 1, &error) > 0 && error == VPAD_READ_SUCCESS) {
            gamepad = status.hold & VPAD_BUTTON_L ? L_HELD : NO_L;
            return;
        }
        if (error == VPAD_READ_INVALID_CONTROLLER) {
            gamepad = NO_GAMEPAD;
            return;
        }
        OSSleepTicks(OSMillisecondsToTicks(2));
    }
    gamepad = NO_L;
}

DECL_FUNCTION(int32_t, CMPTAcctSetDrcCtrlEnabled, int32_t on)
{
    uint32_t r31;

    asm volatile("mr %0, 31" : "=r"(r31));
    const uint32_t sp = (uint32_t)__builtin_frame_address(0);

    start = 0;
    passed = false;
    take_back();
    /* (First: it saves a setting, which may take longer than the word is to be changed) */
    const int32_t r = real_CMPTAcctSetDrcCtrlEnabled(on);
    if (!on && start_screen_wanted()) {
        /* (Should it ask after all, A answers) */
        held = ~0u; /* (the A that began it is still down) */
        ends = OSGetTime() + LONGEST;
        told = false;
        start = find_start(r31, sp);
        volatile uint32_t *w = find_word_up(sp);
        look_at_gamepad();
        if (w && *w != 1 && gamepad != L_HELD && (gamepad != NO_GAMEPAD || start)) {
            word_was = *w;
            OSCancelAlarm(&too_long);
            OSCreateAlarm(&too_long);
            OSSetAlarm(&too_long, OSMillisecondsToTicks(500), on_too_long);
            *w = 1;
            word = w;
        }
    }
    return r;
}

DECL_FUNCTION(int32_t, ACPGetTitleCmpTitleId, uint32_t hi, uint32_t lo, uint64_t *id)
{
    take_back();
    return real_ACPGetTitleCmpTitleId(hi, lo, id);
}

DECL_FUNCTION(int32_t, CMPTAcctSetScreenType, int32_t type)
{
    passed = word && type == SCREEN_BOTH;
    object = start;
    start = 0;
    take_back();
    if (passed && gamepad == NO_GAMEPAD)
        type = SCREEN_TV;
    start_screen_is(type);
    return real_CMPTAcctSetScreenType(type);
}

DECL_FUNCTION(int32_t, CMPTCheckScreenState)
{
    int32_t r = real_CMPTCheckScreenState();

    if (passed && gamepad == NO_GAMEPAD) {
        if (at(object + START_SCREEN) == 2)
            *(volatile uint32_t *)(object + START_SCREEN) = 1;
    } else if (passed && r == NO_TV) {
        real_CMPTAcctSetScreenType(SCREEN_GAMEPAD);
        r = real_CMPTCheckScreenState();
    }
    passed = false;
    return r;
}

ON_APPLICATION_REQUESTS_EXIT()
{
    start = 0;
    passed = false;
    if (word)
        OSCancelAlarm(&too_long);
    word = nullptr;
}

WUPS_MUST_REPLACE_FOR_PROCESS(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead, WUPS_FP_TARGET_PROCESS_WII_U_MENU);
WUPS_MUST_REPLACE_FOR_PROCESS(CMPTAcctSetDrcCtrlEnabled, WUPS_LOADER_LIBRARY_NN_CMPT, CMPTAcctSetDrcCtrlEnabled, WUPS_FP_TARGET_PROCESS_WII_U_MENU);
WUPS_MUST_REPLACE_FOR_PROCESS(CMPTAcctSetScreenType, WUPS_LOADER_LIBRARY_NN_CMPT, CMPTAcctSetScreenType, WUPS_FP_TARGET_PROCESS_WII_U_MENU);
WUPS_MUST_REPLACE_FOR_PROCESS(ACPGetTitleCmpTitleId, WUPS_LOADER_LIBRARY_NN_ACP, ACPGetTitleCmpTitleId, WUPS_FP_TARGET_PROCESS_WII_U_MENU);
WUPS_MUST_REPLACE_FOR_PROCESS(CMPTCheckScreenState, WUPS_LOADER_LIBRARY_NN_CMPT, CMPTCheckScreenState, WUPS_FP_TARGET_PROCESS_WII_U_MENU);
