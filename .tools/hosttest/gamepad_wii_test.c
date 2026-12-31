/* Host test of source/gamepad.c in plain Wii mode, with a made-up bus */
#include <stdio.h>
#include <string.h>
#include "bt_ds4.h"
#include "gamepad.h"
#include "input_device.h"
#include "slots.h"
#include "utils.h"
static egc_input_device_t *in;
static int adds, removes, bad, asked;
static u8 wii[9] = { 0, 0, 0, 0, 0x7B, 0x7E, 0x83, 0x7D, 0x0C };
static bool fresh;
const egc_device_description_t bt_ds4_pro_description = { .num_leds = 4 };
struct slots slots;
void dbglog(u8 code, u8 a, u16 b, u16 c) { (void)code; (void)a; (void)b; (void)c; }
bool gamepad_alone(void) { return false; }
bool gamepad_bus_tick(u8 *s) { asked++; if (fresh) memcpy(s, wii, 9); return fresh; }
bool input_device_add(egc_input_device_t *d) { in = d; adds++; return true; }
void input_device_handle_removed(egc_input_device_t *d, void *u) { (void)u; if (d == in) { in = NULL; removes++; } }
bool bt_ds4_pro_unused(u8 *b) { memset(b, 0x77, 6); return true; }
#define CHECK(c, t) do { if (c) printf("  ok   gamepad, Wii mode: %s\n", t); else { printf("  FAIL gamepad, Wii mode: %s (line %d)\n", t, __LINE__); bad++; } } while (0)
/* n ticks, a read every other one; counts: does it move on? */
static void run(int n, bool counts) { for (int i = 0; i < n; i++) { fresh = i & 1; if (fresh && counts) wii[0] += 18; gamepad_tick_wii(); } }
static void silent(int n) { fresh = false; while (n--) gamepad_tick_wii(); }
int main(void)
{
    slots.wii_gamepad_off = 1; run(10, true); CHECK(!asked, "switched off: the bus left alone"); slots.wii_gamepad_off = 0;
    wii[2] = 0x80; run(400, false); CHECK(!adds, "answers, but always the same: nothing");
    wii[2] = 0; run(20, true); CHECK(!adds, "live, nothing pressed: no player");
    wii[2] = 0x80; run(2, true); CHECK(adds == 1 && in && in->state.gamepad.buttons == BIT(EGC_GAMEPAD_BUTTON_EAST), "A: a player, with A");
    CHECK(!in->state.gamepad.axes[EGC_GAMEPAD_AXIS_LEFTX] && !in->state.gamepad.axes[EGC_GAMEPAD_AXIS_RIGHTY], "the sticks' middles");
    wii[4] = 0xFF; run(100, true); silent(150); CHECK(in->state.gamepad.buttons && in->state.gamepad.axes[EGC_GAMEPAD_AXIS_LEFTX] == 32767, "0.75 s without news: still held");
    silent(60); CHECK(!in->state.gamepad.buttons && !in->state.gamepad.axes[EGC_GAMEPAD_AXIS_LEFTX] && !removes, "a second: let go, but still there");
    run(300, false); CHECK(!in->state.gamepad.buttons, "answers again, all the same: still");
    run(4, true); CHECK(in->state.gamepad.buttons && adds == 1, "live again: goes on, the same player");
    gamepad_hung_up(in); run(100, true); CHECK(removes == 1 && !in, "hung up on: gone, though A is held");
    wii[2] = 0; run(500, true); wii[2] = 0x40; run(2, true); CHECK(adds == 2 && in, "back with the next press");
    return bad != 0;
}
