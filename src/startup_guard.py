"""Emit a compact early PPC hook transaction for regional linker-map profiles.

All entry signatures and original hook instructions must match before any
hook is installed.  The arena setter is tail-called with its original LR.
The validation/patch tables live in the same reserved DOL text section as
this routine; no new runtime allocation or native symbol is required.
"""
import struct


def startup_guard(pc, checks, hooks, arena_set, arena_end):
    hooks = list(hooks)
    checks = list(checks) + [(address, original, 0xffffffff)
                             for address, original, _ in hooks]
    words = []
    labels = {}
    fixups = []

    def emit(*instructions):
        words.extend(instructions)

    def label(name):
        labels[name] = len(words)

    def literal(reg, value):
        emit(0x3c000000 | (reg << 21) | (value >> 16),
             0x60000000 | (reg << 21) | (reg << 16) | (value & 65535))

    def bne(target):
        fixups.append((len(words), target))
        emit(0x40820000)

    def count(n):
        if not 0 <= n <= 0x7fff:
            raise ValueError('Startup guard table exceeds loop counter range')
        emit(0x39000000 | n)  # li r8,n

    # r3 is the original arena floor; use only volatile registers r4-r8.
    # No stack frame, LR changes, CTR changes or SDA dependencies.
    table_load = len(words)
    literal(4, 0)  # fixed up once the final table address is known
    if checks:
        count(len(checks))
        label('check')
        emit(0x80a40000,  # lwz r5,0(r4): address
             0x80c40004,  # lwz r6,4(r4): expected value (masked)
             0x80e40008,  # lwz r7,8(r4): mask
             0x80a50000,  # lwz r5,0(r5): actual instruction
             0x7ca53838,  # and r5,r5,r7
             0x7c053000)  # cmpw r5,r6
        bne('tail')       # mismatch: no writes and no arena change
        emit(0x3884000c,  # addi r4,r4,12
             0x3508ffff)  # addic. r8,r8,-1
        bne('check')

    # r4 now points to the patch table.  As in the original guard, publish
    # every branch only after the complete validation pass succeeds.
    if hooks:
        count(len(hooks))
        label('patch')
        emit(0x80a40000,  # lwz r5,0(r4): address
             0x80c40004,  # lwz r6,4(r4): replacement
             0x90c50000,  # stw r6,0(r5)
             0x7c00286c,  # dcbst 0,r5
             0x7c0004ac,  # sync
             0x7c002fac,  # icbi 0,r5
             0x38840008,  # addi r4,r4,8
             0x3508ffff)  # addic. r8,r8,-1
        bne('patch')
    emit(0x7c0004ac, 0x4c00012c)  # sync; isync

    # Only successful validation raises the arena floor.  Never lower it.
    literal(4, arena_end)
    emit(0x7c032040,  # cmplw r3,r4
         0x40800008,  # bge +8
         0x7c832378)  # mr r3,r4
    label('tail')
    delta = arena_set - (pc + 4 * len(words))
    if delta % 4 or not -(1 << 25) <= delta < (1 << 25):
        raise ValueError('Invalid arena branch')
    emit(0x48000000 | (delta & 0x03fffffc))

    # Tables follow the unconditional tail branch, not executable flow.
    table = pc + 4 * len(words)
    words[table_load] = 0x3c800000 | (table >> 16)
    words[table_load + 1] = 0x60840000 | (table & 65535)
    for index, target in fixups:
        displacement = (labels[target] - index) * 4
        if not -0x8000 <= displacement <= 0x7ffc:
            raise ValueError('Startup check exceeds conditional branch range')
        words[index] |= displacement & 0xfffc
    for address, value, mask in checks:
        emit(address, value & mask, mask)
    for address, _, replacement in hooks:
        emit(address, replacement)
    return struct.pack('>' + str(len(words)) + 'I', *words)
