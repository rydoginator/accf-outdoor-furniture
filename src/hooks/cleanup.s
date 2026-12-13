.text
.globl start
/* Match the draw manager's unload call before releasing cached model data. */
start:
 # dFgDraw::doDelete calls bank unload with r4=0.
 mflr 11
 lwz 12,-8(11)
 lis 0,0x3880
 cmpw 12,0
 bne vanilla
 lwz 12,0(11)
 lis 0,0x2c03
 cmpw 12,0
 bne vanilla
 lwz 12,4(11)
 lis 0,0x4182
 ori 0,0,0x004c
 cmpw 12,0
 bne vanilla
 # Decode branch at Draw1Mat1Shp entry and verify private cache magic.
 lis 12,0x8024
 ori 12,12,0x7320
 lwz 0,0(12)
 srwi 11,0,26
 cmpwi 11,18
 bne vanilla
 clrlwi 0,0,6
 slwi 0,0,6
 srawi 0,0,6
 add 12,12,0
 lwz 11,4(12)
 lis 0,0x4f46
 ori 0,0,0x5452
 cmpw 11,0
 bne vanilla
 stwu 1,-64(1)
 mflr 0
 stw 0,68(1)
 stw 3,40(1)
 stw 4,44(1)
 lwz 0,8(12)
 add 0,0,12
 mtctr 0
 addi 3,12,12
 bctrl
 cmpwi 3,0
 lwz 0,68(1)
 mtlr 0
 lwz 3,40(1)
 lwz 4,44(1)
 addi 1,1,64
 bne vanilla
 li 3,0
 blr
vanilla:
 stwu 1,-16(1)
 .long 0
