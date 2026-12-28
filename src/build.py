"""Build the RUUE01 Riivolution DOL overlay payload. No game data bundled."""
from pathlib import Path
import argparse, subprocess, struct, tempfile, shutil, hashlib, os
ROOT = Path(__file__).resolve().parent
PAYLOAD_BASE = 0x80766000
from build_overlay import SIDECAR_CODE
from regional_build import overlay_base, profile, matches_image, digest_id
from source_layout import stage_runtime_sources
# The first block exports four relative offsets from the linked ELF.
SIDECAR_CALLS = {
    'save_all': (0,),
    'load_all': (0x800d332c, 1),
    'delete_all': (0x800d3464, 2),
    'rating_static': (3,),
    'rating_live': (3,),
}


def branch_link(source, target):
    """Encode a relative PPC branch-with-link or reject an out-of-range target."""
    delta=target-source
    if delta&3 or delta < -0x02000000 or delta > 0x01fffffc:
        raise ValueError(f'PPC call out of range: {source:08X} -> {target:08X}')
    return 0x48000001|(delta&0x03fffffc)
HOOKS = [("menu",0x8015e498,0x80010114), ("dispatch",0x800ce910,0x38000001), ("mark",0x800a6c08,0xa0030000), ("pickup",0x800a7004,0x2c030056), ("draw",0x80247320,0x9421fda0), ("cleanup",0x8008620c,0x9421fff0), ("collision",0x8008d3fc,0xa0630000), ("reach",0x800737e4,0x9421fda0), ("placement",0x8008c850,0x7c892378), ("interaction",0x80081b10,0x38600000), ("tv_tick",0x802aed44,0x80630004), ("music_play",0x800ab98c,0x9421ffe0), ("music_stop",0x800ab8d4,0x9421fff0), ("music_current",0x8013e2dc,0x9421ffe0), ("hud_clock",0x8018be70,0x9421fff0), ("hud_tags",0x8017ed08,0x9421fff0), ("save_town",0x800d3314,0x4bfffcb9), ("save_all",0x800d3138,0x4bfffe95), ("load_all",0x800d3450,0x4bfffedd), ("delete_all",0x800d2550,0x48000f15), ("rating_static",0x80092314,0x480304cd), ("rating_live",0x800927ec,0x4802fff5)]
# Keep expanding gameplay code separate from the persistent sound buffers.
HOOKS.append(("menu_available",0x8017faf4,0x9421fff0))
HOOKS.append(("furniture_task",0x800a2f7c,0x9421ffe0))
HOOKS.insert(0,("light_import",0x80244060,0x9421ffe0))
HOOKS.insert(0,("structure_cleanup",0x8008c970,0x7caa2b78))
HOOKS.append(HOOKS.pop(next(i for i,h in enumerate(HOOKS) if h[0]=='draw')))
def validate_dol(path, layout):
    """Optional reference check for the selected build region."""
    from regional_layout import resolve_layout
    image = Path(path).read_bytes()
    if not matches_image(image,layout) or resolve_layout(image) != layout['targets']:
        raise ValueError('Reference DOL does not match selected region')

def build(clang='clang', objcopy='llvm-objcopy', linker='ld.lld', readelf='readelf', layout=None):
    """Compile hooks, link the position-independent overlay, and pack hook records."""
    layout = layout or profile("RUUE01")
    pointer_debug = os.environ.get("OF_POINTER_DEBUG") == "1"
    extras=bytearray(); out=bytearray(); block_address=overlay_base(layout) if layout else PAYLOAD_BASE; exports=[]
    with tempfile.TemporaryDirectory() as d:
        from regional_build import prepare_sources
        inputs = Path(d) / "inputs"
        stage_runtime_sources(ROOT, inputs)
        prepare_sources(inputs, layout, pointer_debug=pointer_debug)
        for name,addr,_ in HOOKS:
            if name == 'save_town': block_address = SIDECAR_CODE + layout.get("private_shift", 0)
            if name == 'draw': block_address = 0x80810000 + layout.get("private_shift", 0)
            asm_name = 'assess_item' if name.startswith('rating_') else name
            obj=Path(d)/(name+'.o'); raw=Path(d)/(name+'.bin')
            subprocess.run([clang,'-target','powerpc-unknown-linux-gnu','-I',str(inputs),'-c',str(inputs/(asm_name+'.s')),'-o',str(obj)],check=True,cwd=inputs)
            if name in ('draw', 'save_town'):
                c_source = 'model.c' if name == 'draw' else 'sidecar.c'
                helper=Path(d)/(name+'_c.o'); linked=Path(d)/(name+'.elf')
                subprocess.run([clang,*(['-DOF_POINTER_DEBUG'] if pointer_debug and name == 'draw' else []),*(['-DOF_KOREAN_WORD'] if layout.get('rel_offsets') else []),'-target','powerpc-unknown-linux-gnu','-Oz','-ffreestanding','-fno-builtin','-fno-stack-protector','-fno-pic','-fno-jump-tables','-fno-vectorize','-fno-slp-vectorize','-fno-asynchronous-unwind-tables','-fno-unwind-tables','-c',str(inputs/c_source),'-o',str(helper)],check=True)
                # Raw relocated payload must not reference absolute linker data.
                relocs=subprocess.check_output([readelf,'-r',str(helper)],text=True)
                if 'R_PPC_ADDR' in relocs or 'R_PPC_UADDR' in relocs or 'R_PPC_SDA' in relocs: raise ValueError('Non-position-independent model relocation: '+relocs)
                # Fit cold functions in the existing gap before the native call table.
                extra_base = (0x8076c200 if name == 'save_town' else 0x8076e300) + layout.get('private_shift', 0)
                subprocess.run([linker,f'--defsym=main_base={block_address}',f'--defsym=extra_base={extra_base}','-m','elf32ppc','-e','start','-T',str(inputs/'link.ld'),str(obj),str(helper),'-o',str(linked)],check=True)
                subprocess.run([objcopy,'-O','binary','--only-section=.extra',str(linked),str(raw)],check=True)
                extra=raw.read_bytes()
                if extra:
                    extras+=struct.pack('>III',0xffffffff,extra_base,len(extra))+extra
                obj=linked
            subprocess.run([objcopy,'-O','binary','--only-section=.text',str(obj),str(raw)],check=True)
            b=raw.read_bytes()
            if name == 'save_town':
                offsets = struct.unpack_from('>4I', b, 8)
                if any(n < 24 or n >= len(b)-4 or n%4 for n in offsets):
                    raise ValueError('Invalid sidecar export')
                exports = [block_address + n for n in offsets]
            if name in SIDECAR_CALLS:
                marker = struct.pack('>I',0x48000001)
                targets = SIDECAR_CALLS[name]
                positions = [i for i in range(0,len(b),4) if b[i:i+4]==marker]
                if len(positions) != len(targets):
                    raise ValueError(f'{name}: wrong number of call markers')
                for pos, target in zip(positions, targets):
                    if target < 4: target = exports[target]
                    elif layout: target = layout["addresses"][f"{target:08x}"]
                    instr = branch_link(block_address+pos,target)
                    b = b[:pos]+struct.pack('>I',instr)+b[pos+4:]
            if b[-4:]!=bytes(4): raise ValueError(f'{name}: missing hook return slot')
            if len(b)%8:b=b[:-4]+bytes.fromhex('60000000')+b[-4:]
            out+=struct.pack('>III',addr,layout["words"][name] if layout else _,len(b))+b
            block_address+=len(b)
    out+=extras+bytes(12)
    (ROOT/'hooks.bin').write_bytes(out)
    (ROOT/'payload.target').write_text(digest_id(layout) + ' ' + hashlib.sha256(out).hexdigest())
if __name__=='__main__':
    ap=argparse.ArgumentParser();ap.add_argument('--dol');ap.add_argument('--clang',default='clang');ap.add_argument('--objcopy',default='llvm-objcopy');ap.add_argument('--linker',default='ld.lld');ap.add_argument('--readelf',default='readelf');ap.add_argument('--region',default='RUUE01');args=ap.parse_args()
    if args.dol:validate_dol(args.dol,profile(args.region))
    build(args.clang,args.objcopy,args.linker,args.readelf,profile(args.region))
