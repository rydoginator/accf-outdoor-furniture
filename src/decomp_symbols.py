"""Bind legacy source IDs to cf-decomp symbols before compiling the payload."""
from bisect import bisect_right
from collections import defaultdict
from dataclasses import dataclass
from pathlib import Path
import json
import re

ROW = re.compile(r'^(\S+) = (\S+):0x([\da-f]+); // [^\n]*?\bsize:0x([\da-f]+)\b', re.I | re.M)
LITERALS = {0x80004000, 0x801e2270, 0x80032248}


@dataclass(frozen=True)
class Symbol:
    name: str
    section: str
    start: int
    size: int


class SymbolMap:
    def __init__(self, path):
        self.path = path
        symbols = [Symbol(n,s,int(a,16),int(z,16)) for n,s,a,z in
                   ROW.findall(path.read_text(encoding='utf-8')) if int(z,16)]
        if not symbols:
            raise ValueError(f'No sized symbols in {path}')
        self.rows = sorted(symbols,key=lambda r:r.start)
        self.starts = [r.start for r in self.rows]
        self.named = defaultdict(list)
        for row in self.rows:
            self.named[row.name,row.section].append(row)

    def relocate(self, address, destination):
        index = bisect_right(self.starts,address)-1
        if index < 0:
            raise ValueError(f'{self.path}: no symbol at {address:#x}')
        row = self.rows[index]
        displacement = address-row.start
        if displacement >= row.size:
            raise ValueError(f'{self.path}: {address:#x} falls between symbols')
        name = row.name
        if destination.path.parent.name == "RUUK01_01" and name == "set__Q27dScript6Word_cFPCwi":
            name = "set__Q27dScript6Word_cFPCwiwl"
        matches = {item.start+displacement for item in destination.named[name,row.section]
                   if displacement < item.size}
        if len(matches)!=1:
            raise ValueError(f'{destination.path}: {row.section} {row.name}+{displacement:#x} has {len(matches)} matches')
        return matches.pop()


def bind_profile(staging, config, disc):
    """Write the profile actually consumed by both the compiler and packager."""
    path = staging/'region_profiles.json'
    profiles = json.loads(path.read_text())
    layout = profiles[disc]
    baseline = profiles['RUUE01']
    rev = disc if '_' in disc else disc+'_00'
    if 'revision' in layout:
        from decomp_profiles import derive
        derived=derive(config,rev,baseline)
        for key in ('sections','size','bss','stack','arena','words','sha1'):
            if layout[key]!=derived[key]:
                raise ValueError(f'{rev}: {key} conflicts with bundled linker profile')
        layout.update(derived)
    source = SymbolMap(config/'RUUE01_00'/'symbols.txt')
    target = SymbolMap(config/rev/'symbols.txt')
    for group in ('addresses','targets'):
        bound = {}
        for name,address in baseline[group].items():
            # Instruction comparisons and MEM1 bounds are not symbols.
            if group=='addresses' and address in LITERALS:
                continue
            result = source.relocate(address,target)
            if layout[group][name]!=result:
                raise ValueError(f'{rev}: {name} resolved to {result:#x}, conflicts with verified profile')
            bound[name]=result
        layout[group]=bound
    path.write_text(json.dumps(profiles,indent=1)+'\n')
    return rev
