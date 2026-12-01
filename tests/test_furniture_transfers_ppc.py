"""Run packaged foreground commit/visual ownership and original removal PPC.
Native field, renderer, heap and actor APIs are mocked at their boundaries.
"""
from _paths import ROOT, SOURCE, QC
from pathlib import Path
import struct,sys,xml.etree.ElementTree as E
from unicorn import Uc,UC_ARCH_PPC,UC_MODE_PPC32,UC_MODE_BIG_ENDIAN,UC_HOOK_CODE
from unicorn import ppc_const as r
package,dol,rel=map(Path,sys.argv[1:]);u=Uc(UC_ARCH_PPC,UC_MODE_PPC32|UC_MODE_BIG_ENDIAN)
u.mem_map(0x80000000,0x1800000);image=bytearray(dol.read_bytes())
for part in E.parse(next(package.glob('*.xml'))).findall('./patch/file'):
 data=(package/part.get('external')).read_bytes();off=int(part.get('offset'),0);image[off:off+len(data)]=data
for i in range(18):
 off,va,n=[struct.unpack_from('>I',image,b+i*4)[0] for b in (0,0x48,0x90)]
 if n:u.mem_write(va,bytes(image[off:off+n]))
be=lambda n:struct.pack('>I',n&0xffffffff)
word=lambda p:int.from_bytes(u.mem_read(p,4),'big')
export=lambda i:0x80800240+word(0x80800240+24+i*4)
b=rel.read_bytes();v=lambda p:struct.unpack_from('>I',b,p)[0];table=v(0x10)
bases={i:0x80a00000+i*0x40000 for i in range(v(0xc))};text=bases[1]
for i,base in bases.items():
 off=v(table+i*8)&~3;n=v(table+i*8+4)
 if off and n:u.mem_write(base,b[off:off+n])
# Relocate the original executeRemove method and its constants.
for q in range(v(0x28),v(0x28)+v(0x2c),8):
 module,p=struct.unpack_from('>II',b,q);section=offset=0
 while p+8<=len(b):
  delta,kind,target,addend=struct.unpack_from('>HBBI',b,p);p+=8
  if kind==203:break
  if kind==202:section=target;offset=0;continue
  offset+=delta
  if section!=1 or not 0x2bcc<=offset<0x2c64:continue
  value=addend if module==0 else bases[target]+addend;pc=bases[1]+offset
  if kind==10:u.mem_write(pc,be((word(pc)&0xfc000003)|((value-pc)&0x03fffffc)))
  elif kind in (4,6):u.mem_write(pc,struct.pack('>H',((value+0x8000)>>16 if kind==6 else value)&0xffff))
  else:raise AssertionError(kind)
field,tile,bank,bitm,heap,entry,output=0x80900000,0x80901000,0x80902000,0x80903000,0x80904000,0x80905000,0x80906000
record,actor=0x80910000,0x80920000
u.mem_write(0x8074e888,be(heap));u.mem_write(0x80808020,be(text))
u.mem_write(entry+0x14,struct.pack('>3f',336,0,656));u.mem_write(entry+0x4a,struct.pack('>H',0xbde3))
cursor=0x80e00000;allocations=set();sounds=[];events=[];deletions=[];scene=0;replacement=0xfff1;commits=0
u.mem_write(bitm+0x166,bytes([3]));u.mem_write(bitm+0x171,bytes([0x10]))
def number(reg):return struct.unpack('>d',struct.pack('>Q',u.reg_read(reg)))[0]
def service(cpu,pc,n,data):
 global cursor,commits
 a,c,d,e=[cpu.reg_read(r.UC_PPC_REG_0+i) for i in (3,4,5,6)];result=1
 if pc==0x80162548:result=scene
 elif pc==0x80190c44:assert a==1;result=field
 elif pc==0x8008c850:assert a==field and (c,d,e)==(10,20,0);result=tile
 elif pc==0x800a2f80:
  assert (a,c,d)==(10,20,0) or d==1
  commits+=1;cpu.mem_write(tile,struct.pack('>H',replacement));cpu.reg_write(r.UC_PPC_REG_1,cpu.reg_read(r.UC_PPC_REG_1)+32)
 elif pc==0x800c24cc:result=bank
 elif pc==0x800c27e0:assert a==bank;result=bitm
 elif pc in (0x80440230,0x80440238):assert a==heap;result=4*1024*1024
 elif pc==0x804401a8:assert a==heap;result=cursor;cursor+=256;allocations.add(result)
 elif pc==0x80440220:
  assert a==heap or c==record
  if c in allocations:allocations.remove(c)
 elif pc==0x8000443c:cpu.mem_write(a,bytes([c])*d);result=a
 elif pc==0x80074974:
  cpu.reg_write(r.UC_PPC_REG_FPR1,0)
 elif pc==0x802ad070:result=actor if a==91 else 0
 elif pc==text+0x2098:
  assert a==actor and c in (0,5);events.append(c);cpu.mem_write(actor+0x3ac,be(c))
  if c==0:cpu.mem_write(actor+0x370,bytes(12))
 elif pc==text+0x716c:sounds.append(0x1839)
 elif pc==0x8000f828:sounds.append(a)
 elif pc==text+0x7098:pass
 elif pc==text+0x4ccc:cpu.mem_write(c,struct.pack('>3f',336,0,656))
 elif pc==0x8018f470:result=0
 elif pc==0x802a9b24:
  target,step=number(r.UC_PPC_REG_FPR1),number(r.UC_PPC_REG_FPR2)
  current=struct.unpack('>f',bytes(cpu.mem_read(a,4)))[0]
  value=target if abs(target-current)<=step else current+step if target>current else current-step
  cpu.mem_write(a,struct.pack('>f',value))
 elif pc==0x802ac8d8:assert a==actor;deletions.append(a)
 elif pc==0x8080d000+13*8:pass # native destructor reports completion
 else:raise AssertionError(hex(pc))
 cpu.reg_write(r.UC_PPC_REG_3,result);cpu.reg_write(r.UC_PPC_REG_PC,cpu.reg_read(r.UC_PPC_REG_LR))
for pc in (0x80162548,0x80190c44,0x8008c850,0x800a2f80,0x800c24cc,0x800c27e0,0x80440230,0x80440238,0x804401a8,0x80440220,0x8000443c,0x80074974,0x802ad070,text+0x2098,text+0x716c,0x8000f828,text+0x7098,text+0x4ccc,0x8018f470,0x802a9b24,0x802ac8d8,0x8080d000+13*8):
 u.hook_add(UC_HOOK_CODE,service,begin=pc,end=pc)
def run(pc,*args):
 u.reg_write(r.UC_PPC_REG_1,0x817ff000);u.reg_write(r.UC_PPC_REG_MSR,0x2000);u.reg_write(r.UC_PPC_REG_LR,0x80908000)
 for i,a in enumerate(args,3):u.reg_write(r.UC_PPC_REG_0+i,a)
 try:u.emu_start(pc,0x80908000,count=1000000)
 except Exception as exc:raise AssertionError(f'PPC execution failed at {u.reg_read(r.UC_PPC_REG_PC):08x}, r3={u.reg_read(r.UC_PPC_REG_3):08x}, r4={u.reg_read(r.UC_PPC_REG_4):08x}') from exc
 assert u.reg_read(r.UC_PPC_REG_1)==0x817ff000
 return u.reg_read(r.UC_PPC_REG_3)
def transfer():return word(0x80808064)
def commit(old,new,layer=0):
 global replacement
 u.mem_write(tile,struct.pack('>H',old));replacement=new;run(0x800a2f7c,10,20,layer)
# Real patched DOL entry: rejected and unrelated actions never create records.
commit(0xfff1,0xfff1);assert not transfer() and commits==1
commit(0xfff1,0xbde0);assert not transfer()
commit(0xfff1,0xbde3,1);assert not transfer()
scene=1;commit(0xfff1,0xbde3);assert not transfer();scene=0
u.mem_write(0x8080800c,be(64));commit(0xfff1,0xbde3)
first=transfer();assert first and len(allocations)==1
commit(0xbde3,0xbde3);assert transfer()==first and len(allocations)==1
u.mem_write(entry+0x44,bytes([1]));assert run(export(45),entry,output,1)==0 and not sounds
u.mem_write(entry+0x44,bytes([0]))
assert run(export(45),entry,output,1)==1 and struct.unpack('>f',bytes(u.mem_read(output,4)))[0]==0
assert sounds==[0x1839] and word(0x8080800c)==64
run(export(25),0,0,2) # no fabricated 65th actor, model-only transition pinned separately
values=[]
for i in range(15):
 run(export(17));run(export(45),entry,output,1)
 if transfer():values.append(struct.unpack('>f',bytes(u.mem_read(output,4)))[0])
assert all(a<b for a,b in zip(values,values[1:])) and not transfer() and not allocations
# Placement with a newly ready actor starts the original native APPEAR state.
commit(0xfff1,0xbde3)
u.mem_write(0x80808000,be(record));u.mem_write(record,bytes(84))
for off,value in ((4,101),(8,5),(12,1),(16,91),(20,actor),(44,4),(64,1),(68,1)):
 u.mem_write(record+off,be(value))
u.mem_write(record+28,struct.pack('>7H',0xbde3,10,20,0,2,1,1));u.mem_write(actor,be(91));u.mem_write(actor+0x3b4,be(8))
run(export(45),entry,output,1)
assert events==[0] and int.from_bytes(u.mem_read(actor+0x3f4,2),'big')==46
run(export(25),0,0,2);assert word(record+48)==1
u.mem_write(actor+0x3ac,be(1));run(export(17));assert not transfer()
# Pickup: original removal executes a full shrink while its reservation stays held.
u.mem_write(actor+0x370,struct.pack('>3f',1,1,1));commit(0xbde3,0xfff1)
assert events[-1]==5 and word(0x8080800c)==64
assert run(export(46),10,20)==0 and run(export(46),11,20)==1
run(export(25),0,0,2);assert word(record+48)==1
run(export(17));assert not deletions and word(0x8080800c)==64
for i in range(16):run(text+0x2bcc,actor)
assert deletions and all(v==0 for v in struct.unpack('>3f',bytes(u.mem_read(actor+0x370,12))))
assert word(0x8080800c)==64 # native request is not teardown completion
run(export(13),actor,0,0,0,0,0);assert word(0x8080800c)==63
run(export(17));assert not transfer() and not allocations
assert run(export(46),10,20)==1
u.mem_write(0x80808000,be(0));u.mem_write(0x8080800c,be(64))
# A model-only pickup queues one explicit draw at the old full-world anchor.
module,sections,fgtext=0x80930000,0x80930100,0x80f00000;ghosts=[]
u.mem_write(0x800030c8,be(module));u.mem_write(module,be(112));u.mem_write(module+0x10,be(sections))
u.mem_write(sections+8,be(fgtext|1));u.mem_write(sections+12,be(0x4384))
def ghost(cpu,pc,n,data):
 item,pos,scale=[cpu.reg_read(r.UC_PPC_REG_0+i) for i in (3,4,5)]
 ghosts.append((item,struct.unpack('>3f',bytes(cpu.mem_read(pos,12)))))
 cpu.reg_write(r.UC_PPC_REG_PC,cpu.reg_read(r.UC_PPC_REG_LR))
u.hook_add(UC_HOOK_CODE,ghost,begin=fgtext+0x2b2c,end=fgtext+0x2b2c)
commit(0xbde3,0xfff1);assert run(export(45),entry,output,1)==4 # suppress old static draw
run(export(17));assert ghosts==[(0xbde3,(336.,0.,656.))]
u.mem_write(entry+0x44,bytes([1]));assert run(export(45),entry,output,1)==2
assert 0<struct.unpack('>f',bytes(u.mem_read(output,4)))[0]<1
for i in range(14):run(export(17))
assert not transfer() and not allocations and word(0x8080800c)==64 and run(export(46),10,20)==1
print('PASS: packaged DOL task hook preserves native arguments/stack and observes committed changes only; rejected/indoor/upper-layer/duplicate guards; model-only placement at 64 reservations, native APPEAR dispatch after drop flight, pinned original 15-frame REMOVE shrink, reservation release only after destructor, transient cleanup (native service boundaries mocked)')
