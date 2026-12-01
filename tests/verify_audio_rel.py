"""Verify instrument wrapper relocations and the original music box sound table."""
from _paths import ROOT, SOURCE, QC
import struct,sys,zipfile
from pathlib import Path
b=zipfile.ZipFile(sys.argv[1]).read('rels/d_a_ftr_actNP.rel');dol=Path(sys.argv[2]).read_bytes()
u=lambda a:struct.unpack_from('>I',b,a)[0]
assert u(0)==16
r={}
for i in range(u(0x28),u(0x28)+u(0x2c),8):
 m,p=struct.unpack_from('>II',b,i);s=off=0
 while p+8<=len(b):
  d,t,sec,a=struct.unpack_from('>HBBI',b,p);p+=8
  if t==203:break
  if t==202:s=sec;off=0;continue
  off+=d;r[s,off]=(m,t,sec,a)
for off,addr in [(0xf21c,0x80011188),(0xf2b0,0x8001118c),(0xf2d8,0x800111d0),(0xf30c,0x800111cc)]:assert r[1,off]==(0,10,4,addr)
v=lambda a:struct.unpack_from('>I',dol,a)[0]
def get(a,n):
 for i in range(18):
  o,x,s=v(4*i),v(0x48+4*i),v(0x90+4*i)
  if x<=a and a+n<=x+s:return dol[o+a-x:o+a-x+n]
 raise ValueError(hex(a))
assert get(0x8047f460,8)==bytes.fromhex('1be2000011021b73')
assert get(0x8047f120,8)==bytes.fromhex('1b841b8500000000') # native FTR_SFX_BU_BU sit/stand
for a,w in [(0x80011100,0x9421fff0),(0x80011188,0x481c6cb0),(0x800111cc,0x481c6ed8),(0x800111d0,0x481c6e74)]:assert get(a,4)==struct.pack('>I',w)
print('PASS: module 16 instrument relocations, DOL wrappers and native orgel sound profile 108')
for a,w in [(0x8026e40c,0x9421fff0),(0x8026d310,0x9421fff0),
            (0x8026d358,0x9421fff0),(0x8026d3c8,0x3863001c),
            (0x8026d3d8,0x9421ffe0),(0x8026d4b4,0x9421fff0),
            (0x803823c8,0x9421ffe0),(0x803824a4,0x9421ffe0),
            (0x8039a3f8,0x9421ff60),(0x8039a970,0x9421ffe0),(0x8039a6a4,0x9421fff0)]:
 assert get(a,4)==struct.pack('>I',w),hex(a)
for a in (0x802690ac,0x802690a4,0x802690b4,0x802690dc,0x802690f4,0x802690fc,0x802690e4,0x802690ec):
 assert get(a,4)==bytes.fromhex('80630004'),hex(a)
assert get(0x8026d4dc,4)==bytes.fromhex('38630354') # native SoundThread mutex
print('PASS: original RUUE01 sound archive, SoundHeap, DVD and mutex entry points')
