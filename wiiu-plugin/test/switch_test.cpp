// PC test of src/mcp_switch.h with a made-up memory: g++ -I../src switch_test.cpp
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
enum { MOCHA_RESULT_SUCCESS = 0 };
static std::map<uint32_t, uint32_t> mem;
static int fail_at = -1, writes;
static int Mocha_IOSUKernelRead32(uint32_t a, uint32_t *v) { *v = mem.at(a); return 0; }
static int Mocha_IOSUKernelWrite32(uint32_t a, uint32_t v) { if (writes++ == fail_at) return -1; mem.at(a) = v; return 0; }
static void note(const char *, ...) {}
#include "mcp_switch.h"
static int bad;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); bad++; } } while (0)
static void fresh()
{
    mem.clear(); mem[sig.addr] = sig.from; sig_is_ours = false; fail_at = -1; writes = 0;
    for (auto &g : groups) for (size_t i = 0; i < g.n; i++) { CHECK(!mem.count(g.w[i].addr)); mem[g.w[i].addr] = g.w[i].from; }
}
int main()
{
    fresh(); const auto stock = mem;
    auto with = [&](bool a, bool b, bool other_sig) {   // what memory is to be
        auto m = stock; const bool on[2] = { a, b };
        for (int g = 0; g < 2; g++) if (on[g]) for (size_t i = 0; i < groups[g].n; i++) m[groups[g].w[i].addr] = groups[g].w[i].to;
        if (a || b || other_sig) m[sig.addr] = sig.to;
        return m;
    };
    for (int g = 0; g < 2; g++) {
        fresh();
        CHECK(switch_to(g, false, true) && mem == stock && !writes);
        CHECK(!switch_to(g, true, false) && mem == stock && !writes);   // no file: never on
        CHECK(switch_to(g, true, true) && group_state(g) == 1 && mem == with(g == 0, g == 1, false));
        CHECK(switch_to(g, false, false) && mem == stock);
        for (int n = 0; n <= (int)groups[g].n; n++) { fresh(); fail_at = n; CHECK(!switch_to(g, true, true) && mem == stock); }
        for (int n = 0; n < (int)groups[g].n; n++) {    // the other stays on through a failure
            fresh(); CHECK(switch_to(!g, true, true)); auto m = mem; writes = 0; fail_at = n; CHECK(!switch_to(g, true, true) && mem == m); }
        fresh(); mem[groups[g].w[4].addr] = 0x1234; auto odd = mem;     // something unknown: hands off, but the other works
        CHECK(!switch_to(g, true, true) && !switch_to(g, false, true) && mem == odd);
        CHECK(switch_to(!g, true, true) && switch_to(!g, false, true) && mem == odd);
        fresh(); mem[sig.addr] = 0x1234; odd = mem; CHECK(!switch_to(g, true, true) && mem == odd);
    }
    for (int other = 0; other < 2; other++) {   // any order; the signature's: another plugin's, or ours
        fresh(); if (other) mem[sig.addr] = sig.to;
        bool on[2] = { false, false }; unsigned r = 1;
        for (int k = 0; k < 2000; k++) { r = r * 1103515245 + 12345; int g = r >> 16 & 1; on[g] = r >> 17 & 1; CHECK(switch_to(g, on[g], true) && mem == with(on[0], on[1], other)); }
    }
    printf("%s\n", bad ? "FAILED" : "switch test PASSED"); return bad != 0;
}
