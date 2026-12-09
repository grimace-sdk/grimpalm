    .text
    .globl __grimpalm_divide_significands
__grimpalm_divide_significands:
    move.l %d2,-(%sp)
    move.l (8,%sp),%a0
    move.l (%a0),%d1
    move.l (12,%sp),%d2
    move.l (16,%sp),%a1
    move.w %a1,%d0
    subq.w #1,%d0
    move.l %d3,-(%sp)
    move.w %d0,%d3
    moveq #0,%d0
.Ldivide:
    sub.l %d2,%d1
    bcc.s .Lsubtracted
    add.l %d2,%d1
.Lsubtracted:
    addx.l %d0,%d0
    add.l %d1,%d1
    dbra %d3,.Ldivide
    not.l %d0
    move.l %a1,%d3
    moveq #-1,%d2
    lsl.l %d3,%d2
    not.l %d2
    and.l %d2,%d0
    move.l %d1,(%a0)
    move.l (%sp)+,%d3
    move.l (%sp)+,%d2
    rts

    .globl __grimpalm_multiply_significands
__grimpalm_multiply_significands:
    movem.l %d2-%d4,-(%sp)
    move.l (16,%sp),%d0
    move.l (20,%sp),%d1
    move.w %d0,%d2
    mulu.w %d1,%d2
    move.l %d0,%d3
    swap %d3
    move.w %d3,%d4
    mulu.w %d1,%d4
    swap %d1
    mulu.w %d1,%d0
    mulu.w %d3,%d1
    add.l %d4,%d0
    move.l %d0,%d4
    swap %d4
    clr.w %d4
    clr.w %d0
    swap %d0
    add.l %d0,%d1
    add.l %d4,%d2
    bcc.s .Lno_carry
    addq.l #1,%d1
.Lno_carry:
    move.l (24,%sp),%a0
    move.l %d2,(%a0)
    move.l %d1,%d0
    movem.l (%sp)+,%d2-%d4
    rts
