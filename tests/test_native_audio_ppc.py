"""Run packaged selective audio loading and dispatch against mocked native DVD/heap APIs."""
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
be=lambda x:struct.pack('>I',x)
word=lambda a:int.from_bytes(u.mem_read(a,4),'big')
SND,PLAYER,ROOT=0x805641e0,0x80564398,0x80930000
u.mem_write(0x8074e888,be(ROOT));u.mem_write(SND+0x778,be(0));u.mem_write(SND+0x780,be(0xffffffff));u.mem_write(0x8080802c,be(1))
cursor=0x80c00000;heaps={};allocated=set();freed=[];reads=[];events=[];fail_read=False;borrow=False
sound_requests=[]

def native(cpu,pc,size,data):
 global cursor
 a,b,c,d,e=[cpu.reg_read(r.UC_PPC_REG_0+i) for i in range(3,8)];result=1
 if pc in (0x80162548,):result=0
 elif pc in (0x80440230,0x80440238):assert a==ROOT;result=8*1024*1024
 elif pc==0x802690ac:assert a==SND+0x2c;sound_requests.append(b);cpu.mem_write(c,be(10)+bytes(28))
 elif pc==0x802690a4:result=1
 elif pc==0x802690b4:cpu.mem_write(c,be(0)+be(2)+bytes(12))
 elif pc==0x802690dc:cpu.mem_write(c,be(20))
 elif pc==0x802690f4:cpu.mem_write(c,struct.pack('>4I',64,96 if b==20 else 0,0,1))
 elif pc==0x802690fc:cpu.mem_write(d,be(159)+be(b))
 elif pc==0x802690e4:cpu.mem_write(c,struct.pack('>6I',32,0,0x1000,0x10000,0x20000,0x10000))
 elif pc==0x802690ec:cpu.mem_write(d,struct.pack('>5I',c,c*64,64,c*128,96 if c==20 else 0))
 elif pc==0x804401a8:
  assert a==ROOT and c==32;result=cursor;cursor+=(b+31)&~31;allocated.add(result)
 elif pc==0x80440220:
  assert a==ROOT and b in allocated;allocated.remove(b);freed.append(b);events.append('free')
 elif pc==0x8000443c:cpu.mem_write(a,bytes([b])*c);result=a
 elif pc==0x8026d310:events.append('construct')
 elif pc==0x8026d3c8:heaps[a]=[b,c];events.append('create')
 elif pc==0x8026d3d8:
  result=heaps[a][0];assert b<=heaps[a][1];heaps[a][0]+=b;heaps[a][1]-=b
 elif pc==0x8039a3f8:
  assert bytes(cpu.mem_read(a,24)).split(bytes(1))[0]==b'/Sound/rv_forest.brsar';events.append('open')
 elif pc==0x8039a970:
  assert b%32==0 and c%32==0 and e==2
  reads.append((b,c,d));cpu.mem_write(b,bytes([d//64&255])*c);result=0xffffffff if fail_read else c
 elif pc==0x8039a6a4:events.append('close')
 elif pc==0x8026e40c:result=0x80931000
 elif pc in (0x803823c8,0x803824a4):assert a==0x80931354
 elif pc==0x8026d4b4:assert a in heaps;events.append('clear')
 elif pc==0x8026d358:assert a in heaps;events.append('destruct')
 elif pc in (0x8080d000+33*8,0x8080d000+34*8):result=0x80932000 if borrow else 0
 elif pc==0x8080d000+35*8:events.append('stage');result=1
 else:raise AssertionError(hex(pc))
 cpu.reg_write(r.UC_PPC_REG_3,result);cpu.reg_write(r.UC_PPC_REG_PC,cpu.reg_read(r.UC_PPC_REG_LR))
addresses=[0x80162548,0x80440230,0x80440238,0x802690ac,0x802690a4,0x802690b4,0x802690dc,0x802690f4,0x802690fc,0x802690e4,0x802690ec,0x804401a8,0x80440220,0x8000443c,0x8026d310,0x8026d3c8,0x8026d3d8,0x8039a3f8,0x8039a970,0x8039a6a4,0x8026e40c,0x803823c8,0x803824a4,0x8026d4b4,0x8026d358]+[0x8080d000+i*8 for i in (33,34,35)]
for pc in addresses:u.hook_add(UC_HOOK_CODE,native,begin=pc,end=pc)
def exported(index,*args):
 entry=0x80800240+word(0x80800240+24+index*4)
 u.reg_write(r.UC_PPC_REG_1,0x817ff000);u.reg_write(r.UC_PPC_REG_MSR,0x2000)
 for i,v in enumerate(args,3):u.reg_write(r.UC_PPC_REG_0+i,v)
 u.reg_write(r.UC_PPC_REG_LR,0x80933000);u.emu_start(entry,0x80933000,count=100000)
 return u.reg_read(r.UC_PPC_REG_3)
# Instrument zero's native sequence and bank are prepared once, one file per tick.
assert exported(36,0x2d000000)==0;assert len(allocated)==1 and len(reads)==2
assert exported(36,0x2d000000)==0 and len(allocated)==1
u.mem_write(0x8080802c,be(2));assert exported(36,0x2d000000)==1 and len(allocated)==2 and len(reads)==3
assert exported(33,PLAYER,20)!=0 and exported(34,PLAYER,20)!=0
assert exported(33,PLAYER,10)!=0 and exported(34,PLAYER,10)==0
assert exported(33,PLAYER+4,20)==0
before=len(reads);assert exported(36,0x2d000000)==1 and len(reads)==before
assert exported(35,SND,1)==1 and not allocated and len(freed)==2
assert events[-1]=='stage' and word(0x80808054)==0
# A read failure closes the DVD file, disposes unpublished data and backs off.
u.mem_write(0x8080802c,be(3));fail_read=True;assert exported(36,0x2d000000)==0 and not allocated
before=len(reads);u.mem_write(0x8080802c,be(4));assert exported(36,0x2d000000)==0 and len(reads)==before
u.mem_write(0x8080802c,be(200));fail_read=False;borrow=True;assert exported(36,0x2d000000)==1 and not allocated
print('PASS: packaged instrument resource preparation, sequence/bank/wave offsets, one-file-per-tick sharing, native lookup fallback, scene cleanup before native setup, DVD failure rollback/backoff and borrowing existing audio')
sound_requests.clear()
assert exported(36,0x10040000)==1 # BITM CHAIR / BU_BU, no furniture actor required
assert sound_requests==[0x1b84,0x1b85]
print('PASS: actual packaged chair sound preparation resolves original froggy chair profile 4 sit/stand sequences through native archive APIs without creating a furniture actor')
