/* Puts the hook and ProMote (../hook, made by its build.sh) into Wii mode's boot
 * program (cafe2wii), called before the jump into the first IOS: the one for plain
 * Wii mode (OSv0), and the one for Wii VC titles (OSv1) */
#include "c2w_patch.h"
#include "hook_bin.h"
#include <mbedtls/aes.h>
#include <mbedtls/sha1.h>
#include <stdlib.h>
#include <string.h>

#define HDR 0x200

/* The pieces that bring the hook along and call it go over text for a print-out nothing
 * in the program prints (no pointer into it); and over the instructions that call them,
 * whose work they do too (see boot.S).
 * The hook goes over the program's debug information, which nothing loads, as a second
 * part of the program for the image's loader to put into memory (behind this file, which
 * MCP loads to 0x01000000); boot.S takes it from there */
#define BOOT_ROOM 0x440
#define BOOT_WAS  0x7076723A /* "pvr:" */
#define HOOK_OFF  0xF800     /* in the ELF; its only part ends before that */
#define HOOK_MEM  0x01700000
#define N_BOOT    (sizeof(boot_bin) / 4)
#define HOOK_ROOM 0x20000

static const struct target {
    uint8_t stock[20];  /* the stock file's SHA-1 of the body, as its header has it */
    uint32_t size, elf_at, part_len, sections, boot_at;
    struct { uint32_t at, was; } calls[3];
    const uint32_t *boot;
} targets[2] = {
    [C2W_WII] = {
        { 0x07, 0xd8, 0x60, 0xa3, 0xdb, 0xe2, 0xa6, 0x73, 0x70, 0x7b,
          0xde, 0x04, 0x40, 0xea, 0x10, 0xdb, 0x78, 0x28, 0xb1, 0x1f },
        0x36000, 0x7C4, 0x73A0, 0x309A8, 0xEAD0,
        { { 0x96A0, 0xEB001343 },    /* bl: the changeover to the Wii's memory layout */
          { 0x96B0, 0xEBFFFF84 },    /* bl: the first IOS' image to its place */
          { 0x9C3C, 0xE3A02401 } },  /* mov r2, #0x01000000 */
        boot_bin },
    [C2W_WII_VC] = {
        { 0xd0, 0xf3, 0x00, 0x94, 0x23, 0x21, 0xa3, 0x61, 0xe8, 0x50,
          0x90, 0xd2, 0x55, 0x44, 0x8c, 0xb5, 0x65, 0xb0, 0xa9, 0x67 },
        0x37000, 0x804, 0x7678, 0x314A0, 0xECE8,
        { { 0x973C, 0xEB00139D }, { 0x974C, 0xEBFFFF75 }, { 0x9CD8, 0xE3A02401 } },
        vcboot_bin },
};
static const uint32_t to[3] = { BOOT_A, BOOT_B, BOOT_C };
_Static_assert(sizeof(boot_bin) <= BOOT_ROOM && sizeof(vcboot_bin) == sizeof(boot_bin), "no room for the boot piece");
_Static_assert(sizeof(hook_bin) <= HOOK_ROOM && sizeof(vc_bin) + sizeof(hook_bin) - PAYLOAD_AT <= HOOK_ROOM, "no room for the hook");

_Static_assert(sizeof(struct slots) % 4 == 0 && SLOTS_AT + sizeof(struct slots) <= sizeof(hook_bin), "the layouts aren't there");

/* For the GamePad in plain Wii mode: its bus stays on, as the Wii VC's program leaves it.
 * File offset, stock instruction, ours (big-endian ARM) */
static const struct { uint32_t off, from, to; } edits[] = {
    { 0xDF30, 0xe3c33b13, 0xe3c33901 }, /* 5E4 resets: bic 0x4C00 -> 0x4000 */
    { 0xDF34, 0xe3c3303f, 0xe3c3303e }, /*             bic 0x3F -> 0x3E */
    { 0xE000, 0xe3c33ef7, 0xe3c33ee7 }, /* 5E8 clocks: bic 0xF70 -> 0xE70 */
    { 0xE004, 0xe3c3300f, 0xe3c3300e }, /*             bic 0xF -> 0xE */
    { 0xE1DC, 0xe3c3302c, 0xe3c33a01 }, /* 5B4 bus access: bic 0x1000 */
    { 0xE1E0, 0xe383302c, 0xe3c3303c }, /*                 bic 0x3C */
    { 0xE1E4, 0xe3c33a01, 0xe383300c }, /*                 orr 0x0C */
    /* 0x664 = 1, as OSv1 sets it (0xE32C there); OSv0 never does, and it can't be
     * written once Wii mode runs. (r0 is 0x0D800000, r2 is free: loaded anew at 0xE1F4) */
    { 0xE1E8, 0xe3833a01, 0xe3a02001 }, /* mov r2, #1 */
    { 0xE1EC, 0xe3c33010, 0xe5802664 }, /* str r2, [r0, #0x664] */
};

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

/* Word i of hook_bin, with these layouts */
static uint32_t with_slots(size_t i, const struct slots *slots)
{
    const size_t k = i - SLOTS_AT / 4;

    return slots && i >= SLOTS_AT / 4 && k < sizeof(*slots) / 4 ? get32((const uint8_t *)slots + 4 * k) : hook_bin[i];
}

void c2w_default_slots(struct slots *slots)
{
    for (size_t k = 0; k < sizeof(*slots) / 4; k++)
        put32((uint8_t *)slots + 4 * k, hook_bin[SLOTS_AT / 4 + k]);
}

/* Word i of what is put into memory: the hook, or the Wii VC's; ProMote behind it */
static uint32_t hook_word(int which, size_t i, const uint32_t own[8], int not_nintendont, const struct slots *slots)
{
    if (which == C2W_WII_VC && i == VC_NINTENDONT_AT / 4)
        return (uint32_t)not_nintendont;
    if (which == C2W_WII_VC)
        return i < sizeof(vc_bin) / 4 ? vc_bin[i] : with_slots(PAYLOAD_AT / 4 + i - sizeof(vc_bin) / 4, slots);
    if (i >= OWN_AT / 4 && i < OWN_AT / 4 + 8)
        return own[i - OWN_AT / 4];
    return i == OWN_AT / 4 + 8 ? (uint32_t)not_nintendont : with_slots(i, slots);
}

int c2w_patch(int which, uint8_t *img, size_t size, const uint8_t key[16], const uint8_t *expect_sha1,
              const uint32_t own[8], int not_nintendont, const struct slots *slots)
{
    const struct target *t = &targets[which];
    const size_t words = which == C2W_WII_VC ? (sizeof(vc_bin) + sizeof(hook_bin) - PAYLOAD_AT) / 4
                                             : sizeof(hook_bin) / 4;
    const uint32_t entry = which == C2W_WII_VC ? 0 : HOOK_ENTRY;
    uint8_t *elf = img + t->elf_at, *ph2 = elf + 0x54;
    uint8_t sum[20];
    uint32_t check = 0;
    size_t n;

    if (size < HDR || get32(img) != 0xEFA282D9)
        return -1;
    n = get32(img + 0x1AC);
    if (n != size - HDR || (n & 15) || n != t->size)
        return -2;
    if (mbedtls_sha1_ret(img + HDR, n, sum) != 0 || memcmp(sum, img + 0x1B0, 20) != 0 ||
        memcmp(sum, expect_sha1 ? expect_sha1 : t->stock, 20) != 0)
        return -3; /* Not the file this was made for, or already changed */
    if (crypt_body(MBEDTLS_AES_DECRYPT, img + HDR, n, key) != 0)
        return -4;
    for (int i = 0; i < 3; i++)
        if (get32(img + t->calls[i].at) != t->calls[i].was)
            return -5;
    if (get32(img + t->boot_at) != BOOT_WAS)
        return -5;
    /* One part so far, at 0x8000, and nothing where a second goes */
    if (get32(elf) != 0x7F454C46 || get32(elf + 0x1C) != 0x34 || get32(elf + 0x20) != t->sections ||
        get32(elf + 0x2C) >> 16 != 1 || get32(elf + 0x38) != 0x8000 || get32(elf + 0x44) != t->part_len)
        return -6;
    for (int i = 0; i < 8; i++)
        if (get32(ph2 + 4 * i))
            return -6;
    if (which == C2W_WII && !(slots && slots->wii_gamepad_off)) {
        for (size_t i = 0; i < sizeof(edits) / sizeof(edits[0]); i++)
            if (get32(img + edits[i].off) != edits[i].from)
                return -5;
        for (size_t i = 0; i < sizeof(edits) / sizeof(edits[0]); i++)
            put32(img + edits[i].off, edits[i].to);
    }
    for (int i = 0; i < 3; i++)
        put32(img + t->calls[i].at, 0xEB000000 | (((t->boot_at + to[i] - t->calls[i].at - 8) >> 2) & 0xFFFFFF)); /* bl */
    for (size_t i = 0; i < words; i++)
    {
        const uint32_t v = hook_word(which, i, own, not_nintendont, slots);

        put32(elf + HOOK_OFF + 4 * i, v);
        check = v + (check << 1 | check >> 31);
    }
    /* The boot piece ends with three words: the hook's size, its sum (boot.S
     * checks it), its entry */
    for (size_t i = 0; i < N_BOOT - 3; i++)
        put32(img + t->boot_at + 4 * i, t->boot[i]);
    put32(img + t->boot_at + 4 * (N_BOOT - 3), words);
    put32(img + t->boot_at + 4 * (N_BOOT - 2), check);
    put32(img + t->boot_at + 4 * (N_BOOT - 1), 0x01200000 + entry);
    const uint32_t part[8] = { 1, HOOK_OFF, HOOK_MEM, HOOK_MEM, 4 * words, 4 * words, 7, 4 };
    for (int i = 0; i < 8; i++)
        put32(ph2 + 4 * i, part[i]);
    put32(elf + 0x2C, 2 << 16 | (get32(elf + 0x2C) & 0xFFFF));
    if (crypt_body(MBEDTLS_AES_ENCRYPT, img + HDR, n, key) != 0)
        return -6;
    return mbedtls_sha1_ret(img + HDR, n, img + 0x1B0) == 0 ? 0 : -7;
}
