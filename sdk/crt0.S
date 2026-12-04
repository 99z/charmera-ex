@ Payload entry. The loader calls offset 0 with r0 = load address.
@ Payloads are linked at 0 and built with -fPIE, so startup only has to add the
@ load address to each GOT entry and zero .bss before any C code runs.

        .arm
        .section .text.start, "ax"
        .global _start
_start:
        b       check
        @ Filled in by build_payload.py: image size in bytes, and a rotating sum of the image's
        @ words with these two words counted as 0. A HACK.BIN that is cut short (or damaged) on
        @ the card fails the check and the payload returns at once: the camera stays stock
        @ instead of running with missing data.
image_size:
        .word   0
image_sum:
        .word   0
check:
        push    {r4, r5, r6, lr}
        mov     r4, r0
        ldr     r5, [r4, #4]            @ size
        ldr     r6, [r4, #8]            @ expected sum
        mov     r3, #0
        str     r3, [r4, #4]
        str     r3, [r4, #8]
        cmp     r5, #0
        beq     bad
        add     r1, r4, r5              @ end
        mov     r2, r4
3:      cmp     r2, r1
        ldrlo   r12, [r2], #4
        addlo   r3, r12, r3, ror #31    @ sum = rotl(sum, 1) + word
        blo     3b
        cmp     r3, r6
        bne     bad
        ldr     r1, =__got_start
        ldr     r2, =__got_end
        add     r1, r1, r4
        add     r2, r2, r4
1:      cmp     r1, r2
        ldrlo   r3, [r1]
        addlo   r3, r3, r4
        strlo   r3, [r1], #4
        blo     1b

        ldr     r1, =__bss_start
        ldr     r2, =__bss_end
        add     r1, r1, r4
        add     r2, r2, r4
        mov     r3, #0
2:      cmp     r1, r2
        strlo   r3, [r1], #4
        blo     2b

        mov     r0, r4
        bl      main                    @ int main(unsigned load_address)
        pop     {r4, r5, r6, lr}
        bx      lr
bad:
        mov     r0, #0
        pop     {r4, r5, r6, lr}
        bx      lr
        .ltorg
