#pragma once
#include "../../include/slots.h"
#include <wups/config.h>

/* The settings' pages for ProMote's own layouts (slots.h) */

/* From the plugin's storage, or as they come */
void slots_load(void);
const struct slots *slots_now(void);
/* First of all, each time */
void slots_menu_opened(void);
void slots_add_gamepad_to_menu(WUPSConfigCategoryHandle cat);
void slots_add_default_to_menu(WUPSConfigCategoryHandle cat);
void slots_add_to_menu(WUPSConfigCategoryHandle root);
/* Once the menu is closed: true if they were changed (they're in the storage then; it's
 * still to be saved) */
bool slots_menu_closed(void);
