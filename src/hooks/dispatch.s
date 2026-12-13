.text
.globl start
/* Change the inventory answer callback only for the matching furniture menu. */
start:
# Hook dMenuBase::onFlag. Preserve CR and extra temporaries.
stwu 1,-32(1)
stw 6,8(1)
stw 7,12(1)
stw 8,16(1)
mfcr 8
cmpwi 4,11
bne done
mflr 5
lwz 6,0(5)
lis 7,0x2c1f
cmpw 6,7
bne done
lwz 6,4(5)
lis 7,0x4182
ori 7,7,0x000c
cmpw 6,7
bne done
lwz 6,0x14(5)
lis 7,0x7fe4
ori 7,7,0xfb78
cmpw 6,7
bne done
# original call or our replacement
lwz 6,0x18(5)
lis 7,0x4800
ori 7,7,0x239d
cmpw 6,7
beq matched
lis 7,0x4800
ori 7,7,0x3449
cmpw 6,7
bne done
matched:
# normal selection restores native onAnswer; custom routes to putOnGround
lis 7,0x4800
ori 7,7,0x239d
cmpwi 31,0x23
bne write
lis 7,0x4800
ori 7,7,0x3449
write:
cmpw 6,7
beq done
addi 5,5,0x18
stw 7,0(5)
dcbst 0,5
sync
icbi 0,5
isync
done:
mtcrf 255,8
lwz 6,8(1)
lwz 7,12(1)
lwz 8,16(1)
addi 1,1,32
li 0,1
.long 0
