"""Derive regional revision layouts from cf-decomp's linker and symbol maps."""
from pathlib import Path
import json
import re
from decomp_symbols import LITERALS, SymbolMap


def linked_sections(directory):
    bounds = {}
    for name, lo, hi in re.findall(r'^\s*(\S+)\s+start:0x(\w+) end:0x(\w+)', (directory/'splits.txt').read_text(),re.M):
        lo,hi=int(lo,16),int(hi,16)
        old=bounds.get(name,(lo,hi))
        bounds[name]=min(lo,old[0]),max(hi,old[1])
    order='.init .text extab extabindex .ctors .dtors .rodata .data .sdata .sdata2'.split()
    sections=[[0,0,0] for _ in range(18)]
    pos=256
    for slot,name in zip((0,1,7,8,9,10,11,12,13,14),order):
        start,end=bounds[name]
        # The init trailer and exception index sentinel precede the next section.
        if name=='.init': end=bounds['extab'][0]
        if name=='extabindex': end=bounds['.text'][0]
        size=(end-start+31)&~31
        sections[slot]=[pos,start,size]
        pos+=size
    start=bounds['.bss'][0]
    end=(bounds['.sbss2'][1]+31)&~31
    return dict(sections=sections,size=pos,bss=[start,end-start],stack=end+0x10000,arena=end+0x12000)


def derive(config, revision, baseline):
    directory=config/revision
    src=SymbolMap(config/'RUUE01_00'/'symbols.txt')
    dst=SymbolMap(directory/'symbols.txt')
    move=lambda addr: src.relocate(addr,dst)
    layout=linked_sections(directory)
    layout['addresses']={k:move(v) for k,v in baseline['addresses'].items() if v not in LITERALS}
    layout['targets']={k:move(v) for k,v in baseline['targets'].items()}
    layout['words']={}
    for key,word in baseline['words'].items():
        if word & 0xfc000003 == 0x48000001:
            source=baseline['targets'][key]
            displacement=((word & 0x03fffffc)^0x02000000)-0x02000000
            delta=move(source+displacement)-move(source)
            if delta%4 or not -(1<<25)<=delta<(1<<25):raise ValueError(f'{key}: invalid branch')
            word=0x48000001|(delta & 0x03fffffc)
        layout['words'][key]=word
    layout['revision']=int(revision.split('_')[1])
    layout['sha1']=re.search(r'^hash: ([0-9a-f]{40})$',(directory/'config.yml').read_text(),re.M)[1]
    if revision.startswith(('RUUJ', 'RUUK')):
        layout['support'] = 'tested'
    if revision == 'RUUK01_01':
        layout.update(private_shift=0x20000)
        layout['rel_offsets'] = {}
        for module, offsets in {
            'd_a_ftrNP': (0x4ad8, 0x2098, 0x5980),
            'd_menu_desi00NP': (0x2544, 0x28fc, 0x2a3c, 0x362c, 0x1bd4, 0x3594),
        }.items():
            def text_map(folder):
                from decomp_symbols import ROW
                rows = ROW.findall((folder/module/'symbols.txt').read_text())
                return {name:(int(a,16),int(z,16)) for name,sec,a,z in rows if sec=='.text'}
            original = text_map(config/'RUUE01_00')
            regional = text_map(directory)
            mapped = {}
            for off in offsets:
                matches = [regional[name][0]+off-start for name,(start,size) in original.items()
                           if start<=off<start+size and name in regional and off-start<regional[name][1]]
                if len(matches)!=1:
                    raise ValueError(f'{revision} {module}: ambiguous REL offset {off:#x}')
                mapped[hex(off)]=matches[0]
            mapped['size']=max(start+size for start,size in regional.values())
            layout['rel_offsets'][module]=mapped
    return layout
