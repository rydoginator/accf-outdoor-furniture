.text
.globl start
.include "shared.inc"
/* dFdBase_c::setItem: the structure manager's no-plant branch writes
 * empty directly, bypassing getItem. Preserve the original ABI/entry. */
start:
 # Filter empty foreground writes before touching the caller or REL list.
 cmpwi 7,0
 bne vanilla
 cmpwi 4,0
 beq vanilla
 lhz 12,0(4)
 cmplwi 12,0xfff1
 bne vanilla
 mflr 8
 stwu 1,-64(1)
 stw 8,68(1)
 stw 3,32(1)
 stw 4,36(1)
 stw 5,40(1)
 stw 6,44(1)
 stw 7,48(1)
 lis 12,0x8080
 ori 12,12,0x0240
 method 232
 bctrl
 cmpwi 3,0
 lwz 0,68(1)
 mtlr 0
 lwz 3,32(1)
 lwz 4,36(1)
 lwz 5,40(1)
 lwz 6,44(1)
 lwz 7,48(1)
 addi 1,1,64
 beq vanilla
 li 3,1
 blr
vanilla:
 mr 10,5
 .long 0
