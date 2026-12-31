/* ProMote into a Wii VC title's IOS (HAI: its code/fw.img), in memory, just before it
 * starts. All of that IOS is one image, and no other follows, only itself again: so no
 * hook to hand on as in hook.c, only the image itself to change:
 *  - ProMote's two segments behind it, and their program headers
 *  - its thread in the list of modules to start, before OH1's
 *  - the two calls of OH1's (its part for Bluetooth) that go to ProMote
 *  - the kernel's memory pool, that much smaller, and its mapping: ProMote's place is
 *    in it (mapped twice, the kernel stops)
 *  - the kernel's way to start itself again (Metroid Prime Trilogy does, for each of its
 *    games): "again" in vc.S puts ProMote's part back
 * Known: svn r570 and r590, whose OH1s differ; found by what they do, not by address.
 * An inject made for Nintendont knows the Pro Controller itself (hook.c): there ProMote is
 * for the GamePad only, or not at all, as set.
 * All is checked first: an image that isn't as expected starts as it is.
 *
 * Code independent of its address; MMU and caches are off. */
typedef unsigned int u32;
typedef unsigned char u8;

#define HEAD    0x138F0000u /* the segment with the headers; its memory becomes the pool */
#define OH1     0x138B0000u
#define KERNEL  0xFFFF0000u
#define POOL_AT 0xFFFF0DE0u /* "pool(HEAD, 0xC0000)": movs r1, #0xC0; ldr r4; lsls r1, #12; ldr r0; blx r4 */
#define AGAIN   0x139A4000u /* behind ProMote; not in any mapping: nobody's once the IOS runs */
#define BACKUP  0x13AE0000u /* the kernel's copy of the first contents */
#define LIMIT   0x00200000u /* the image is at 0x01000000, this at 0x01200000 */

/* As mkpayload.py packs it */
struct payload {
    u32 text_at, text_len, data_at, data_len, data_mem;
    u32 recv, reply;
    u32 record;
    u32 host; /* and the word behind it, 1: only the GamePad's */
    u32 note[10];
    u32 body[];
};
extern const u32 again[], again_end[];
extern const volatile u32 not_nintendont;
struct ph { u32 type, off, va, pa, fsz, msz, flags, align; };

/* The one call of system call `number` in OH1: "bx pc; nop; b <it>". 0: not just one */
static u32 *wrapper(u32 *text, u32 words, u32 number)
{
    u32 *found = 0, i, k;

    for (i = 0; i + 1 < words; i++) {
        if (text[i] != 0x477846C0 || text[i + 1] >> 24 != 0xEA)
            continue;
        k = (i + 1 + 2 + text[i + 1]) & 0xFFFFFF; /* (in words, from OH1's start) */
        if (k >= words || text[k] != (0xE6000010 | number << 5))
            continue;
        if (found)
            return 0;
        found = &text[i + 1];
    }
    return found;
}

/* An inject's IOS that Nintendont can start itself in, as nfs2iso2nfs makes it (-homebrew):
 * the same change to ES as Nintendont makes on a Wii (hook.c, is_nintendont()) */
static int for_nintendont(const u32 *at, u32 size)
{
    for (; size >= 12; size -= 4, at++)
        if (at[0] == 0x49014788 && at[1] == 0x46C0E001 && at[2] == 0x12FFFE00)
            return 1;
    return 0;
}

/* Address `at` in the kernel, which is where the file has it */
#define KERNEL_WORD(at) elf[(kern->off + (at) - KERNEL) / 4]

/* A piece for "again" to put back */
static u32 *piece(u32 *to, u32 at, const u32 *from, u32 bytes)
{
    *to++ = at;
    *to++ = bytes / 4;
    for (; bytes; bytes -= 4)
        *to++ = *from++;
    return to;
}

/* The pool's entry in the kernel's table of mappings: {phys, virt, size, domain, access,
 * cached}. Its size, or 0: not just one */
static u32 *pool_mapping(u32 *elf, const struct ph *ph, u32 n, u32 *at)
{
    u32 *found = 0, *w, i, k;

    for (i = 3; i < n; i++) {
        if (ph[i].va < KERNEL || (ph[i].off & 3))
            continue;
        w = elf + ph[i].off / 4;
        for (k = 0; k + 6 <= ph[i].fsz / 4; k++) {
            if (w[k] != HEAD || w[k + 1] != HEAD || w[k + 2] != 0xC0000 || w[k + 3] != 15 || w[k + 4] != 3)
                continue;
            if (found)
                return 0;
            found = &w[k + 2];
            *at = ph[i].va + 4 * (k + 2);
        }
    }
    return found;
}

void add_promote(u32 *image, const struct payload *p)
{
    u32 *elf, *pool, *mapping, *text, *recv, *reply, *note, *to, n, i, m, words, end, len, at, last, rest, queue = 0, mapping_at = 0, nintendont;
    struct ph *ph, *kern = 0, *oh1 = 0, *bss = 0, *backup = 0;

    if (image[0] != 0x10 || image[1] > 0x1000 || (image[1] & 3) || image[2] > LIMIT)
        return;
    elf = (u32 *)((u8 *)image + image[0] + image[1]);
    nintendont = not_nintendont && for_nintendont(elf, image[2] & ~3u);
    if (nintendont && not_nintendont != 2)
        return;
    n = elf[11] >> 16;
    if (elf[0] != 0x7F454C46 || elf[7] != 0x34 || n < 4 || n > 100)
        return;
    ph = (struct ph *)(elf + 13);
    for (i = 3; i < n; i++) {
        /* ProMote's own memory: nobody else's */
        if (ph[i].pa < p->data_at + p->data_mem && ph[i].pa + ph[i].msz > p->text_at)
            return;
        if (ph[i].va == KERNEL)
            kern = &ph[i];
        if (ph[i].va == BACKUP)
            backup = &ph[i];
        if (ph[i].va == OH1)
            oh1 = &ph[i];
        if (ph[i].va > OH1 && ph[i].va < OH1 + 0x10000 && !ph[i].fsz)
            bss = &ph[i];
    }
    /* The headers, then the list of modules: 12 bytes, then 40 for each */
    if (!kern || !oh1 || !bss || !backup || (backup->off & 3) || ph[0].type != 6 || ph[1].type != 4 || ph[2].type != 1 || ph[2].va != HEAD ||
        ph[2].off != 0x34 || ph[2].msz != 0xC0000 || ph[1].off != 0x34 + 32 * n || ph[2].fsz != 32 * n + ph[1].fsz ||
        p->text_at < HEAD + 0x80000 || p->data_at + p->data_mem > AGAIN ||
        kern->fsz < 0x7000 || ((kern->off | oh1->off) & 3))
        return;
    note = elf + ph[1].off / 4;
    m = (ph[1].fsz - 12) / 40;
    if (note[0] || note[1] != 40 * m || ph[1].fsz != 12 + 40 * m || note[2] != 6 || m > 40)
        return;
    pool = &KERNEL_WORD(POOL_AT);
    if (pool[0] != 0x21C04C9F || pool[1] != 0x0309489B || pool[2] >> 16 != 0x47A0 ||
        KERNEL_WORD(0xFFFF1054) != HEAD)
        return;
    /* Its end of putting its first contents back: ldr r0, =KERNEL; ldr r3, =0xFFFF1BC0; blx r3,
     * which is mov pc, r0 */
    if (elf[backup->off / 4] != 0x52495245 || KERNEL_WORD(0xFFFF07C8) != 0xE7E9481D ||
        KERNEL_WORD(0xFFFF07CC) != 0x4B1D4798 || KERNEL_WORD(0xFFFF0840) != KERNEL ||
        KERNEL_WORD(0xFFFF0844) != 0xFFFF1BC0 || KERNEL_WORD(0xFFFF1BC0) != 0xE1A0F000)
        return;
    mapping = pool_mapping(elf, ph, n, &mapping_at);
    text = elf + oh1->off / 4;
    words = oh1->fsz / 4;
    recv = wrapper(text, words, 0x0E);  /* IOS_ReceiveMessage */
    reply = wrapper(text, words, 0x2A); /* IOS_ResourceReply */
    /* Its queue's number: the second word of its memory. (Its code has that address) */
    for (i = 0; i < words; i++)
        if (text[i] == bss->va + 4)
            queue = bss->va + 4;
    for (i = at = 0; i < m; i++)
        at += note[3 + 10 * i + 3] == OH1;
    if (!mapping || !recv || !reply || !queue || at != 1)
        return;
    len = 32 * (n + 3) + 12 + 40 * (m + 1);
    end = (image[2] + 31) & ~31u;
    at = (end + len + 31) & ~31u;
    last = at + p->text_len + p->data_len;
    /* (again: its code, three pieces of 2 words and what's in them, the 0) */
    rest = 4 * (u32)(again_end - again) + len + p->data_len + 4 + 7 * 4;
    if (0x10 + image[1] + last + rest > LIMIT || AGAIN + rest > HEAD + 0xC0000)
        return;

    /* From here on it's done. ProMote */
    to = elf + at / 4;
    for (i = 0; i < (p->text_len + p->data_len) / 4; i++)
        to[i] = p->body[i];
    to[(p->text_len + p->host - p->data_at) / 4] = queue;
    to[(p->text_len + p->host - p->data_at) / 4 + 1] = nintendont;
    /* The new list of modules, behind the image */
    to = elf + (end + 32 * (n + 3)) / 4;
    to[0] = 0;
    to[1] = 40 * (m + 1);
    to[2] = 6;
    to += 3;
    note += 3;
    for (; m; m--, note += 10) {
        if (note[3] == OH1)
            for (i = 0; i < 10; i++)
                *to++ = p->note[i];
        for (i = 0; i < 10; i++)
            *to++ = note[i];
    }
    /* The headers: three more, over the old list */
    ph[n] = (struct ph){ 1, at, p->text_at, p->text_at, p->text_len, p->text_len, 0xF00005, 4 };
    ph[n + 1] = (struct ph){ 1, at + p->text_len, p->data_at, p->data_at, p->data_len, p->data_mem, 0xF00006, 4 };
    /* (no owner: the kernel leaves it out) */
    ph[n + 2] = (struct ph){ 1, last, AGAIN, AGAIN, rest, rest, 4, 4 };
    ph[0].off = ph[2].off = end;
    ph[0].fsz = ph[0].msz = 32 * (n + 3);
    ph[1].off = end + 32 * (n + 3);
    ph[1].va = ph[1].pa = HEAD + 32 * (n + 3);
    ph[1].fsz = ph[1].msz = len - 32 * (n + 3);
    ph[2].fsz = len;
    elf[11] += 3 << 16;
    image[2] = last + rest;
    for (i = 0, to = elf + end / 4; i < 8 * (n + 3); i++)
        to[i] = elf[13 + i];
    /* What to do when it starts again */
    to = elf + last / 4;
    for (i = 0; i < (u32)(again_end - again); i++)
        *to++ = again[i];
    to = piece(to, HEAD, elf + end / 4, len);
    to = piece(to, p->data_at, elf + (at + p->text_len) / 4, p->data_len);
    pool[0] = 0x21804C9F; /* movs r1, #0x80 */
    *mapping = 0x80000;
    to = piece(to, mapping_at, mapping, 4);
    *to = 0;
    KERNEL_WORD(0xFFFF0844) = AGAIN;
    i = (OH1 + (u32)((u8 *)recv - (u8 *)text)) + 8;
    *recv = 0xEA000000 | ((p->recv - i) >> 2 & 0xFFFFFF);
    i = (OH1 + (u32)((u8 *)reply - (u8 *)text)) + 8;
    *reply = 0xEA000000 | ((p->reply - i) >> 2 & 0xFFFFFF);
}
