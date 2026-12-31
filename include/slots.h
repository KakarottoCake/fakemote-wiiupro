#ifndef SLOTS_H
#define SLOTS_H

#include <stdint.h>

/* The eight layouts of a Wii U Pro Controller: the right stick's click held, and the
 * D-pad or A, B, X or Y. In the module's data, where the Wii U plugin (../wiiu-plugin,
 * which uses this file too) puts the user's in. The numbers here are what it stores: only
 * add to them, or change SLOTS_VERSION (1 and 2: before any release) */
#define SLOTS_MAGIC   0x504D534C /* "PMSL" */
#define SLOTS_VERSION 3

enum { SLOT_A, SLOT_B, SLOT_X, SLOT_Y, SLOT_UP, SLOT_DOWN, SLOT_LEFT, SLOT_RIGHT, SLOT_COUNT };

/* What is attached to the Wii Remote the game sees */
enum { ATTACHED_CLASSIC, ATTACHED_NUNCHUK, ATTACHED_NOTHING, ATTACHED_COUNT };

/* The controller's buttons (HOME and the right stick's click keep their work) */
enum {
    KEY_A, KEY_B, KEY_X, KEY_Y, KEY_L, KEY_R, KEY_ZL, KEY_ZR, KEY_PLUS, KEY_MINUS, KEY_LSTICK,
    KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT,
    /* The sticks, either in this order */
    KEY_LS_UP, KEY_LS_DOWN, KEY_LS_LEFT, KEY_LS_RIGHT, KEY_RS_UP, KEY_RS_DOWN, KEY_RS_LEFT, KEY_RS_RIGHT,
    KEY_COUNT
};

/* What a button does with a Nunchuk or nothing (then none of the Nunchuk's) */
enum {
    DO_NOTHING, DO_A, DO_B, DO_1, DO_2, DO_PLUS, DO_MINUS, DO_UP, DO_DOWN, DO_LEFT, DO_RIGHT,
    DO_C, DO_Z,
    DO_SHAKE, DO_SHAKE_NUNCHUK,
    DO_TILT,       /* held: the right stick tilts the Remote */
    DO_SHAKE_TILT, /* a shake, but with the right stick moved a tilt */
    DO_TILT_SIDE, DO_SHAKE_TILT_SIDE, /* the same, the Remote held sideways */
    /* As far as the stick goes; a button: all the way */
    DO_STICK_UP, DO_STICK_DOWN, DO_STICK_LEFT, DO_STICK_RIGHT, /* the Nunchuk's */
    DO_AIM_UP, DO_AIM_DOWN, DO_AIM_LEFT, DO_AIM_RIGHT,         /* the pointer */
    DO_COUNT
};
/* And with a Classic Controller */
enum {
    DO_CLASSIC_NOTHING, DO_CLASSIC_A, DO_CLASSIC_B, DO_CLASSIC_X, DO_CLASSIC_Y, DO_CLASSIC_PLUS,
    DO_CLASSIC_MINUS, DO_CLASSIC_UP, DO_CLASSIC_DOWN, DO_CLASSIC_LEFT, DO_CLASSIC_RIGHT,
    DO_CLASSIC_L, DO_CLASSIC_R, DO_CLASSIC_ZL, DO_CLASSIC_ZR,
    DO_CLASSIC_LS_UP, DO_CLASSIC_LS_DOWN, DO_CLASSIC_LS_LEFT, DO_CLASSIC_LS_RIGHT,
    DO_CLASSIC_RS_UP, DO_CLASSIC_RS_DOWN, DO_CLASSIC_RS_LEFT, DO_CLASSIC_RS_RIGHT, /* (the pointer too) */
    DO_CLASSIC_COUNT
};

#define SLOT_SPEED_NORMAL 4 /* in quarters */

struct slot {
    uint8_t attached;
    uint8_t pointer_stays;    /* where it's left; 0: it springs back to the middle */
    uint8_t pointer_hidden;   /* at first */
    int8_t height;            /* the pointer's middle, in steps down (R3 with R is one) */
    uint8_t speed;            /* the pointer's, SLOT_SPEED_NORMAL: as other controllers have */
    uint8_t reach_x, reach_y; /* how far the pointer goes from its middle, sideways and up
                               * or down: in % of the way to the screen's edge */
    uint8_t buttons[ATTACHED_COUNT][KEY_COUNT]; /* DO_..., a set for each */
};
#ifdef __cplusplus
static_assert(
#else
_Static_assert(
#endif
    sizeof(struct slot) == 76, "as it's stored");

struct slots {
    uint32_t magic, version;
    uint8_t start;   /* the one a game starts with: SLOT_... */
    uint8_t gamepad_off; /* the Wii VC's own GamePad support instead (gamepad.c) */
    uint8_t wii_gamepad_off; /* no GamePad in plain Wii mode (gamepad_bus.c) */
    uint8_t one_mode; /* 1: each game starts with that one; 0: with its own, once switched (game_modes.c) */
    struct slot slot[SLOT_COUNT];
};
extern struct slots slots;

#endif
