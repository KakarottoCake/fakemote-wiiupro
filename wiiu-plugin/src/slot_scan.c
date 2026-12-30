#include "slot_scan.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TMD_COUNT    0x1DE
#define TMD_CONTENTS 0x1E4
#define SHARED       0x8000
#define D2X_MAGIC    0x1EE7C105
/* A module's file: the smallest and the largest looked into */
#define SMALLEST 0x2000
#define LARGEST  0x100000

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
}

static int has_text(const uint8_t *p, size_t n, const char *text)
{
    const size_t len = strlen(text);
    const uint8_t *end = p + n;

    while ((size_t)(end - p) >= len && (p = (const uint8_t *)memchr(p, text[0], end - p - len + 1))) {
        if (memcmp(p, text, len) == 0)
            return 1;
        p++;
    }
    return 0;
}

int slot_has_own(int slot, slot_read_fn read, void *arg)
{
    char path[80];
    uint8_t *tmd, *file;
    size_t size = 0, len = 0;
    int count, result = 0;

    snprintf(path, sizeof(path), "/title/00000001/%08x/content/title.tmd", (unsigned)slot);
    if (!(tmd = read(arg, path, 0, &size)))
        return size ? -1 : 0; /* (No such slot) */
    if (size < TMD_CONTENTS || get32(tmd) != 0x00010001 ||
        (count = tmd[TMD_COUNT] << 8 | tmd[TMD_COUNT + 1]) == 0 ||
        size < TMD_CONTENTS + 36u * count) {
        free(tmd);
        return -1;
    }
    /* Only a d2x cIOS starts such a module: its first file says what it is */
    if (!(tmd[TMD_CONTENTS + 6] & (SHARED >> 8))) {
        snprintf(path, sizeof(path), "/title/00000001/%08x/content/%08x.app", (unsigned)slot,
                 (unsigned)get32(tmd + TMD_CONTENTS));
        file = read(arg, path, 64, &len);
        if (!file)
            result = -1;
        else if (len >= 4 && get32(file) == D2X_MAGIC)
            result = 2;
        free(file);
    }
    if (result != 2) {
        free(tmd);
        return result;
    }
    /* (The added modules are the last ones) */
    result = 0;
    for (int i = count; i-- > 1 && result != 1;) {
        const uint8_t *c = tmd + TMD_CONTENTS + 36 * i;

        if (c[6] & (SHARED >> 8) || get32(c + 8) || get32(c + 12) < SMALLEST || get32(c + 12) > LARGEST)
            continue;
        snprintf(path, sizeof(path), "/title/00000001/%08x/content/%08x.app", (unsigned)slot, (unsigned)get32(c));
        file = read(arg, path, 0, &len);
        if (!file)
            result = -1;
        else if (has_text(file, len, "$IOSVersion: FAKEMOTE"))
            result = 1;
        free(file);
    }
    free(tmd);
    return result;
}
