"""Regional layout and compile-time relocation of the furniture payload."""
import json
import re
from pathlib import Path


def revisions():
    return tuple(json.loads(Path(__file__).with_name('region_profiles.json').read_text()))

def digest_id(layout):
    return layout.get('sha256') or layout['sha1']

def matches_image(data,layout):
    import hashlib
    method='sha256' if 'sha256' in layout else 'sha1'
    return hashlib.new(method,data).hexdigest()==layout[method]

def profile(disc):
    profiles = json.loads(Path(__file__).with_name('region_profiles.json').read_text())
    return profiles[disc]


def overlay_base(layout):
    occupied = [addr + size for _, addr, size in layout['sections'] if size]
    occupied.append(sum(layout['bss']))
    floor = max(*occupied, layout['arena'], layout['stack'])
    base = (floor + 4095) & ~4095
    if base >= 0x80770e00 + layout.get("private_shift", 0):
        raise ValueError('Bootstrap section conflicts with native call table')
    return base


def prepare_sources(directory, layout, pointer_debug=False):
    """Relocate native operands in a private compiler input directory."""
    shift = layout.get('private_shift', 0)
    addresses = layout['addresses']
    literal = re.compile(r'\b0x(80[0-9a-fA-F]{6})(?![0-9a-fA-F])')

    def relocate(match):
        address = int(match[1], 16)
        # These are instruction words and a MEM1 bound rather than pointers.
        if address in (0x801e2270, 0x80032248, 0x80004000):
            return match[0]
        if 0x80004000 <= address < 0x80766000:
            return hex(addresses[f'{address:08x}'])
        if shift and 0x80770e00 <= address < 0x80820000:
            return hex(address + shift)
        return match[0]

    if layout.get('rel_offsets'):
        actor = layout['rel_offsets']['d_a_ftrNP']
        design = layout['rel_offsets']['d_menu_desi00NP']
        for filename in ('model.c','native_bridge.c'):
            source = directory / filename
            code = source.read_text().replace('0x91cc', hex(actor['size']))
            code = code.replace('0x3bac', hex(design['size']))
            for prefix, entries in [('actor_text+',actor),('text+',actor),('base+',design)]:
                for old, value in entries.items():
                    if old != 'size':
                        code = re.sub(re.escape(prefix+old)+r'(?![0-9a-f])', prefix+hex(value), code)
            source.write_text(code)
        for source in directory.glob('*.s'):
            code = re.sub(r'(\blis\s+\d+,)0x(808[01])\b',
                          lambda m: m[1]+hex(int(m[2],16)+(shift>>16)),source.read_text())
            source.write_text(code)

    sources = [*directory.glob('*.c'), directory / 'regional_calls.h']
    if pointer_debug:
        sources.append(directory / 'pointer_debug.h')
    for source in sources:
        lines = source.read_text().splitlines(keepends=True)
        source.write_text("".join(line if "=of_rel_site(" in line else literal.sub(relocate,line) for line in lines))

    # EABI initializes r13 to the beginning of .sdata + 0x8000.
    sda = layout['sections'][13][1] + 0x8000
    displacement = addresses['8074f054'] - sda
    if not -32768 <= displacement <= 32767:
        raise ValueError('Field heap exceeds r13-relative instruction range')
    for filename in ('draw.s','model.c'):
        source=directory/filename
        text=source.read_text()
        if text.count('-9836(13)')!=1:
            raise ValueError(f'{filename}: expected one field heap load')
        source.write_text(text.replace('-9836(13)',f'{displacement}(13)'))

    # Other lis/ori pairs in these files encode instruction comparisons.
    pairs = {('shared.inc', 0x80247320), ('cleanup.s', 0x80247320),
             ('collision.s', 0x80162548), ('collision.s', 0x8008d5f0),
             ('reach.s', 0x80190c44), ('save_all.s', 0x800d3158)}
    for filename, address in sorted(pairs):
        source = directory / filename
        target = addresses[f'{address:08x}']
        pattern = rf'(lis (\d+),)0x{address >> 16:04x}(\s+ori \2,\2,)0x{address & 65535:04x}'
        text, count = re.subn(pattern, lambda m: f'{m[1]}0x{target >> 16:04x}{m[3]}0x{target & 65535:04x}', source.read_text())
        if count != 1:
            raise ValueError(f'{filename}: missing native address pair {address:08x}')
        source.write_text(text)
