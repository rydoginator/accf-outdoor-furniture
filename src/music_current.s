 .text
.globl start
.include "shared.inc"
/* Query the selected song through the bridge without restarting playback. */
start:
 stwu 1,-48(1)
 mflr 0
 stw 0,52(1)
 stw 3,8(1)
 header fallback
 method 48
 lwz 4,8(1)
 addi 3,12,12
 bctrl
 cmpwi 3,0
 beq fallback
 lwz 3,8(1)
 lwz 0,52(1)
 mtlr 0
 addi 1,1,48
 blr
fallback:
 lwz 3,8(1)
 lwz 0,52(1)
 mtlr 0
 addi 1,1,48
 stwu 1,-32(1)
 .long 0
