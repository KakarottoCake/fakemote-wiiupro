/* The reload hook: a small piece of code each IOS hands on to the next.
 *
 * Three copies of it, one after another:
 *  - in the boot program (cafe2wii): c2w_entry, before its jump into the first
 *    IOS' image, which MCP left at 0x01000000
 *  - in that image, behind the program headers the loader puts at 0x138F0000:
 *    pool_entry, called for "make the memory pool", moves the hook out of the
 *    pool's way: into its last 4 KB, taken off the pool
 *  - there, at HOME: reload_entry, called by the kernel's only way into another
 *    IOS once the MMU is off (r6: its image, r5: its version). It puts the hook
 *    into that image: two words of the kernel's, and one program header.
 * It also carries ProMote (the static hooks build, behind the code): each time
 * the kernel starts OH1, read_hook puts ProMote into memory, makes OH1 call it,
 * and adds its thread to OH1's.
 * An image that isn't exactly as expected is left alone: the chain ends there.
 *
 * Code independent of its address; big-endian ARM926. */
typedef unsigned int u32;
typedef unsigned char u8;

#define POOL      0x138F0000u
#define POOL_SIZE 0x000C0000u
#define HOME      0x139A4000u /* the pool's last 48 KB; the pool ends at 0x13970000, where ProMote runs */
#define OH1       0x138B0000u
#define OH1_PAGE  0x138B3000u /* the page with its two calls */
#define KERNEL    0xFFFF0000u
#define N_HIST    8

struct state {
    u32 magic;      /* "RLHK" */
    u32 count;      /* images given the hook, the first IOS' included */
    u32 pool_fn;    /* this kernel's own, that the two words were */
    u32 off_fn;
    u32 hist[N_HIST]; /* the version each was started with (the first: 0) */
    u32 read_fn, map_fn, mirror_fn; /* this kernel's */
    u32 seen;       /* times OH1 was started */
    u32 started;    /* times ProMote was, with it */
    u32 result;     /* the last time: 0, or the step that didn't work */
    u32 where;      /* the images ProMote was started in: a bit each, by count (from 1) */
    u32 failed;     /* the last time it wasn't: that image's count << 16 | the step */
};

extern struct state st;
/* Right behind it. The plugin fills in the first two (../src/c2w_patch.c) */
struct choice {
    u32 own[8];     /* the slots with a ProMote or fakemote of their own, a bit each: a
                     * d2x module at the same addresses, loaded later than OH1. Left to
                     * it (../src/slot_scan.c). (The first IOS' number isn't known: 0) */
    u32 not_nintendont; /* 1: ProMote stays out of Nintendont; 2: it's there for the GamePad only */
    u32 skip;       /* the image (by count) that is Nintendont's, if that's so; for 2: with ONLY_GAMEPAD */
};
#define CHOICE(s) ((struct choice *)((s) + 1))
#define ONLY_GAMEPAD 0x80000000u
extern u8 blob_start[], blob_end[], pool_entry[], reload_entry[], read_entry[];

/* Where a kernel has the two words: IOS 28..36 and 38; 37 and 41..55; 56..80
 * and the cIOSes (all the kernels of a Wii U's Wii mode from 28 on) */
struct layout { u32 pool_at, pool_fn, off_at, off_fn, read_at, read_fn, map_fn, mirror_fn; };
extern const struct layout layouts[3];

/* Nintendont starts an IOS58 of its own by the kernel's usual way: the console's,
 * with ES' ioctl 0x1F made to jump to 0x12FFFE00 (its loader/source/Patches.c,
 * ES_Ioctl_1F_Patch). It knows the Pro Controller itself, rumble and all */
static int is_nintendont(const u32 *at, u32 size, u32 version)
{
    if (version >> 16 != 58)
        return 0;
    for (; size >= 12; size -= 4, at++)
        if (at[0] == 0x49014788 && at[1] == 0x46C0E001 && at[2] == 0x12FFFE00)
            return 1;
    return 0;
}

void give_hook(u32 *image, u32 version, struct state *me, const struct layout *l, u32 size)
{
    u32 *elf, *ph, *pool = 0, *kern = 0, *to, end, len, i, n;
    struct state *next;
    int nintendont;

    if (image[0] != 0x10 || image[1] > 0x1000 || image[2] > 0xA00000 || (image[2] & 3))
        return;
    elf = (u32 *)((u8 *)image + image[0] + image[1]);
    if (elf[0] != 0x7F454C46 || elf[7] != 0x34 || (elf[11] >> 16) > 32)
        return;
    n = elf[11] >> 16;
    for (i = 0, ph = elf + 13; i < n; i++, ph += 8) {
        if (ph[0] != 1)
            continue;
        if (ph[2] == POOL)
            pool = ph;
        if (ph[2] == KERNEL)
            kern = ph;
    }
    if (!pool || !kern || pool[3] != POOL || pool[5] != POOL_SIZE || pool[1] != 0x34 ||
        pool[4] > 0x800 || (pool[4] & 3) || kern[4] < 0x8000)
        return;
    for (i = 0; ; i++, l++) {
        if (i == 3)
            return;
        if (elf[(kern[1] + l->pool_at - KERNEL) / 4] == l->pool_fn &&
            elf[(kern[1] + l->off_at - KERNEL) / 4] == l->off_fn &&
            elf[(kern[1] + l->read_at - KERNEL) / 4] == l->read_fn)
            break;
    }

    nintendont = CHOICE(me)->not_nintendont && is_nintendont(elf, image[2] & ~3u, version);
    /* The headers and the hook, at the image's end: what's loaded at POOL */
    len = pool[4];
    end = (image[2] + 31) & ~31u;
    to = (u32 *)((u8 *)elf + end);
    elf[(kern[1] + l->pool_at - KERNEL) / 4] = POOL + len + (u32)(pool_entry - blob_start);
    elf[(kern[1] + l->off_at - KERNEL) / 4] = HOME + (u32)(reload_entry - blob_start);
    elf[(kern[1] + l->read_at - KERNEL) / 4] = HOME + (u32)(read_entry - blob_start);
    pool[1] = end;
    pool[4] = len + size;
    image[2] = end + len + size; /* (the loader clears that much of it, after) */
    for (i = 0; i < len / 4; i++)
        to[i] = elf[13 + i];
    next = (struct state *)(to + i);
    for (i = 0; i < size / 4; i++)
        ((u32 *)next)[i] = ((u32 *)me)[i];
    next->pool_fn = l->pool_fn;
    next->off_fn = l->off_fn;
    next->read_fn = l->read_fn;
    next->map_fn = l->map_fn;
    next->mirror_fn = l->mirror_fn;
    next->hist[next->count % N_HIST] = version;
    next->count++;
    CHOICE(next)->skip = !nintendont ? 0 : CHOICE(me)->not_nintendont == 2 ? next->count | ONLY_GAMEPAD : next->count;
}

/* ProMote as mkpayload.py packs it */
struct payload {
    u32 text_at, text_len, data_at, data_len, data_mem;
    u32 recv, reply;    /* the jumps OH1 is to branch to */
    u32 record;         /* where it wants a copy of the state */
    u32 host;           /* its word for where OH1 has its queue (vc.c); behind it, 1: only the GamePad's */
    u32 note[10];       /* its thread, as IOS' own modules tell theirs */
    u32 body[];
};
/* The kernel's description of a mapping */
struct map { u32 phys, virt, size, domain, access, cached; };

static void clean(u32 at, u32 len)
{
    u32 end = at + len;

    for (at &= ~31u; at < end; at += 32)
        __asm__ volatile("mcr p15, 0, %0, c7, c10, 1" :: "r"(at));
    __asm__ volatile("mcr p15, 0, %0, c7, c10, 4\n mcr p15, 0, %0, c7, c5, 0" :: "r"(0));
}

static int map(struct state *s, u32 at, u32 len, u32 domain, u32 access)
{
    struct map m = { at, at, (len + 0xFFF) & ~0xFFFu, domain, access, 1 };

    return ((int (*)(struct map *))s->map_fn)(&m);
}

/* As the kernel does after loading a module: the same memory, uncached */
static int mirror(struct state *s, u32 at, u32 len, u32 domain, u32 access)
{
    struct map m = { at, at | 0x80000000u, (len + 0xFFF) & ~0xFFFu, domain, access, 0 };

    return ((int (*)(struct map *))s->mirror_fn)(&m);
}

static u32 start(struct state *s, const struct payload *p, u32 *note)
{
    volatile u32 *call;
    u32 i, *to;

    struct map registers = { 0x0D800000, 0x139A3000, 0x1000, 15, 3, 0 };

    /* Which of the two OH1s (as main.c's Patch_OH1UsbModule). Its code is
     * readable to us only once it's mapped for all */
    if (map(s, OH1_PAGE, 0x1000, 15, 3))
        return 1;
    call = (volatile u32 *)0x138B365C;
    if (call[0] != 0x477846C0)
        call = (volatile u32 *)0x138B366C;
    if (call[0] != 0x477846C0 || call[1] >> 24 != 0xEA ||
        call[38] != 0x477846C0 || call[39] >> 24 != 0xEA) {
        map(s, OH1_PAGE, 0x1000, 15, 2);
        return 2;
    }
    if (map(s, p->text_at, p->text_len, 15, 3) || map(s, p->data_at, p->data_mem, 15, 3)) {
        map(s, OH1_PAGE, 0x1000, 15, 2);
        return 3;
    }
    to = (u32 *)p->text_at;
    for (i = 0; i < p->text_len / 4; i++)
        to[i] = p->body[i];
    to = (u32 *)p->data_at;
    for (i = 0; i < p->data_mem / 4; i++)
        to[i] = i < p->data_len / 4 ? p->body[p->text_len / 4 + i] : 0;
    ((u32 *)p->host)[1] = CHOICE(s)->skip == (s->count | ONLY_GAMEPAD);
    s->started++;
    s->where |= 1u << (s->count & 31);
    s->result = 0;
    for (i = 0; i < sizeof(*s) / 4; i++)
        ((u32 *)p->record)[i] = ((u32 *)s)[i];
    /* The hardware's registers for ProMote's own reads of the GamePad (../../source/
     * gamepad_bus.c), at the last page of its memory: it uses none of it. Are they there?
     * Told in place of pool_fn, which it has no use for */
    ((u32 *)p->record)[2] = ((int (*)(struct map *))s->map_fn)(&registers) == 0;
    clean(p->text_at, p->text_len);
    clean(p->data_at, p->data_mem);
    if (map(s, p->text_at, p->text_len, 15, 2) || mirror(s, p->text_at, p->text_len, 15, 2) ||
        mirror(s, p->data_at, p->data_mem, 15, 3)) {
        s->started--;
        s->where &= ~(1u << (s->count & 31));
        map(s, OH1_PAGE, 0x1000, 15, 2);
        return 4;
    }
    /* From here on it's all in place: OH1's calls (ARM "b"), and the thread */
    call[1] = 0xEA000000 | (((p->recv - (u32)&call[1] - 8) >> 2) & 0xFFFFFF);
    call[39] = 0xEA000000 | (((p->reply - (u32)&call[39] - 8) >> 2) & 0xFFFFFF);
    clean((u32)call, 160);
    map(s, OH1_PAGE, 0x1000, 15, 2);
    for (i = 0; i < 10; i++)
        note[3 + 10 + i] = p->note[i];
    note[1] = 0x50;
    return 0;
}

/* In place of the read of a module's thread list, the last thing the kernel
 * does before it starts the module: all of it is in memory by then */
int read_hook(int fd, u32 *note, u32 len, struct state *s, const struct payload *p)
{
    int n = ((int (*)(int, u32 *, u32))s->read_fn)(fd, note, len);
    u32 ios;

    if (n != 0x34 || len != 0x34 || note[0] || note[1] != 0x28 || note[2] != 6 ||
        note[3] != 0xB || note[4] != 5 || note[5] != 9 || note[6] != OH1)
        return n;
    s->seen++;
    ios = s->hist[(s->count - 1) % N_HIST] >> 16;
    if (!(CHOICE(s)->own[ios >> 5 & 7] >> (ios & 31) & 1) && CHOICE(s)->skip != s->count) {
        s->result = start(s, p, note);
        if (s->result)
            s->failed = s->count << 16 | s->result;
    }
    clean((u32)s, sizeof(*s));
    return n;
}
