"""Emit the early PPC hook transaction for profiles derived from linker maps."""
import struct


def startup_guard(pc, checks, hooks, arena_set, arena_end):
    words=[]
    fixups=[]
    def literal(reg,value):
        words.extend((0x3c000000|(reg<<21)|(value>>16),
                      0x60000000|(reg<<21)|(reg<<16)|(value&65535)))
    def require(address,value,mask):
        literal(4,address)
        words.append(0x80a40000)  # lwz r5,0(r4)
        if mask!=0xffffffff:
            literal(6,mask)
            words.append(0x7ca53038)  # and r5,r5,r6
        literal(6,value&mask)
        words.append(0x7c053000)  # cmpw r5,r6
        fixups.append(len(words))
        words.append(0)
    for address,value,mask in checks:
        require(address,value,mask)
    for address,original,replacement in hooks:
        require(address,original,0xffffffff)
    for address,original,replacement in hooks:
        literal(4,address)
        literal(5,replacement)
        words.extend((0x90a40000,0x7c00206c,0x7c0004ac,0x7c0027ac))  # stw/dcbst/sync/icbi
    words.extend((0x7c0004ac,0x4c00012c))  # sync/isync
    literal(4,arena_end)
    words.extend((0x7c032040,0x40800008,0x7c832378))
    failure=len(words)
    for i in fixups:
        displacement=(failure-i)*4
        if displacement>0x7ffc:raise ValueError('Startup check exceeds conditional branch range')
        words[i]=0x40820000|displacement
    # Preserve OSInit's LR and the original arena request on mismatch.
    delta=arena_set-(pc+4*len(words))
    if delta%4 or not -(1<<25)<=delta<(1<<25):raise ValueError('Invalid arena branch')
    words.append(0x48000000|(delta&0x03fffffc))
    return struct.pack('>'+str(len(words))+'I',*words)
