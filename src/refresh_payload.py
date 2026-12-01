"""Refresh the installer embedded payload from the freshly packed hooks."""
from pathlib import Path
import base64,zlib,re
root=Path(__file__).resolve().parent
# Keep the self-contained installer source synchronized with the newly packed hooks.
p=root/'build_overlay.py'
s=p.read_text()
encoded=base64.b85encode(zlib.compress((root/'payload.bin').read_bytes(),9)).decode('ascii')
s,n=re.subn(r'^PAYLOAD=.*$',lambda _: 'PAYLOAD='+repr(encoded),s,flags=re.M)
assert n==1
p.write_text(s)
