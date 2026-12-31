/* A message on the screen, on the Wii U's side: message.cpp */
#pragma once
void message_init(void);
/* For so many seconds. bad: red. late: kept till one can be shown (as the console starts) */
void message(const char *text, float seconds, bool bad, bool late);
