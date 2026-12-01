#!/usr/bin/env python3
"""Package a versioned code-only DOL overlay (no original game data)."""
from pathlib import Path
import argparse, re, zipfile, xml.etree.ElementTree as ET
from build_overlay import build

def main():
    """Package the prepared overlay as Riivolution XML and patch assets."""
    ap=argparse.ArgumentParser();ap.add_argument('dol',type=Path);ap.add_argument('output',type=Path);ap.add_argument('--version',default=None);ap.add_argument('--payload',type=Path);ap.add_argument('--local-id')
    ap.add_argument('--public',dest='public_release',action='store_true')
    ap.add_argument('--readme',type=Path);args=ap.parse_args()
    version=args.version or (Path(__file__).resolve().parent.parent/'VERSION').read_text().strip()
    if not re.fullmatch(r'0\.\d{2}',version): raise ValueError('VERSION must use 0.01, 0.02, ... format')
    if args.local_id and not re.fullmatch(r'[0-9a-f]{8}',args.local_id): raise ValueError('local ID must be eight lowercase hex digits')
    tag='v'+version.replace('.','')
    patch_tag=tag+('_local_'+args.local_id if args.local_id else '')
    visible_id=args.local_id if not args.public_release else None
    display='Outdoor Furniture v'+version+(' local '+visible_id if visible_id else '')
    p=args.output;p.mkdir(exist_ok=True,parents=True);assets=p/'patch';assets.mkdir(exist_ok=True)
    orig=args.dol.read_bytes()
    root=ET.Element('wiidisc',{'version':'1'});ET.SubElement(root,'id',{'game':'RUUE','developer':'01','version':'0'})
    opts=ET.SubElement(root,'options');sec=ET.SubElement(opts,'section',{'name':'Outdoor Furniture'})
    opt=ET.SubElement(sec,'option',{'name':display,'id':'outdoor_furniture_'+tag,'default':'1'})
    variants=[(patch_tag,'Enabled',args.payload.read_bytes() if args.payload else None)]
    results={}
    for pid,label,payload in variants:
        new,base,end=build(orig,payload=payload)
        assert base==0x80766000 and 0x807fff00<=end<=0x80820000
        choice=ET.SubElement(opt,'choice',{'name':label});ET.SubElement(choice,'patch',{'id':pid})
        patch=ET.SubElement(root,'patch',{'id':pid});results[pid]=new
        for i in range(0,len(orig),4):
            if orig[i:i+4]!=new[i:i+4]:
                name=f'{pid}_{i:08X}.bin';(assets/name).write_bytes(new[i:i+4]);ET.SubElement(patch,'file',{'disc':'main.dol','external':'patch/'+name,'offset':hex(i),'resize':'false'})
        name=f'{pid}_payload.bin';(assets/name).write_bytes(new[len(orig):]);ET.SubElement(patch,'file',{'disc':'main.dol','external':'patch/'+name,'offset':hex(len(orig)),'resize':'true'})
    ET.SubElement(opt,'choice',{'name':'Disabled'})
    ET.indent(root);xml=p/('OutdoorFurnitureV'+version+('-local-'+visible_id if visible_id else '')+'.xml');ET.ElementTree(root).write(xml,encoding='utf-8',xml_declaration=True)
    for patch in ET.parse(xml).findall('./patch'):
        check=bytearray(orig)
        for f in patch.findall('file'):
            data=(p/f.get('external')).read_bytes();offset=int(f.get('offset'),0);check[offset:offset+len(data)]=data
        assert bytes(check)==results[patch.get('id')]
        print(f'PASS: reconstructed {patch.get("id")} DOL overlay, MEM1 reservation ends at {end:08X}')
    readme_path=args.readme or Path(__file__).resolve().parent.parent/'README.md'
    readme=readme_path.read_text(encoding='utf-8')
    readme=re.sub(r'v0\.\d{2}', 'v'+version, readme)
    if visible_id: readme='Local test build '+visible_id+'; gameplay QC pending. Public version remains v'+version+'.\n\n'+readme
    (p/'README.txt').write_text(readme,encoding='utf-8')
    archive=Path(str(p)+'.zip')
    with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
        for f in sorted(p.rglob('*')):
            if f.is_file():
                entry=zipfile.ZipInfo(f.relative_to(p).as_posix(),date_time=(1980,1,1,0,0,0))
                entry.compress_type=zipfile.ZIP_DEFLATED
                entry.external_attr=0o644<<16
                z.writestr(entry,f.read_bytes())
    print('Archive:',archive)
if __name__=='__main__':main()
