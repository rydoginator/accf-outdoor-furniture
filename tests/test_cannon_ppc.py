"""Execute original cannon executeOn with the packaged call-site adapter.
Native model/animation and terrain APIs are mocked; lifetime control is original PPC.
"""
from _paths import ROOT, SOURCE, QC
from pathlib import Path
import struct,sys,xml.etree.ElementTree as E
from unicorn import Uc,UC_ARCH_PPC,UC_MODE_PPC32,UC_MODE_BIG_ENDIAN,UC_HOOK_CODE
from unicorn import ppc_const as r
package,dol,rel=map(Path,sys.argv[1:]);u=Uc(UC_ARCH_PPC,UC_MODE_PPC32|UC_MODE_BIG_ENDIAN);u.mem_map(0x80000000,0x1800000)
image=bytearray(dol.read_bytes())
for part in E.parse(next(package.glob('*.xml'))).findall('./patch/file'):
 data=(package/part.get('external')).read_bytes();off=int(part.get('offset'),0);image[off:off+len(data)]=data
for i in range(18):
 off,va,n=[struct.unpack_from('>I',image,b+i*4)[0] for b in (0,0x48,0x90)]
 if n:u.mem_write(va,bytes(image[off:off+n]))
be=lambda v:struct.pack('>I',v)
word=lambda a:int.from_bytes(u.mem_read(a,4),'big')
b=rel.read_bytes();v=lambda a:struct.unpack_from('>I',b,a)[0];assert v(0)==16
bases={i:0x80a00000+i*0x40000 for i in range(v(0xc))};table=v(0x10)
for i,base in bases.items():
 off=v(table+i*8)&~3;n=v(table+i*8+4)
 if off and n:u.mem_write(base,b[off:off+n])
ftr=0x80d80000
for q in range(v(0x28),v(0x28)+v(0x2c),8):
 module,p=struct.unpack_from('>II',b,q);section=offset=0
 while p+8<=len(b):
  delta,kind,target,addend=struct.unpack_from('>HBBI',b,p);p+=8
  if kind==203:break
  if kind==202:section=target;offset=0;continue
  offset+=delta
  if section!=1 or not 0xd0f0<=offset<0xd1fc:continue
  value=addend if module==0 else ftr+addend if module==15 else bases[target]+addend
  pc=bases[1]+offset
  if kind==10:u.mem_write(pc,be((word(pc)&0xfc000003)|((value-pc)&0x03fffffc)))
  elif kind in (4,6):u.mem_write(pc,struct.pack('>H',((value+0x8000)>>16 if kind==6 else value)&0xffff))
  else:raise AssertionError(kind)
actor,record=0x80920000,0x80918000
u.mem_write(0x80808000,be(record));u.mem_write(record+20,be(actor))
finished=False;off_events=[];terrain_calls=[];trajectory=(2300.,12.,2800.)
def native(cpu,pc,n,data):
 a,c,d=[cpu.reg_read(r.UC_PPC_REG_0+i) for i in (3,4,5)];result=1
 if pc==0x802af358:result=0x80930000
 elif pc==0x802aeb88:result=77
 elif pc==0x802aed54:pass
 elif pc==0x802af0d4:assert c==77;cpu.mem_write(d,bytes(48))
 elif pc==0x803911a4:cpu.mem_write(d,struct.pack('>3f',*trajectory))
 elif pc==0x8006cc64:
  x,y,z=struct.unpack('>3f',bytes(cpu.mem_read(d,12)));cpu.mem_write(a,be(int(x)//32));cpu.mem_write(c,be(int(z)//32))
 elif pc==0x80073158:terrain_calls.append((a,c));result=0
 elif pc==0x800a9a28:off_events.append((a,c));assert c==0
 elif pc==ftr+0x1a44:assert c==31;result=int(finished)
 else:raise AssertionError(hex(pc))
 cpu.reg_write(r.UC_PPC_REG_3,result);cpu.reg_write(r.UC_PPC_REG_PC,cpu.reg_read(r.UC_PPC_REG_LR))
for pc in (0x802af358,0x802aeb88,0x802aed54,0x802af0d4,0x803911a4,0x8006cc64,0x80073158,0x800a9a28,ftr+0x1a44):u.hook_add(UC_HOOK_CODE,native,begin=pc,end=pc)
def run(a=actor):
 u.reg_write(r.UC_PPC_REG_1,0x817ff000);u.reg_write(r.UC_PPC_REG_MSR,0x2000);u.reg_write(r.UC_PPC_REG_3,a);u.reg_write(r.UC_PPC_REG_LR,0x80933000);u.emu_start(bases[1]+0xd0f0,0x80933000,count=100000)
# Original class immediately resets when town terrain rejects item placement.
run();assert off_events==[(actor,0)] and len(terrain_calls)==1
off_events.clear();terrain_calls.clear()
# Same BL patch as bridge_call_patch, using the actual packaged r30 assembly stub.
pc=bases[1]+0xd18c;stub=0x80800240+word(0x80800240+24+39*4);u.mem_write(pc,be(0x48000001|((stub-pc)&0x03fffffc)))
u.ctl_remove_cache(bases[1]+0xd0f0,bases[1]+0xd1fc)
for frame in range(90):
 trajectory=(2300.,12.,2800.+frame*32);run()
assert not off_events and not terrain_calls,(off_events[:2],terrain_calls[:2],hex(stub))
finished=True;run();assert off_events==[(actor,0)]
finished=False;off_events.clear();run(actor+0x1000)
assert off_events==[(actor+0x1000,0)] and len(terrain_calls)==1
print('PASS: original cannon executeOn, packaged r30 ownership bridge, sustained flight over placement-blocked town terrain, native animation-end reset, original unowned/indoor boundary behavior')
