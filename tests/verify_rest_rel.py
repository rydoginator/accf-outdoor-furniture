"""Verify native positioning helpers against original section-1 text (no game data included)."""
from _paths import ROOT, SOURCE, QC
import sys,struct,zipfile,hashlib
from pathlib import Path
p=Path(sys.argv[1]); b=zipfile.ZipFile(p).read('rels/d_a_playerNP.rel') if p.suffix=='.zip' else p.read_bytes()
u=lambda a:struct.unpack_from('>I',b,a)[0]
assert u(0)==80
st=u(0x10);off=u(st+8)&~3;size=u(st+12);assert size==0x2de00
checks={0xdc20:0x9421fff0,0xdc28:0x38800037,0xdc3c:0x48016a0d,0xd688:0x9421ffe0,0xd68c:0x7c0802a6,0xd694:0x38a32068,0xd6ac:0xa8c322c4,0xd6b4:0x801f224c,0xdbb4:0x80032248,0xdbe4:0x3483060c,0xf204:0x3c800000,0xf208:0xc063205c,0xf218:0xd0630064}
checks.update({0xc0:0x7c7c1b78,0x200:0x38600010,0xe188:0x9421ffd0,0x196e4:0x9421ffd0,0x19978:0x9421fff0,0x19a64:0x9421fff0})
states={0x2b:(0xd394,0xd4ec,0xd624),0x2d:(0xd8b0,0xd9d4,0xdb40),
        0x2e:(0xdc20,0xdc64,0xdd98),0x30:(0xdf44,0xe088,0xe124),
        0x31:(0xe270,0xe3a4,0xe424),0x32:(0x196e4,0x1986c,0x19964),
        0x33:(0x19978,0x19a18,0x19a58),0x34:(0x19a64,0x19b3c,0x19bbc)}
checks.update({0x23de4:0x9421ffe0,0x19b10:0xc03e03ec})
checks.update({0x256b4:0x9421ffd0,0x3440:0x7c7d1b78,0x3578:0xb061000c,0x357c:0x3861000c})
ro=u(st+32)&~3;assert u(st+36)==0x27e0
expected={0x138+state*36+index*12+8:address for state,methods in states.items() for index,address in enumerate(methods)}
for member in expected:
    assert u(ro+member-8)==0 and u(ro+member-4)==0xffffffff
# Verify stable instruction words at offsets, including native field reads.
for a,w in checks.items():assert u(off+a)==w,(hex(a),hex(u(off+a)),hex(w))
found=[];members={};bubble=[]
for entry in range(u(0x28),u(0x28)+u(0x2c),8):
    module,pointer=struct.unpack_from('>II',b,entry);section=offset=0
    while pointer+8<=len(b):
        delta,kind,target,addend=struct.unpack_from('>HBBI',b,pointer);pointer+=8
        if kind==203:break
        if kind==202:section=target;offset=0;continue
        offset+=delta
        if section==1 and offset==0x204:found.append((module,kind,addend))
        if section==1 and offset==0x3580:bubble.append((module,kind,target,addend))
        if section==4 and offset in expected:members[offset]=(module,kind,target,addend)
assert found==[(0,10,0x801625d0)], 'timingA root predicate must be the original scene-attribute BL'
assert bubble==[(0,10,4,0x801b0a5c)], 'town-only outdoor item-name balloon call'
assert members=={offset:(80,1,1,address) for offset,address in expected.items()}, 'Original player state member function table must match verified init/execute/end targets'
print('PASS: player module 80 positioning helper instructions; SHA256',hashlib.sha256(b).hexdigest())
print('PASS: original native bed/chest init/execute/end member pointers, state setter entry, and reverse-close frame maximum field')
