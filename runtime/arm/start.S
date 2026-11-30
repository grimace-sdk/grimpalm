#include "grimpalm/image.h"

    .syntax unified
    .arm

    .section .text.grimpalm_start, "ax", %progbits
    .global _start
    .type _start, %function
_start:
    b __grimpalm_entry
    .global __grimpalm_header
__grimpalm_header:
    .space GRIMPALM_HEADER_SIZE

__grimpalm_entry:
    push {r4-r11, lr}
    mov r11, sp
    bic sp, sp, #7
    mov r4, r0
    mov r5, r1
    mov r6, r2
    mov r7, r9
    adr r3, _start
    sub sp, sp, #8
    str r7, [sp]
    bl __grimpalm_load
    add sp, sp, #8
    cmp r0, #0
    mvneq r0, #0
    beq .Lreturn
    mov r8, r0
    mov r9, r0
    ldr r10, [r9, #GRIMPALM_CONTEXT_CODE_BASE]
    adr r6, .Lmain_offset
    ldr r12, [r6]
    add r12, r12, r6
    adr r6, _start
    sub r12, r12, r6
    add r12, r12, r10
    mov lr, pc
    bx r12
    mov r4, r0
    mov r9, r7
    mov r0, r8
    bl __grimpalm_unload
    mov r0, r4
.Lreturn:
    mov sp, r11
    pop {r4-r11, lr}
    bx lr

.Lmain_offset:
    .word __grimpalm_main - .
    .size _start, . - _start

    .section .text.grimpalm_start.call, "ax", %progbits
    .global __grimpalm_call_68k
    .type __grimpalm_call_68k, %function
__grimpalm_call_68k:
    push {r4, r5, r9, lr}
    mov r3, r2
    mov r2, r1
    mov r1, r0
    ldr r0, [r9, #GRIMPALM_CONTEXT_EMULATION_STATE]
    ldr r12, [r9, #GRIMPALM_CONTEXT_CALL_68K]
    ldr r9, [r9, #GRIMPALM_CONTEXT_SYSTEM_STATIC_BASE]
    mov lr, pc
    bx r12
    pop {r4, r5, r9, lr}
    bx lr
    .size __grimpalm_call_68k, . - __grimpalm_call_68k
