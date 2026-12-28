"""Compare every installed call and hook against both regional symbol maps."""
import bisect
import re
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "src"))
from regional_layout import resolve_layout
from build import HOOKS

def symbols(revision):
    path = root / "cf-decomp" / "config" / revision / "symbols.txt"
    rows = re.findall(r"^(\S+) = \.(?:text|init):0x(\w+); // type:function size:0x(\w+)",
                      path.read_text(), re.M)
    return {int(addr, 16): (name, int(size, 16)) for name, addr, size in rows}

baseline = symbols("RUUE01_00")
starts = sorted(baseline)
hooks = {name: addr for name, addr, _ in HOOKS}
hooks.update(arena_call=0x8037ab10, arena_set=0x8037be1c)
for revision, filename in (("RUUE01_00", "main.dol"), ("RUUP01_00", "main_pal.dol")):
    mapping = {name: (addr, size) for addr, (name, size) in symbols(revision).items()}
    targets = resolve_layout((root / filename).read_bytes())
    assert set(hooks) <= targets.keys()
    assert sum(key.startswith("call_") for key in targets) == 195
    for key, resolved in targets.items():
        if key == "call_light_switch":
            assert mapping["set__Q24dSTR7light_cFiiif"][0] == resolved
            continue
        if key.startswith(("call_city_", "call_light_")):
            cls, method = key.split("_", 2)[2].rsplit("_", 1)
            prefix = f"{method}__{len(cls)}{cls}"
            assert [a for sym, (a, _) in mapping.items() if sym.startswith(prefix)] == [resolved], key
            continue
        addr = int(key.split("_")[-1], 16) if key.startswith("call_") else hooks[key]
        start = starts[bisect.bisect_right(starts, addr) - 1]
        name, size = baseline[start]
        regional, regional_size = mapping[name]
        assert addr-start < min(size, regional_size)
        assert resolved == regional + addr-start, (revision, key, name)
    print(f"PASS {revision}: {len(targets)} resolved addresses")
