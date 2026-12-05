"""Verify local Riivolution installation in an isolated directory."""
from _paths import ROOT, SOURCE, QC
import argparse
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(ROOT))
from install import install, package_files, region_key

parser = argparse.ArgumentParser()
parser.add_argument('--package', type=Path, required=True)
args = parser.parse_args()
info, xml, files = package_files(args.package.resolve())
import xml.etree.ElementTree as ET
option=ET.parse(xml).find('./options/section/option')
tree = ET.parse(xml)
key = region_key(tree)
installed_name = f'OutdoorFurnitureV{info["version"]}-{key}.xml'
if info.get('release_kind')=='public':
    assert option.get('name')==('Outdoor Furniture v'+info['version']+(' (untested, unsupported)' if key=='RUUK01_01' else ''))
    assert xml.name==installed_name
    region = ET.parse(xml).find('id').get('game')+'01'
    revision=int(ET.parse(xml).find('id').get('version'))
    if revision: region+=f'_{revision:02d}'
    suffix = '' if region=='RUUE01' else '-'+region
    assert args.package.name=='ACCF_OutdoorFurniture_v'+info['version']+suffix
    assert info['build_id'].removeprefix('local-') not in (args.package/'README.txt').read_text(encoding='utf-8')
else:assert info['build_id'].removeprefix('local-') in option.get('name')
with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    target = root / 'riivolution'
    target.mkdir()
    original = b'<wiidisc version="1" />'
    (target / installed_name).write_bytes(original)
    (target / 'OtherMod.xml').write_bytes(b'<other />')
    old = target / 'OutdoorFurnitureV0.00.xml'
    old.write_text('<wiidisc>'+ET.tostring(tree.find('id'),encoding='unicode')+'<options><section><option id="outdoor_furniture_v000" /></section></options></wiidisc>')
    unrelated = target / 'OutdoorFurnitureVUnrelated.xml'
    unrelated.write_text('<wiidisc><options><section><option id="other_mod" /></section></options></wiidisc>')
    install(args.package.resolve(), target, backup_dir=root / 'backups')
    assert (target / installed_name).read_bytes() == xml.read_bytes()
    assert (target / 'OtherMod.xml').read_bytes() == b'<other />'
    assert not old.exists() and old.with_name(old.name+'.previous').exists()
    assert unrelated.exists()
    assert all((target / relative).read_bytes() == source.read_bytes() for source, relative in files)
    backups = list((root / 'backups').glob('*.xml'))
    assert any(path.read_bytes() == original for path in backups)
    install(args.package.resolve(), target, backup_dir=root / 'backups')

# Dolphin's generated user directory has a Riivolution root containing a
# nested Riivolution patch scan folder. Passing the root must install once,
# archive the duplicate root XML, and leave other mods alone.
with tempfile.TemporaryDirectory() as temp:
    load_root = Path(temp) / 'Load' / 'Riivolution'
    scan_root = load_root / 'riivolution'
    scan_root.mkdir(parents=True)
    current_xml = load_root / installed_name
    current_xml.write_bytes(xml.read_bytes())
    (scan_root / installed_name).write_bytes(xml.read_bytes())
    (scan_root / 'OtherMod.xml').write_bytes(b'<other />')
    install(args.package.resolve(), load_root, backup_dir=Path(temp) / 'backups')
    active = list(load_root.rglob(installed_name))
    assert active == [scan_root / installed_name]
    assert current_xml.with_name(current_xml.name + '.previous').exists()
    assert (scan_root / 'OtherMod.xml').read_bytes() == b'<other />'
    assert (scan_root / installed_name).read_bytes() == xml.read_bytes()
print('PASS: Riivolution installer copies and verifies patch assets, preserves other mods')
