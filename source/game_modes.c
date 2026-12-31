/* The layout each game was last switched to, kept in a file on the Wii's side, the game played
 * last first. (Off in the settings: neither read nor written) */
#include <string.h>

#include "game_modes.h"
#include "input_device.h"
#include "slots.h"
#include "syscalls.h"
#include "utils.h"

#define PATH      "/shared2/sys/promote.mod"
#define MAGIC     0x504D4744 /* "PMGD" */
#define GAMES     63
/* Not at each switch, on the way to another, nor for one that's switched back from */
#define SAVE_WAIT (3 * 200)

static struct {
    u32 magic, spare;
    struct { u32 title, slot; } game[GAMES]; /* (title: its lower half. 0: none) */
} modes ATTRIBUTE_ALIGN(32);
static bool loaded;
static u8 chosen;
static u16 wait;

static void load(void)
{
    int fd, n = 0;

    if (loaded)
        return;
    loaded = true;
    fd = os_open(PATH, IOS_OPEN_READ);
    if (fd >= 0) {
        n = os_read(fd, &modes, sizeof(modes));
        os_close(fd);
    }
    if (n != sizeof(modes) || modes.magic != MAGIC)
        memset(&modes, 0, sizeof(modes));
}

static void save(void)
{
    /* ISFS CreateFile: as dbglog.c's */
    static struct {
        u32 owner;
        u16 group;
        char path[64];
        u8 perm[3];
        u8 attributes;
        u8 pad[2];
    } attr ATTRIBUTE_ALIGN(32) = { .path = PATH, .perm = { 3, 3, 3 } };
    int fd = os_open(PATH, IOS_OPEN_WRITE);

    if (fd < 0) {
        fd = os_open("/dev/fs", 0);
        if (fd < 0)
            return;
        os_ioctl(fd, 9, &attr, sizeof(attr), NULL, 0);
        os_close(fd);
        fd = os_open(PATH, IOS_OPEN_WRITE);
        if (fd < 0)
            return;
    }
    modes.magic = MAGIC;
    os_sync_after_write(&modes, sizeof(modes));
    os_write(fd, &modes, sizeof(modes));
    os_close(fd);
}

static int find(u32 title)
{
    int i = 0;

    while (i < GAMES && modes.game[i].title != title)
        i++;
    return i;
}

int game_mode(u64 title)
{
    int i;

    if (slots.one_mode || !(u32)title)
        return slots.start;
    load();
    i = find(title);
    return i < GAMES && modes.game[i].slot < SLOT_COUNT ? (int)modes.game[i].slot : slots.start;
}

void game_mode_chosen(int slot)
{
    chosen = slot;
    wait = SAVE_WAIT;
}

void game_modes_tick(void)
{
    u32 title;
    int i;

    if (!wait || --wait || slots.one_mode)
        return;
    title = current_title_id();
    if (!title || game_mode(title) == chosen)
        return;
    /* (A new one, and the list full: the one at the end goes) */
    i = find(title);
    if (i == GAMES)
        i--;
    for (; i > 0; i--)
        modes.game[i] = modes.game[i - 1];
    modes.game[0].title = title;
    modes.game[0].slot = chosen;
    save();
}
