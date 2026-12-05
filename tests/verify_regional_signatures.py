"""Validate selected DOL signatures against supplied RUUE/PAL executables."""
import hashlib
import re
import sys
from pathlib import Path


PATTERNS = {
    "getSceneParamA__6dSceneFUc": [
        (0x28030044, 0xFFFFFFFF), (0x40800028, 0xFFFF0003),
        (0x3C800000, 0xFFFF0000), (0x38000020, 0xFFFFFFFF),
        (0x38840000, 0xFFFF0000), (0x7C6418AE, 0xFFFFFFFF),
        (0x28030040, 0xFFFFFFFF), (0x41810008, 0xFFFFFFFF),
        (0x7C601B78, 0xFFFFFFFF), (0x7C030378, 0xFFFFFFFF),
        (0x4E800020, 0xFFFFFFFF),
    ],
    "convFtrFunc__FUl": [
        (0x28030041, 0xFFFFFFFF), (0x40800018, 0xFFFF0003),
        (0x3C800000, 0xFFFF0000), (0x5460083C, 0xFFFFFFFF),
        (0x38840000, 0xFFFF0000), (0x7C64022E, 0xFFFFFFFF),
        (0x4E800020, 0xFFFFFFFF), (0x38600021, 0xFFFFFFFF),
        (0x4E800020, 0xFFFFFFFF),
    ],
}


def sections(dol):
    if len(dol) < 0x100:
        raise ValueError("truncated DOL header")
    out = []
    for i in range(7):
        off = int.from_bytes(dol[i * 4:i * 4 + 4], "big")
        addr = int.from_bytes(dol[0x48 + i * 4:0x4C + i * 4], "big")
        size = int.from_bytes(dol[0x90 + i * 4:0x94 + i * 4], "big")
        if not size:
            if off or addr:
                raise ValueError("invalid empty DOL text section")
            continue
        if off % 4 or addr % 4 or size % 4 or off + size > len(dol):
            raise ValueError("invalid DOL text section bounds")
        out.append((addr, dol[off:off + size]))
    return out


def symbol_address(config, region, symbol):
    text = (config / region / "symbols.txt").read_text(encoding="utf-8")
    match = re.search(rf"^{re.escape(symbol)}\s*=\s*\.text:0x([0-9A-Fa-f]+);", text, re.M)
    if not match:
        raise ValueError(f"{symbol} is missing from {region}")
    return int(match.group(1), 16)


def find_matches(text_sections, pattern):
    matches = []
    width = len(pattern) * 4
    for base, data in text_sections:
        for offset in range(0, len(data) - width + 1, 4):
            if all((int.from_bytes(data[offset + i * 4:offset + i * 4 + 4], "big") & mask)
                   == (value & mask) for i, (value, mask) in enumerate(pattern)):
                matches.append(base + offset)
    return matches


def check(dol_path, config, region):
    dol = dol_path.read_bytes()
    if region == "RUUE01_00":
        digest = hashlib.sha256(dol).hexdigest()
        expected = "408a386fad63ba3e22118fda01ca22b9ef1779e3916d239533477ea447d53ddd"
        if digest != expected:
            raise ValueError(f"{dol_path}: RUUE Rev 0 SHA256 mismatch ({digest})")
    elif region == "RUUP01_00":
        digest = hashlib.sha1(dol).hexdigest()
        expected = "613391116da82577ffa16e8994241ca6b2e3bc83"
        if digest != expected:
            raise ValueError(f"{dol_path}: PAL Rev 0 SHA1 mismatch ({digest})")
    text = sections(dol)
    for symbol, pattern in PATTERNS.items():
        expected = symbol_address(config, region, symbol)
        matches = find_matches(text, pattern)
        if matches != [expected]:
            raise ValueError(f"{region} {symbol}: expected unique {expected:#010x}, found {[hex(x) for x in matches]}")
        print(f"PASS: {region} {symbol} unique at {expected:#010x}")


def main():
    if len(sys.argv) != 4:
        raise SystemExit("usage: verify_regional_signatures.py main.dol main_pal.dol cf-decomp/config")
    ntu, pal, config = map(Path, sys.argv[1:])
    check(ntu, config, "RUUE01_00")
    check(pal, config, "RUUP01_00")
    print("UNVALIDATED: RUUE01_01 RUUP01_01 RUUJ01_01 RUUJ01_02 RUUK01_01 (matching executable references not supplied)")


if __name__ == "__main__":
    main()
