.text
.globl start
/* Keep menu availability scoped to the outdoor furniture UI flag. */
start:
 # Only the outdoor furniture menu owns this flag. The UI tag must remain
 # hidden through catalog/pocket-picker handoffs, as with native furniture.
 lis 12,0x8080
 lwz 12,-0x710(12)
 cmpwi 12,1
 bne normal
 li 3,0
 blr
normal:
 stwu 1,-16(1)
 .long 0
