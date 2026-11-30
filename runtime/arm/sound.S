    .syntax unified
    .arm

    .section .text.__grimpalm_sound_trampoline, "ax", %progbits
    .global __grimpalm_sound_trampoline
    .type __grimpalm_sound_trampoline, %function
__grimpalm_sound_trampoline:
    push {r4, r9, r10, lr}
    ldr r9, [r0, #8]
    ldr r12, [r0, #0]
    ldr r0, [r0, #4]
    mov lr, pc
    bx r12
    pop {r4, r9, r10, lr}
    bx lr
    .size __grimpalm_sound_trampoline, . - __grimpalm_sound_trampoline
