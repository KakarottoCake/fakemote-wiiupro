#pragma once
#include <stddef.h>
#include <stdint.h>
#include "../../include/slots.h"
#ifdef __cplusplus
extern "C" {
#endif
/* The two boot files, both called c2w.img: title 10004000's, for plain Wii mode, and
 * 10004001's, for Wii VC titles */
enum { C2W_WII, C2W_WII_VC };
/* Patches one of them (encrypted, as on the console) in place.
 * expect_sha1: of its body; NULL: Nintendo's. (Another: for ../test only)
 * For plain Wii mode (else not used), own: the IOS slots ProMote stays out of, a bit
 * each (slot_scan.h); not_nintendont: 1: and out of Nintendont, 2: there for the GamePad only.
 * slots: ProMote's layouts, NULL: as they come.
 * 0, or a negative step number; the buffer isn't to be used then. */
int c2w_patch(int which, uint8_t *img, size_t size, const uint8_t key[16], const uint8_t *expect_sha1,
              const uint32_t own[8], int not_nintendont, const struct slots *slots);
/* ProMote's layouts as they come */
void c2w_default_slots(struct slots *slots);
#ifdef __cplusplus
}
#endif
