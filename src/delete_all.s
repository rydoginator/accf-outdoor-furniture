.text
.globl start
.include "shared.inc"
/* Keep bulk removal on the shared cleanup path so resources and slots are freed. */
start:
 .long 0x48000001
 cmpwi 3,1
 bne done
 .long 0x48000001
done:
 .long 0
