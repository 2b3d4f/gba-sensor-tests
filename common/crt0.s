@ Startup code and cartridge header for the sensor test ROMs.
@
@ The header is deliberately incomplete: the 156-byte logo block at 0x04 is
@ left as zeroes, so these ROMs contain nothing taken from a real cartridge.
@ Emulators that start the game directly do not care. (A real BIOS boot
@ sequence, or real hardware, would refuse to start them.)
@
@ Title, game code and header checksum are filled in by tools/gbahdr.py.

    .section .header, "ax"
    .arm
    .global _start
_start:
    b       _init                   @ 0x00  entry point
    .fill   156, 1, 0               @ 0x04  logo block (intentionally blank)
    .fill   12, 1, 0                @ 0xA0  game title
    .fill   4, 1, 0                 @ 0xAC  game code
    .ascii  "00"                    @ 0xB0  maker code
    .byte   0x96                    @ 0xB2  fixed value
    .byte   0                       @ 0xB3  main unit code
    .byte   0                       @ 0xB4  device type
    .fill   7, 1, 0                 @ 0xB5  reserved
    .byte   0                       @ 0xBC  software version
    .byte   0                       @ 0xBD  header checksum
    .byte   0, 0                    @ 0xBE  reserved

    @ 0xC0-0xDF is kept empty on purpose. The cartridge GPIO port is mapped
    @ over ROM offsets 0xC4-0xC9, so no code or data may live there.
    .fill   0x20, 1, 0

_init:
    msr     cpsr_c, #0xD2           @ IRQ mode, interrupts off
    ldr     sp, =0x03007FA0
    msr     cpsr_c, #0x1F           @ system mode
    ldr     sp, =0x03007F00

    ldr     r0, =__data_lma         @ copy .data from ROM to RAM
    ldr     r1, =__data_start
    ldr     r2, =__data_end
1:  cmp     r1, r2
    ldrlo   r3, [r0], #4
    strlo   r3, [r1], #4
    blo     1b

    ldr     r1, =__bss_start        @ clear .bss
    ldr     r2, =__bss_end
    mov     r3, #0
2:  cmp     r1, r2
    strlo   r3, [r1], #4
    blo     2b

    ldr     r0, =main
    mov     lr, pc
    bx      r0
3:  b       3b

    .pool
