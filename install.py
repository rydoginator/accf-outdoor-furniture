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
    manifests = list(package.glob('OutdoorFurnitureV*.xml'))
    if len(manifests) != 1:
        raise ValueError('Expected one Outdoor Furniture manifest per regional package')
    xml, = manifests
    tree = ET.parse(xml)
    region = region_key(tree)
    if not region:
        raise ValueError('Invalid game or revision in Riivolution manifest')
    suffix = '' if public else f'-{channel}-{build_id}'
    legacy = xml.name == f'OutdoorFurnitureV{version}{suffix}.xml'
    if not legacy and xml.name != f'OutdoorFurnitureV{version}-{region}{suffix}.xml':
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
    files = []
    asset_channel = 'local' if public else channel
    for entry in tree.findall('./patch/file'):
        external = entry.get('external', '')
        if not re.fullmatch(rf'patch/{namespace}_{asset_channel}_{build_id}_(?:[0-9A-F]{{8}}|payload)\.bin', external):
            raise ValueError('Unsafe or unexpected patch path: ' + external)
        source = package / external
        if not source.is_file() or source.resolve().parent != (package / 'patch').resolve():
            raise ValueError('Missing patch asset: ' + external)
        files.append((source, Path(external)))
    if not files or not any(rel.name.endswith('_payload.bin') for _, rel in files):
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
    target = destination
    duplicate_roots = []
    if target.name.lower() == 'riivolution' and (target / 'riivolution').is_dir():
        duplicate_roots.append(target)
        target = target / 'riivolution'
    elif target.name.lower() == 'riivolution' and target.parent.name.lower() == 'riivolution':
        duplicate_roots.append(target.parent)
    if not destination.is_dir() or not target.is_dir():
        raise ValueError('Dolphin Riivolution directory not found: ' + str(destination))
    patch_dir = target / 'patch'
    if patch_dir.exists() and not patch_dir.is_dir():
        raise ValueError('Patch path is not a directory: ' + str(patch_dir))
    region = region_key(ET.parse(xml))
    final_xml = target / f'OutdoorFurnitureV{info["version"]}-{region}.xml'
    for source, relative in files:
        existing = target / relative
        if existing.exists() and sha256(existing) != sha256(source):
            raise ValueError('Existing patch file differs: ' + str(existing))
    if dry_run:
        print(f'DRY RUN: would install {info["build_id"]} to {final_xml} with {len(files)} patch assets')
        return
    patch_dir.mkdir(parents=True, exist_ok=True)
    for source, relative in files:
        installed = target / relative
        if not installed.exists():
            shutil.copy2(source, installed)
        if sha256(installed) != sha256(source):
            raise IOError('Patch copy failed verification: ' + str(installed))
    for scan_root in [target, *duplicate_roots]:
        for older in scan_root.glob('OutdoorFurnitureV*.xml'):
            if older == final_xml:
                continue
            try:
                tree = ET.parse(older)
                option = tree.find('./options/section/option')
            except ET.ParseError:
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
