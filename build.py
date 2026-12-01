"""Build and verify the RUUE01 outdoor furniture patch from the repository root."""
import argparse
import hashlib
import importlib.util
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
    """Resolve a tool from the command line, environment, or standard install paths."""
    found = shutil.which(name)
    if found:
        return found
    if os.name == 'nt':
        roots = [Path('C:/msys64/clang64/bin'), Path('C:/devkitPro/msys2/clang64/bin')]
        for root in roots:
            candidate = root / (name if name.lower().endswith('.exe') else name + '.exe')
            if candidate.is_file():
                return str(candidate)
    return None


def run(*args, cwd=None):
    """Run one build step and stop immediately if it fails."""
    print('+', ' '.join(map(str, args)), flush=True)
    subprocess.run([str(a) for a in args], cwd=cwd, check=True)


def sha256(path):
    """Return the digest used to identify packaged patch bytes."""
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    """Validate inputs, run automated checks, and create the Riivolution package."""
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--dol', type=Path, default=ROOT / 'main.dol')
    p.add_argument('--rels', type=Path, default=ROOT / 'rels')
    p.add_argument('--output', type=Path, default=ROOT / 'dist')
    p.add_argument('--clang', default='clang')
    p.add_argument('--llvm-objcopy', default='llvm-objcopy')
    p.add_argument('--ld-lld', default='ld.lld')
    p.add_argument('--readelf', default='readelf')
    p.add_argument('--cc', default='cc')
    p.add_argument('--clean', action='store_true')
    p.add_argument('--test-only', action='store_true')
    p.add_argument('--public', dest='public_release', action='store_true', help='Use hash-free public version labels and package names; does not publish or change VERSION')
    a = p.parse_args()
    version = (ROOT / 'VERSION').read_text(encoding='utf-8').strip()
    if not re.fullmatch(r'0\.\d{2}', version):
        raise ValueError('VERSION must use 0.01, 0.02, ... format')
    if not a.dol.is_file() or sha256(a.dol) != EXPECTED_DOL:
        raise ValueError('Original RUUE01 Rev 0 main.dol is missing or has an unsupported SHA-256')
    if not a.rels.is_dir() or any(not (a.rels / n).is_file() for n in REQUIRED_RELS):
        raise ValueError('Original REL directory is missing required player, draw, or furniture modules')

    # Verify native instructions and relocations before compiling or packaging.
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

    # Existing host tests invoke cc themselves; provide a compiler by PATH.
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
    if a.test_only:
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
    with tempfile.TemporaryDirectory(prefix='outdoor-furniture-') as tmp:
        staging = Path(tmp) / 'src'
        shutil.copytree(SOURCE, staging, ignore=shutil.ignore_patterns('__pycache__', '*.pyc', 'payload.bin', 'payload.lz', 'hooks.bin'))
        run(sys.executable, staging / 'build.py', '--dol', a.dol, '--clang', tool_paths[a.clang],
            '--objcopy', tool_paths[a.llvm_objcopy], '--linker', tool_paths[a.ld_lld],
            '--readelf', tool_paths[a.readelf])
        run(sys.executable, staging / 'pack.py')
        payload_hash = sha256(staging / 'payload.bin')
        built_at_utc = datetime.now(timezone.utc).isoformat()
        local_id = hashlib.sha256(built_at_utc.encode('ascii')).hexdigest()[:8]
        matches_baseline = version == '0.01' and payload_hash == V001_PAYLOAD_SHA256
        run(sys.executable, staging / 'refresh_payload.py')
        release_dir = Path(tmp) / ('ACCF_OutdoorFurniture_v' + version + ('' if a.public_release else '-local-' + local_id))
        package_args=['--version',version,'--payload',staging/'payload.bin','--local-id',local_id,'--readme',ROOT/'README.md']
        if a.public_release:package_args.append('--public')
        run(sys.executable, staging / 'make_riivolution.py', a.dol, release_dir, *package_args)
        run(sys.executable, TEST_DIR / 'test_release_packaging.py', a.dol, staging / 'make_riivolution.py', version)
        if importlib.util.find_spec('unicorn') is not None:
            run(sys.executable, TEST_DIR / 'test_sidecar_ppc.py', release_dir, a.dol)
            run(sys.executable, TEST_DIR / 'test_native_render_ppc.py', release_dir, a.dol)
            run(sys.executable, TEST_DIR / 'test_native_audio_ppc.py', release_dir, a.dol)
            run(sys.executable, TEST_DIR / 'test_cannon_ppc.py', release_dir, a.dol, a.rels / 'd_a_ftr_actNP.rel')
            run(sys.executable, TEST_DIR / 'test_bed_ppc.py', a.rels / 'd_a_playerNP.rel')
            run(sys.executable, TEST_DIR / 'test_display_ppc.py', release_dir, a.dol)
            run(sys.executable, TEST_DIR / 'test_stereo_ppc.py', release_dir, a.dol)
            run(sys.executable, TEST_DIR / 'test_viewport_priority_ppc.py', release_dir, a.dol)
            run(sys.executable, TEST_DIR / 'test_furniture_transfers_ppc.py', release_dir, a.dol, a.rels / 'd_a_ftrNP.rel')
            run(sys.executable, TEST_DIR / 'test_pickup_ppc.py', release_dir, a.dol, a.rels)
        else:
            print('Optional PowerPC sidecar integration test skipped (unicorn unavailable)')
        destination = output / release_dir.name
        output.mkdir(parents=True, exist_ok=True)
        if destination.exists():
            if destination.resolve().parent != output:
                raise ValueError('Refusing to replace an output directory outside the selected output root')
            shutil.rmtree(destination)
        shutil.copytree(release_dir, destination)
        archive = Path(str(release_dir) + '.zip')
        shutil.copy2(archive, output / archive.name)
        info = {'version': version, 'build_id': 'local-' + local_id,
                'release_kind': 'public' if a.public_release else 'private',
                'build_label': 'v'+version+('' if a.public_release else '-local-'+local_id),
                'game': 'RUUE01 Rev 0', 'original_dol_sha256': EXPECTED_DOL,
                'payload_sha256': payload_hash, 'source_rebuild_matches_v001_baseline': matches_baseline,
                'built_at_utc': built_at_utc,
                'native_actor_bridge': 'experimental',
                'native_actor_capacity': 64,
                'streaming_policy': 'native camera frustum; screen-center actor/model priority; player-contact boost; model-only fallback; allocation safeguards',
                'native_registry_host_test': 'passed',
                'native_audio_ppc_test': 'passed' if importlib.util.find_spec('unicorn') is not None else 'skipped',
                'cannon_ppc_test': 'passed' if importlib.util.find_spec('unicorn') is not None else 'skipped',
                'sidecar_ppc_test': 'passed' if importlib.util.find_spec('unicorn') is not None else 'skipped',
                'player_states_ppc_test': 'passed' if importlib.util.find_spec('unicorn') is not None else 'skipped',
                'menu_ownership_ppc_test': 'passed' if importlib.util.find_spec('unicorn') is not None else 'skipped',
                'display_menu_ppc_test': 'passed' if importlib.util.find_spec('unicorn') is not None else 'skipped',
                'stereo_state_ppc_test': 'passed' if importlib.util.find_spec('unicorn') is not None else 'skipped',
                'viewport_priority_ppc_test': 'passed' if importlib.util.find_spec('unicorn') is not None else 'skipped',
                'furniture_transfers_ppc_test': 'passed' if importlib.util.find_spec('unicorn') is not None else 'skipped',
                'pickup_ppc_test': 'passed' if importlib.util.find_spec('unicorn') is not None else 'skipped',
                'rotation_storage': 'native item IDs in v2 ROT1 sidecar banks; legacy rotations migrated',
                'verification': 'native checks, host tests, overlay reconstruction; gameplay QC pending'}
        # Include metadata inside the release; its own archive hash is stored
        # outside the ZIP to avoid a self-referential digest.
        with zipfile.ZipFile(output / archive.name, 'a', zipfile.ZIP_DEFLATED) as package:
            package.writestr('build-info.json', json.dumps(info, indent=2) + '\n')
        info['archive_sha256'] = sha256(output / archive.name)
        (destination / 'build-info.json').write_text(json.dumps(info, indent=2) + '\n', encoding='utf-8')
        run(sys.executable, TEST_DIR / 'test_install.py', '--package', destination)
        sys.path.insert(0, str(ROOT / 'qc'))
        import app as qc_app
        with closing(qc_app.connect()) as db:
            db.execute('INSERT INTO revisions(version,created_at,artifact) VALUES (?,?,?) '
                       'ON CONFLICT(version) DO UPDATE SET artifact=excluded.artifact',
                       (version, info['built_at_utc'], archive.name))
            db.commit()
        manifest = ROOT / 'qc/builds.json'
        entries = json.loads(manifest.read_text(encoding='utf-8')) if manifest.exists() else []
        entries = [entry for entry in entries if entry['build_id'] != info['build_id']]
        entries.append({'version': version, 'build_id': info['build_id'], 'archive': archive.name,
                        'release_kind': info['release_kind'], 'build_label': info['build_label'],
                        'archive_sha256': info['archive_sha256'], 'built_at_utc': info['built_at_utc'],
                        'gameplay_qc': 'pending'})
        manifest.write_text(json.dumps(sorted(entries, key=lambda item: item['built_at_utc']), indent=2) + '\n', encoding='utf-8')
    print('PASS:', output / archive.name)


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError) as exc:
        print('BUILD FAILED:', exc, file=sys.stderr)
        sys.exit(1)
