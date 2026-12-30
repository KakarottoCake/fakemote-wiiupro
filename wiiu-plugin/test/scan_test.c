/* PC test of src/slot_scan.c on a copy of a console's IOS folders:
 * gcc -I../src scan_test.c ../src/slot_scan.c; ./a.out <folder: 000000fd/title.tmd, ...> */
#include "slot_scan.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const char *root; static const char *break_it; static size_t total; static int files;
static uint8_t *rd(void *a, const char *path, size_t most, size_t *size)
{
    char p[512]; unsigned slot; char name[64]; (void)a;
    if (sscanf(path, "/title/00000001/%8x/content/%63s", &slot, name) != 2) abort();
    snprintf(p, sizeof p, "%s/%08x/%s", root, slot, name);
    FILE *f = fopen(p, "rb"); *size = 0;
    if (!f) return NULL;
    if (break_it && strstr(path, break_it)) { fclose(f); *size = 1; return NULL; }
    fseek(f, 0, SEEK_END); size_t n = ftell(f); rewind(f);
    if (most && n > most) n = most;
    uint8_t *b = malloc(n); *size = fread(b, 1, n, f); fclose(f); total += n; files++; return b;
}
int main(int c, char **v)
{
    int bad = 0; (void)c; root = v[1];
    for (int s = 3; s < 256; s++) {
        int r = slot_has_own(s, rd, NULL), want = s == 252 || s == 253;
        if (r) printf("slot %d: %d\n", s, r);
        bad += r != want;
    }
    printf("read %d files, %zu KB\n", files, total / 1024);
    break_it = "title.tmd"; bad += slot_has_own(253, rd, NULL) != -1 || slot_has_own(240, rd, NULL) != 0;
    break_it = "00000019.app"; bad += slot_has_own(253, rd, NULL) != -1;
    puts(bad ? "FAILED" : "scan test PASSED"); return bad != 0;
}
