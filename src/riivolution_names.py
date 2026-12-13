"""Compact, collision-checked names for Riivolution SD patch packages."""
import base64
import hashlib
import re

ASSET_ROOT = "outfurn"
XML_DIR = "riivolution"
PATCH_DIR = "patch"


def short_manifest_name(region):
    match = re.fullmatch(r'RUU([EJPK])01_([0-9]{2})', region)
    if match is None:
        raise ValueError('Invalid Riivolution region: ' + region)
    return 'OF' + ''.join(match.groups()) + '.xml'


def short_asset_name(region, offset, data):
    # Include the disc revision and DOL offset: regions can share identical
    # bytes, but their assets must not alias in an all-regions archive.
    # Content addressing also lets old and new packages coexist on SD.
    short_manifest_name(region)
    if not 0 <= offset <= 0xffffffff:
        raise ValueError('Invalid DOL patch offset')
    digest = hashlib.sha256(region.encode('ascii') + offset.to_bytes(4, 'big') + data).digest()
    token = base64.b32encode(digest).decode('ascii').lower()[:7]
    return 'o' + token + '.bin'  # 8.3 FAT filename, 18-byte patch/ path.
