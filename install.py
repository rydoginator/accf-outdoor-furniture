"""Install every regional revision from the latest combined Riivolution build."""
import argparse
import hashlib
import json
import os
import re
import shutil
import sys
import tempfile
import zipfile
import xml.etree.ElementTree as ET
from datetime import datetime, timezone
from pathlib import Path
from src.riivolution_names import short_manifest_name, short_asset_name, ASSET_ROOT, XML_DIR, PATCH_DIR

ROOT = Path(__file__).resolve().parent
DEFAULT_DEST = Path.home() / 'Documents' / 'Dolphin Emulator' / 'Load' / 'Riivolution'


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


# The seven current disc revisions packaged by build.py --all-regions.
REGIONS = frozenset(('RUUE01_00', 'RUUE01_01', 'RUUP01_00', 'RUUP01_01',
                     'RUUJ01_01', 'RUUJ01_02', 'RUUK01_01'))
COMBINED_NAME = re.compile(
    r'ACCF_OutdoorFurniture_v(\d+\.\d+\.\d+|0\.\d{2})(?:-nightly-([0-9a-f]{8})(-debug)?)?-all-regions\.zip')
PROJECT_OPTION = re.compile(r'outdoor_furniture_v[0-9]+(?:_RUU[EJPK]01_[0-9]{2})?')


def latest_package(debug=False):
    """Select the newest combined ZIP in the selected build channel."""
    folder = ROOT / ('dist-debug' if debug else 'dist')
    version = (ROOT / 'VERSION').read_text(encoding='utf-8').strip()
    candidates = [p for p in folder.glob('ACCF_OutdoorFurniture_v*-all-regions.zip')
                  if p.is_file() and (match := COMBINED_NAME.fullmatch(p.name))
                  and match[1] == version and bool(match[3]) == debug]
    if not candidates:
        raise ValueError('No all-regions build exists. Run python build.py --all-regions'
                         + (' --debug' if debug else '') + ' first.')
    return max(candidates, key=lambda p: (p.stat().st_mtime_ns, p.name))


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
    manifests = [p for p in [*package.glob('*.xml'), *(package / XML_DIR).glob('*.xml')]
                 if p.name.startswith('OutdoorFurnitureV') or re.fullmatch(r'OF[EJPK][0-9]{2}\.xml', p.name)]
    if len(manifests) != 1:
        raise ValueError('Expected one Outdoor Furniture manifest per regional package')
    xml, = manifests
    files = manifest_files(package, xml, info)
    archive = Path(str(package) + '.zip')
    if not archive.is_file() or sha256(archive) != info['archive_sha256']:
        raise ValueError('Release ZIP does not match build metadata')
    return info, xml, files


def manifest_files(package, xml, info):
    """Validate one manifest and its referenced assets (also used for combined ZIPs)."""
    version = (ROOT / 'VERSION').read_text(encoding='utf-8').strip()
    match = re.fullmatch(r'(local|nightly)-([0-9a-f]{8})', info['build_id'])
    if info['version'] != version or not match:
        raise ValueError('Package version or build ID is invalid')
    channel, build_id = match.groups()
    kind = info.get('release_kind')
    public = kind == 'public'
    if not public and (channel, kind) not in (('local', 'private'), ('nightly', 'nightly')):
        raise ValueError('Unexpected build channel')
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
    if option is not None and ('(debug diagnostics)' in option.get('name', '')) != bool(info.get('debug')):
        raise ValueError('Manifest debug label disagrees with build metadata')
    choices = option.findall('./choice') if option is not None else []
    default = int(option.get('default', '0')) if option is not None else -1
    # Index 0 is Riivolution's implicit Disabled choice. A second explicit
    # Disabled choice would appear twice in the menu.
    if (len(choices) != 1 or choices[0].get('name') != 'Enabled' or
            default != 1 or len(choices[0].findall('./patch')) != 1):
        raise ValueError('Expected only the Enabled choice (Disabled is implicit); rebuild older packages')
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
    return files


def combined_entries(archive, staging):
    """Extract only known package paths and validate every revision before installing."""
    match = COMBINED_NAME.fullmatch(archive.name)
    if not match:
        raise ValueError('Expected an all-regions ZIP generated by build.py')
    version, nightly_id, debug_suffix = match.groups()
    debug = bool(debug_suffix)
    if version != (ROOT / 'VERSION').read_text(encoding='utf-8').strip():
        raise ValueError('Combined package version does not match VERSION')
    xml_names = {f'{XML_DIR}/{short_manifest_name(region)}' for region in REGIONS}
    asset_pattern = re.compile(rf'{ASSET_ROOT}/{PATCH_DIR}/o[a-z2-7]{{7}}\.bin')
    readme = f'{ASSET_ROOT}/README.txt'
    seen = set()
    with zipfile.ZipFile(archive) as z:
        for entry in z.infolist():
            name = entry.filename
            if entry.is_dir() and name in (f'{XML_DIR}/', f'{ASSET_ROOT}/', f'{ASSET_ROOT}/{PATCH_DIR}/'):
                continue
            if name.casefold() in seen:
                raise ValueError('Duplicate archive path: ' + name)
            seen.add(name.casefold())
            if name not in xml_names and name != readme and not asset_pattern.fullmatch(name):
                raise ValueError('Unexpected archive path: ' + name)
            dest = staging / name
            dest.parent.mkdir(parents=True, exist_ok=True)
            # Do not use extractall: only allow the explicit package paths above.
            with z.open(entry) as source, dest.open('wb') as target:
                shutil.copyfileobj(source, target)
    entries = []
    referenced = set()
    found_regions = set()
    batch_id = None
    channel = 'nightly' if nightly_id else 'local'
    for region in sorted(REGIONS):
        xml = staging / XML_DIR / short_manifest_name(region)
        if not xml.is_file():
            raise ValueError('Combined package is missing ' + region)
        tree = ET.parse(xml)
        if region_key(tree) != region or region in found_regions:
            raise ValueError('Unexpected or duplicate region: ' + xml.name)
        found_regions.add(region)
        tag = 'v' + version.replace('.', '') + '_' + region + '_' + channel
        patches = tree.findall('./patch')
        patch_id = patches[0].get('id', '') if len(patches) == 1 else ''
        id_match = re.fullmatch(re.escape(tag) + r'_([0-9a-f]{8})', patch_id)
        if not id_match or (nightly_id and id_match[1] != nightly_id):
            raise ValueError('Patch ID does not match the combined build: ' + xml.name)
        if batch_id is None:
            batch_id = id_match[1]
        if batch_id != id_match[1]:
            raise ValueError('Combined package mixes different build IDs')
        choice_patch = tree.find('./options/section/option/choice/patch')
        if choice_patch is None or choice_patch.get('id') != patch_id:
            raise ValueError('Enabled choice does not reference its patch: ' + xml.name)
        info = {'version': version, 'build_id': channel + '-' + batch_id,
                'release_kind': 'nightly' if nightly_id else 'public',
                'build_label': 'v' + version + ('-nightly-' + batch_id if nightly_id else '') + (debug_suffix or ''),
                'debug': debug}
        files = manifest_files(staging, xml, info)
        for _, relative in files:
            name = relative.as_posix().casefold()
            if name in referenced:
                raise ValueError('Patch asset collision across revisions: ' + name)
            referenced.add(name)
        entries.append((info, xml, files))
    if referenced != {name for name in seen if asset_pattern.fullmatch(name)}:
        raise ValueError('Combined ZIP contains unreferenced patch assets')
    return entries


def install_entries(package, entries, destination, dry_run=False, backup_dir=None):
    """Preflight all revisions, then copy assets before enabling their manifests."""
    root = destination
    if root.name.lower() == XML_DIR and root.parent.name.lower() == XML_DIR:
        root = root.parent
    if not root.is_dir():
        raise ValueError('Riivolution root not found: ' + str(root))
    plans = []
    assets = {}
    final_paths = set()
    regions = set()
    # Validate all seven destination paths before modifying any of them.
    for info, xml, files in entries:
        nested = xml.parent == package / XML_DIR
        target = root / XML_DIR if nested or (root / XML_DIR).is_dir() else root
        asset_destination = root if nested else target
        patch_dir = asset_destination / ASSET_ROOT / PATCH_DIR if nested else asset_destination / PATCH_DIR
        for directory in (target, patch_dir.parent, patch_dir):
            if directory.exists() and not directory.is_dir():
                raise ValueError('Expected directory: ' + str(directory))
        region = region_key(ET.parse(xml))
        final_xml = target / short_manifest_name(region)
        if region in regions or final_xml in final_paths:
            raise ValueError('Duplicate installation target: ' + str(final_xml))
        regions.add(region)
        final_paths.add(final_xml)
        if final_xml.exists():
            existing_tree = ET.parse(final_xml)
            option = existing_tree.find('./options/section/option')
            if (region_key(existing_tree) != region or option is None or
                    not PROJECT_OPTION.fullmatch(option.get('id', ''))):
                raise ValueError('Refusing to replace unrelated XML: ' + str(final_xml))
        for source, relative in files:
            installed = asset_destination / relative
            digest = sha256(source)
            if installed in assets and assets[installed][1] != digest:
                raise ValueError('Conflicting patch file: ' + str(installed))
            if installed.exists() and sha256(installed) != digest:
                raise ValueError('Existing patch file differs: ' + str(installed))
            assets[installed] = (source, digest)
        plans.append((info, xml, final_xml))
    if dry_run:
        for info, _, final_xml in plans:
            print(f'DRY RUN: would install {info["build_id"]} to {final_xml}')
        print(f'DRY RUN: {len(plans)} regional manifests, {len(assets)} patch assets')
        return
    # Do not delete old assets: older manifests may still refer to them until
    # the new manifests are installed. Content-derived filenames are immutable.
    for installed, (source, digest) in assets.items():
        installed.parent.mkdir(parents=True, exist_ok=True)
        if not installed.exists():
            with tempfile.NamedTemporaryFile(dir=installed.parent, suffix='.tmp', delete=False) as temp:
                temporary = Path(temp.name)
            try:
                shutil.copy2(source, temporary)
                if sha256(temporary) != digest:
                    raise IOError('Patch copy failed verification: ' + str(installed))
                os.replace(temporary, installed)
            finally:
                if temporary.exists():
                    temporary.unlink()
        if sha256(installed) != digest:
            raise IOError('Patch copy failed verification: ' + str(installed))
    for info, xml, final_xml in plans:
        final_xml.parent.mkdir(parents=True, exist_ok=True)
        if final_xml.exists() and final_xml.read_bytes() != xml.read_bytes():
            backups = backup_dir or ROOT / 'qc/data/install-backups'
            backups.mkdir(parents=True, exist_ok=True)
            stamp = datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%S%fZ')
            backup = backups / f'{final_xml.stem}-{stamp}.xml'
            shutil.copy2(final_xml, backup)
            print('Previous Outdoor Furniture XML backed up to:', backup)
        if not final_xml.exists() or final_xml.read_bytes() != xml.read_bytes():
            with tempfile.NamedTemporaryFile(dir=final_xml.parent, suffix='.xml.tmp', delete=False) as temp:
                temporary = Path(temp.name)
                temp.write(xml.read_bytes())
            try:
                os.replace(temporary, final_xml)
            finally:
                if temporary.exists():
                    temporary.unlink()
        if final_xml.read_bytes() != xml.read_bytes():
            raise IOError('Installed XML failed verification: ' + str(final_xml))
        print('Installed', info.get('build_label', info['build_id']), 'at', final_xml)
    # Disable only superseded Outdoor Furniture XMLs, including those from
    # older flat layouts; never disable other mods or another region.
    for scan_root in (root, root / XML_DIR):
        for older in scan_root.glob('*.xml'):
            if older in final_paths:
                continue
            try:
                tree = ET.parse(older)
                option = tree.find('./options/section/option')
            except (OSError, ET.ParseError):
                continue
            if (option is None or not PROJECT_OPTION.fullmatch(option.get('id', ''))
                    or region_key(tree) not in regions):
                continue
            disabled = older.with_name(older.name + '.previous')
            if disabled.exists():
                stamp = datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%S%fZ')
                disabled = older.with_name(older.name + '.' + stamp + '.previous')
            os.replace(older, disabled)
            print('Disabled duplicate or previous project XML:', disabled)
    print(f'Installed {len(plans)} regional manifests and {len(assets)} patch assets.')


def install(package, destination, dry_run=False, backup_dir=None):
    if package.is_file():
        with tempfile.TemporaryDirectory(prefix='outfurn-install-') as temp:
            staging = Path(temp)
            entries = combined_entries(package, staging)
            install_entries(staging, entries, destination, dry_run, backup_dir)
    else:
        # Explicit --package still accepts an existing regional build directory.
        install_entries(package, [package_files(package)], destination, dry_run, backup_dir)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--destination', type=Path, default=DEFAULT_DEST)
    parser.add_argument('--package', type=Path, default=None,
                        help='Combined all-regions ZIP or explicit regional build directory')
    parser.add_argument('--debug', action='store_true', help='Select the latest combined debug package from dist-debug/')
    parser.add_argument('--dry-run', action='store_true')
    parser.add_argument('--all-regions', action='store_true',
                        help='Install the combined package (already the default)')
    args = parser.parse_args()
    if args.all_regions and args.package and args.package.is_dir():
        parser.error('--all-regions requires a combined ZIP, not a regional directory')
    install((args.package or latest_package(debug=args.debug)).resolve(), args.destination.resolve(), args.dry_run)


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, KeyError, ET.ParseError, zipfile.BadZipFile) as exc:
        print('INSTALL FAILED:', exc, file=sys.stderr)
        sys.exit(1)
