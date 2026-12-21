"""Build the regional outdoor furniture Riivolution patch."""
import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile
from contextlib import closing
from datetime import datetime, timezone
from pathlib import Path
import xml.etree.ElementTree as ET
from src.riivolution_names import ASSET_ROOT, XML_DIR, PATCH_DIR

ROOT = Path(__file__).resolve().parent
SOURCE = ROOT / 'src'
TEST_DIR = ROOT / 'tests'
EXPECTED_DOL = '408a386fad63ba3e22118fda01ca22b9ef1779e3916d239533477ea447d53ddd'
V001_PAYLOAD_SHA256 = 'c09f602e30173e9ea6248426009955b54a9e2c75d76c9b7c955ae3550e2ec696'
REQUIRED_RELS = ('d_a_playerNP.rel', 'd_fg_drawNP.rel', 'd_a_ftr_actNP.rel',
                 'd_a_ftrNP.rel', 'd_ftr_managerNP.rel')
TESTS = ('test_cache.py', 'test_footprint.py', 'test_motion.py', 'test_state.py',
         'test_rest_entry.py', 'test_rest_navigation.py', 'test_chair_sound.py', 'test_turn.py', 'test_music.py', 'test_song_index.py',
         'test_handlers.py', 'test_revision_context.py', 'test_storage.py', 'test_display_resources.py', 'test_memory.py', 'test_native_instances.py', 'test_boot_layout.py')


def find_tool(name):
    found = shutil.which(name)
    if found:
        return found
    if os.name == 'nt':
        for root in (Path('C:/msys64/clang64/bin'), Path('C:/devkitPro/msys2/clang64/bin')):
            candidate = root / (name if name.lower().endswith('.exe') else name + '.exe')
            if candidate.is_file():
                return str(candidate)
    return None


def run(*args, cwd=None):
    print('+', ' '.join(map(str, args)), flush=True)
    subprocess.run([str(a) for a in args], cwd=cwd, check=True)


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def package_name(version, region, public, build_id):
    region_suffix = '' if region == 'RUUE01' else '-' + region
    channel_suffix = '' if public else '-nightly-' + build_id
    return f'ACCF_OutdoorFurniture_v{version}{region_suffix}{channel_suffix}'


def clean_dist(output, debug=False):
    """Reset only the appropriate repository output directory."""
    dist = ROOT / ('dist-debug' if debug else 'dist')
    if output != dist.resolve():
        return
    if (dist.is_symlink() or getattr(dist, 'is_junction', lambda: False)()
            or dist.resolve() != dist):
        raise ValueError('Refusing to clean a linked dist directory')
    if dist.exists():
        shutil.rmtree(dist)
    dist.mkdir(parents=True, exist_ok=True)
    print('Cleaned:', dist, flush=True)


def pack_all_regions(output, version, regions, public, build_id, debug=False):
    """Combine only the requested batch's verified regional packages."""
    from install import package_files, region_key
    suffix = '' if public else '-nightly-' + build_id
    debug_suffix = '-debug' if debug else ''
    archive = output / f'ACCF_OutdoorFurniture_v{version}{suffix}{debug_suffix}-all-regions.zip'
    with tempfile.TemporaryDirectory(dir=output) as temp:
        staged = Path(temp) / archive.name
        with zipfile.ZipFile(staged, 'w', zipfile.ZIP_DEFLATED) as release:
            names = set()
            for region in regions:
                package = output / (package_name(version, region, public, build_id) + debug_suffix)
                info, xml, assets = package_files(package)
                target = region if '_' in region else region + '_00'
                expected_kind = 'public' if public else 'nightly'
                if (bool(info.get('debug')) != debug
                        or info.get('release_kind') != expected_kind
                        or info.get('build_id') != ('local-' if public else 'nightly-') + build_id
                        or region_key(ET.parse(xml)) != target):
                    raise ValueError(f'Unexpected release package for {region}')
                for source, relative in [(xml, xml.relative_to(package)), *assets]:
                    name = relative.as_posix()
                    if name.casefold() in names:
                        raise ValueError(f'Duplicate release path {name}')
                    names.add(name.casefold())
                    release.write(source, name)
            release.writestr(f'{ASSET_ROOT}/README.txt',
                'Installation: extract both riivolution/ and outfurn/ to the SD card root '
                'or Dolphin Load/Riivolution directory. Keep the folders side by side.\n\n'
                + ('Debug diagnostics: D-pad Up/Down adjusts the player-centered interaction box.\n\n' if debug else '')
                + (ROOT / 'README.md').read_text(encoding='utf-8'))
        staged.replace(archive)
    print('All-regions ZIP:', archive)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--dol', type=Path)
    p.add_argument('--rels', type=Path)
    p.add_argument('--output', type=Path, default=ROOT / 'dist')
    p.add_argument('--clang', default='clang')
    p.add_argument('--llvm-objcopy', default='llvm-objcopy')
    p.add_argument('--ld-lld', default='ld.lld')
    p.add_argument('--readelf', default='readelf')
    p.add_argument('--cc', default='cc')
    p.add_argument('--clean', action='store_true')
    p.add_argument('--debug', action='store_true', help='Enable native diagnostic overlay for any supported build region')
    p.add_argument('--test-only', action='store_true')
    p.add_argument('--public', dest='public_release', action='store_true', help='Use hash-free public version labels and package names; does not publish or change VERSION')
    p.add_argument('--build-id', help=argparse.SUPPRESS)
    p.add_argument('--batch-child', action='store_true', help=argparse.SUPPRESS)
    regions = tuple(json.loads((SOURCE/'region_profiles.json').read_text()))
    selection = p.add_mutually_exclusive_group()
    selection.add_argument('--region', choices=regions, default='RUUE01')
    selection.add_argument('--all-regions', action='store_true', help='Build every enabled revision and a combined ZIP')
    p.add_argument('--cf-decomp', type=Path, help='Path to the cf-decomp checkout providing regional symbols')
    a = p.parse_args()
    # Keep legacy environment opt-in working, but normal builds are unchanged.
    a.debug = a.debug or os.environ.get('OF_POINTER_DEBUG') == '1'
    if a.debug:
        if a.public_release or a.test_only:
            p.error('--debug cannot be combined with --public or --test-only')
        os.environ['OF_POINTER_DEBUG'] = '1'
        if a.output.resolve() == (ROOT / 'dist').resolve():
            a.output = ROOT / 'dist-debug'

    version = (ROOT / 'VERSION').read_text(encoding='utf-8').strip()
    if not re.fullmatch(r'\d+\.\d+\.\d+', version):
        raise ValueError('VERSION must use 0.01, 0.02, ... format')
    built_at_utc = datetime.now(timezone.utc).isoformat()
    build_id = a.build_id or hashlib.sha256(built_at_utc.encode('ascii')).hexdigest()[:8]
    if not re.fullmatch(r'[0-9a-f]{8}', build_id):
        p.error('Build ID must be eight lowercase hex digits')
    if a.batch_child and (not a.build_id or a.all_regions or a.test_only):
        p.error('--batch-child is reserved for regional builds within an all-regions batch')
    if a.all_regions:
        if a.dol or a.rels or a.test_only or a.build_id:
            p.error('Select one region for reference-file verification or an explicit build ID')
        clean_dist(a.output.resolve(), debug=a.debug)
        common = [arg for arg in sys.argv[1:] if arg != '--all-regions']
        for region in regions:
            run(sys.executable, ROOT/'build.py', *common, '--region', region, '--build-id', build_id, '--batch-child')
        pack_all_regions(a.output.resolve(), version, regions, a.public_release, build_id, debug=a.debug)
        return
    references = a.dol is not None or a.rels is not None
    if a.test_only or references:
        a.dol = a.dol or ROOT / ('main_pal.dol' if a.region == 'RUUP01' else 'main.dol')
        a.rels = a.rels or ROOT / ('rels_pal' if a.region == 'RUUP01' else 'rels')
        sys.path.insert(0, str(SOURCE))
        from regional_build import profile, matches_image
        from regional_layout import resolve_layout
        layout = profile(a.region)
        if not matches_image(a.dol.read_bytes(), layout) or resolve_layout(a.dol.read_bytes()) != layout['targets']:
            raise ValueError('Reference executable failed regional verification')
        if a.test_only and a.region != 'RUUE01':
            sys.path.insert(0, str(TEST_DIR))
            from test_regional_package import verify_modules
            verify_modules(a.rels, layout)
            print(f'PASS: {a.region} DOL signatures and actor REL hook contexts')
            return
    if a.test_only:
        if not a.dol.is_file() or sha256(a.dol) != EXPECTED_DOL:
            raise ValueError('Original RUUE01 Rev 0 main.dol is missing or has an unsupported SHA-256')
        if not a.rels.is_dir() or any(not (a.rels / n).is_file() for n in REQUIRED_RELS):
            raise ValueError('Original REL directory is missing required player, draw, or furniture modules')
        run(sys.executable, TEST_DIR / 'verify_rest_rel.py', a.rels / REQUIRED_RELS[0])
        run(sys.executable, TEST_DIR / 'verify_display_rel.py', a.rels, a.dol)
        run(sys.executable, TEST_DIR / 'verify_fg_rel.py', a.rels / REQUIRED_RELS[1], a.dol)
        run(sys.executable, TEST_DIR / 'verify_native_actor_bridge.py', a.rels, a.dol)
        with tempfile.TemporaryDirectory() as tmp:
            rel_zip = Path(tmp) / 'original_rels.zip'
            with zipfile.ZipFile(rel_zip, 'w') as z:
                z.write(a.rels / REQUIRED_RELS[2], 'rels/' + REQUIRED_RELS[2])
            run(sys.executable, TEST_DIR / 'verify_audio_rel.py', rel_zip, a.dol)
        run(sys.executable, ROOT / 'qc/catalog.py')
        run(sys.executable, TEST_DIR / 'test_qc.py')
        compiler = find_tool(a.cc)
        if compiler is None:
            raise RuntimeError(f'Host C compiler not found: {a.cc}. Tests and build cannot pass.')
        os.environ['PATH'] = str(Path(compiler).parent) + os.pathsep + os.environ.get('PATH', '')
        os.environ['CC'] = compiler
        for test in TESTS:
            if test == 'test_boot_layout.py':
                run(sys.executable, TEST_DIR / test, a.dol)
            else:
                run(sys.executable, TEST_DIR / test)
        print('PASS: native binary checks and host tests (gameplay still requires QC)')
        return
    tool_paths = {}
    for tool in (a.clang, a.llvm_objcopy, a.ld_lld, a.readelf):
        resolved = find_tool(tool)
        if resolved is None:
            raise RuntimeError(f'Build tool not found: {tool}')
        tool_paths[tool] = resolved
    output = a.output.resolve()
    if output in (ROOT, SOURCE) or output in ROOT.parents:
        raise ValueError('Output must not replace the repository root or source directory')
    if not a.batch_child:
        clean_dist(output, debug=a.debug)
    with tempfile.TemporaryDirectory(prefix='outdoor-furniture-') as tmp:
        staging = Path(tmp) / 'src'
        shutil.copytree(SOURCE, staging, ignore=shutil.ignore_patterns('__pycache__', '*.pyc', 'payload.bin', 'payload.lz', 'hooks.bin'))
        config = (a.cf_decomp or ROOT / 'cf-decomp') / 'config'
        if a.cf_decomp is not None or config.exists():
            sys.path.insert(0, str(staging))
            from decomp_symbols import bind_profile
            symbol_source = bind_profile(staging, config, a.region)
            print(f'Using cf-decomp symbols from {symbol_source}', flush=True)
        else:
            symbol_source = 'bundled profile'
        run(sys.executable, staging / 'build.py', '--region', a.region, '--clang', tool_paths[a.clang],
            '--objcopy', tool_paths[a.llvm_objcopy], '--linker', tool_paths[a.ld_lld],
            '--readelf', tool_paths[a.readelf])
        run(sys.executable, staging / 'pack.py')
        payload_hash = sha256(staging / 'payload.bin')
        matches_baseline = version == '0.01' and payload_hash == V001_PAYLOAD_SHA256
        release_dir = Path(tmp) / (package_name(version, a.region, a.public_release, build_id) + ('-debug' if a.debug else ''))
        package_args = ['--version', version, '--payload', staging/'payload.bin', '--local-id', build_id, '--readme', ROOT/'README.md']
        if a.public_release:
            package_args.append('--public')
        run(sys.executable, staging / 'make_riivolution.py', release_dir, '--region', a.region, *package_args)
        if references:
            # The existing native verification script expects a flat package.
            # Resolve the actual XML root and its assets into a temporary view;
            # no files from that view are distributed.
            verification_dir = Path(tmp) / 'verify-package'
            verification_dir.mkdir()
            manifests = list((release_dir / XML_DIR).glob('*.xml'))
            if len(manifests) != 1:
                raise ValueError('Expected exactly one regional manifest')
            tree = ET.parse(manifests[0])
            for patch in tree.findall('./patch'):
                if patch.get('root') != '/' + ASSET_ROOT:
                    raise ValueError('Invalid patch root during reference verification')
                for entry in patch.findall('file'):
                    external = entry.get('external', '')
                    if not re.fullmatch(r'patch/o[a-z2-7]{7}\.bin', external):
                        raise ValueError('Invalid patch path during reference verification')
                    source = release_dir / ASSET_ROOT / external
                    dest = verification_dir / external
                    dest.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copy2(source, dest)
                patch.attrib.pop('root')
            tree.write(verification_dir / manifests[0].name, encoding='utf-8', xml_declaration=True)
            run(sys.executable, TEST_DIR / 'test_regional_package.py', verification_dir, a.dol, a.rels)
        destination = output / release_dir.name
        output.mkdir(parents=True, exist_ok=True)
        if destination.exists():
            if destination.resolve().parent != output:
                raise ValueError('Refusing to replace an output directory outside the selected output root')
            shutil.rmtree(destination)
        shutil.copytree(release_dir, destination)
        archive = Path(str(release_dir) + '.zip')
        shutil.copy2(archive, output / archive.name)
        regional = json.loads((SOURCE/'region_profiles.json').read_text())[a.region]
        region_digest = regional.get('sha256') or regional['sha1']
        info = {'version': version, 'build_id': ('local-' if a.public_release else 'nightly-') + build_id,
                'release_kind': 'public' if a.public_release else 'nightly',
                'build_label': 'v'+version+('' if a.public_release else '-nightly-'+build_id),
                'game': a.region[:6] + ' Rev ' + str(int(a.region[7:] or '0')),
                'original_dol_digest': region_digest,
                'symbol_source': symbol_source, 'payload_sha256': payload_hash, 'source_rebuild_matches_v001_baseline': matches_baseline,
                'built_at_utc': built_at_utc,
                'native_actor_bridge': 'experimental', 'native_actor_capacity': 64,
                'streaming_policy': 'native camera frustum; screen-center actor/model priority; player-contact boost; model-only fallback; allocation safeguards',
                'rotation_storage': 'native item IDs in v2 ROT1 sidecar banks; legacy rotations migrated',
                'regional_support': ('tested and supported' if regional.get('support') == 'tested' else 'supported'),
                'verification': 'current build gameplay QC pending'}
        if a.debug:
            info['debug'] = True
        with zipfile.ZipFile(output / archive.name, 'a', zipfile.ZIP_DEFLATED) as package:
            package.writestr(f'{ASSET_ROOT}/build-info.json', json.dumps(info, indent=2) + '\n')
        info['archive_sha256'] = sha256(output / archive.name)
        (destination / 'build-info.json').write_text(json.dumps(info, indent=2) + '\n', encoding='utf-8')
        if a.debug:
            print('PASS:', output / archive.name)
            return
        sys.path.insert(0, str(ROOT / 'qc'))
        import app as qc_app
        with closing(qc_app.connect()) as db:
            db.execute('INSERT INTO revisions(version,created_at,artifact) VALUES (?,?,?) '
                       'ON CONFLICT(version) DO UPDATE SET artifact=excluded.artifact',
                       (version, info['built_at_utc'], archive.name))
            db.commit()
        # Do not write qc/builds.json. Install discovers packages from dist/.
    print('PASS:', output / archive.name)


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError) as exc:
        print('BUILD FAILED:', exc, file=sys.stderr)
        sys.exit(1)
