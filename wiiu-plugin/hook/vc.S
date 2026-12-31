/* The Wii VC's: its start, called by the small piece in the boot program (boot.S)
 * just before the jump into the title's IOS. ProMote (payload.bin) is right behind */
    .syntax unified
    .arm
    .section .head, "ax", %progbits
    .global vc_entry, vc_start, not_nintendont, again, again_end
vc_start:
vc_entry:
    push {r0, r1, r3, ip, lr}
    mov r0, #0x01000000
    adr r1, vc_start
    ldr ip, =VC_SIZE
    add r1, r1, ip
    bl add_promote
    mov r2, #0x01000000
    pop {r0, r1, r3, ip, pc}
    .ltorg
not_nintendont: /* 1: ProMote stays out of Nintendont, 2: the GamePad only (c2w_patch.c puts the setting here) */
    .word 1

/* A game that asks for another IOS gets this one again: the kernel puts back the first
 * contents of all that is written to, from a copy it brings (0x13AE0000), and starts
 * over. Not our code or changed instructions, which stay; but the module list, ProMote's
 * data and the mapping of the pool. Called in place of the jump to the start (r0), MMU
 * off; copied to AGAIN (vc.c), the pieces behind it: where to, how many words, and
 * those words; then a 0 */
again:
    adr r1, again_end
1:  ldr r2, [r1], #4
    cmp r2, #0
    moveq pc, r0
    ldr r3, [r1], #4
2:  ldr ip, [r1], #4
    str ip, [r2], #4
    subs r3, r3, #1
    bne 2b
    b 1b
again_end:
