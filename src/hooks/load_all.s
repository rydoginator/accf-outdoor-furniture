.text
.globl start
.include "shared.inc"
/* Request field furniture after the native foreground list becomes available. */
start:
 .long 0x48000001
 cmpwi 3,1
 bne done
 .long 0x48000001
done:
 .long 0
