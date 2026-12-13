.text
.globl start
.include "shared.inc"
/* Adapt native input dispatch for outdoor furniture while preserving fallback. */
start:
 # Calls from the native idle and walking input dispatchers, patched in RAM.
 mflr 11
 lwz 12,0(11)
 lis 0,0x801e
 ori 0,0,0x2270
 cmpw 12,0
 beq movement
 lis 0,0x819e
 ori 0,0,0x02a0
 cmpw 12,0
 beq bgcheck
 lis 0,0x2c03
 cmpw 12,0
 bne vanilla
 lwz 12,4(11)
 lis 0,0x4182
 ori 0,0,0x000c
 cmpw 12,0
 beq idle
 lis 0,0x4082
 ori 0,0,0x01dc
 cmpw 12,0
 bne vanilla
 addi 5,11,-0x398c
 b check
idle:
 addi 5,11,-0x33c0
check:
 addis 12,5,2
 lwz 12,0x4a84(12)
 lis 0,0x9421
 ori 0,0,0xfff0
 cmpw 12,0
 bne vanilla
 # Real function entry, standard ABI. Preserve caller LR and input args.
 stwu 1,-48(1)
 stw 11,52(1)
 stw 3,8(1)
 stw 4,12(1)
 stw 5,16(1)
 header fallback
 method 24
 lwz 4,8(1)
 lwz 5,16(1)
 addi 3,12,12
 bctrl
 cmpwi 3,0
 beq fallback
 lwz 11,52(1)
 mtlr 11
 addi 1,1,48
 li 3,1
 blr
fallback:
 lwz 3,8(1)
 lwz 4,12(1)
 lwz 5,16(1)
 lwz 11,52(1)
 mtlr 11
 addi 1,1,48
 addis 12,5,2
 addi 12,12,0x4a84
 mtctr 12
 bctr
movement:
 lwz 12,4(11)
 lis 0,0x5400
 ori 0,0,0x00c7
 cmpw 12,0
 bne vanilla
 addi 5,11,-0xd9c
 # Verify the original calcMove entry before the fallback / patched call.
 addis 12,5,2
 lwz 12,0x4000(12)
 lis 0,0x9421
 ori 0,0,0xfff0
 cmpw 12,0
 bne vanilla
 stwu 1,-48(1)
 stw 11,52(1)
 stw 3,8(1)
 stw 5,16(1)
 header movement_fallback
 method 36
 lwz 4,8(1)
 lwz 5,16(1)
 addi 3,12,12
 bctrl
 lwz 11,52(1)
 mtlr 11
 addi 1,1,48
 blr
movement_fallback:
 lwz 3,8(1)
 lwz 5,16(1)
 lwz 11,52(1)
 mtlr 11
 addi 1,1,48
 addis 12,5,2
 addi 12,12,0x4000
 mtctr 12
 bctr
bgcheck:
 lwz 12,4(11)
 lis 0,0x387e
 ori 0,0,0x02a0
 cmpw 12,0
 bne vanilla
 addi 5,11,-0xdcc
 lwz 12,0x10bc(5)
 lis 0,0x9421
 ori 0,0,0xffe0
 cmpw 12,0
 bne vanilla
 stwu 1,-48(1)
 stw 11,52(1)
 stw 3,8(1)
 stw 5,16(1)
 header bg_fallback
 method 40
 lwz 4,8(1)
 lwz 5,16(1)
 addi 3,12,12
 bctrl
 lwz 11,52(1)
 mtlr 11
 addi 1,1,48
 blr
bg_fallback:
 lwz 3,8(1)
 lwz 5,16(1)
 lwz 11,52(1)
 mtlr 11
 addi 1,1,48
 addi 12,5,0x10bc
 mtctr 12
 bctr
vanilla:
 # Preserve original stub behavior for the old NPC lookup caller.
 li 3,0
 .long 0
