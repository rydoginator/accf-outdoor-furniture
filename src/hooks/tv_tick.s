.text
.globl start
.include "shared.inc"
/* Advance the outdoor TV adapter from the native field update hook. */
start:
 mflr 11
 lwz 12,-16(11)
 lis 0,0x3863
 ori 0,0,0x0064
 cmpw 12,0
 bne vanilla
 lwz 12,-12(11)
 lis 0,0x9001
 ori 0,0,0x0054
 cmpw 12,0
 bne vanilla
 lwz 12,-8(11)
 lis 0,0x3881
 ori 0,0,0x0018
 cmpw 12,0
 bne vanilla
 lwz 12,4(11)
 cmpw 12,0
 bne vanilla
 header vanilla
 method 32
 stwu 1,-80(1)
 mflr 0
 stw 0,84(1)
 stw 3,40(1)
 stw 4,44(1)
 stw 5,48(1)
 stw 6,52(1)
 stw 7,56(1)
 stw 8,60(1)
 stw 9,64(1)
 stw 10,68(1)
 lwz 4,84(1) # drawOpa return site, after header clobbered r11
 addi 3,12,12
 bctrl
 lwz 0,84(1)
 mtlr 0
 lwz 3,40(1)
 lwz 4,44(1)
 lwz 5,48(1)
 lwz 6,52(1)
 lwz 7,56(1)
 lwz 8,60(1)
 lwz 9,64(1)
 lwz 10,68(1)
 addi 1,1,80
vanilla:
 lwz 3,4(3)
 .long 0
