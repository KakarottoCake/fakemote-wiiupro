/* Host test of source/game_modes.c, with a made-up file system */
#include <stdio.h>
#include <string.h>
#include "game_modes.h"
#include "slots.h"
#include "syscalls.h"
struct slots slots;
static u64 now; static u8 file[512]; static int size = -1, writes, creates, titles, bad, fs_down;
u64 current_title_id(void) { titles++; return now; }
s32 os_open(const char *p, s32 m) { (void)m; if (fs_down) return -1; if (!strcmp(p, "/dev/fs")) return 9; return size < 0 ? -106 : 3; }
s32 os_close(s32 f) { (void)f; return 0; }
s32 os_read(s32 f, void *b, s32 n) { (void)f; if (n > size) n = size; memcpy(b, file, n); return n; }
s32 os_write(s32 f, void *b, s32 n) { (void)f; memcpy(file, b, n); size = n; writes++; return n; }
s32 os_ioctl(s32 f, s32 c, void *i, s32 n, void *o, s32 m) { (void)o; (void)m; if (f != 9 || c != 9 || n != 76 || strcmp((char *)i + 6, "/shared2/sys/promote.mod")) bad++; size = 0; creates++; return 0; }
void __os_sync_after_write(void *p, s32 n) { (void)p; (void)n; }
static void tick(int n) { while (n--) game_modes_tick(); }
#define CHECK(c, t) do { if (c) printf("  ok   modes per game: %s\n", t); else { printf("  FAIL modes per game: %s (line %d)\n", t, __LINE__); bad++; } } while (0)
#define G(x) (0x0001000000000000ULL | 0x52000000u | (x))
int main(int argc, char **argv)
{
    (void)argv;
    slots.start = SLOT_RIGHT; now = G(1);
    if (argc > 1) { size = 512; memset(file, 0xA5, 512); CHECK(game_mode(now) == SLOT_RIGHT, "a file of something else: the default"); return bad != 0; }
    CHECK(game_mode(now) == SLOT_RIGHT && !creates && !writes, "no file: the default, nothing written");
    tick(5000); CHECK(!writes && !titles, "nothing switched: nothing written");
    game_mode_chosen(SLOT_UP); tick(500); game_mode_chosen(SLOT_X); tick(599); CHECK(!writes, "not yet");
    tick(1); CHECK(writes == 1 && creates == 1 && size == 512 && game_mode(now) == SLOT_X, "3 s after the last: saved, once");
    tick(5000); CHECK(writes == 1, "and not again");
    game_mode_chosen(SLOT_Y); tick(100); game_mode_chosen(SLOT_X); tick(700); CHECK(writes == 1, "switched back: nothing written");
    now = G(2); CHECK(game_mode(now) == SLOT_RIGHT, "another game: the default");
    game_mode_chosen(SLOT_RIGHT); tick(700); CHECK(writes == 1, "the default chosen: nothing written");
    now = 0; game_mode_chosen(SLOT_UP); tick(700); CHECK(writes == 1 && game_mode(0) == SLOT_RIGHT, "no title: nothing written");
    now = G(1); slots.one_mode = 1; game_mode_chosen(SLOT_UP); tick(700); CHECK(writes == 1 && game_mode(now) == SLOT_RIGHT, "disabled: the default, nothing written");
    slots.one_mode = 0; tick(700); CHECK(writes == 1 && game_mode(now) == SLOT_X, "enabled again: what was saved");
    for (int i = 10; i < 72; i++) { now = G(i); game_mode_chosen(i % 7 == SLOT_RIGHT ? SLOT_UP : i % 7); tick(600); }
    CHECK(writes == 63 && game_mode(G(1)) == SLOT_X, "63 games: the first still there");
    now = G(99); game_mode_chosen(SLOT_Y); tick(600); CHECK(game_mode(G(1)) == SLOT_RIGHT && game_mode(G(10)) != SLOT_RIGHT && game_mode(now) == SLOT_Y, "one more: the oldest goes");
    now = G(10); game_mode_chosen(SLOT_RIGHT); tick(600); CHECK(game_mode(now) == SLOT_RIGHT && game_mode(G(11)) != SLOT_RIGHT && writes == 65, "back to the default: saved, the others stay");
    fs_down = 1; game_mode_chosen(SLOT_UP); tick(600); CHECK(game_mode(now) == SLOT_UP && writes == 65, "can't be written: kept till the end");
    return bad != 0;
}
