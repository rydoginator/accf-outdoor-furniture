.text
.globl start
/* Forward the selected answer to the outdoor menu adapter, then resume the REL. */
start:
 # dSelect::MComp_c::addItem epilogue; r28=this, r29=answer,
 # stack+114 contains the original REL caller. Native answers stay intact.
 stwu 1,-32(1)
 mflr 0
 stw 0,36(1)
 mr 3,28
 mr 4,29
 lwz 5,0x134(1)
 lis 12,0x8081
 lwz 0,60(12)
 add 12,12,0
 mtctr 12
 bctrl
 lwz 0,36(1)
 mtlr 0
 addi 1,1,32
 lwz 0,0x114(1)
 .long 0
