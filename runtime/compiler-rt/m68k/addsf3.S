    .text
    .globl __addsf3
__addsf3:
    movem.l %d2-%d6,-(%sp)
    move.l (24,%sp),%d0
    move.l (28,%sp),%d1
    move.l %d0,%d2
    and.l #0x7fffffff,%d2
    move.l %d1,%d3
    and.l #0x7fffffff,%d3
    cmp.l %d3,%d2
    bcc.s .Lordered
    exg %d0,%d1
    exg %d2,%d3
.Lordered:
    move.l %d2,%d4
    swap %d4
    lsr.w #7,%d4
    move.l %d3,%d5
    swap %d5
    lsr.w #7,%d5
    tst.w %d5
    beq.w .Lslow
    cmp.w #254,%d4
    bhi.w .Lslow
    and.l #0x007fffff,%d2
    or.l #0x00800000,%d2
    lsl.l #3,%d2
    and.l #0x007fffff,%d3
    or.l #0x00800000,%d3
    lsl.l #3,%d3
    move.w %d4,%d6
    sub.w %d5,%d6
    beq.s .Laligned
    cmp.w #27,%d6
    bcs.s .Lshift
    moveq #1,%d3
    bra.s .Laligned
.Lshift:
    moveq #-1,%d5
    lsl.l %d6,%d5
    not.l %d5
    and.l %d3,%d5
    lsr.l %d6,%d3
    tst.l %d5
    beq.s .Laligned
    or.l #1,%d3
.Laligned:
    move.l %d0,%d5
    eor.l %d1,%d5
    bmi.s .Lsubtract
    add.l %d3,%d2
    btst #27,%d2
    beq.s .Lround
    moveq #1,%d5
    and.l %d2,%d5
    lsr.l #1,%d2
    or.l %d5,%d2
    addq.w #1,%d4
    bra.s .Lround
.Lsubtract:
    sub.l %d3,%d2
    beq.s .Lzero
.Lnormalise:
    btst #26,%d2
    bne.s .Lround
    add.l %d2,%d2
    subq.w #1,%d4
    bra.s .Lnormalise
.Lround:
    tst.w %d4
    ble.s .Lslow
    moveq #7,%d5
    and.l %d2,%d5
    lsr.l #3,%d2
    cmp.w #4,%d5
    bcs.s .Lpack
    bhi.s .Lup
    btst #0,%d2
    beq.s .Lpack
.Lup:
    addq.l #1,%d2
    btst #24,%d2
    beq.s .Lpack
    lsr.l #1,%d2
    addq.w #1,%d4
.Lpack:
    cmp.w #255,%d4
    bcc.s .Linfinity
    and.l #0x007fffff,%d2
    moveq #0,%d5
    move.w %d4,%d5
    swap %d5
    lsl.l #7,%d5
    or.l %d5,%d2
    and.l #0x80000000,%d0
    or.l %d2,%d0
    movem.l (%sp)+,%d2-%d6
    rts
.Linfinity:
    and.l #0x80000000,%d0
    or.l #0x7f800000,%d0
    movem.l (%sp)+,%d2-%d6
    rts
.Lzero:
    moveq #0,%d0
    movem.l (%sp)+,%d2-%d6
    rts
.Lslow:
    movem.l (%sp)+,%d2-%d6
    jmp __grimpalm_addsf3_slow
