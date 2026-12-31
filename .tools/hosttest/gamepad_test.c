/* Host test of source/gamepad.c, with made-up memory round a made-up queue */
#include <stdio.h>
#include <string.h>
#include "bt_ds4.h"
#include "gamepad.h"
#include "input_device.h"
#include "slots.h"
#include "utils.h"
void dbglog(u8 code, u8 a, u16 b, u16 c) { (void)code; (void)a; (void)b; (void)c; }

static _Alignas(16) u8 room[4 + 0x6A10 + 0x272C + 8];
static egc_input_device_t *in;
static int adds, removes, bad;
static bool full, unused = true;
const egc_device_description_t bt_ds4_pro_description = { .num_leds = 4 };
struct slots slots;
static bool alone;
bool gamepad_alone(void) { return alone; }
bool input_device_add(egc_input_device_t *d) { if (full) return false; in = d; adds++; return true; }
void input_device_handle_removed(egc_input_device_t *d, void *u) { (void)u; if (d == in) { in = NULL; removes++; } }
bool bt_ds4_pro_unused(u8 *b) { memset(b, 0x77, 6); return unused; }
bool gamepad_bus_tick(u8 *state) { (void)state; return false; } /* (gamepad_wii_test.c) */
#define CHECK(c, t) do { if (c) printf("  ok   gamepad: %s\n", t); else { printf("  FAIL gamepad: %s (line %d)\n", t, __LINE__); bad++; } } while (0)

int main(void)
{
    /* (the listener's place aligned for a PC's longer addresses) */
    const uintptr_t q = (uintptr_t)room + 4 + 0x6A10;
    u8 *b = (u8 *)q - 0x1040;
    void *volatile *listens = (void *volatile *)(q + 0x24);
    volatile u32 *connected = (volatile u32 *)(q + 0x272C);
    volatile u8 *in_use = (volatile u8 *)(q + 0x252C);
    static const u8 remote[6] = { 1, 2, 3, 4, 5, 6 }, other[6] = { 9, 2, 3, 4, 5, 6 };
    egc_input_device_t pro;
    u8 a[6];
#define TICK(n) for (int i_ = 0; i_ < (n); i_++) gamepad_tick(q)
#define BUTTONS (in->state.gamepad.buttons)
#define AXIS(x) (in->state.gamepad.axes[EGC_GAMEPAD_AXIS_##x])

    memset(b + 4, 0x80, 4);
    *connected = 1; b[2] = 0x80; b[0] = 1; gamepad_take(q); TICK(5);
    CHECK(*connected == 1 && !*listens && !adds && !*in_use, "another version of OH1: nothing touched");
    *connected = 0; b[2] = b[0] = 0;
    *(u32 *)(q - 0x6A08) = (u32)q + 0x272C; /* r570's */
    gamepad_take(q); b[2] = 0x80; b[0] = 1; TICK(5);
    CHECK(!*listens && !adds && !*in_use, "started with the Wii Remote: nothing");
    b[2] = b[0] = 0; *connected = 1; *listens = room; slots.gamepad_off = 1; gamepad_take(q);
    CHECK(*connected == 1 && *listens == room, "switched off in the settings: left alone");
    slots.gamepad_off = 0; gamepad_take(q);
    CHECK(!*connected && *listens && *listens != room, "started with the GamePad: taken over");
    *connected = 1; alone = true; gamepad_take(q); CHECK(!*connected, "in Nintendont too"); alone = false;
    ((void (*)(int))*listens)(-1); gamepad_take(q); CHECK(!*connected, "once more: no harm");
    *(u32 *)(q - 0x6A08) = 0; *connected = 1; gamepad_take(q); CHECK(*connected == 1, "neither version: not taken");
    *(u32 *)(q - 0x5920) = (u32)q + 0x272C; gamepad_take(q); CHECK(!*connected, "r590: known too");
    *(u32 *)(q - 0x5920) = 0; *(u32 *)(q - 0x69BC) = (u32)q + 0x2730; *connected = 7; connected[1] = 1; alone = true; gamepad_take(q);
    CHECK(connected[1] == 1, "r569 in Nintendont: left to its own support"); alone = false; gamepad_take(q);
    CHECK(*connected == 7 && !connected[1], "r569: its own word, four bytes on"); *connected = 0;

    b[2] = 0x80; TICK(3); CHECK(!adds, "no read yet: nothing");
    b[2] = 0; b[0] = 1; b[4] = 0x7B; b[5] = 0x7E; b[6] = 0x83; b[7] = 0x7D; TICK(400);
    CHECK(!adds && !*in_use, "lies there: no player, and not in use");
    b[4] = 0xF0; TICK(1); CHECK(!adds && *in_use, "a stick: in use"); b[4] = 0x7B;
    b[2] = 0x80; full = true; TICK(1); CHECK(!in, "no room for it");
    b[2] = 0; full = false; TICK(1); b[2] = 0x80; TICK(5);
    CHECK(adds == 1 && in && in->desc->num_leds == 4 && in->driver && in->connection == EGC_CONNECTION_BT, "a press: a player, once");
    CHECK(!AXIS(LEFTX) && !AXIS(LEFTY) && !AXIS(RIGHTX) && !AXIS(RIGHTY), "its sticks' middles are where they were");
    static const struct { u8 at, bit, is; } keys[] = {
        { 2, 0x80, EGC_GAMEPAD_BUTTON_EAST }, { 2, 0x40, EGC_GAMEPAD_BUTTON_SOUTH }, { 2, 0x20, EGC_GAMEPAD_BUTTON_NORTH },
        { 2, 0x10, EGC_GAMEPAD_BUTTON_WEST }, { 2, 0x08, EGC_GAMEPAD_BUTTON_DPAD_LEFT }, { 2, 0x04, EGC_GAMEPAD_BUTTON_DPAD_RIGHT },
        { 2, 0x02, EGC_GAMEPAD_BUTTON_DPAD_UP }, { 2, 0x01, EGC_GAMEPAD_BUTTON_DPAD_DOWN }, { 3, 0x80, EGC_GAMEPAD_BUTTON_LEFT_PADDLE1 },
        { 3, 0x40, EGC_GAMEPAD_BUTTON_RIGHT_PADDLE1 }, { 3, 0x20, EGC_GAMEPAD_BUTTON_LEFT_SHOULDER }, { 3, 0x10, EGC_GAMEPAD_BUTTON_RIGHT_SHOULDER },
        { 3, 0x08, EGC_GAMEPAD_BUTTON_START }, { 3, 0x04, EGC_GAMEPAD_BUTTON_BACK }, { 3, 0x02, EGC_GAMEPAD_BUTTON_GUIDE },
        { 8, 0x80, EGC_GAMEPAD_BUTTON_LEFT_STICK }, { 8, 0x40, EGC_GAMEPAD_BUTTON_RIGHT_STICK },
    };
    int right = 0;
    b[2] = 0;
    for (int i = 0; i < ARRAY_SIZE(keys); i++) { b[8] = 0x3F; b[keys[i].at] |= keys[i].bit; TICK(1); right += BUTTONS == BIT(keys[i].is); b[keys[i].at] = 0; }
    CHECK(right == ARRAY_SIZE(keys), "each button is the right one, the battery none");
    b[3] = 1; TICK(1); CHECK(!BUTTONS, "SYNC: none"); b[3] = 0;
    b[4] = 0x7B + 75; b[5] = 0x7E - 75; b[6] = 0x83 + 36; b[7] = 0xFF; TICK(1);
    CHECK(AXIS(LEFTX) == 32767 && AXIS(LEFTY) == -32767 && AXIS(RIGHTX) > 16000 && AXIS(RIGHTX) < 16800 && AXIS(RIGHTY) == 32767, "the sticks, all the way and half");

    memset(&pro, 0, sizeof(pro));
    CHECK(!gamepad_address(&pro, a), "another controller borrows nothing");
    CHECK(gamepad_address(in, a) && a[0] == 0x77, "no Wii Remote paired: a Pro Controller's address");
    unused = false; CHECK(!gamepad_address(in, a), "nor one of those: none");
    gamepad_lend(remote); CHECK(gamepad_address(in, a) && !memcmp(a, remote, 6), "a Wii Remote's");
    gamepad_claim(other); CHECK(gamepad_address(in, a), "another Wii Remote comes: still");
    gamepad_claim(remote); CHECK(!gamepad_address(in, a), "that one comes: not any more");

    b[2] = 0x80; TICK(1); gamepad_hung_up(&pro); TICK(1); CHECK(!removes, "another is hung up on: nothing");
    gamepad_hung_up(in); TICK(100); CHECK(removes == 1 && !in, "hung up on: gone, though A is held");
    b[2] = 0; TICK(1); b[2] = 0x40; TICK(1); CHECK(!in, "a press right after: not yet");
    TICK(400); CHECK(!in, "nor later, still held");
    b[2] = 0; TICK(5); CHECK(!in, "and when let go"); b[2] = 0x40; TICK(1); CHECK(in && adds == 2, "back with the next press");
    return bad != 0;
}
