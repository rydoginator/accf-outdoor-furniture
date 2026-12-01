"""Packaged music hooks under interaction-state pressure; native APIs mocked."""
from _paths import ROOT, SOURCE, QC
from pathlib import Path
import struct,sys,xml.etree.ElementTree as ET
from unicorn import Uc,UC_ARCH_PPC,UC_MODE_PPC32,UC_MODE_BIG_ENDIAN,UC_HOOK_CODE
from unicorn import ppc_const as r
package,dol=map(Path,sys.argv[1:]);u=Uc(UC_ARCH_PPC,UC_MODE_PPC32|UC_MODE_BIG_ENDIAN);u.mem_map(0x80000000,0x1800000)
image=bytearray(dol.read_bytes())
for part in ET.parse(next(package.glob('*.xml'))).findall('./patch/file'):
 data=(package/part.get('external')).read_bytes();off=int(part.get('offset'),0);image[off:off+len(data)]=data
for i in range(18):
 off,va,n=[struct.unpack_from('>I',image,b+i*4)[0] for b in (0,0x48,0x90)]
 if n:u.mem_write(va,bytes(image[off:off+n]))
be=lambda n:struct.pack('>I',n&0xffffffff)
record=lambda *v:struct.pack('>6H',*v)
cache,field,bank,bitm,song,out=0x80900000,0x80910000,0x80911000,0x80912000,0x80913000,0x80914000
states=0x807ff120;new_tile,old_tile,near_tile=0x80915000,0x80915004,0x80915008
u.mem_write(0x8081000c,be(cache));u.mem_write(cache+3132,be(new_tile));u.mem_write(cache+3136,struct.pack('>H',0xc047));u.mem_write(cache+3140,be(24));u.mem_write(cache+3144,be(3));u.mem_write(cache+3148,be(1));u.mem_write(cache+3164,be(-1))
u.mem_write(new_tile,struct.pack('>H',0xc047));u.mem_write(old_tile,struct.pack('>H',0xc04b));u.mem_write(near_tile,struct.pack('>H',0xc04b));u.mem_write(song,struct.pack('>H',0x9578))
for i in range(128):u.mem_write(states+i*12,record(0xb503,100+i%32,100+i//32,8,0xfff1,0))
old=record(0xc04b,10,10,0,0x9578,51);off=record(0xb503,101,100,0,0xfff1,0);rot=record(0xb503,102,100,9,0xfff1,0)
for i,entry in enumerate((old,off,rot)):u.mem_write(states+i*12,entry)
def native(cpu,pc,n,data):
 a,b,c=[cpu.reg_read(r.UC_PPC_REG_0+i) for i in (3,4,5)];result=0
 if pc==0x80162548:result=0
 elif pc==0x80190c44:assert a==1;result=field
 elif pc==0x8008c850:
  assert a==field;result={(24,3):new_tile,(10,10):old_tile,(25,3):near_tile}.get((b,c),0)
 elif pc in (0x800c24cc,0x800c2b34):result=bank
 elif pc==0x800c27e0:
  item=int.from_bytes(cpu.mem_read(b,2),'big');assert item==0xb500
  cpu.mem_write(bitm+0x171,bytes([0x25]));cpu.mem_write(bitm+0x188,bytes([0]));result=bitm
 elif pc==0x800a658c:result=14
 elif pc==0x800c303c:result=5
 else:raise AssertionError(hex(pc))
 cpu.reg_write(r.UC_PPC_REG_3,result);cpu.reg_write(r.UC_PPC_REG_PC,cpu.reg_read(r.UC_PPC_REG_LR))
for pc in (0x80162548,0x80190c44,0x8008c850,0x800c24cc,0x800c2b34,0x800c27e0,0x800a658c,0x800c303c):u.hook_add(UC_HOOK_CODE,native,begin=pc,end=pc)
def call(pc,arg):
 u.reg_write(r.UC_PPC_REG_1,0x817ff000);u.reg_write(r.UC_PPC_REG_MSR,0x2000);u.reg_write(r.UC_PPC_REG_3,arg);u.reg_write(r.UC_PPC_REG_LR,0x80923000)
 u.emu_start(pc,0x80923000,count=100000)
 assert u.reg_read(r.UC_PPC_REG_1)==0x817ff000
call(0x800ab98c,song)
assert bytes(u.mem_read(states+36,12))==record(0xc047,24,3,0,0x9578,6),'Full native-default table discarded the new stereo song'
assert bytes(u.mem_read(states,36))==old+off+rot,'Another stereo or meaningful furniture state was overwritten'
call(0x8013e2dc,out);assert bytes(u.mem_read(out,2))==bytes.fromhex('9578')
# A nearby playing emitter synchronizes; the distant one keeps its own song.
u.mem_write(states+48,record(0xc04b,25,3,0,0x9580,8));call(0x800ab98c,song)
assert bytes(u.mem_read(states+48,12))==record(0xc04b,25,3,0,0x9578,6)
assert bytes(u.mem_read(states,12))==old
call(0x800ab8d4,0)
assert bytes(u.mem_read(states+36,12))==record(0xc047,24,3,0,0x9578,0)
assert bytes(u.mem_read(states+48,12))==record(0xc04b,25,3,0,0x9578,6)
call(0x8013e2dc,out);assert bytes(u.mem_read(out,2))==bytes.fromhex('fff1')
print('PASS: actual packaged stereo play/current/stop hooks with all 128 records occupied; new song retained, default-ON record reclaimed, explicit OFF/rotation/distant song preserved, nearby synchronization and per-emitter stop retained (native services mocked)')
