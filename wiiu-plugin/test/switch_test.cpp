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
static void fresh() { mem.clear(); for (auto &p : patches) mem[p.addr] = p.from; first_is_ours = false; fail_at = -1; writes = 0; }
int main()
{
    fresh(); auto stock = mem;
    CHECK(switch_to(false, true) && mem == stock && !writes);
    CHECK(!switch_to(true, false) && mem == stock && !writes);          // no file: never on
    CHECK(switch_to(true, true) && patch_state() == 1); auto ours = mem;
    CHECK(switch_to(true, true) && mem == ours);
    for (int i = 0; i < 3; i++) { CHECK(switch_to(false, true) && mem == stock); CHECK(switch_to(true, true) && mem == ours); }
    CHECK(switch_to(false, false) && mem == stock);
    fresh(); mem[patches[0].addr] = patches[0].to; auto other = mem;    // the first is another plugin's: left alone
    CHECK(switch_to(true, true) && mem == ours && switch_to(false, true) && mem == other);
    CHECK(switch_to(true, true) && switch_to(false, true) && mem == other);
    for (int n = 0; n < (int)N_PATCHES; n++) { fresh(); fail_at = n; CHECK(!switch_to(true, true) && mem == stock); }
    fresh(); mem[patches[5].addr] = 0x1234; auto odd = mem;             // something unknown: hands off
    CHECK(!switch_to(true, true) && !switch_to(false, true) && mem == odd);
    printf("%s\n", bad ? "FAILED" : "switch test PASSED"); return bad != 0;
}
