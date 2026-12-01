.text
.globl start
.include "shared.inc"
/* Route eligible placed furniture through the original inventory request. */
start:
# 800A7004: r3 is kind from native getKind; r30 is returned Item object.
# Clear marker for furniture variant 3 only, before continuing native path.
display_kind 3,furniture_kind,finish
furniture_kind:
lhz 5,0(30)
andi. 6,5,3
cmpwi 6,3
bne finish
rlwinm 5,5,0,0,29
sth 5,0(30)
finish:
cmpwi 3,86
.long 0
