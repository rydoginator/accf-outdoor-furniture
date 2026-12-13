"""Install the latest build into Dolphin's Riivolution directory."""
import argparse
import hashlib
import json
import os
import re
import shutil
import sys
import tempfile
import xml.etree.ElementTree as ET
from datetime import datetime, timezone
from pathlib import Path
from src.riivolution_names import short_manifest_name, short_asset_name, ASSET_ROOT, XML_DIR, PATCH_DIR

ROOT = Path(__file__).resolve().parent
DEFAULT_DEST = Path.home() / 'Documents' / 'Dolphin Emulator' / 'Load' / 'Riivolution'


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def latest_package():
    """Find the newest complete regional package without a QC manifest."""
    dist = ROOT / 'dist'
    candidates = []
    for package in dist.glob('ACCF_OutdoorFurniture_v*'):
        archive = Path(str(package) + '.zip')
        if package.is_dir() and archive.is_file() and (package / 'build-info.json').is_file():
            candidates.append((archive.stat().st_mtime_ns, package.name, package))
    for _, _, package in sorted(candidates, reverse=True):
        try:
            package_files(package)
        except (OSError, ValueError, KeyError, ET.ParseError):
            continue
        return package
    raise ValueError('No valid regional build exists. Run python build.py first.')


def region_key(tree):
    disc = tree.find('id')
    if disc is None:
        return None
    game = disc.get('game', '')
    developer = disc.get('developer', '01')
    revision = disc.get('version', '0')
    if not re.fullmatch(r'RUU[EJPK]', game) or developer != '01' or not re.fullmatch(r'[0-9]{1,2}', revision):
        return None
    return f'{game}{developer}_{int(revision):02d}'


def package_files(package):
    """Validate legacy or nightly package metadata, XML and referenced assets."""
    info = json.loads((package / 'build-info.json').read_text(encoding='utf-8'))
    version = (ROOT / 'VERSION').read_text(encoding='utf-8').strip()
    match = re.fullmatch(r'(local|nightly)-([0-9a-f]{8})', info['build_id'])
    if info['version'] != version or not match:
        raise ValueError('Package version or build ID is invalid')
    channel, build_id = match.groups()
    kind = info.get('release_kind')
    public = kind == 'public'
    if not public and (channel, kind) not in (('local', 'private'), ('nightly', 'nightly')):
        raise ValueError('Unexpected build channel')
    manifests = [p for p in [*package.glob('*.xml'), *(package / XML_DIR).glob('*.xml')]
                 if p.name.startswith('OutdoorFurnitureV') or re.fullmatch(r'OF[EJPK][0-9]{2}\.xml', p.name)]
    if len(manifests) != 1:
        raise ValueError('Expected one Outdoor Furniture manifest per regional package')
    xml, = manifests
    tree = ET.parse(xml)
    region = region_key(tree)
    if not region:
        raise ValueError('Invalid game or revision in Riivolution manifest')
    suffix = '' if public else f'-{channel}-{build_id}'
    legacy = xml.name == f'OutdoorFurnitureV{version}{suffix}.xml'
    compact = xml.name == short_manifest_name(region)
    if not compact and not legacy and xml.name != f'OutdoorFurnitureV{version}-{region}{suffix}.xml':
        raise ValueError('Manifest filename disagrees with its target or build metadata')
    tag = 'v' + version.replace('.', '')
    namespace = tag if legacy else f'{tag}_{region}'
    option = tree.find('./options/section/option')
    choices = option.findall('./choice') if option is not None else []
    default = int(option.get('default', '0')) if option is not None else -1
    if (len(choices) != 2 or choices[0].get('name') != 'Enabled' or
            choices[1].get('name') != 'Disabled' or default != 1 or
            choices[0].find('./patch') is None or choices[1].find('./patch') is not None):
        raise ValueError('Riivolution must default to its first, Enabled choice and retain the Disabled choice')
    nested = xml.parent == package / XML_DIR
    patches = tree.findall('./patch')
    if not patches or any(p.get('root', '') != ('/' + ASSET_ROOT if nested else '') for p in patches):
        raise ValueError('Unexpected Riivolution patch root')
    if nested and not compact:
        raise ValueError('Nested packages require compact manifest names')
    asset_base = package / ASSET_ROOT if nested else package
    files = []
    seen = set()
    payloads = 0
    asset_channel = 'local' if public else channel
    for entry in tree.findall('./patch/file'):
        external = entry.get('external', '')
        pattern = (r'patch/o[a-z2-7]{7}\.bin' if compact else
                   rf'patch/{namespace}_{asset_channel}_{build_id}_(?:[0-9A-F]{{8}}|payload)\.bin')
        if not re.fullmatch(pattern, external) or external.casefold() in seen:
            raise ValueError('Unsafe, duplicate or unexpected patch path: ' + external)
        seen.add(external.casefold())
        source = asset_base / external
        if not source.is_file() or source.resolve().parent != (asset_base / PATCH_DIR).resolve():
            raise ValueError('Missing patch asset: ' + external)
        if compact:
            try:
                offset = int(entry.get('offset', ''), 0)
            except ValueError as exc:
                raise ValueError('Invalid patch offset: ' + external) from exc
            if source.name != short_asset_name(region, offset, source.read_bytes()):
                raise ValueError('Patch asset contents or offset do not match filename: ' + external)
            if entry.get('resize') not in ('true', 'false'):
                raise ValueError('Invalid patch resize flag: ' + external)
            payloads += entry.get('resize') == 'true'
        else:
            payloads += source.name.endswith('_payload.bin')
        files.append((source, source.relative_to(package)))
    if not files or payloads != 1:
        raise ValueError('Package has no complete payload')
    if tree.find('./options/section/option').get('id') != 'outdoor_furniture_' + namespace:
        raise ValueError('Unexpected Riivolution option ID')
    archive = Path(str(package) + '.zip')
    if not archive.is_file() or sha256(archive) != info['archive_sha256']:
        raise ValueError('Release ZIP does not match build metadata')
    return info, xml, files


def install(package, destination, dry_run=False, backup_dir=None):
    """Copy a validated patch into Dolphin and atomically replace its XML entry."""
    info, xml, files = package_files(package)
    # Accept either the SD-style root or its nested riivolution XML folder.
    root = destination
    if root.name.lower() == XML_DIR and root.parent.name.lower() == XML_DIR:
        root = root.parent
    if not root.is_dir():
        raise ValueError('Riivolution root not found: ' + str(root))
    nested = xml.parent == package / XML_DIR
    target = root / XML_DIR if nested or (root / XML_DIR).is_dir() else root
    duplicate_roots = [p for p in (root, root / XML_DIR) if p != target and p.is_dir()]
    asset_destination = root if nested else target
    patch_dir = asset_destination / ASSET_ROOT / PATCH_DIR if nested else asset_destination / PATCH_DIR
    if patch_dir.exists() and not patch_dir.is_dir():
        raise ValueError('Patch path is not a directory: ' + str(patch_dir))
    region = region_key(ET.parse(xml))
    final_xml = target / short_manifest_name(region)
    if final_xml.exists():
        existing_tree = ET.parse(final_xml)
        existing_option = existing_tree.find('./options/section/option')
        if (region_key(existing_tree) != region or existing_option is None or
                not re.fullmatch(r'outdoor_furniture_v[0-9]+(?:_RUU[EJPK]01_[0-9]{2})?', existing_option.get('id', ''))):
            raise ValueError('Refusing to replace unrelated XML: ' + str(final_xml))
    for source, relative in files:
        existing = asset_destination / relative
        if existing.exists() and sha256(existing) != sha256(source):
            raise ValueError('Existing patch file differs: ' + str(existing))
    if dry_run:
        print(f'DRY RUN: would install {info["build_id"]} to {final_xml} with {len(files)} patch assets')
        return
    target.mkdir(parents=True, exist_ok=True)
    patch_dir.mkdir(parents=True, exist_ok=True)
    for source, relative in files:
        installed = asset_destination / relative
        if not installed.exists():
            shutil.copy2(source, installed)
        if sha256(installed) != sha256(source):
            raise IOError('Patch copy failed verification: ' + str(installed))
    for scan_root in [target, *duplicate_roots]:
        for older in scan_root.glob('*.xml'):
            if older == final_xml:
                continue
            try:
                tree = ET.parse(older)
                option = tree.find('./options/section/option')
            except (OSError, ET.ParseError):
                continue
            if option is None or not re.fullmatch(r'outdoor_furniture_v[0-9]+(?:_RUU[EJPK]01_[0-9]{2})?', option.get('id', '')):
                continue
            if region_key(tree) != region:
                continue
            disabled = older.with_name(older.name + '.previous')
            if disabled.exists():
                stamp = datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%S%fZ')
                disabled = older.with_name(older.name + '.' + stamp + '.previous')
            os.replace(older, disabled)
            print('Disabled duplicate or previous project XML:', disabled)
    if final_xml.exists() and final_xml.read_bytes() != xml.read_bytes():
        backup_dir = backup_dir or ROOT / 'qc/data/install-backups'
        backup_dir.mkdir(parents=True, exist_ok=True)
        stamp = datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%S%fZ')
        backup = backup_dir / f'OutdoorFurnitureV{info["version"]}-{stamp}.xml'
        shutil.copy2(final_xml, backup)
        print('Previous Outdoor Furniture XML backed up to:', backup)
    if not final_xml.exists() or final_xml.read_bytes() != xml.read_bytes():
        with tempfile.NamedTemporaryFile(dir=target, suffix='.xml.tmp', delete=False) as temp:
            temporary = Path(temp.name)
            temp.write(xml.read_bytes())
        try:
            os.replace(temporary, final_xml)
        finally:
            if temporary.exists():
                temporary.unlink()
    if final_xml.read_bytes() != xml.read_bytes():
        raise IOError('Installed XML failed verification')
    print('Installed', info.get('build_label',info['build_id']), 'at', final_xml)
    label = 'Outdoor Furniture v' + info['version']
    if info.get('release_kind') != 'public':
        label += ' nightly' if info.get('release_kind') == 'nightly' else ' local'
    print('Use the ' + label + ' option in Dolphin; gameplay QC is pending.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--destination', type=Path, default=DEFAULT_DEST)
    parser.add_argument('--package', type=Path, default=None)
    parser.add_argument('--dry-run', action='store_true')
    args = parser.parse_args()
    install((args.package or latest_package()).resolve(), args.destination.resolve(), args.dry_run)


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, KeyError, ET.ParseError) as exc:
        print('INSTALL FAILED:', exc, file=sys.stderr)
        sys.exit(1)
