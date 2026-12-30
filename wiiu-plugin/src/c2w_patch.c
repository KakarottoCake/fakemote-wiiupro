/* Puts the hook and ProMote (../hook, made by its build.sh) into plain Wii
 * mode's boot program (cafe2wii, OSv0), called before the jump into the first IOS */
#include "c2w_patch.h"
#include "hook_bin.h"
#include <mbedtls/aes.h>
#include <mbedtls/sha1.h>
#include <stdlib.h>
#include <string.h>

#define HDR 0x200

const uint8_t c2w_stock_sha1[20] = {
    0x07, 0xd8, 0x60, 0xa3, 0xdb, 0xe2, 0xa6, 0x73, 0x70, 0x7b,
    0xde, 0x04, 0x40, 0xea, 0x10, 0xdb, 0x78, 0x28, 0xb1, 0x1f };

/* Where the pieces that bring the hook along and call it go: text for a print-out
 * nothing in this program prints (0xEAD0..0xEF10: no pointer into it); and the
 * instructions that call them, whose work they do too (see boot.S) */
#define BOOT_AT   0xEAD0
#define BOOT_ROOM 0x440
#define BOOT_WAS  0x7076723A /* "pvr:" */
/* The hook: over the program's debug information, which nothing loads, as a
 * second part of the program for the image's loader to put into memory (behind
 * this file, which MCP loads to 0x01000000); boot.S takes it from there */
static const struct { uint32_t at, was, to; } calls[3] = {
    { 0x96A0, 0xEB001343, BOOT_A }, /* bl: the changeover to the Wii's memory layout */
    { 0x96B0, 0xEBFFFF84, BOOT_B }, /* bl: the first IOS' image to its place */
    { 0x9C3C, 0xE3A02401, BOOT_C }, /* mov r2, #0x01000000 */
};
#define ELF_AT    0x7C4
#define HOOK_OFF  0xF800     /* in the ELF; its only part ends at 0xF3A0 */
#define HOOK_MEM  0x01700000
#define PH2_AT    (ELF_AT + 0x54)
_Static_assert(sizeof(boot_bin) <= BOOT_ROOM, "no room for the boot piece");
_Static_assert(HOOK_OFF + sizeof(hook_bin) <= 0x309A8, "no room for the hook");

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
}

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v;
}

static int crypt_body(int mode, uint8_t *body, size_t n, const uint8_t key[16])
{
    mbedtls_aes_context aes;
    uint8_t iv[16] = { 0 }; /* (Not the real one: only the first block's plain
                             * text comes out wrong, and goes back as it was) */
    int r;

    mbedtls_aes_init(&aes);
    r = mode == MBEDTLS_AES_DECRYPT ? mbedtls_aes_setkey_dec(&aes, key, 128)
                                    : mbedtls_aes_setkey_enc(&aes, key, 128);
    if (r == 0)
        r = mbedtls_aes_crypt_cbc(&aes, mode, n, iv, body, body);
    mbedtls_aes_free(&aes);
    return r;
}

int c2w_patch(uint8_t *img, size_t size, const uint8_t key[16], const uint8_t expect_sha1[20],
              const uint32_t own[8], int not_nintendont)
{
    const size_t n_boot = sizeof(boot_bin) / sizeof(boot_bin[0]);
    uint8_t sum[20];
    uint32_t check = 0;
    size_t n;

    if (size < HDR || get32(img) != 0xEFA282D9)
        return -1;
    n = get32(img + 0x1AC);
    if (n != size - HDR || (n & 15) || n < 0x36000)
        return -2;
    if (mbedtls_sha1_ret(img + HDR, n, sum) != 0 || memcmp(sum, img + 0x1B0, 20) != 0 ||
        memcmp(sum, expect_sha1, 20) != 0)
        return -3; /* Not the file this was made for, or already changed */
    if (crypt_body(MBEDTLS_AES_DECRYPT, img + HDR, n, key) != 0)
        return -4;
    for (int i = 0; i < 3; i++)
        if (get32(img + calls[i].at) != calls[i].was)
            return -5;
    if (get32(img + BOOT_AT) != BOOT_WAS)
        return -5;
    /* One part so far: 0x73A0 bytes at 0x8000, and nothing where a second goes */
    if (get32(img + ELF_AT) != 0x7F454C46 || get32(img + ELF_AT + 0x1C) != 0x34 ||
        get32(img + ELF_AT + 0x20) != 0x309A8 || get32(img + ELF_AT + 0x2C) >> 16 != 1 ||
        get32(img + ELF_AT + 0x38) != 0x8000 || get32(img + ELF_AT + 0x44) != 0x73A0)
        return -6;
    for (int i = 0; i < 8; i++)
        if (get32(img + PH2_AT + 4 * i))
            return -6;
    for (int i = 0; i < 3; i++)
        put32(img + calls[i].at, 0xEB000000 | (((BOOT_AT + calls[i].to - calls[i].at - 8) >> 2) & 0xFFFFFF)); /* bl */
    for (size_t i = 0; i < sizeof(hook_bin) / sizeof(hook_bin[0]); i++)
    {
        uint32_t v = hook_bin[i];

        if (i >= OWN_AT / 4 && i < OWN_AT / 4 + 8)
            v = own[i - OWN_AT / 4];
        else if (i == OWN_AT / 4 + 8)
            v = not_nintendont != 0;
        put32(img + ELF_AT + HOOK_OFF + 4 * i, v);
        check = v + (check << 1 | check >> 31);
    }
    /* The boot piece ends with three words: the hook's size, its sum (boot.S
     * checks it), its entry */
    for (size_t i = 0; i < n_boot; i++)
        put32(img + BOOT_AT + 4 * i, i == n_boot - 2 ? check : boot_bin[i]);
    const uint32_t part[8] = { 1, HOOK_OFF, HOOK_MEM, HOOK_MEM, sizeof(hook_bin), sizeof(hook_bin), 7, 4 };
    for (int i = 0; i < 8; i++)
        put32(img + PH2_AT + 4 * i, part[i]);
    put32(img + ELF_AT + 0x2C, 2 << 16 | (get32(img + ELF_AT + 0x2C) & 0xFFFF));
    if (crypt_body(MBEDTLS_AES_ENCRYPT, img + HDR, n, key) != 0)
        return -6;
    return mbedtls_sha1_ret(img + HDR, n, img + 0x1B0) == 0 ? 0 : -7;
}
