"""Verify FG_DRAW integration against the user's original REL and DOL, no game data bundled."""
from _paths import ROOT, SOURCE, QC
import sys, struct, zipfile, hashlib
from pathlib import Path
relfile=Path(sys.argv[1]); dol=Path(sys.argv[2]).read_bytes()
if relfile.suffix.lower()=='.zip':
 with zipfile.ZipFile(relfile) as z:
  b=z.read(next(n for n in z.namelist() if n.endswith('/d_fg_drawNP.rel') or n=='d_fg_drawNP.rel'))
else:b=relfile.read_bytes()
u=lambda p:struct.unpack_from('>I',b,p)[0]
assert u(0)==112
st=u(0x10);off=u(st+8)&~3;text=b[off:off+u(st+12)]
checks={0x26c8:0x9421ff80,0x296c:0x9421ffe0,0x2b54:0x3c600000,0x2b6c:0x38630000,0x2b70:0x4bfff845,0x1b54:0x93a10028,0x1b5c:0x38e00000,0x1b60:0x39000000,0x1b70:0xc01e0038}
for a,w in checks.items():assert struct.unpack_from('>I',text,a)[0]==w,(hex(a),hex(w))
relocs={}
for i in range(u(0x28),u(0x28)+u(0x2c),8):
 m,p=struct.unpack_from('>II',b,i);s=off=0
 while p+8<=len(b):
  d,t,sec,a=struct.unpack_from('>HBBI',b,p);p+=8
  if t==203:break
  if t==202:s=sec;off=0;continue
  off+=d;relocs[s,off]=(m,t,sec,a)
assert relocs[1,0x2b56]==(112,6,6,0xe90)
assert relocs[1,0x2b6e]==(112,4,6,0xe90)
for a in (0x2994,0x29a8,0x2760,0x2774):assert relocs[1,a]==(0,10,4,0x8022a3f0)
assert relocs[1,0x1b68]==(0,10,4,0x80247320)
assert relocs[1,0x2712]==(0,6,9,0x80623fec)
assert relocs[1,0x271e]==(0,4,9,0x80623fec)
assert relocs[1,0x2720]==(0,10,4,0x8006cc64)
assert relocs[1,0x21ac]==(0,10,4,0x80162bf8)
assert relocs[1,0x2210]==(0,10,4,0x800829d4)
assert relocs[1,0x223c]==(0,10,4,0x802b7658)
# Native entry.draw passes &camera.mCullFrustum at +0x254.
assert struct.unpack_from('>I',text,0x2218)[0] == 0x387f0254
v=lambda p:struct.unpack_from('>I',dol,p)[0]
def get(a,n):
 for i in range(7):
  o,x,s=v(4*i),v(0x48+4*i),v(0x90+4*i)
  if x<=a and a+n<=x+s:return dol[o+a-x:o+a-x+n]
 raise AssertionError(hex(a))
assert get(0x8022a3f0,32)==bytes.fromhex('2c0400004082000c806300004e800020a003000a7c640214806300044e800020')
assert get(0x800c43b8,4)==bytes.fromhex('9421fff0')
assert get(0x8018a16c,4)==bytes.fromhex('9421ff60') # dCamera::worldToScreen(cam,float*,float*,const Vec*)
print('PASS: module 112 draw return, native manager relocations, List_GetNext, camera center, and DOL loader release entry. REL SHA256:',hashlib.sha256(b).hexdigest())
