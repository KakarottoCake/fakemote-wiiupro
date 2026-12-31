/* The GamePad on the Wii U Menu's question before Wii mode: start_screen.cpp */
#pragma once
enum { SCREEN_TV = 1, SCREEN_GAMEPAD = 2, SCREEN_BOTH = 3 }; /* (nn_cmpt's screen types) */
bool start_screen_wanted(void);  /* (main.cpp: is the GamePad to be a controller in Wii mode?) */
void start_screen_is(int type);  /* (main.cpp) */
