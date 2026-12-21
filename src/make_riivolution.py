#!/usr/bin/env python3
"""Package a versioned code-only DOL overlay (no original game data)."""
from pathlib import Path
import argparse, os, re, zipfile, xml.etree.ElementTree as ET
from build_overlay import build, overlay_writes
from regional_build import profile, revisions, matches_image, digest_id
import hashlib
from riivolution_names import short_manifest_name, short_asset_name, ASSET_ROOT, XML_DIR, PATCH_DIR


def main():
    ap=argparse.ArgumentParser();ap.add_argument('dol',type=Path,nargs='?');ap.add_argument('output',type=Path);ap.add_argument('--version',default=None);ap.add_argument('--payload',type=Path);ap.add_argument('--local-id', '--build-id', dest='local_id')
    ap.add_argument('--public',dest='public_release',action='store_true')
    ap.add_argument('--readme',type=Path);ap.add_argument('--region',choices=revisions(),default='RUUE01');args=ap.parse_args()
    version=args.version or (Path(__file__).resolve().parent.parent/'VERSION').read_text().strip()
    if not re.fullmatch(r'\d+\.\d+\.\d+',version): raise ValueError('VERSION must use 0.01, 0.02, ... format')
    if args.local_id and not re.fullmatch(r'[0-9a-f]{8}',args.local_id): raise ValueError('build ID must be eight lowercase hex digits')
    tag='v'+version.replace('.','')
    region_key = args.region if '_' in args.region else args.region + '_00'
    channel = 'local' if args.public_release else 'nightly'
    patch_tag=tag+'_'+region_key+('_'+channel+'_'+args.local_id if args.local_id else '')
    visible_id=args.local_id if not args.public_release else None
    display='Outdoor Furniture v'+version+(' nightly '+visible_id if visible_id else '')
    p=args.output; assets=p/ASSET_ROOT/PATCH_DIR; assets.mkdir(exist_ok=True,parents=True)
    manifests=p/XML_DIR; manifests.mkdir(exist_ok=True,parents=True)
    layout = profile(args.region)
    debug = os.environ.get('OF_POINTER_DEBUG') == '1'
    if debug:
        if args.public_release or not args.payload:
            raise ValueError('Debug packaging requires a private source-built payload')
        display += ' (debug diagnostics)'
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
    generated_assets = set()
    for pid,label,payload in variants:
        if payload is None:
            import base64,zlib
            from build_overlay import PAYLOAD
            if args.region != 'RUUE01': raise ValueError('Baseline payload requires RUUE01')
            payload = zlib.decompress(base64.b85decode(PAYLOAD))
        writes,base,end = overlay_writes(layout,payload,debug=debug)
        if orig is not None:
            results[pid] = build(orig,payload,debug=debug)[0]
        choice=ET.SubElement(opt,'choice',{'name':label});ET.SubElement(choice,'patch',{'id':pid})
        patch=ET.SubElement(root,'patch',{'id':pid,'root':'/'+ASSET_ROOT})
        for offset,data in sorted(writes.items()):
            append = offset == layout['size']
            name = short_asset_name(region_key, offset, data)
            target = assets / name
            if name in generated_assets or (target.exists() and target.read_bytes() != data):
                raise ValueError('Short patch filename collision: ' + name)
            generated_assets.add(name)
            target.write_bytes(data)
            ET.SubElement(patch,'file',{'disc':'main.dol','external':PATCH_DIR+'/'+name,'offset':hex(offset),'resize':str(append).lower()})
    # Riivolution supplies Disabled at index 0; only emit real patch choices.
    ET.indent(root);xml=manifests/short_manifest_name(region_key);ET.ElementTree(root).write(xml,encoding='utf-8',xml_declaration=True)
    for patch in ET.parse(xml).findall('./patch'):
        if orig is None: continue
        check=bytearray(orig)
        for f in patch.findall('file'):
            data=(p/ASSET_ROOT/f.get('external')).read_bytes();offset=int(f.get('offset'),0);check[offset:offset+len(data)]=data
        assert bytes(check)==results[patch.get('id')]
        print(f'PASS: reconstructed {patch.get("id")} DOL overlay, MEM1 reservation ends at {end:08X}')
    readme_path=args.readme or Path(__file__).resolve().parent.parent/'README.md'
    readme=readme_path.read_text(encoding='utf-8')
    readme=re.sub(r'v0\.\d{2}', 'v'+version, readme)
    if os.environ.get('OF_POINTER_DEBUG') == '1':
        readme = 'Debug diagnostics: build with python build.py --all-regions --debug. D-pad Up/Down adjusts the player-centered interaction box. Diagnostic overlay is not a public release.\n\n' + readme
    if visible_id: readme='Nightly build '+visible_id+'; gameplay QC pending. Public version remains v'+version+'.\n\n'+readme
    readme = ('Installation: extract both riivolution/ and outfurn/ to the SD card root '
              'or Dolphin Load/Riivolution directory. Keep the folders side by side.\n\n' + readme)
    (p/ASSET_ROOT/'README.txt').write_text(readme,encoding='utf-8')
    archive=Path(str(p)+'.zip')
    with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
        for f in sorted([xml, p/ASSET_ROOT/'README.txt', *(assets/name for name in generated_assets)]):
            if f.is_file():
                entry=zipfile.ZipInfo(f.relative_to(p).as_posix(),date_time=(1980,1,1,0,0,0))
                entry.compress_type=zipfile.ZIP_DEFLATED
                entry.external_attr=0o644<<16
                z.writestr(entry,f.read_bytes())
    print('Archive:',archive)
if __name__=='__main__':main()
