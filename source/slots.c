#include "slots.h"

/* The buttons, as they come */
#define WITH_CLASSIC                                                                               \
    [ATTACHED_CLASSIC] = {                                                                         \
        [KEY_A] = DO_CLASSIC_A, [KEY_B] = DO_CLASSIC_B, [KEY_X] = DO_CLASSIC_X, [KEY_Y] = DO_CLASSIC_Y,\
        [KEY_L] = DO_CLASSIC_L, [KEY_R] = DO_CLASSIC_R, [KEY_ZL] = DO_CLASSIC_ZL, [KEY_ZR] = DO_CLASSIC_ZR,\
        [KEY_PLUS] = DO_CLASSIC_PLUS, [KEY_MINUS] = DO_CLASSIC_MINUS, [KEY_UP] = DO_CLASSIC_UP,    \
        [KEY_DOWN] = DO_CLASSIC_DOWN, [KEY_LEFT] = DO_CLASSIC_LEFT, [KEY_RIGHT] = DO_CLASSIC_RIGHT,\
        [KEY_LS_UP] = DO_CLASSIC_LS_UP, [KEY_LS_DOWN] = DO_CLASSIC_LS_DOWN,                        \
        [KEY_LS_LEFT] = DO_CLASSIC_LS_LEFT, [KEY_LS_RIGHT] = DO_CLASSIC_LS_RIGHT,                  \
        [KEY_RS_UP] = DO_CLASSIC_RS_UP, [KEY_RS_DOWN] = DO_CLASSIC_RS_DOWN,                        \
        [KEY_RS_LEFT] = DO_CLASSIC_RS_LEFT, [KEY_RS_RIGHT] = DO_CLASSIC_RS_RIGHT                   \
    }
#define WITH_NUNCHUK                                                                               \
    [ATTACHED_NUNCHUK] = {                                                                         \
        [KEY_A] = DO_A, [KEY_B] = DO_B, [KEY_X] = DO_2, [KEY_Y] = DO_1, [KEY_L] = DO_C,            \
        [KEY_R] = DO_SHAKE_TILT, [KEY_ZL] = DO_Z, [KEY_ZR] = DO_B, [KEY_PLUS] = DO_PLUS,           \
        [KEY_MINUS] = DO_MINUS, [KEY_LSTICK] = DO_SHAKE_NUNCHUK, [KEY_UP] = DO_UP,                 \
        [KEY_DOWN] = DO_DOWN, [KEY_LEFT] = DO_LEFT, [KEY_RIGHT] = DO_RIGHT,                        \
        [KEY_LS_UP] = DO_STICK_UP, [KEY_LS_DOWN] = DO_STICK_DOWN,                                  \
        [KEY_LS_LEFT] = DO_STICK_LEFT, [KEY_LS_RIGHT] = DO_STICK_RIGHT,                            \
        [KEY_RS_UP] = DO_AIM_UP, [KEY_RS_DOWN] = DO_AIM_DOWN,                                      \
        [KEY_RS_LEFT] = DO_AIM_LEFT, [KEY_RS_RIGHT] = DO_AIM_RIGHT                                 \
    }
/* (Held sideways: up is its right) */
#define WITH_NOTHING                                                                               \
    [ATTACHED_NOTHING] = {                                                                         \
        [KEY_A] = DO_2, [KEY_X] = DO_2, [KEY_B] = DO_1, [KEY_Y] = DO_1, [KEY_L] = DO_A,            \
        [KEY_R] = DO_SHAKE_TILT_SIDE, [KEY_ZL] = DO_B, [KEY_ZR] = DO_B, [KEY_PLUS] = DO_PLUS,      \
        [KEY_MINUS] = DO_MINUS, [KEY_UP] = DO_RIGHT, [KEY_DOWN] = DO_LEFT,                         \
        [KEY_LEFT] = DO_UP, [KEY_RIGHT] = DO_DOWN,                                                 \
        [KEY_LS_UP] = DO_RIGHT, [KEY_LS_DOWN] = DO_LEFT,                                           \
        [KEY_LS_LEFT] = DO_UP, [KEY_LS_RIGHT] = DO_DOWN,                                           \
        [KEY_RS_UP] = DO_AIM_UP, [KEY_RS_DOWN] = DO_AIM_DOWN,                                      \
        [KEY_RS_LEFT] = DO_AIM_LEFT, [KEY_RS_RIGHT] = DO_AIM_RIGHT                                 \
    }
#define ANY_POINTER .speed = SLOT_SPEED_NORMAL, .reach_x = 100, .reach_y = 100

struct slots slots = {
    .magic = SLOTS_MAGIC,
    .version = SLOTS_VERSION,
    .start = SLOT_RIGHT,
    .slot = {
        [SLOT_UP] = {
            .attached = ATTACHED_NUNCHUK, ANY_POINTER,
            .buttons = { WITH_CLASSIC, WITH_NUNCHUK, WITH_NOTHING },
        },
        [SLOT_DOWN] = {
            .attached = ATTACHED_NUNCHUK, .pointer_stays = 1, ANY_POINTER,
            .buttons = { WITH_CLASSIC, WITH_NUNCHUK, WITH_NOTHING },
        },
        [SLOT_LEFT] = {
            .attached = ATTACHED_NOTHING, ANY_POINTER,
            .buttons = { WITH_CLASSIC, WITH_NUNCHUK, WITH_NOTHING },
        },
        [SLOT_RIGHT] = {
            .attached = ATTACHED_CLASSIC, .pointer_hidden = 1, ANY_POINTER,
            .buttons = { WITH_CLASSIC, WITH_NUNCHUK, WITH_NOTHING },
        },
        /* Classic Controller, L and ZL, R and ZR the other way round */
        [SLOT_A] = {
            .attached = ATTACHED_CLASSIC, .pointer_hidden = 1, ANY_POINTER,
            .buttons = {
                WITH_NUNCHUK, WITH_NOTHING,
                [ATTACHED_CLASSIC] = {
                    [KEY_A] = DO_CLASSIC_A, [KEY_B] = DO_CLASSIC_B, [KEY_X] = DO_CLASSIC_X,
                    [KEY_Y] = DO_CLASSIC_Y, [KEY_L] = DO_CLASSIC_ZL, [KEY_R] = DO_CLASSIC_ZR,
                    [KEY_ZL] = DO_CLASSIC_L, [KEY_ZR] = DO_CLASSIC_R,
                    [KEY_PLUS] = DO_CLASSIC_PLUS, [KEY_MINUS] = DO_CLASSIC_MINUS,
                    [KEY_UP] = DO_CLASSIC_UP, [KEY_DOWN] = DO_CLASSIC_DOWN,
                    [KEY_LEFT] = DO_CLASSIC_LEFT, [KEY_RIGHT] = DO_CLASSIC_RIGHT,
                    [KEY_LS_UP] = DO_CLASSIC_LS_UP, [KEY_LS_DOWN] = DO_CLASSIC_LS_DOWN,
                    [KEY_LS_LEFT] = DO_CLASSIC_LS_LEFT, [KEY_LS_RIGHT] = DO_CLASSIC_LS_RIGHT,
                    [KEY_RS_UP] = DO_CLASSIC_RS_UP, [KEY_RS_DOWN] = DO_CLASSIC_RS_DOWN,
                    [KEY_RS_LEFT] = DO_CLASSIC_RS_LEFT, [KEY_RS_RIGHT] = DO_CLASSIC_RS_RIGHT,
                },
            },
        },
        /* A Nunchuk, for games with much shaking: that on Y and X. (B is on ZR alone) */
        [SLOT_B] = {
            .attached = ATTACHED_NUNCHUK, ANY_POINTER,
            .buttons = {
                WITH_CLASSIC, WITH_NOTHING,
                [ATTACHED_NUNCHUK] = {
                    [KEY_A] = DO_A, [KEY_B] = DO_2, [KEY_X] = DO_SHAKE_NUNCHUK, [KEY_Y] = DO_SHAKE,
                    [KEY_L] = DO_C, [KEY_R] = DO_SHAKE_TILT, [KEY_ZL] = DO_Z, [KEY_ZR] = DO_B,
                    [KEY_PLUS] = DO_PLUS, [KEY_MINUS] = DO_MINUS, [KEY_LSTICK] = DO_1,
                    [KEY_UP] = DO_UP, [KEY_DOWN] = DO_DOWN, [KEY_LEFT] = DO_LEFT, [KEY_RIGHT] = DO_RIGHT,
                    [KEY_LS_UP] = DO_STICK_UP, [KEY_LS_DOWN] = DO_STICK_DOWN,
                    [KEY_LS_LEFT] = DO_STICK_LEFT, [KEY_LS_RIGHT] = DO_STICK_RIGHT,
                    [KEY_RS_UP] = DO_AIM_UP, [KEY_RS_DOWN] = DO_AIM_DOWN,
                    [KEY_RS_LEFT] = DO_AIM_LEFT, [KEY_RS_RIGHT] = DO_AIM_RIGHT,
                },
            },
        },
        /* Metroid Prime Trilogy: its view is level with the pointer 5 steps down. L and R
         * held are its visor and beam menus, the right stick chooses */
        [SLOT_X] = {
            .attached = ATTACHED_NUNCHUK, .height = 5, ANY_POINTER,
            .buttons = {
                WITH_CLASSIC, WITH_NOTHING,
                [ATTACHED_NUNCHUK] = {
                    [KEY_ZL] = DO_Z,              /* lock on */
                    [KEY_ZR] = DO_A,              /* fire */
                    [KEY_L] = DO_MINUS,           /* visors */
                    [KEY_R] = DO_PLUS,            /* beams */
                    [KEY_B] = DO_B,               /* jump */
                    [KEY_A] = DO_C,               /* morph ball */
                    [KEY_Y] = DO_DOWN,            /* missile */
                    [KEY_X] = DO_SHAKE_NUNCHUK,   /* grapple */
                    [KEY_PLUS] = DO_1,
                    [KEY_MINUS] = DO_2,
                    [KEY_UP] = DO_SHAKE,
                    [KEY_DOWN] = DO_DOWN,
                    [KEY_LEFT] = DO_TILT,
                    [KEY_RIGHT] = DO_1,
                    [KEY_LS_UP] = DO_STICK_UP, [KEY_LS_DOWN] = DO_STICK_DOWN,
                    [KEY_LS_LEFT] = DO_STICK_LEFT, [KEY_LS_RIGHT] = DO_STICK_RIGHT,
                    [KEY_RS_UP] = DO_AIM_UP, [KEY_RS_DOWN] = DO_AIM_DOWN,
                    [KEY_RS_LEFT] = DO_AIM_LEFT, [KEY_RS_RIGHT] = DO_AIM_RIGHT,
                },
            },
        },
        /* A Wii Remote held upright, nothing attached: either stick aims */
        [SLOT_Y] = {
            .attached = ATTACHED_NOTHING, ANY_POINTER,
            .buttons = {
                WITH_CLASSIC, WITH_NUNCHUK,
                [ATTACHED_NOTHING] = {
                    [KEY_A] = DO_A, [KEY_B] = DO_B, [KEY_X] = DO_2, [KEY_Y] = DO_1,
                    [KEY_L] = DO_A, [KEY_R] = DO_SHAKE_TILT, [KEY_ZL] = DO_B, [KEY_ZR] = DO_B,
                    [KEY_PLUS] = DO_PLUS, [KEY_MINUS] = DO_MINUS, [KEY_UP] = DO_UP,
                    [KEY_DOWN] = DO_DOWN, [KEY_LEFT] = DO_LEFT, [KEY_RIGHT] = DO_RIGHT,
                    [KEY_LS_UP] = DO_AIM_UP, [KEY_LS_DOWN] = DO_AIM_DOWN,
                    [KEY_LS_LEFT] = DO_AIM_LEFT, [KEY_LS_RIGHT] = DO_AIM_RIGHT,
                    [KEY_RS_UP] = DO_AIM_UP, [KEY_RS_DOWN] = DO_AIM_DOWN,
                    [KEY_RS_LEFT] = DO_AIM_LEFT, [KEY_RS_RIGHT] = DO_AIM_RIGHT,
                },
            },
        },
    },
};
