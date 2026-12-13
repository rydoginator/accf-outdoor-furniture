.text
.globl start
.include "shared.inc"
/* Stop this emitter only; nearby furniture owns independent song state. */
start:
 stwu 1,-48(1)
 mflr 0
 stw 0,52(1)
 stw 3,8(1)
 header fallback
 method 44
 li 4,0
 addi 3,12,12
 bctrl
 cmpwi 3,0
 beq fallback
 lwz 0,52(1)
 mtlr 0
 addi 1,1,48
 li 3,1
 blr
fallback:
 lwz 3,8(1)
 lwz 0,52(1)
 mtlr 0
 addi 1,1,48
 stwu 1,-16(1)
 .long 0
