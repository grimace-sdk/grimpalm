    .text
    .globl memcpy
memcpy:
    move.l (4,%sp),%a1
    move.l (8,%sp),%a0
    move.l (12,%sp),%d0
    beq.s .Ldone
    move.l %a1,%d1
    sub.l %a0,%d1
    btst #0,%d1
    bne.s .Lbytes
    move.l %a0,%d1
    btst #0,%d1
    beq.s .Leven
    move.b (%a0)+,(%a1)+
    subq.l #1,%d0
.Leven:
    move.l %d0,%d1
    lsr.l #5,%d1
    beq.s .Llongs
.Lblock:
    move.l (%a0)+,(%a1)+
    move.l (%a0)+,(%a1)+
    move.l (%a0)+,(%a1)+
    move.l (%a0)+,(%a1)+
    move.l (%a0)+,(%a1)+
    move.l (%a0)+,(%a1)+
    move.l (%a0)+,(%a1)+
    move.l (%a0)+,(%a1)+
    subq.l #1,%d1
    bne.s .Lblock
.Llongs:
    moveq #31,%d1
    and.l %d1,%d0
    move.l %d0,%d1
    lsr.l #2,%d1
    beq.s .Ltail
.Llong:
    move.l (%a0)+,(%a1)+
    subq.l #1,%d1
    bne.s .Llong
.Ltail:
    moveq #3,%d1
    and.l %d1,%d0
    beq.s .Ldone
.Lbytes:
    move.b (%a0)+,(%a1)+
    subq.l #1,%d0
    bne.s .Lbytes
.Ldone:
    move.l (4,%sp),%a0
    move.l %a0,%d0
    rts
