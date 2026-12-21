.text
.globl start
.include "shared.inc"
start:
 lhz 0,0(3)
 cmplwi 0,0xfff1
 beq candidate
 cmplwi 0,0x9000
 blt vanilla
 cmplwi 0,0xcfff
 bgt vanilla
 # Real item IDs include buried items on secondary furniture cells.
 # The C collision resolver preserves the native path for ordinary drops.
candidate:
 lis 12,0x8016
 ori 12,12,0x2548
 mtctr 12
 bctrl
 clrlwi. 0,3,24
 beq outdoor
 cmpwi 0,0x2d
 bne restore
outdoor:
 header restore
 method 16
 addi 3,12,12
 mr 4,25
 mr 5,26
 mr 6,27
 stwu 1,-32(1)
 bctrl
 addi 1,1,32
 cmpwi 3,0
 beq restore
 lis 0,0x4180
 stw 0,0(29)
 lis 0,0x4240
 stw 0,0(30)
 li 0,0x15
 stw 0,0(31)
 li 3,1
 lis 12,0x8008
 ori 12,12,0xd5f0
 mtctr 12
 bctr
restore:
 mr 3,28
vanilla:
 lhz 3,0(3)
 .long 0
