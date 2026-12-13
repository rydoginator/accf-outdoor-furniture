"""Assemble the model unity source for regional builds and source-based tests."""
from pathlib import Path
import re

_FRAGMENT = re.compile(r'^\s*#\s*include\s+"((?:model/)?model_[a-z_]+\.inc)"\s*$')


def _read_model(directory):
    directory = Path(directory)
    fragments = set()
    output = []
    for line in (directory / 'model.c').read_text(encoding='utf-8').splitlines(keepends=True):
        match = _FRAGMENT.fullmatch(line)
        if not match:
            output.append(line)
            continue
        name = match.group(1)
        if name in fragments:
            raise ValueError(f'Duplicate model fragment: {name}')
        fragment = directory / name
        if not fragment.is_file():
            raise ValueError(f'Missing model fragment: {name}')
        fragments.add(name)
        content = fragment.read_text(encoding='utf-8')
        output.append(content if content.endswith('\n') else content+'\n')
    return ''.join(output), fragments


def read_model_source(directory):
    """Read combined C text without changing files (also accepts old monoliths)."""
    return _read_model(directory)[0]


def expand_model_source(directory):
    """Flatten only in a PRIVATE compiler input directory before relocation.

    Do not call this on the repository source directory. Keeping the existing
    source order preserves static linkage, inline optimization, native call
    relocation, Korean REL offset substitutions and the r13 heap load.
    """
    directory = Path(directory)
    source, fragments = _read_model(directory)
    if fragments:
        (directory / 'model.c').write_text(source, encoding='utf-8')
        # Remove only staging copies, so regional passes don't process the
        # same native operands twice. The original source is untouched.
        for name in fragments:
            (directory / name).unlink()
