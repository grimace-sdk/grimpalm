    .section .text.grimpalm_start.mulsi3, "ax"
    .globl __mulsi3
__mulsi3:
    move.w (4,%sp),%d0
    mulu.w (10,%sp),%d0
    move.w (6,%sp),%d1
    mulu.w (8,%sp),%d1
    add.w %d1,%d0
    swap %d0
    clr.w %d0
    move.w (6,%sp),%d1
    mulu.w (10,%sp),%d1
    add.l %d1,%d0
    rts
