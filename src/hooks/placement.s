.text
.globl start
.include "shared.inc"
/* Leave non-placement callers on the original path after checking the call site. */
start:
 cmpwi 6,1
 bne ground
 mflr 7
 stwu 1,-48(1)
 stw 7,52(1)
 stmw 29,36(1)
 mr 29,3
 mr 30,4
 mr 31,5
 lis 12,0x8080
 ori 12,12,0x0240
 method 284
 bctrl
 lwz 7,52(1)
 mtlr 7
 cmpwi 3,0
 bne upper_done
 mr 3,29
 mr 4,30
 mr 5,31
 li 6,1
upper_done:
 lmw 29,36(1)
 addi 1,1,48
 bne upper_return
 b vanilla
upper_return:
 blr
ground:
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
