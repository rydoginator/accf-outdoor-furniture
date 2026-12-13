# Resolve the private draw hook header. r12=header, r11/r0 clobbered.
.macro header fail
 lis 12,0x8024
 ori 12,12,0x7320
 lwz 0,0(12)
 srwi 11,0,26
 cmpwi 11,18
 bne \fail
 clrlwi 0,0,6
 slwi 0,0,6
 srawi 0,0,6
 add 12,12,0
 lwz 11,4(12)
 lis 0,0x4f46
 ori 0,0,0x5452
 cmpw 11,0
 bne \fail
.endm
# Match outdoor_display_kind in native_behaviors.h for native pickup's return.
.macro display_kind reg, yes, no
 cmplwi \reg,3
 blt \no
 cmplwi \reg,8
 ble \yes
 cmplwi \reg,11
 blt \no
 cmplwi \reg,13
 ble \yes
 cmplwi \reg,17
 blt \no
 cmplwi \reg,21
 ble \yes
 cmplwi \reg,23
 beq \yes
 cmplwi \reg,24
 beq \yes
 cmplwi \reg,31
 beq \yes
 cmplwi \reg,52
 beq \yes
 cmplwi \reg,56
 beq \yes
 cmplwi \reg,57
 beq \yes
 cmplwi \reg,76
 beq \yes
 cmplwi \reg,78
 beq \yes
 b \no
.endm
.macro method offset
 lwz 0,\offset(12)
 add 0,0,12
 mtctr 0
.endm
