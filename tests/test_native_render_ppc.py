"""Execute the packaged outdoor model adapter, with native matrix/model calls stubbed."""
from _paths import ROOT, SOURCE, QC
from pathlib import Path
import struct, sys, xml.etree.ElementTree as ET
from unicorn import Uc,UC_ARCH_PPC,UC_MODE_PPC32,UC_MODE_BIG_ENDIAN,UC_HOOK_CODE
from unicorn import ppc_const as r
u=Uc(UC_ARCH_PPC,UC_MODE_PPC32|UC_MODE_BIG_ENDIAN)
u.mem_map(0x80000000,0x1800000)
package,dol=map(Path,sys.argv[1:])
image=bytearray(dol.read_bytes())
for part in ET.parse(next(package.glob('*.xml'))).findall('./patch/file'):
 data=(package/part.get('external')).read_bytes();off=int(part.get('offset'),0);image[off:off+len(data)]=data
for i in range(18):
 off,va,n=[struct.unpack_from('>I',image,b+i*4)[0] for b in (0,0x48,0x90)]
 if n:u.mem_write(va,bytes(image[off:off+n]))
be=lambda x:struct.pack('>I',x)
actor,record,bitm,explicit=0x80920000,0x80918000,0x80921000,0x80922000
u.mem_write(0x80808000,be(record));u.mem_write(record+20,be(actor))
u.mem_write(actor+0x3a0,be(bitm));u.mem_write(actor+0x64,struct.pack('>3f',2100,30,1800))
u.mem_write(actor+0x7e,struct.pack('>H',0x4000))
logical=bytes(u.mem_read(actor+0x64,12))
base=[0.,0.,1.,100.,-0.6,0.8,0.,-80.,-0.8,-0.6,0.,140.]
observed=[];curves=[];camera_available=True
entry_object=0x80925000;camera=0x80924000
original=0x8080d000+30*8

def call(cpu,pc,n,data):
 a,b,c=[cpu.reg_read(r.UC_PPC_REG_0+i) for i in range(3,6)]
 if pc==0x8000bf3c:
  assert b==actor+0x64 and c==actor+0x7e
  curves.append(1);cpu.mem_write(a,struct.pack('>12f',*base))
 elif pc==0x80162bf8:
  cpu.reg_write(r.UC_PPC_REG_3,camera if camera_available else 0)
  cpu.reg_write(r.UC_PPC_REG_PC,cpu.reg_read(r.UC_PPC_REG_LR));return
 elif pc==0x800829d4:
  cpu.mem_write(a,bytes(cpu.mem_read(b,12)))
 elif pc==0x8018a16c:
  point=cpu.reg_read(r.UC_PPC_REG_6);x,y,z=struct.unpack('>3f',bytes(cpu.mem_read(point,12)))
  assert a==camera
  cpu.mem_write(b,struct.pack('>f',0.5+(x-1024)/640));cpu.mem_write(c,struct.pack('>f',0.5+(z-528)/640))
 elif pc==0x802b7658:
  assert a==camera+0x254
  x,y,z,radius=struct.unpack('>4f',bytes(cpu.mem_read(b,16)))
  assert abs(radius-48)<0.001
  cpu.reg_write(r.UC_PPC_REG_3,int(x-radius<=1184 and x+radius>=864))
  cpu.reg_write(r.UC_PPC_REG_PC,cpu.reg_read(r.UC_PPC_REG_LR));return
 elif pc==0x802ad070:
  cpu.reg_write(r.UC_PPC_REG_3,actor if a==123 else 0)
  cpu.reg_write(r.UC_PPC_REG_PC,cpu.reg_read(r.UC_PPC_REG_LR));return
 else:
  assert a==actor
  observed.append((b,struct.unpack('>12f',bytes(cpu.mem_read(b,48))) if b else None))
 cpu.reg_write(r.UC_PPC_REG_3,1);cpu.reg_write(r.UC_PPC_REG_PC,cpu.reg_read(r.UC_PPC_REG_LR))
for pc in (0x8000bf3c,original,0x80162bf8,0x800829d4,0x8018a16c,0x802b7658,0x802ad070):u.hook_add(UC_HOOK_CODE,call,begin=pc,end=pc)
entry=0x80800240+int.from_bytes(u.mem_read(0x80800240+24+30*4,4),'big')
def run(matrix=0):
 u.reg_write(r.UC_PPC_REG_1,0x817ff000);u.reg_write(r.UC_PPC_REG_MSR,0x2000)
 for i,value in enumerate((actor,matrix,0,0,0,0),3):u.reg_write(r.UC_PPC_REG_0+i,value)
 u.reg_write(r.UC_PPC_REG_LR,0x80923000);u.emu_start(entry,0x80923000,count=10000)
for size in (0,1,2):
 u.mem_write(bitm+0x179,bytes([size<<4]));run()
 expected=base[:]
 if size==1:
  for row in (0,4,8):expected[row+3]+=expected[row]*16
 assert all(abs(a-b)<0.0001 for a,b in zip(observed[-1][1],expected))
 assert bytes(u.mem_read(actor+0x64,12))==logical
before=len(curves);run(explicit);assert len(curves)==before and observed[-1][0]==explicit
u.mem_write(0x80808000,be(0));run();assert len(curves)==before and observed[-1]==(0,None)
print('PASS: packaged native rendering adapter, curved matrix routing, 1x1/2x1/2x2 offsets, unchanged logical position, explicit-matrix and unowned/indoor passthrough')

# The new player callback BL stub passes its original mask to the native
# predicate when there is no active bed cache. No scene-wide spoofing.
scene_masks=[]
def scene_query(cpu,pc,n,data):
 scene_masks.append(cpu.reg_read(r.UC_PPC_REG_3))
 cpu.reg_write(r.UC_PPC_REG_3,7);cpu.reg_write(r.UC_PPC_REG_PC,cpu.reg_read(r.UC_PPC_REG_LR))
u.hook_add(UC_HOOK_CODE,scene_query,begin=0x801625d0,end=0x801625d0)
entry=0x80810000+int.from_bytes(u.mem_read(0x80810000+52,4),'big')
u.mem_write(0x80810000+12,be(0));u.reg_write(r.UC_PPC_REG_1,0x817ff000)
u.reg_write(r.UC_PPC_REG_3,16);u.reg_write(r.UC_PPC_REG_28,0x80931000)
u.reg_write(r.UC_PPC_REG_LR,0x80923000);u.emu_start(entry,0x80923000,count=10000)
assert scene_masks==[16] and u.reg_read(r.UC_PPC_REG_3)==7
assert u.reg_read(r.UC_PPC_REG_28)==0x80931000
print('PASS: packaged bed callback stub preserves caller register and native scene predicate fallback')

def exported(index,*args):
 entry=0x80800240+int.from_bytes(u.mem_read(0x80800240+24+index*4,4),'big')
 u.reg_write(r.UC_PPC_REG_1,0x817ff000);u.reg_write(r.UC_PPC_REG_MSR,0x2000)
 for i,value in enumerate(args,3):u.reg_write(r.UC_PPC_REG_0+i,value)
 u.reg_write(r.UC_PPC_REG_LR,0x80923000);u.emu_start(entry,0x80923000,count=10000)
 return u.reg_read(r.UC_PPC_REG_3)
u.mem_write(entry_object+0x34,struct.pack('>f',16))
for x in (1008,1040):
 u.mem_write(entry_object+0x14,struct.pack('>3f',x,0,528));assert exported(32,entry_object)==1
u.mem_write(entry_object+0x14,struct.pack('>3f',1500,0,528));assert exported(32,entry_object)==0
u.mem_write(entry_object+0x44,bytes([4]));assert exported(32,entry_object)==0
u.mem_write(entry_object+0x44,bytes([0]));camera_available=False;assert exported(32,entry_object)==1;camera_available=True
u.mem_write(0x80808000,be(record));u.mem_write(0x8080800c,be(64))
u.mem_write(record+12,be(1));u.mem_write(record+30,struct.pack('>2H',16,16));u.mem_write(record+48,be(1))
u.mem_write(entry_object+0x14,struct.pack('>3f',528,0,528));assert exported(32,entry_object)==1
u.mem_write(record+48,be(0));assert exported(32,entry_object)==0
u.mem_write(record+16,be(123));u.mem_write(actor+0x3b4,be(8))
assert exported(31,16,16,1)==1 and int.from_bytes(u.mem_read(record+68,4),'big')==1
u.mem_write(record+20,be(0));assert exported(31,16,16,2)==0
assert int.from_bytes(u.mem_read(record+68,4),'big')==1
assert int.from_bytes(u.mem_read(0x8080800c,4),'big')==64
print('PASS: packaged native frustum across acre boundaries and off-screen rejection, active-interaction pin, model readiness independent of 64 reservations, and exclusive native/model-only routing')

# Native interaction uses the secondary alwaysAc vtable, not the actor vtable.
switches=[];method=0x80926000;vtable=0x80927000
def switch_call(cpu,pc,n,data):
 args=tuple(cpu.reg_read(r.UC_PPC_REG_0+i) for i in (3,4,5))
 switches.append((pc,args));cpu.reg_write(r.UC_PPC_REG_3,7)
 cpu.reg_write(r.UC_PPC_REG_PC,cpu.reg_read(r.UC_PPC_REG_LR))
fallback=0x8080d000+15*8
for pc in (method,fallback,0x8080d000+37*8):u.hook_add(UC_HOOK_CODE,switch_call,begin=pc,end=pc)
u.mem_write(record+20,be(actor));u.mem_write(actor+0x158,be(vtable));u.mem_write(vtable+0x1c,be(method))
assert exported(15,actor,1,9,0,0,0)==7 and switches[-1]==(method,(actor+0x158,1,9))
assert exported(15,actor+4,1,9,0,0,0)==7 and switches[-1]==(fallback,(actor+4,1,9))
assert exported(37,actor,1,9,0,0,0)==7 and switches[-1]==(method,(actor+0x158,1,9))
assert exported(37,actor+4,1,9,0,0,0)==7 and switches[-1][0]==0x8080d000+37*8
u.mem_write(bitm+0x171,bytes([0x33]));u.mem_write(entry_object+0x14,struct.pack('>3f',1500,0,528))
u.mem_write(record+30,struct.pack('>2H',46,16))
assert exported(15,actor,1,9,0,0,0)==7 and int.from_bytes(u.mem_read(record+48,4),'big')==1
assert exported(32,entry_object)==1  # the firing cannon stays admitted off screen
assert exported(37,actor,0,9,0,0,0)==7 and int.from_bytes(u.mem_read(record+48,4),'big')==0
assert exported(32,entry_object)==0  # native animation-end OFF releases the pin
u.mem_write(bitm+0x171,bytes([0]))
u.mem_write(record+30,struct.pack('>2H',16,16))
u.mem_write(record+44,be(4));u.mem_write(actor+0x3b4,be(8))
assert exported(18,16,16,1)==1 and int.from_bytes(u.mem_read(actor+0x3b4,4),'big')==8
assert exported(18,16,16,0)==1 and int.from_bytes(u.mem_read(actor+0x3b4,4),'big')==0x48
u.mem_write(record+44,be(1));u.mem_write(0x8080802c,be(100))
assert exported(18,16,16,0)==1 and int.from_bytes(u.mem_read(record+72,4),'big')==220
assert exported(18,17,16,0)==0
u.mem_write(record+44,be(4));u.mem_write(record+76,be(0x25000000));u.mem_write(actor+0x409,bytes([1]))
assert exported(18,16,16,0)==7 and switches[-1]==(method,(actor+0x158,0,255))
u.mem_write(actor+0x409,bytes([0]))
assert exported(18,16,16,0)==7 and switches[-1]==(method,(actor+0x158,1,255))
u.mem_write(record+76,be(0))

print('PASS: packaged native secondary-vtable switch ABI, indoor passthrough, cannon ON/OFF actor pin across off-screen culling, side-effect-free interaction probe, active tap and deferred model-only tap')

# Town local MEM2 may be full: native child heaps can use free root MEM2,
# preserving headroom and avoiding the MEM1 game heap.
bank,entries,slot=0x80928000,0x80928100,0x80928200
local_heap,root_heap=0x9014f998,0x9014f900
capacity={local_heap:300000,root_heap:3000000};parents=[]
def heap_call(cpu,pc,n,data):
 a,b,c,d,e=[cpu.reg_read(r.UC_PPC_REG_0+i) for i in range(3,8)]
 if pc==0x802adea8:assert (a,b)==(0x8400,32);result=0x8500
 elif pc in (0x80440230,0x80440238):result=capacity[a]
 else:
  assert a==0x8400 and d==32 and e==0;parents.append(b);result=0x8092c000
 cpu.reg_write(r.UC_PPC_REG_3,result);cpu.reg_write(r.UC_PPC_REG_PC,cpu.reg_read(r.UC_PPC_REG_LR))
for pc in (0x802adea8,0x80440230,0x80440238,0x802add18):u.hook_add(UC_HOOK_CODE,heap_call,begin=pc,end=pc)
u.mem_write(0x80808038,be(bank));u.mem_write(0x8074e888,be(root_heap))
u.mem_write(bank,struct.pack('>6I',0,local_heap,1,entries,0,0))
def allocate_heap():
 u.mem_write(slot,bytes.fromhex('ffff'));u.mem_write(entries,bytes(8))
 return exported(23,bank,slot,0,0,0,0)
assert allocate_heap()==0x8092c000 and parents[-1]==root_heap
capacity[local_heap]=1000000;assert allocate_heap()==0x8092c000 and parents[-1]==local_heap
capacity[local_heap]=capacity[root_heap]=300000;before=len(parents)
assert allocate_heap()==0 and len(parents)==before
print('PASS: native child heap uses preferred local MEM2 or guarded root MEM2 fallback, refuses low-memory allocation and never uses MEM1 game heap')

u.mem_write(record+20,be(actor));u.mem_write(record+44,be(4));u.mem_write(bitm+0x171,bytes([0x16]));u.mem_write(record+76,be(0x16000000))
assert exported(18,16,16,1)==0 # storage keeps its existing menu adapter
assert exported(38,16,16,1)==7 and switches[-1]==(method,(actor+0x158,1,0xff))
assert exported(38,16,16,3)==7 and switches[-1]==(method,(actor+0x158,3,0xff))
u.mem_write(record+20,be(0));u.mem_write(record+44,be(1))
assert exported(38,16,16,1)==1 and int.from_bytes(u.mem_read(record+80,4),'big')==2
assert exported(38,16,16,3)==1 and int.from_bytes(u.mem_read(record+80,4),'big')==4
print('PASS: cannon/internal switch entry and original indoor fallback; storage menu isolation, native opening/closing dispatch and deferred action replacement')

# Execute the real streaming scheduler with one stalled gyroid model and one
# ready torch. Mock actor construction, retaining the real sort/selection loop.
record2=record+128;fg=0x8092d000;fgentries=[0x8092d100,0x8092d200];player=0x8092e000
u.mem_write(record,bytes(84));u.mem_write(record2,bytes(84));u.mem_write(0x80808000,be(record))
u.mem_write(record,be(record2));u.mem_write(0x80808028,be(1));u.mem_write(0x8080802c,be(100));u.mem_write(0x80808040,be(0))
u.mem_write(fg+0x18,struct.pack('>2H',2,0));u.mem_write(player+0x64,struct.pack('>3f',1040,0,528))
for i,(rp,ep,item) in enumerate(zip((record,record2),fgentries,(0xb57f,0xbb9f))):
 u.mem_write(rp+12,be(1));u.mem_write(rp+24,be(100));u.mem_write(rp+28,struct.pack('>7H',item,31+i,16,0,0,1,1));u.mem_write(rp+44,be(1));u.mem_write(rp+68,be(i))
 u.mem_write(ep+0x14,struct.pack('>3f',1008+i*32,0,528));u.mem_write(ep+0x34,struct.pack('>f',16));u.mem_write(ep+0x4a,struct.pack('>H',item))
u.mem_write(bitm+0x166,bytes([3]));considered=[];constructed=[]
consider=0x80800240+int.from_bytes(u.mem_read(0x80800240+24+16*4,4),'big')
def schedule_call(cpu,pc,n,data):
 a,b,c=[cpu.reg_read(r.UC_PPC_REG_0+i) for i in (3,4,5)]
 if pc==0x8022a3f0:result=fgentries[0] if not b else fgentries[1] if b==fgentries[0] else 0
 elif pc==0x800fbc7c:result=player
 elif pc==0x800c24cc:result=0x8092f000
 elif pc==0x800c27e0:result=bitm
 else:
  rp=record if b==31 else record2
  if not int.from_bytes(u.mem_read(0x8080804c,4),'big'):
   considered.append(a)
   if int.from_bytes(u.mem_read(rp+68,4),'big'):constructed.append(a)
  result=1
 cpu.reg_write(r.UC_PPC_REG_3,result);cpu.reg_write(r.UC_PPC_REG_PC,cpu.reg_read(r.UC_PPC_REG_LR))
for pc in (0x8022a3f0,0x800fbc7c,0x800c24cc,0x800c27e0,consider):u.hook_add(UC_HOOK_CODE,schedule_call,begin=pc,end=pc)
exported(28,fg)
assert set(considered)=={0xb57f,0xbb9f} and constructed==[0xbb9f],(considered,constructed)
print('PASS: packaged scheduler admits the ready torch while a visible gyroid model is stalled; no global model-readiness deadlock')

# Run original demo ID setter/getter: identical local coordinates in separate
# town acres/layers retain distinct IDs in the native profile namespace.
u.mem_write(actor+8,struct.pack('>H',0x44));demo_ids=set()
for z in range(16,96,16):
 for x in range(16,96,16):
  for layer in (0,1):
   key=(z<<7)|x|(layer<<14)
   for pc,args in ((0x80081a68,(actor,key)),(0x80081a60,(actor,))):
    u.reg_write(r.UC_PPC_REG_1,0x817ff000);u.reg_write(r.UC_PPC_REG_LR,0x80923000)
    for i,v in enumerate(args,3):u.reg_write(r.UC_PPC_REG_0+i,v)
    u.emu_start(pc,0x80923000,count=1000)
   value=u.reg_read(r.UC_PPC_REG_3);assert value==(0x44<<16)|key and value not in demo_ids;demo_ids.add(value)
print('PASS: original native demo ID setter/getter preserves profile namespace and distinct full-world IDs across 25 acres and two layers')

# Actual DOL canOpenTab executes normally outside furniture ownership. Only
# its dependencies are mocked; this checks both branches of the packaged hook.
tab_calls=[];can_move=1
def tab_service(cpu,pc,n,data):
 tab_calls.append(pc)
 result=1 if pc==0x80162548 else can_move if pc==0x800fca28 else 0
 cpu.reg_write(r.UC_PPC_REG_3,result);cpu.reg_write(r.UC_PPC_REG_PC,cpu.reg_read(r.UC_PPC_REG_LR))
for pc in (0x80162548,0x80162594,0x8018f438,0x800ffca8,0x800ffac0,0x800ffbe4,0x800ffc38,0x800ffb18,0x800fca28):
 u.hook_add(UC_HOOK_CODE,tab_service,begin=pc,end=pc)
for owner,movement,expected in ((1,1,0),(0,1,1),(0,0,0)):
 u.mem_write(0x807ff8f0,be(owner));can_move=movement;tab_calls.clear()
 u.reg_write(r.UC_PPC_REG_1,0x817ff000);u.reg_write(r.UC_PPC_REG_LR,0x80923000)
 u.emu_start(0x8017faf4,0x80923000,count=10000)
 assert u.reg_read(r.UC_PPC_REG_3)==expected
 assert bool(tab_calls)==(not owner)
 assert u.reg_read(r.UC_PPC_REG_1)==0x817ff000
print('PASS: packaged menu ownership guard prevents UI tab reopening; original canOpenTab and native movement restriction remain active outside ownership')

# The new BED_WAIT PMF wrapper must preserve the actor argument and delegate
# to the original handler for an indoor/unowned player (no model cache).
module,section_table,text=0x80d00000,0x80d01000,0x80a40000
u.mem_write(0x800030c8,be(module));u.mem_write(module,be(80));u.mem_write(module+4,be(0))
u.mem_write(module+0x10,be(section_table));u.mem_write(section_table+8,be(text));u.mem_write(section_table+12,be(0x2de00))
u.mem_write(0x80810000+12,be(0));bed_wait_calls=[]
def original_wait(cpu,pc,n,data):
 bed_wait_calls.append(cpu.reg_read(r.UC_PPC_REG_3));cpu.reg_write(r.UC_PPC_REG_PC,cpu.reg_read(r.UC_PPC_REG_LR))
u.hook_add(UC_HOOK_CODE,original_wait,begin=text+0xdc64,end=text+0xdc64)
u.reg_write(r.UC_PPC_REG_1,0x817ff000);u.reg_write(r.UC_PPC_REG_3,actor);u.reg_write(r.UC_PPC_REG_LR,0x80923000)
entry=0x80810000+int.from_bytes(u.mem_read(0x80810000+56,4),'big');u.emu_start(entry,0x80923000,count=10000)
assert bed_wait_calls==[actor] and u.reg_read(r.UC_PPC_REG_1)==0x817ff000
print('PASS: packaged native BED_WAIT member wrapper and original indoor/unowned fallback, unchanged player argument and stack')
