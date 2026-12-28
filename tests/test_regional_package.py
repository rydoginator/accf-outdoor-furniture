"""Verify actual Riivolution writes against an original regional DOL and REL directory."""
import argparse
import json
import re
import struct
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "src"))
from regional_layout import Code, resolve_layout
from regional_build import overlay_base, profile, matches_image
from build import HOOKS


def verify_modules(directory, layout=None):
    source = ROOT / "src/native/native_bridge.c"
    bridge = (source if source.exists() else ROOT / "src/native_bridge.c").read_text()
    modules = {"actor":"d_a_ftrNP", "manager":"d_ftr_managerNP", "specialized":"d_a_ftr_actNP"}
    for module, filename in modules.items():
        raw = (directory / (filename+".rel")).read_bytes()
        table = struct.unpack_from(">I",raw,16)[0]
        offset,size = struct.unpack_from(">II",raw,table+8)
        text = raw[offset & ~3:(offset & ~3)+size]
        imports,length = struct.unpack_from(">II",raw,40)
        relocated = set()
        for entry in range(imports,imports+length,8):
            stream = struct.unpack_from(">I",raw,entry+4)[0]
            section = pos = 0
            while True:
                delta,kind,arg,_ = struct.unpack_from(">HBBI",raw,stream)
                stream += 8
                if kind == 203: break
                if kind == 202:
                    section,pos = arg,0
                    continue
                pos += delta
                if section == 1 and kind != 201: relocated.add(pos & ~3)
        matches = re.findall(rf"unsigned {module}_([a-f0-9]+)=of_rel_site\({module},(0x\w+),(-?\d+),([^;]+)\);",bridge)
        assert matches
        if module == "actor":
            frame, = re.findall(r"BRIDGE->light_frame=of_rel_site\(actor,(0x\w+),(\d+),([^;]+)\);", bridge)
            matches.append(("1d8c", *frame))
        for legacy,expected,delta,values in matches:
            regional = (layout or {}).get('rel_offsets',{}).get(filename,{})
            assert size == regional.get('size',int(expected,16))
            words = [int(v.rstrip('u'),16) for v in values.split(',')]
            signature = struct.pack(">3I",*words)
            assert text.count(signature)==1
            anchor = text.find(signature)
            assert anchor % 4 == 0 and 0 <= anchor-int(delta) <= size-4
            if not regional:
                assert anchor == int(legacy,16)+int(delta)
            assert not relocated.intersection(range(anchor,anchor+12,4))


def verify(package, executable, rels):
    xml = ET.parse(next(package.glob("*.xml")))
    region = xml.find("id").get("game")+"01"
    revision=int(xml.find("id").get("version"))
    if revision:
        region+=f"_{revision:02d}"
    layout = profile(region)
    original = executable.read_bytes()
    assert matches_image(original,layout)
    resolved = resolve_layout(original)
    assert resolved==layout["targets"]
    image = bytearray(original)
    for patch in xml.findall("./patch/file"):
        pos = int(patch.get("offset"),0)
        data = (package / patch.get("external")).read_bytes()
        image[pos:pos+len(data)] = data
    code = Code(image)
    base = overlay_base(layout)
    # Match build_overlay's release ceiling and check the actual text extent.
    extent, = (len(raw) for address,raw,_ in code.sections if address == base)
    assert base + extent <= 0x80821000 + layout.get("private_shift", 0)
    assert base > layout["stack"] and base >= layout["arena"]
    if revision:
        guards=json.loads((ROOT/'src/entry_checks.json').read_text())
        for key,(expected,mask) in guards.items():
            assert code.word(resolved[key]) & mask == expected, key
        for name,_,_ in HOOKS:
            assert code.word(resolved[name])==layout['words'][name], name
    immediate_hooks=[] if revision else [h[0] for h in HOOKS]
    for name in immediate_hooks+["arena_call"]:
        pc = resolved[name]
        word = code.word(pc)
        assert word & 0xfc000003 == (0x48000001 if name=="arena_call" else 0x48000000)
        target = pc+((word & 0x03fffffc)^0x02000000)-0x02000000
        assert base <= target <= base + extent - 4, name
        code.word(target)
    expected = [resolved[k] for k in sorted(resolved) if k.startswith("call_")]
    assert expected==[code.word(0x80770e00+layout.get("private_shift", 0)+4*i) for i in range(len(expected))]
    # Use native call sites and unrelocated words, independent of load addresses.
    shift_actor = 0x28 if region.startswith("RUUK") else 0
    for module, checks in {
        "d_menu_itemxxNP": {0x2cd8:0x38800005,0x2ce0:0x2c030000,0x2ce4:0x4182002c,0x2ce8:0x381ffff9},
        "d_menu_item00NP": {0x4020:0x38800005,0x4038:0x38a00002},
        "d_fgobj_managerNP": {0x17f4:0x7fa3eb78,0x17f8:0x4bfffac1,0x37e0:0x7fc3f378,0x37e4:0x4bffd99d},
        "d_a_playerNP": {0xc90c:0x9421fff0,0xc934:0x881f03f8,0xca74:0x981f03f8,
                         0x13a20:0x3880171d,0x13a24:0x4bfef041,0x13a28:0x2c1e0000,
                         0x270c8:0x38800052,0x270cc:0x4bffcd19,0x270e0:0x3880007e,0x270e4:0x4bffcd01},
        "d_a_ftrNP": {0x257c:0x818c01fc,0x2674:0x818c0200,0x2760:0x7ca01bd6,0x2788:0xb01f007e,
                      0x716c+shift_actor:0x38801839,0x7170+shift_actor:0x38630470,
                      0x7178+shift_actor:0x3880183a,0x717c+shift_actor:0x38630470},
        "d_ftr_managerNP": {0x2ec:0xa0630084,0x2fc:0xa0630082,0x2f0:0x4e800020,0x300:0x4e800020},
    }.items():
        raw=(rels/(module+".rel")).read_bytes()
        sections=struct.unpack_from(">I",raw,16)[0]
        text=struct.unpack_from(">I",raw,sections+8)[0]&~3
        for offset, expected_word in checks.items():
            assert struct.unpack_from(">I",raw,text+offset)[0]==expected_word,(module,hex(offset))
    pc=layout["addresses"]["8000bf3c"]+0x60
    call=code.word(pc)
    assert call&0xfc000003==0x48000001
    mul=pc+((call&0x03fffffc)^0x02000000)-0x02000000
    assert code.word(mul+12)==0xa8040000 and code.word(mul+0x30)==0x4bffff1d
    verify_modules(rels,layout)
    print(f"PASS {region}: reconstructed package, arena and stack bounds, hook instructions, {len(expected)} call slots and actor REL signatures")


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ("package","dol","rels"): parser.add_argument(name,type=Path)
    args=parser.parse_args()
    verify(args.package,args.dol,args.rels)
