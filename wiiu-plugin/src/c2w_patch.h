#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* The stock file's SHA-1 of the body, as its header has it */
extern const uint8_t c2w_stock_sha1[20];
/* Patches plain Wii mode's c2w.img (encrypted, as on the console) in place.
 * own: the IOS slots ProMote stays out of, a bit each (slot_scan.h).
 * not_nintendont: and out of Nintendont.
 * 0, or a negative step number; the buffer isn't to be used then. */
int c2w_patch(uint8_t *img, size_t size, const uint8_t key[16], const uint8_t expect_sha1[20],
              const uint32_t own[8], int not_nintendont);
#ifdef __cplusplus
}
#endif
