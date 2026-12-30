/* The boot file's switch: which one MCP starts Wii mode with. Only words in memory,
 * so on and off work at any time in Wii U mode, no restart needed.
 * (Included by main.cpp and by ../test/switch_test.cpp; needs note() and Mocha's two calls) */
#pragma once

/* MCP (5.5.x). Its function at 0x05008940 finds a boot file in a table by
 * mode and file; an entry without a title has a whole path for its name, but
 * only in the Wii VC's mode: that test goes. In the order they're written:
 * the table's entry last, when all it needs is there. */
static const struct { uint32_t addr, from, to; } patches[] = {
    { 0x0500A818, 0xf04efcca, 0x20002000 }, /* boot image signature: r0 = 0 */
    { 0x050089C0, 0x2902d129, 0x290246c0 }, /* a whole path, in any mode */
    /* "MCP-CMPT: Cleaning: %08x" (a log line) -> "/vol/system_ram/c2w.img" */
    { 0x050620EC, 0x4d43502d, 0x2f766f6c }, { 0x050620F0, 0x434d5054, 0x2f737973 },
    { 0x050620F4, 0x3a20436c, 0x74656d5f }, { 0x050620F8, 0x65616e69, 0x72616d2f },
    { 0x050620FC, 0x6e673a20, 0x6332772e }, { 0x05062100, 0x25303878, 0x696d6700 },
    /* Mode 0 (plain Wii mode), file 0 (c2w.img): {title, name} */
    { 0x050623C8, 0x05062344, 0x050620EC },
    { 0x050623C4, 0x10004000, 0 }, { 0x050623C0, 0x00050010, 0 },
};
#define N_PATCHES (sizeof(patches) / sizeof(patches[0]))

/* What was there before, to put back if a write fails */
static uint32_t before[N_PATCHES];

/* 1: all in place already, 0: all stock, -1: something else's (logged).
 * The first may be in place already, by another plugin: either way. */
static int patch_state()
{
    size_t stock = 0, ours = 0;

    for (size_t i = 0; i < N_PATCHES; i++) {
        const auto &p = patches[i];
        uint32_t v = 0;

        if (Mocha_IOSUKernelRead32(p.addr, &v) != MOCHA_RESULT_SUCCESS) {
            note("  %08x: not read", (unsigned)p.addr);
            return -1;
        }
        before[i] = v;
        if (v != p.from && v != p.to) {
            note("  %08x: %08x, expected %08x", (unsigned)p.addr, (unsigned)v, (unsigned)p.from);
            return -1;
        }
        if (i == 0 || v == p.to)
            ours++;
        if (i == 0 || v == p.from)
            stock++;
    }
    return ours == N_PATCHES ? 1 : stock == N_PATCHES ? 0 : -1;
}

static bool write_patches()
{
    for (size_t n = 0; n < N_PATCHES; n++) {
        uint32_t v = 0;

        if (Mocha_IOSUKernelWrite32(patches[n].addr, patches[n].to) == MOCHA_RESULT_SUCCESS &&
            Mocha_IOSUKernelRead32(patches[n].addr, &v) == MOCHA_RESULT_SUCCESS && v == patches[n].to)
            continue;
        note("  write %u failed: put back", (unsigned)n);
        for (size_t i = n + 1; i-- > 0;)
            Mocha_IOSUKernelWrite32(patches[i].addr, before[i]);
        return false;
    }
    return true;
}

/* Was the first one (not ours alone) stock before us? Then "off" takes it back too */
static bool first_is_ours;

/* Back to Nintendo's boot file: the table's entry first */
static bool write_stock()
{
    bool ok = true;

    for (size_t i = N_PATCHES; i-- > (first_is_ours ? 0u : 1u);) {
        uint32_t v = 0;

        if (Mocha_IOSUKernelWrite32(patches[i].addr, patches[i].from) != MOCHA_RESULT_SUCCESS ||
            Mocha_IOSUKernelRead32(patches[i].addr, &v) != MOCHA_RESULT_SUCCESS || v != patches[i].from) {
            note("  taking back %u failed", (unsigned)i);
            ok = false;
        }
    }
    return ok;
}

/* True: it is as asked now. file_ready: our file is in the RAM disk, whole */
static bool switch_to(bool on, bool file_ready)
{
    const int state = patch_state();

    if (state < 0 || (on && !file_ready))
        return false;
    if (on == (state == 1))
        return true;
    if (!on)
        return write_stock();
    first_is_ours = before[0] == patches[0].from;
    return write_patches();
}
