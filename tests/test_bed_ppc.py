"""Run native setBedPos from the supplied REL; stub only outdoor ground sampling."""
from _paths import ROOT, SOURCE, QC
from pathlib import Path
import struct,sys
from unicorn import Uc,UC_ARCH_PPC,UC_MODE_PPC32,UC_MODE_BIG_ENDIAN,UC_HOOK_CODE
from unicorn import ppc_const as r
b=Path(sys.argv[1]).read_bytes();word=lambda a:struct.unpack_from('>I',b,a)[0]
assert word(0)==80
u=Uc(UC_ARCH_PPC,UC_MODE_PPC32|UC_MODE_BIG_ENDIAN);u.mem_map(0x80000000,0x1800000)
section_table=word(0x10);bases={i:0x80a00000+i*0x40000 for i in range(word(0xc))}
for i,base in bases.items():
 offset=word(section_table+i*8)&~3;size=word(section_table+i*8+4)
 if offset and size:u.mem_write(base,b[offset:offset+size])
for q in range(word(0x28),word(0x28)+word(0x2c),8):
 module,at=struct.unpack_from('>II',b,q);section=offset=0
 while at+8<=len(b):
  delta,kind,target,addend=struct.unpack_from('>HBBI',b,at);at+=8
  if kind==203:break
  if kind==202:section=target;offset=0;continue
  offset+=delta
  if section!=1 or not any(a<=offset<z for a,z in ((0xd4ec,0xd720),(0xe088,0xe268),(0xe3a4,0xe424),(0x1986c,0x19964),(0x19a64,0x19bbc))):continue
  if module not in (0,80):continue
  value=bases[target]+addend if module==80 else addend
  if kind==10:
   pc=bases[section]+offset;old=int.from_bytes(u.mem_read(pc,4),'big')
   u.mem_write(pc,struct.pack('>I',(old&0xfc000003)|((value-pc)&0x03fffffc)));continue
  if kind==6:value=(value+0x8000)>>16
  elif kind==4:value&=0xffff
  else:raise AssertionError(kind)
  u.mem_write(bases[section]+offset,struct.pack('>H',value&0xffff))
actor=0x80920000;calls=[]
def ground(cpu,pc,size,data):
 a,out,origin,yaw=[cpu.reg_read(r.UC_PPC_REG_0+i) for i in range(3,7)]
 assert a==actor
 position=list(struct.unpack('>3f',bytes(cpu.mem_read(origin,12))))
 distance=struct.unpack('>d',struct.pack('>Q',cpu.reg_read(r.UC_PPC_REG_FPR1)))[0]
 assert distance==32
 q=(yaw&0xffff)>>14
 position[0]+=(32 if q==1 else -32 if q==3 else 0)
 position[2]+=(32 if q==0 else -32 if q==2 else 0)
 cpu.mem_write(out,struct.pack('>3f',*position));calls.append(1)
 cpu.reg_write(r.UC_PPC_REG_PC,cpu.reg_read(r.UC_PPC_REG_LR))
address=bases[1]+0x248f4;u.hook_add(UC_HOOK_CODE,ground,begin=address,end=address)
for angle in range(4):
 bed_yaw=(angle+1)&3
 for double in (False,True):
  w=2 if double or not angle&1 else 1;h=2 if double or angle&1 else 1
  for q in range(4):
   if (q-bed_yaw)&1==0:continue
   side=2 if q==((bed_yaw+1)&3) else 1
   sx,sz=10+(w-1 if angle==0 else 0),20+(h-1 if angle==3 else 0)
   x=10*32+w*16 if bed_yaw&1 else sx*32+16
   z=sz*32+16 if bed_yaw&1 else 20*32+h*16
   target=(x-(32 if q==1 else -32 if q==3 else 0),28,z-(32 if q==0 else -32 if q==2 else 0))
   u.mem_write(actor+0x2068,struct.pack('>3f',*target));u.mem_write(actor+0x22c4,struct.pack('>H',q<<14));u.mem_write(actor+0x224c,struct.pack('>I',side))
   u.reg_write(r.UC_PPC_REG_1,0x817ff000);u.reg_write(r.UC_PPC_REG_MSR,0x2000);u.reg_write(r.UC_PPC_REG_3,actor);u.reg_write(r.UC_PPC_REG_LR,0x80923000)
   u.emu_start(bases[1]+0xd688,0x80923000,count=10000)
   assert struct.unpack('>3f',bytes(u.mem_read(actor+0x64,12)))==(x,28,z)
   assert int.from_bytes(u.mem_read(actor+0x7e,2),'big')==bed_yaw<<14
print('PASS: original PowerPC setBedPos, verified relocation constants, 16 single/double bed approaches across all rotations and both sides; outdoor ground callback mocked')

def local_player(cpu,pc,size,data):
 cpu.reg_write(r.UC_PPC_REG_3,0);cpu.reg_write(r.UC_PPC_REG_PC,cpu.reg_read(r.UC_PPC_REG_LR))
u.hook_add(UC_HOOK_CODE,local_player,begin=0x800dcf58,end=0x800dcf58)
u.mem_write(actor+0x2240,struct.pack('>I',0))
for yaw in range(4):
 for direction in (1,3):
  u.mem_write(actor+0x64,struct.pack('>3f',352,28,656));u.mem_write(actor+0x7e,struct.pack('>H',yaw<<14));u.mem_write(actor+0x2248,struct.pack('>I',direction))
  u.reg_write(r.UC_PPC_REG_1,0x817ff000);u.reg_write(r.UC_PPC_REG_MSR,0x2000);u.reg_write(r.UC_PPC_REG_3,actor);u.reg_write(r.UC_PPC_REG_LR,0x80923000)
  u.emu_start(bases[1]+0xe188,0x80923000,count=10000)
  q=(yaw+(1 if direction==1 else 3))&3
  assert struct.unpack('>3f',bytes(u.mem_read(actor+0x64,12)))==(352+(32 if q==1 else -32 if q==3 else 0),28,656+(32 if q==0 else -32 if q==2 else 0))
print('PASS: original PowerPC setBedRollPos commits exactly 32 units for both directions and all four rotations; local-player and ground callbacks mocked')

# Execute the real completion handlers. Animation/ground services are mocked;
# the decisions to leave a state, and the reverse-close initializer, are PPC.
states=[];animations=[];frame_requests=[];stopped=False
def service(cpu,pc,size,data):
 a,c,d,e=[cpu.reg_read(r.UC_PPC_REG_0+i) for i in (3,4,5,6)]
 result=0
 if pc==bases[1]+0x23de4:states.append(c)
 elif pc==bases[1]+0x24668:
  animations.append((c,d,e));cpu.mem_write(actor+0x2220,struct.pack('>I',c));result=1
 elif pc==0x802b0a08:result=int(stopped)
 elif pc==0x802b0994:
  assert a==actor+0x3c4
  frame_requests.append(struct.unpack('>d',struct.pack('>Q',cpu.reg_read(r.UC_PPC_REG_FPR1)))[0])
 elif pc in (0x802a99f8,0x802a9b40,0x802ab448,0x802b0ac8):pass
 else:raise AssertionError(hex(pc))
 cpu.reg_write(r.UC_PPC_REG_3,result);cpu.reg_write(r.UC_PPC_REG_PC,cpu.reg_read(r.UC_PPC_REG_LR))
for pc in (bases[1]+0x23de4,bases[1]+0x24668,0x802b0a08,0x802b0994,0x802a99f8,0x802a9b40,0x802ab448,0x802b0ac8):
 u.hook_add(UC_HOOK_CODE,service,begin=pc,end=pc)
def run_native(offset):
 u.reg_write(r.UC_PPC_REG_1,0x817ff000);u.reg_write(r.UC_PPC_REG_MSR,0x2000)
 u.reg_write(r.UC_PPC_REG_3,actor);u.reg_write(r.UC_PPC_REG_LR,0x80923000)
 u.emu_start(bases[1]+offset,0x80923000,count=10000)
for offset,next_state in ((0xd4ec,0x2e),(0xe088,0x2e),(0xe3a4,0x2e),(0x1986c,0x33),(0x19b3c,0)):
 u.mem_write(actor+0x2220,struct.pack('>I',0x37));states.clear();stopped=False
 for tick in range(12):run_native(offset)
 assert not states,(hex(offset),states)
 stopped=True;run_native(offset);assert states==[next_state],(hex(offset),states)
for category in range(3):
 u.mem_write(actor+0x2254,struct.pack('>I',category))
 # Original initChestClose text+19b10 loads mFrameMax at player+3ec.
 assert word((word(section_table+8)&~3)+0x19b10)==0xc03e03ec
 u.mem_write(actor+0x3ec,struct.pack('>f',41))
 run_native(0x19a64)
 assert animations[-1]==(0x74+category*2,3,0),animations[-1] # REVERSE_ONCE, no root flag
 assert frame_requests[-1]==40,frame_requests
print('PASS: original PPC bed entry/roll/rejection and storage-open/close completion handlers wait for animation stop; all three native storage close initializers select REVERSE_ONCE and start at the last frame (animation APIs mocked)')
