.text
.globl start
.include "shared.inc"
/* Leave non-placement callers on the original path after checking the call site. */
start:
 # Native ad14 caller signature. Do not intercept helper's own lookups.
 mflr 11
 lwz 12,0(11)
 lis 0,0x2c03
 cmpw 12,0
 bne vanilla
 lwz 12,4(11)
 lis 0,0x7c7d
 ori 0,0,0x1b78
 cmpw 12,0
 beq vanilla
 lis 0,0x7c7f
 ori 0,0,0x1b78
 cmpw 12,0
 bne vanilla
 lwz 12,12(11)
 lis 0,0xa003
 cmpw 12,0
 bne vanilla
 lwz 12,16(11)
 lis 0,0x2800
 ori 0,0,0xfff1
 cmpw 12,0
 bne vanilla
 # Match the a788 -> aea4 -> ad14 call chain to avoid intercepting helper lookups.
 lwz 12,68(1)
 lwz 0,0(12)
 lis 11,0x2c03
 cmpw 0,11
 bne vanilla
 lwz 0,4(12)
 lis 11,0x4182
 ori 11,11,0x00a0
 cmpw 0,11
 bne vanilla
 lwz 12,0(1)
 lwz 11,84(12)
 lwz 0,4(11)
 lis 11,0x4182
 ori 11,11,0x0088
 cmpw 0,11
 bne vanilla
 lwz 7,72(12)
 header vanilla
 stwu 1,-48(1)
 mflr 0
 stw 0,52(1)
 stw 3,16(1)
 stw 4,20(1)
 stw 5,24(1)
 stw 6,28(1)
 mr 6,5
 mr 5,4
 mr 4,3
 addi 3,12,12
 method 20
 bctrl
 cmpwi 3,0
 lwz 0,52(1)
 mtlr 0
 lwz 3,16(1)
 lwz 4,20(1)
 lwz 5,24(1)
 lwz 6,28(1)
 addi 1,1,48
 bne vanilla
 li 3,0
 blr
vanilla:
 mr 9,4
 .long 0
