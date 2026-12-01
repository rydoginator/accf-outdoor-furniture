"""Run packaged center-priority scheduling and teardown at 64 reservations."""
from _paths import ROOT, SOURCE, QC
from pathlib import Path
import struct,sys,xml.etree.ElementTree as E
from unicorn import Uc,UC_ARCH_PPC,UC_MODE_PPC32,UC_MODE_BIG_ENDIAN,UC_HOOK_CODE
from unicorn import ppc_const as r
package,dol=map(Path,sys.argv[1:]);u=Uc(UC_ARCH_PPC,UC_MODE_PPC32|UC_MODE_BIG_ENDIAN);u.mem_map(0x80000000,0x1800000)
image=bytearray(dol.read_bytes())
for f in E.parse(next(package.glob('*.xml'))).findall('./patch/file'):
 b=(package/f.get('external')).read_bytes();off=int(f.get('offset'),0);image[off:off+len(b)]=b
for i in range(18):
 off,va,n=[struct.unpack_from('>I',image,b+i*4)[0] for b in (0,0x48,0x90)]
 if n:u.mem_write(va,bytes(image[off:off+n]))
be=lambda n:struct.pack('>I',n&0xffffffff)
word=lambda p:int.from_bytes(u.mem_read(p,4),'big')
export=lambda i:0x80800240+word(0x80800240+24+i*4)
fg,player,camera,bank,bitm,manager=0x80900000,0x80901000,0x80904000,0x80905000,0x80906000,0x80907000
records=[0x80910000+i*128 for i in range(65)];entries=[0x80920000+i*160 for i in range(65)];actors=[0x80a00000+i*0x1000 for i in range(65)]
deleted=[];created=[];projected=[];center=(1024.,528.);invalid_projection=False
u.mem_write(0x80808000,be(records[0]));u.mem_write(0x8080800c,be(64));u.mem_write(0x80808010,be(64))
for off,value in ((24,manager),(28,999),(32,0x80f00000),(40,1),(44,100),(56,bank)):
 u.mem_write(0x80808000+off,be(value))
u.mem_write(manager+0xa,bytes([1]));u.mem_write(fg+0x18,struct.pack('>2H',65,0));u.mem_write(player+0x64,struct.pack('>3f',5000,0,5000))
for i,(p,e,a) in enumerate(zip(records,entries,actors)):
 x,z=(38+i%8,16+i//8) if i<64 else (31,16)
 item=0xb503+i*4 if i<64 else 0xbb9f
 values=(records[i+1] if i<64 else 0,i+1,i+1,1,i+1 if i<64 else 0,a if i<64 else 0,100)
 u.mem_write(p,struct.pack('>7I8H10I',*values,item,x,z,0,0,1,1,0,4 if i<64 else 1,0,0,0,1,0,1,0,0,0))
 u.mem_write(a,be(i+1));u.mem_write(a+0x3b4,be(8));u.mem_write(e+0x14,struct.pack('>3f',x*32+16,0,z*32+16));u.mem_write(e+0x34,struct.pack('>f',16));u.mem_write(e+0x4a,struct.pack('>H',item))
# The new furniture is at screen center; old gyroids are all near the edge.
center=(31*32+16.,16*32+16.)
def service(cpu,pc,n,data):
 a,b,c,d=[cpu.reg_read(r.UC_PPC_REG_0+i) for i in (3,4,5,6)];result=1
 if pc==0x80162548:result=0
 elif pc==0x800fbc7c:result=player
 elif pc==0x80162bf8:result=camera
 elif pc==0x8022a3f0:result=entries[0] if not b else entries[entries.index(b)+1] if entries.index(b)<64 else 0
 elif pc in (0x800c24cc,0x800c2b34):result=bank
 elif pc==0x800c27e0:
  item=int.from_bytes(cpu.mem_read(b,2),'big');cpu.mem_write(bitm+0x166,bytes([3 if item==0xbb9c else 12]));cpu.mem_write(bitm+0x171,bytes([1 if item==0xbb9c else 0x25]));cpu.mem_write(bitm+0x188,bytes([0]));result=bitm
 elif pc==0x800c303c:result=(int.from_bytes(cpu.mem_read(b,2),'big')-0xb500)//4
 elif pc==0x800829d4:cpu.mem_write(a,bytes(cpu.mem_read(b,12)))
 elif pc==0x8018a16c:
  x,y,z=struct.unpack('>3f',bytes(cpu.mem_read(d,12)));assert a==camera;projected.append((x,z))
  cpu.mem_write(b,struct.pack('>f',float('nan') if invalid_projection else .5+(x-center[0])/640));cpu.mem_write(c,struct.pack('>f',.5+(z-center[1])/640))
 elif pc==0x802b7658:result=1
 elif pc==0x802ad070:result=manager if a==999 else actors[a-1] if 1<=a<=65 else 0
 elif pc==0x802ac8d8:deleted.append(a)
 elif pc==0x80f05980:result=1
 elif pc==export(23):cpu.mem_write(b,bytes(2));result=0x80940000
 elif pc==0x800c1ca8:result=0x22
 elif pc==0x8000be34:
  assert word(0x8080800c)<=64
  created.append(a);result=actors[64]
 elif pc==0x8080d000+13*8:result=1 # native destructor completes now
 else:raise AssertionError(hex(pc))
 cpu.reg_write(r.UC_PPC_REG_3,result);cpu.reg_write(r.UC_PPC_REG_PC,cpu.reg_read(r.UC_PPC_REG_LR))
for pc in (0x80162548,0x800fbc7c,0x80162bf8,0x8022a3f0,0x800c24cc,0x800c2b34,0x800c27e0,0x800c303c,0x800829d4,0x8018a16c,0x802b7658,0x802ad070,0x802ac8d8,0x80f05980,export(23),0x800c1ca8,0x8000be34,0x8080d000+13*8):
 u.hook_add(UC_HOOK_CODE,service,begin=pc,end=pc)
def call(index,*args):
 u.reg_write(r.UC_PPC_REG_1,0x817ff000);u.reg_write(r.UC_PPC_REG_MSR,0x2000);u.reg_write(r.UC_PPC_REG_LR,0x80903000)
 for i,v in enumerate(args,3):u.reg_write(r.UC_PPC_REG_0+i,v)
 u.emu_start(export(index),0x80903000,count=1000000);assert u.reg_read(r.UC_PPC_REG_1)==0x817ff000
 return u.reg_read(r.UC_PPC_REG_3)
assert call(41,entries[64])<call(41,entries[0])
# Contact takes precedence even when an unrelated gyroid is nearer screen center.
u.mem_write(player+0x64,struct.pack('>3f',center[0]-28,0,center[1]));center_old=center;center=(38*32+16.,16*32+16.)
assert call(41,entries[64])<call(41,entries[0]);center=center_old
u.mem_write(player+0x64,struct.pack('>3f',5000,0,5000));invalid_projection=True
assert call(41,entries[64])>0x100000;invalid_projection=False
assert call(28,fg)==64
assert word(records[64]+64)==1 and len(deleted)==1 and not created
assert word(0x8080800c)==64 and word(0x80808010)==64 # deleting still consumes capacity
loser=actors.index(deleted[0]);assert loser<64 and word(records[loser]+44)==5
call(13,actors[loser],0,0,0,0,0);assert word(0x8080800c)==63
u.mem_write(0x8080802c,be(115));assert call(28,fg)==64
assert created==[0x22] and word(records[64]+44)==3 and word(0x8080800c)==64 and word(0x80808010)==64
# A lower-priority model unload protects pins/requests and waits for actor deletion.
victim=records[0];item=int.from_bytes(u.mem_read(victim+28,2),'big')&~3
u.mem_write(victim+48,be(1));assert call(42,item,0)==0
u.mem_write(victim+48,be(0));u.mem_write(victim+72,be(200));assert call(42,item,0)==0
u.mem_write(victim+72,be(0));assert call(42,item,0)==1
assert call(42,item,1)==1 and word(victim+68)==0 and word(victim+44)==5 and word(0x8080800c)==64
u.mem_write(victim+76,be(0x33000000));u.mem_write(actors[0]+0x409,bytes([1]));call(25,0,0,2)
assert word(victim+48)==1 and call(42,item,0)==0
print('PASS: packaged native camera projection priority, contact boost, invalid-projection fallback, 64 gyroids yield to center furniture, deleting reservations remain counted, admission after teardown, model invalidation, interaction/request pins and cannon-flight preservation (native services mocked)')
