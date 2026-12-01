.text
.globl start
.include "shared.inc"
/* Narrow the native walkability exception to marked furniture pickup targets. */
start:
# Entry of checkWalkable. Match the player pickup call before adapting it.
mflr 11
lwz 12,0(11)
lis 0,0x8001
ori 0,0,0x0034
cmpw 12,0
bne vanilla
lwz 12,-12(11)
lis 0,0x7f86
ori 0,0,0xe378
cmpw 12,0
bne vanilla
lwz 12,52(1)
lwz 0,4(12)
lis 12,0x4182
ori 12,12,0x0034
cmpw 0,12
bne vanilla
# Bound exception to a marked furniture target one tile from the player.
subf 12,3,6
addi 12,12,1
cmplwi 12,2
bgt vanilla
subf 12,4,7
addi 12,12,1
cmplwi 12,2
bgt vanilla
stwu 1,-48(1)
stw 11,52(1)
stw 3,8(1)
stw 4,12(1)
stw 5,16(1)
stw 6,20(1)
stw 7,24(1)
li 3,1
lis 12,0x8019
ori 12,12,0x0c44
mtctr 12
bctrl
cmpwi 3,0
beq restore
# Resolve both anchor and covered secondary tiles using our shared helper.
lwz 4,20(1)
lwz 5,24(1)
addi 6,1,32
header restore
method 28
mr 7,6
mr 6,5
mr 5,4
mr 4,3
addi 3,12,12
bctrl
cmpwi 3,0
blt deny_pickup
beq restore
# Caller is canWalkToUnit. Rewrite its saved caller r30/r31 (pickup X/Z)
# and the local player's target unit so native pickup requests the anchor.
lwz 12,0(1)
lwz 4,32(1)
lwz 5,36(1)
stw 4,40(12)
stw 5,44(12)
lwz 11,36(12)
stw 4,0x2190(11)
stw 5,0x2194(11)
lwz 0,52(1)
mtlr 0
addi 1,1,48
li 3,1
blr
deny_pickup:
lwz 0,52(1)
mtlr 0
addi 1,1,48
li 3,0
blr
restore:
lwz 0,52(1)
mtlr 0
lwz 3,8(1)
lwz 4,12(1)
lwz 5,16(1)
lwz 6,20(1)
lwz 7,24(1)
addi 1,1,48
vanilla:
stwu 1,-608(1)
.long 0
