.text
.globl start
/* Preserve the town-save failure through the original writeAll epilogue. */
start:
 .long 0x48000001
 cmpwi 3,1
 beq done
 # writeAll normally discards the town write result before saving the banner.
 # Return the failure through writeAll's existing epilogue.
 lis 12,0x800d
 ori 12,12,0x3158
 mtctr 12
 bctr
done:
 .long 0
