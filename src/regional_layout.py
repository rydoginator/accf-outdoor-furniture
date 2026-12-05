"""Resolve named gameplay targets in executable DOL sections before patch installation."""
import json
import struct
from pathlib import Path

def normalize(word):
    opcode = word >> 26
    if opcode == 18:
        return word & 0xfc000003
    if opcode == 16:
        return word & 0xffff0003
    if opcode in (14, 15, 24) or 32 <= opcode <= 55:
        return word & 0xffff0000
    return word

class Code:
    def __init__(self, dol):
        self.sections = []
        if len(dol) < 256:
            raise ValueError("Truncated DOL")
        for index in range(7):
            offset, address, size = (struct.unpack_from(">I", dol, base + index * 4)[0]
                                     for base in (0, 72, 144))
            if not size:
                continue
            if (offset | address | size) & 3 or offset < 256 or offset + size > len(dol) or address + size > 2**32:
                raise ValueError("Invalid DOL section")
            raw = dol[offset:offset + size]
            masked = b"".join(struct.pack(">I", normalize(w)) for w, in struct.iter_unpack(">I", raw))
            self.sections.append((address, raw, masked))

    def hits(self, pattern, delta):
        hits = set()
        for base, raw, masked in self.sections:
            pos = masked.find(pattern)
            while pos >= 0:
                if pos % 4 == 0 and 0 <= pos + delta <= len(raw) - 4:
                    hits.add(base + pos + delta)
                pos = masked.find(pattern, pos + 1)
        return hits

    def branch_hits(self, pattern, delta):
        targets = set()
        for pc in self.hits(pattern, delta):
            word = self.word(pc)
            if word & 0xfc000003 != 0x48000001:
                raise ValueError("Invalid caller signature")
            offset = ((word & 0x03fffffc) ^ 0x02000000) - 0x02000000
            self.word(pc + offset)
            targets.add(pc + offset)
        return targets

    def resolve(self, variants):
        matches = set()
        for delta, signature, *mode in variants:
            find = self.branch_hits if mode else self.hits
            matches.update(find(bytes.fromhex(signature), delta))
        if len(matches) != 1:
            raise ValueError(f"Expected one executable address, found {len(matches)}")
        return matches.pop()

    def word(self, address):
        for base, raw, _ in self.sections:
            if base <= address <= base + len(raw) - 4 and address % 4 == 0:
                return struct.unpack_from(">I", raw, address-base)[0]
        raise ValueError("Unmapped instruction")

def resolve_layout(dol):
    code = Code(dol)
    entries = json.loads(Path(__file__).with_name("regional_signatures.json").read_text())
    targets = {key: code.resolve(variants) for key, variants in entries.items()}
    call = targets["arena_call"]
    instruction = code.word(call)
    displacement = instruction & 0x03fffffc
    if displacement & 0x02000000:
        displacement -= 0x04000000
    if instruction & 0xfc000003 != 0x48000001 or call + displacement != targets["arena_set"]:
        raise ValueError("OSInit arena call does not reach OSSetMEM1ArenaLo")
    return targets
