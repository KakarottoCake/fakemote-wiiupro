/* The boot files' switches: which ones MCP starts Wii mode with, plain and for Wii VC
 * titles. Only words in memory, so on and off work at any time in Wii U mode, no restart
 * needed. (Included by main.cpp and by ../test/switch_test.cpp; needs note() and Mocha's
 * two calls) */
#pragma once

/* MCP (5.5.x). Its function at 0x05008940 finds a boot file in a table by
 * mode and file; an entry without a title has a whole path for its name, but
 * only in the Wii VC's mode: that test goes, for plain Wii mode. In the order
 * they're written: the table's entry last, when all it needs is there. */
struct word { uint32_t addr, from, to; };
/* Boot image signature: r0 = 0. For both (another plugin may have done it already) */
static const word sig = { 0x0500A818, 0xf04efcca, 0x20002000 };
static const word plain_words[] = {
    { 0x050089C0, 0x2902d129, 0x290246c0 }, /* a whole path, in any mode */
    /* "MCP-CMPT: Cleaning: %08x" (a log line) -> "/vol/system_ram/c2w.img" */
    { 0x050620EC, 0x4d43502d, 0x2f766f6c }, { 0x050620F0, 0x434d5054, 0x2f737973 },
    { 0x050620F4, 0x3a20436c, 0x74656d5f }, { 0x050620F8, 0x65616e69, 0x72616d2f },
    { 0x050620FC, 0x6e673a20, 0x6332772e }, { 0x05062100, 0x25303878, 0x696d6700 },
    /* Mode 0 (plain Wii mode), file 0 (c2w.img): {title, name} */
    { 0x050623C8, 0x05062344, 0x050620EC },
    { 0x050623C4, 0x10004000, 0 }, { 0x050623C0, 0x00050010, 0 },
};
static const word vc_words[] = {
    /* "MCP-CMPT: Buffer shortage" (a log line) -> "/vol/system_ram/c2v.img" */
    { 0x05062110, 0x4d43502d, 0x2f766f6c }, { 0x05062114, 0x434d5054, 0x2f737973 },
    { 0x05062118, 0x3a204275, 0x74656d5f }, { 0x0506211C, 0x66666572, 0x72616d2f },
    { 0x05062120, 0x2073686f, 0x6332762e }, { 0x05062124, 0x72746167, 0x696d6700 },
    /* Mode 2 (Wii VC), file 0 */
    { 0x05062458, 0x05062344, 0x05062110 },
    { 0x05062454, 0x10004001, 0 }, { 0x05062450, 0x00050010, 0 },
};
/* (Numbered as in c2w_patch.h) */
static const struct { const word *w; size_t n; } groups[2] = {
    { plain_words, sizeof(plain_words) / sizeof(word) }, { vc_words, sizeof(vc_words) / sizeof(word) },
};
static bool sig_is_ours; /* we changed it: "off" for both takes it back */

static bool write_word(uint32_t addr, uint32_t to)
{
    uint32_t v = 0;

    return Mocha_IOSUKernelWrite32(addr, to) == MOCHA_RESULT_SUCCESS &&
           Mocha_IOSUKernelRead32(addr, &v) == MOCHA_RESULT_SUCCESS && v == to;
}

/* 1: all in place already, 0: all stock, -1: something else's (logged) */
static int group_state(int g)
{
    size_t stock = 0, ours = 0;

    for (size_t i = 0; i < groups[g].n; i++) {
        const word &p = groups[g].w[i];
        uint32_t v = 0;

        if (Mocha_IOSUKernelRead32(p.addr, &v) != MOCHA_RESULT_SUCCESS || (v != p.from && v != p.to)) {
            note("  %08x: %08x, expected %08x", (unsigned)p.addr, (unsigned)v, (unsigned)p.from);
            return -1;
        }
        (v == p.to ? ours : stock)++;
    }
    return ours == groups[g].n ? 1 : stock == groups[g].n ? 0 : -1;
}

static bool sig_back(int other)
{
    if (!sig_is_ours || group_state(other) == 1)
        return true;
    sig_is_ours = false;
    return write_word(sig.addr, sig.from);
}

/* Nintendo's words again, from number n - 1 down: the table's entry first */
static bool stock_back(int g, size_t n)
{
    bool ok = true;

    while (n-- > 0)
        if (!write_word(groups[g].w[n].addr, groups[g].w[n].from)) {
            note("  taking back %d.%u failed", g, (unsigned)n);
            ok = false;
        }
    return sig_back(!g) && ok;
}

/* True: it is as asked now. file_ready: our file is in the RAM disk, whole */
static bool switch_to(int g, bool on, bool file_ready)
{
    const int state = group_state(g);
    uint32_t v = 0;

    if (state < 0 || (on && !file_ready))
        return false;
    if (on == (state == 1))
        return true;
    if (!on)
        return stock_back(g, groups[g].n);
    if (Mocha_IOSUKernelRead32(sig.addr, &v) != MOCHA_RESULT_SUCCESS || (v != sig.from && v != sig.to)) {
        note("  %08x: %08x, expected %08x", (unsigned)sig.addr, (unsigned)v, (unsigned)sig.from);
        return false;
    }
    if (v == sig.from) {
        sig_is_ours = true;
        if (!write_word(sig.addr, sig.to)) {
            sig_back(!g);
            return false;
        }
    }
    for (size_t i = 0; i < groups[g].n; i++)
        if (!write_word(groups[g].w[i].addr, groups[g].w[i].to)) {
            note("  write %d.%u failed: put back", g, (unsigned)i);
            stock_back(g, i + 1);
            return false;
        }
    return true;
}
