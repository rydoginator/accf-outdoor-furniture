.text
.globl start
/* Observe the field task around its native tile update to detect commits. */
start:
 # Observe the real foreground task commit, preserving native inventory,
 # task/layer arguments, effects and success/failure handling.
 stwu 1,-64(1)
 mflr 0
 stw 0,68(1)
 stw 3,8(1)
 stw 4,12(1)
 stw 5,16(1)
 li 6,0
 bl observe
 stw 3,20(1)
 lwz 3,8(1)
 lwz 4,12(1)
 lwz 5,16(1)
 bl original
 lwz 3,8(1)
 lwz 4,12(1)
 lwz 5,16(1)
 lwz 6,20(1)
 oris 6,6,1
 bl observe
 lwz 0,68(1)
 mtlr 0
 addi 1,1,64
 blr
observe:
 lis 12,0x8080
 ori 12,12,0x0240
 lwz 0,196(12) # native bridge export 43
 add 12,12,0
 mtctr 12
 bctr
original:
 stwu 1,-32(1)
 .long 0
