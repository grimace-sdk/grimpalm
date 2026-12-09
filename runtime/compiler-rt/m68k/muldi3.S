    .text
    .globl __muldi3
__muldi3:
    movem.l %d2-%d5,-(%sp)
    move.l (24,%sp),%d0
    move.l (32,%sp),%d1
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
    bcc.s .Lno_middle_carry
    add.l #0x10000,%d1
.Lno_middle_carry:
    move.l %d0,%d4
    swap %d4
    clr.w %d4
    clr.w %d0
    swap %d0
    add.l %d0,%d1
    add.l %d4,%d2
    bcc.s .Lno_low_carry
    addq.l #1,%d1
.Lno_low_carry:
    move.l (20,%sp),%d0
    beq.s .Lno_left_high
    move.l (32,%sp),%d3
    bsr.s .Llow_product
    add.l %d0,%d1
.Lno_left_high:
    move.l (28,%sp),%d0
    beq.s .Lno_right_high
    move.l (24,%sp),%d3
    bsr.s .Llow_product
    add.l %d0,%d1
.Lno_right_high:
    move.l %d1,%d0
    move.l %d2,%d1
    movem.l (%sp)+,%d2-%d5
    rts

.Llow_product:
    move.l %d0,%d4
    swap %d4
    mulu.w %d3,%d4
    move.l %d3,%d5
    swap %d5
    mulu.w %d0,%d5
    add.w %d5,%d4
    swap %d4
    clr.w %d4
    mulu.w %d3,%d0
    add.l %d4,%d0
    rts
