#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Finds the IOS slots with a fakemote or ProMote of their own (a d2x module): two of
 * them at the same addresses would overwrite each other.
 *
 * read() gives a file of the Wii mode's system storage, whole or its first `most`
 * bytes (0: whole), in memory from malloc; NULL: not there or not read, *size 0 if
 * it isn't there at all, else 1. The path is from the storage's top. */
typedef uint8_t *(*slot_read_fn)(void *arg, const char *path, size_t most, size_t *size);

/* Looks at one slot. 1: has its own, 0: hasn't, -1: couldn't tell */
int slot_has_own(int slot, slot_read_fn read, void *arg);
#ifdef __cplusplus
}
#endif
