.text
.globl start
/* Suppress the clock only while the outdoor furniture menu owns the HUD. */
start:
 lis 12,0x8080
 lwz 12,-0x710(12) # 0x807ff8f0
 cmpwi 12,1
 bne normal
 li 3,1
 blr
normal:
 stwu 1,-16(1) # original instruction
 .long 0
