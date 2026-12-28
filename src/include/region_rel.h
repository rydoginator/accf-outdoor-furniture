#ifndef OF_REGION_REL_H
#define OF_REGION_REL_H
/* The official linker fixes imported words before gameplay. Match only
 * instructions outside relocation records, relative to the loaded text. */
static int of_rel_layout(unsigned id, unsigned text, unsigned bytes) {
    unsigned offset, a, b, c;
    switch (id) {
    case 4: offset=0x2ce0; a=0x2c030000u; b=0x4182002cu; c=0x381ffff9u; break;
    case 15: offset=100; a=0x90050000u; b=0x90850004u; c=0x90650008u; break;
    case 16: offset=100; a=0x90050000u; b=0x90850004u; c=0x90650008u; break;
    case 80: offset=104; a=0x9421fff0u; b=0x7c0802a6u; c=0x38602314u; break;
    case 111: offset=100; a=0x90050000u; b=0x90850004u; c=0x90650008u; break;
    case 112: offset=100; a=0x90050000u; b=0x90850004u; c=0x90650008u; break;
    case 115: offset=100; a=0x90050000u; b=0x90850004u; c=0x90650008u; break;
    case 134: offset=96; a=0x7c0802a6u; b=0x90010024u; c=0x39610020u; break;
    case 150: offset=96; a=0x7c0802a6u; b=0x90010024u; c=0x39610020u; break;

    default: return 0;
    }
    if ((text & 3u) || bytes < offset+12u || text+bytes < text) return 0;
    if (!((text>=0x80004000u && text+bytes<=0x81800000u) ||
          (text>=0x90000000u && text+bytes<=0x94000000u))) return 0;
    const volatile unsigned *words=(const volatile unsigned *)(text+offset);
    return words[0]==a && words[1]==b && words[2]==c;
}
/* Caller supplies the executable section from the currently linked module.
 * A unique unrelocated instruction sequence identifies the hook. */
static unsigned of_rel_site(unsigned base,unsigned size,int shift,unsigned a,unsigned b,unsigned c) {
    unsigned result=0;
    for(unsigned i=0;i+12<=size;i+=4) {
        const volatile unsigned *w=(const volatile unsigned *)(base+i);
        if(w[0]!=a || w[1]!=b || w[2]!=c)continue;
        int offset=(int)i-shift;
        if(offset<0 || (unsigned)offset>size-4 || result)return 0;
        result=base+(unsigned)offset;
    }
    return result;
}
#endif
