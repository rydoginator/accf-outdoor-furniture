# NW4R LightState::SetLightSetting(this, source). Pass the original
# prologue as a continuation so the helper can restore every borrowed slot.
.text
.globl start
.include "shared.inc"
start:
 header vanilla
 lwz 5,12(12)
 cmpwi 5,0
 beq vanilla
 mflr 7
 bl 1f
1:
 mflr 6
 mtlr 7
 addi 6,6,vanilla-1b
 method 96
 bctr
vanilla:
 stwu 1,-32(1)
 .long 0
