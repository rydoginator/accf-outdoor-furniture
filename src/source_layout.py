"""Stage the organized runtime sources for the existing flat PPC toolchain."""
from pathlib import Path
import shutil

from model_sources import read_model_source

RUNTIME_DIRS = ('model', 'hooks', 'native', 'save', 'include', 'linker')
RUNTIME_SUFFIXES = frozenset(('.c', '.h', '.s', '.inc', '.ld'))


def stage_runtime_sources(source, destination):
    """Copy runtime inputs by their original basenames into an empty directory.

    The native code, assembly include names and regional relocator expect this
    flat layout. Flatten the model unity source before its regional relocation.
    Never modify the source checkout and never silently shadow a duplicate.
    Accept a legacy flat checkout as well as the organized layout.
    """
    source, destination = Path(source), Path(destination)
    destination.mkdir(parents=True, exist_ok=True)
    if any(destination.iterdir()):
        raise ValueError(f'Compiler input directory is not empty: {destination}')
    paths = {}
    for directory in (source, *(source / name for name in RUNTIME_DIRS)):
        if not directory.is_dir():
            continue
        for path in sorted(directory.iterdir()):
            if not path.is_file() or path.suffix not in RUNTIME_SUFFIXES:
                continue
            key = path.name.casefold()
            if key in paths:
                raise ValueError(f'Duplicate runtime source: {paths[key]} and {path}. '
                                 'Remove the obsolete flat copy before building.')
            paths[key] = path
    if 'model.c' not in paths or 'link.ld' not in paths:
        raise ValueError('Missing model entry point or linker script')
    for path in paths.values():
        if path.name == 'model.c':
            (destination / path.name).write_text(read_model_source(source), encoding='utf-8')
        else:
            shutil.copyfile(path, destination / path.name)
    # Model fragments are already included in model.c. Keep copies in this
    # private view for source-level tests, but regional_build only visits *.c
    # and specific headers/assembly files, so they are not relocated twice.
    return destination


def stage_legacy_test_sources(source, destination):
    """Create a flat test fixture with unity C and unchanged helper scripts/data."""
    source, destination = Path(source), Path(destination)
    stage_runtime_sources(source, destination)
    for path in source.iterdir():
        if path.is_file() and path.suffix in ('.py', '.json'):
            shutil.copyfile(path, destination / path.name)
    return destination
