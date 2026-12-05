#!/usr/bin/env python3
"""Package a versioned code-only DOL overlay (no original game data)."""
from pathlib import Path
import argparse, re, zipfile, xml.etree.ElementTree as ET
from build_overlay import build, overlay_writes
from regional_build import profile, revisions, matches_image, digest_id
import hashlib

def main():
    """Package the prepared overlay as Riivolution XML and patch assets."""
    ap=argparse.ArgumentParser();ap.add_argument('dol',type=Path,nargs='?');ap.add_argument('output',type=Path);ap.add_argument('--version',default=None);ap.add_argument('--payload',type=Path);ap.add_argument('--local-id')
    ap.add_argument('--public',dest='public_release',action='store_true')
    ap.add_argument('--readme',type=Path);ap.add_argument('--region',choices=revisions(),default='RUUE01');args=ap.parse_args()
    version=args.version or (Path(__file__).resolve().parent.parent/'VERSION').read_text().strip()
    if not re.fullmatch(r'0\.\d{2}',version): raise ValueError('VERSION must use 0.01, 0.02, ... format')
    if args.local_id and not re.fullmatch(r'[0-9a-f]{8}',args.local_id): raise ValueError('local ID must be eight lowercase hex digits')
    tag='v'+version.replace('.','')
    region_key = args.region if '_' in args.region else args.region + '_00'
    patch_tag=tag+'_'+region_key+('_local_'+args.local_id if args.local_id else '')
    visible_id=args.local_id if not args.public_release else None
    display='Outdoor Furniture v'+version+(' local '+visible_id if visible_id else '')
    p=args.output;p.mkdir(exist_ok=True,parents=True);assets=p/'patch';assets.mkdir(exist_ok=True)
    layout = profile(args.region)
    if layout.get('unsupported'):
        display += ' (untested, unsupported)'
    orig = args.dol.read_bytes() if args.dol else None
    if orig is not None and not matches_image(orig,layout):
        raise ValueError('DOL does not match selected region')
    if args.payload:
        stamp = args.payload.with_name('payload.target').read_text().split()
        if stamp != [digest_id(layout), hashlib.sha256(args.payload.read_bytes()).hexdigest()]:
            raise ValueError('Payload was not compiled for this region')
    elif orig is None:
        raise ValueError('Source-built payload required')
    root=ET.Element('wiidisc',{'version':'1'});ET.SubElement(root,'id',{'game':args.region[:4],'developer':'01','version':str(layout.get('revision',0))})
    opts=ET.SubElement(root,'options');sec=ET.SubElement(opts,'section',{'name':'Outdoor Furniture'})
    opt=ET.SubElement(sec,'option',{'name':display,'id':'outdoor_furniture_'+tag+'_'+region_key,'default':'1'})
    variants=[(patch_tag,'Enabled',args.payload.read_bytes() if args.payload else None)]
    results={}
    for pid,label,payload in variants:
        if payload is None:
            import base64,zlib
            from build_overlay import PAYLOAD
            if args.region != 'RUUE01': raise ValueError('Baseline payload requires RUUE01')
            payload = zlib.decompress(base64.b85decode(PAYLOAD))
        writes,base,end = overlay_writes(layout,payload)
        if orig is not None:
            results[pid] = build(orig,payload)[0]
        choice=ET.SubElement(opt,'choice',{'name':label});ET.SubElement(choice,'patch',{'id':pid})
        patch=ET.SubElement(root,'patch',{'id':pid})
        for offset,data in sorted(writes.items()):
            append = offset == layout['size']
            name = f'{pid}_payload.bin' if append else f'{pid}_{offset:08X}.bin'
            (assets/name).write_bytes(data)
            ET.SubElement(patch,'file',{'disc':'main.dol','external':'patch/'+name,'offset':hex(offset),'resize':str(append).lower()})
    ET.SubElement(opt,'choice',{'name':'Disabled'})
    ET.indent(root);xml=p/('OutdoorFurnitureV'+version+'-'+region_key+('-local-'+visible_id if visible_id else '')+'.xml');ET.ElementTree(root).write(xml,encoding='utf-8',xml_declaration=True)
    for patch in ET.parse(xml).findall('./patch'):
        if orig is None: continue
        check=bytearray(orig)
        for f in patch.findall('file'):
            data=(p/f.get('external')).read_bytes();offset=int(f.get('offset'),0);check[offset:offset+len(data)]=data
        assert bytes(check)==results[patch.get('id')]
        print(f'PASS: reconstructed {patch.get("id")} DOL overlay, MEM1 reservation ends at {end:08X}')
    readme_path=args.readme or Path(__file__).resolve().parent.parent/'README.md'
    readme=readme_path.read_text(encoding='utf-8')
    readme=re.sub(r'v0\.\d{2}', 'v'+version, readme)
    if visible_id: readme='Local test build '+visible_id+'; gameplay QC pending. Public version remains v'+version+'.\n\n'+readme
    if layout.get('unsupported'):
        readme = args.region + ' is untested and unsupported. Hook offsets are inferred from cf-decomp maps.\n\n' + readme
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
