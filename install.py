"""Install the latest local test build into Dolphin's Riivolution directory."""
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
    """Hash an installed asset before replacing or accepting it."""
    return hashlib.sha256(path.read_bytes()).hexdigest()


def latest_package():
    """Select the newest package recorded by this checkout's build manifest."""
    manifest = ROOT / 'qc/builds.json'
    if not manifest.is_file():
        raise ValueError('No local test build exists. Run python build.py first.')
    builds = json.loads(manifest.read_text(encoding='utf-8'))
    if not builds:
        raise ValueError('No local test build exists. Run python build.py first.')
    name = max(builds, key=lambda b: b['built_at_utc'])['archive']
    return ROOT / 'dist' / name.removesuffix('.zip')


def package_files(package):
    """Validate package metadata and return the XML plus its referenced assets."""
    info = json.loads((package / 'build-info.json').read_text(encoding='utf-8'))
    version = (ROOT / 'VERSION').read_text(encoding='utf-8').strip()
    if info['version'] != version or not re.fullmatch(r'local-[0-9a-f]{8}', info['build_id']):
        raise ValueError('Package version or build ID is invalid')
    local_id = info['build_id'].removeprefix('local-')
    public=info.get('release_kind')=='public'
    xml = package / (f'OutdoorFurnitureV{version}.xml' if public else f'OutdoorFurnitureV{version}-local-{local_id}.xml')
    tree = ET.parse(xml)
    option = tree.find('./options/section/option')
    choices = option.findall('./choice') if option is not None else []
    default = int(option.get('default', '0')) if option is not None else -1
    if (len(choices) != 2 or choices[0].get('name') != 'Enabled' or
            choices[1].get('name') != 'Disabled' or default != 1 or
            choices[0].find('./patch') is None or choices[1].find('./patch') is not None):
        raise ValueError('Riivolution must default to its first, Enabled choice and retain the Disabled choice')
    files = []
    for entry in tree.findall('./patch/file'):
        external = entry.get('external', '')
        if not re.fullmatch(r'patch/v\d{3}_local_[0-9a-f]{8}_(?:[0-9A-F]{8}|payload)\.bin', external):
            raise ValueError('Unsafe or unexpected patch path: ' + external)
        source = package / external
        if not source.is_file() or source.resolve().parent != (package / 'patch').resolve():
            raise ValueError('Missing patch asset: ' + external)
        files.append((source, Path(external)))
    if not files or not any(rel.name.endswith('_payload.bin') for _, rel in files):
        raise ValueError('Package has no complete payload')
    if tree.find('./options/section/option').get('id') != 'outdoor_furniture_v' + version.replace('.', ''):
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
    final_xml = target / f'OutdoorFurnitureV{info["version"]}.xml'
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
    # Keep one manifest in Dolphin's nested Riivolution scan directory. The
    # same option ID in both folders is loaded twice and appears duplicated.
    for scan_root in [target, *duplicate_roots]:
      for older in scan_root.glob('OutdoorFurnitureV*.xml'):
        if older == final_xml:
            continue
        try:
            option = ET.parse(older).find('./options/section/option')
        except ET.ParseError:
            continue
        if option is None or not re.fullmatch(r'outdoor_furniture_v[0-9]+', option.get('id', '')):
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
        label += ' local'
    print('Use the ' + label + ' option in Dolphin; gameplay QC is pending.')


def main():
    """Parse the optional package, destination, and dry-run arguments."""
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
