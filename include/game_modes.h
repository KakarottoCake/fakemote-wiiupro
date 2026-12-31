#ifndef GAME_MODES_H
#define GAME_MODES_H

#include "types.h"

/* The layout last switched to in each game (game_modes.c), if the settings say so */

/* The one a title starts with: its own, else the settings' */
int game_mode(u64 title);
/* Switched to this one: stored a little later */
void game_mode_chosen(int slot);
/* Every tick (5 ms) */
void game_modes_tick(void);

#endif
