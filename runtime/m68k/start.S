#include "grimpalm/image.h"

#define TRAP_SYS_APP_STARTUP 0xa08f
#define TRAP_SYS_APP_EXIT 0xa090
#define TRAP_FRM_ALERT 0xa192
#define ALERT_NO_MEMORY 1001
#define TRAP_NUMBER_LIMIT 0x1000
#define WANT_A0_BIT 28

    .section .text.grimpalm_start, "ax"
    .globl _start
_start:
    bra.w __grimpalm_entry
    .globl __grimpalm_header
__grimpalm_header:
    .space GRIMPALM_HEADER_SIZE

__grimpalm_entry:
    link.w %fp,#-12
    move.l %d3,-(%sp)
    move.l %a2,-(%sp)
    pea (-12,%fp)
    pea (-8,%fp)
    pea (-4,%fp)
    trap #15
    .short TRAP_SYS_APP_STARTUP
    lea (12,%sp),%sp
    tst.w %d0
    bne.w .Lstartup_failed
    moveq #0,%d3
    move.l (-4,%fp),%a0
    tst.w (%a0)
    bne.w .Lfinish
    clr.l -(%sp)
    pea (_start,%pc)
    pea (__grimpalm_m68k_call,%pc)
    move.l (-4,%fp),-(%sp)
    clr.l -(%sp)
    jsr (__grimpalm_load,%pc)
    lea (20,%sp),%sp
    move.l %a0,%a2
    move.l %a0,%d0
    beq.w .Lno_memory
    lea (.Lmain_offset,%pc),%a0
    move.l (%a0),%d0
    add.l %a0,%d0
    lea (_start,%pc),%a1
    sub.l %a1,%d0
    add.l (GRIMPALM_CONTEXT_CODE_BASE,%a2),%d0
    move.l %d0,%a0
    jsr (%a0)
    move.l %d0,%d3
    move.l %a2,-(%sp)
    jsr (__grimpalm_unload,%pc)
    lea (4,%sp),%sp
    bra.w .Lfinish
.Lno_memory:
    move.w #ALERT_NO_MEMORY,-(%sp)
    trap #15
    .short TRAP_FRM_ALERT
    lea (2,%sp),%sp
    moveq #-1,%d3
.Lfinish:
    move.l (-12,%fp),-(%sp)
    move.l (-8,%fp),-(%sp)
    move.l (-4,%fp),-(%sp)
    trap #15
    .short TRAP_SYS_APP_EXIT
    lea (12,%sp),%sp
    move.l %d3,%d0
    bra.w .Lreturn
.Lstartup_failed:
    moveq #0,%d0
.Lreturn:
    move.l (-20,%fp),%a2
    move.l (-16,%fp),%d3
    unlk %fp
    rts

    .even
.Lmain_offset:
    .long __grimpalm_main - .

    .section .text.grimpalm_start.call, "ax"
    .globl __grimpalm_m68k_call
__grimpalm_m68k_call:
    link.w %fp,#-8
    move.l %d2,-(%sp)
    move.l %a2,-(%sp)
    move.l (20,%fp),%d0
    and.l #0xffff,%d0
    move.l (16,%fp),%a0
    sub.l %d0,%sp
    move.l %sp,%a1
    bra.s .Lcopy_next
.Lcopy:
    move.b (%a0)+,(%a1)+
.Lcopy_next:
    subq.l #1,%d0
    bpl.s .Lcopy
    move.l (12,%fp),%d0
    cmp.l #TRAP_NUMBER_LIMIT,%d0
    bcc.s .Lcall_function
    lea (-8,%fp),%a1
    move.w #0x4e4f,(%a1)
    or.w #0xa000,%d0
    move.w %d0,(2,%a1)
    move.w #0x4ed2,(4,%a1)
    lea (.Lcalled,%pc),%a2
    jmp (%a1)
.Lcall_function:
    move.l %d0,%a0
    jsr (%a0)
.Lcalled:
    move.l (20,%fp),%d1
    btst #WANT_A0_BIT,%d1
    beq.s .Lresult_in_d0
    move.l %a0,%d0
.Lresult_in_d0:
    move.l (-16,%fp),%a2
    move.l (-12,%fp),%d2
    unlk %fp
    rts

    .globl __grimpalm_call_68k
__grimpalm_call_68k:
    move.l (12,%sp),-(%sp)
    move.l (12,%sp),-(%sp)
    move.l (12,%sp),-(%sp)
    clr.l -(%sp)
    jsr (__grimpalm_m68k_call,%pc)
    lea (16,%sp),%sp
    rts
