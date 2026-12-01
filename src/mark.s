.text
.globl start
start:
# 800A6C08: original item argument, caller is outdoor drop request.
# Limit the r31 change to the caller that saves and restores that register.
lhz 0,0(3)
cmplwi 0,0x9000
blt finish
cmplwi 0,0xcfff
bgt finish
andi. 6,0,3
bne finish
mflr 5
lwz 6,0(5)
lis 7,0x2c03
cmpw 6,7
bne finish
lwz 6,4(5)
lis 7,0x3880
ori 7,7,0x0010
cmpw 6,7
bne finish
lwz 6,-8(5)
lis 7,0xb081
ori 7,7,8
cmpw 6,7
bne finish
# Saved LR in a878 points to putOnGround, verify exact return code.
lwz 5,36(1)
lwz 6,0(5)
lis 7,0x2c03
ori 7,7,0xffff
cmpw 6,7
bne finish
lwz 6,4(5)
lis 7,0x907f
ori 7,7,0x5098
cmpw 6,7
bne finish
# The parent putOnGround frame saved the action selection register.
lwz 5,0(1)
lwz 6,28(5)
cmplwi 6,0x23
bne finish
lwz 5,36(5)
lwz 6,-4(5)
lis 7,0x4800
ori 7,7,0x3449
cmpw 6,7
bne finish
cmplw 31,0
bne finish
ori 31,31,3
finish:
# execute original lhz, let original isFg74 return normally
lhz 0,0(3)
.long 0
