"""Exercise both release labels and the implicit Riivolution Disabled choice.
Usage: python src/test_release_packaging.py MAIN_DOL PACKAGER VERSION
"""
from pathlib import Path
import hashlib
import json
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
import zipfile

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT))
from install import install, package_files
from src.riivolution_names import ASSET_ROOT, XML_DIR, PATCH_DIR, short_manifest_name


def main():
    dol, packager = (Path(arg).resolve() for arg in sys.argv[1:3])
    version = sys.argv[3]
    ident = '1234abcd'
    region = 'RUUE01_00'
    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp)
        packages = []
        for public in (False, True):
            package = root / ('public' if public else 'nightly')
            packages.append(package)
            args = [sys.executable, str(packager), str(dol), str(package),
                    '--version', version, '--local-id', ident,
                    '--readme', str(ROOT / 'README.md')]
            if public:
                args.append('--public')
            subprocess.run(args, check=True)
            xml = package / XML_DIR / short_manifest_name(region)
            tree = ET.parse(xml)
            option = tree.find('./options/section/option')
            choices = option.findall('choice')
            assert [choice.get('name') for choice in choices] == ['Enabled']
            assert option.get('default') == '1'
            assert choices[0].find('patch').get('id') == tree.find('patch').get('id')
            label = 'Outdoor Furniture v' + version
            assert option.get('name') == label + ('' if public else ' nightly ' + ident)
            if public:
                assert ident not in (package / ASSET_ROOT / 'README.txt').read_text(encoding='utf-8')
            metadata = {'version': version,
                        'build_id': ('local-' if public else 'nightly-') + ident,
                        'release_kind': 'public' if public else 'nightly',
                        'build_label': 'v' + version + ('' if public else '-nightly-' + ident)}
            archive = Path(str(package) + '.zip')
            with zipfile.ZipFile(archive, 'a') as z:
                z.writestr(ASSET_ROOT + '/build-info.json', json.dumps(metadata))
            metadata['archive_sha256'] = hashlib.sha256(archive.read_bytes()).hexdigest()
            (package / 'build-info.json').write_text(json.dumps(metadata), encoding='utf-8')
            _, manifest, files = package_files(package)
            target = root / ('public-install' if public else 'nightly-install')
            target.mkdir()
            install(package, target, backup_dir=root / 'backups')
            assert (target / XML_DIR / xml.name).read_bytes() == manifest.read_bytes()
            assert all((target / relative).read_bytes() == source.read_bytes() for source, relative in files)
        nightly, public = packages
        def assets(package):
            return {p.name: p.read_bytes() for p in (package / ASSET_ROOT / PATCH_DIR).iterdir()}
        assert assets(nightly) == assets(public)
    print('PASS: public/nightly labels, one explicit Enabled choice, default, identical assets and both installer modes')


if __name__ == '__main__':
    main()
