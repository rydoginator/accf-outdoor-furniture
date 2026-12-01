"""Execute packaged placement menus and design transactions; native services mocked."""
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
word=lambda p:int.from_bytes(u.mem_read(p,4),'big')
module,table,text=0x80d00000,0x80d01000,0x80a40000
fgmodule,fgtable,fgtext=0x80d02000,0x80d03000,0x80b00000
menu=0x80d10000;select=menu+0x3cb4;bank=0x80e00000
scene=0;kind=3;player=0;order=0;alone=1;request=9
words=[];indices=[];placements=[];errors=[];waits=[];original=[]
def module_setup(identity,size):
 u.mem_write(0x800030c8,be(module));u.mem_write(module,be(identity));u.mem_write(module+4,be(fgmodule));u.mem_write(module+0x10,be(table))
 u.mem_write(table+8,be(text));u.mem_write(table+12,be(size))
 u.mem_write(fgmodule,be(111));u.mem_write(fgmodule+4,be(0));u.mem_write(fgmodule+0x10,be(fgtable));u.mem_write(fgtable+8,be(fgtext));u.mem_write(fgtable+12,be(0xc08c))
def native(cpu,pc,n,data):
 a,b,c=[cpu.reg_read(r.UC_PPC_REG_0+i) for i in (3,4,5)];result=1
 if pc==0x80162548:result=scene
 elif pc==0x800a658c:result=kind
 elif pc==0x801590f0:words.append(a)
 elif pc==0x80168fa4:result=alone
 elif pc==0x801017b8:result=player
 elif pc==text+0x1bd4:assert a==menu and b==order;result=order
 elif pc==0x800c24cc:result=bank
 elif pc==0x800c2998:
  assert a==bank;indices.append(b);result=0x9000+((b+0x10b)<<2)
 elif pc==0x800dcf58:result=0
 elif pc==fgtext+0xa788:placements.append((a,b,c));result=request
 elif pc==text+0x3594:waits.append(a)
 elif pc==text+0x362c:errors.append((a,b,c))
 elif pc==text+0x2548:
  original.append((a,b));cpu.reg_write(r.UC_PPC_REG_1,cpu.reg_read(r.UC_PPC_REG_1)+32)
 else:raise AssertionError(hex(pc))
 cpu.reg_write(r.UC_PPC_REG_3,result&0xffffffff);cpu.reg_write(r.UC_PPC_REG_PC,cpu.reg_read(r.UC_PPC_REG_LR))
for pc in (0x80162548,0x800a658c,0x801590f0,0x80168fa4,0x801017b8,text+0x1bd4,0x800c24cc,0x800c2998,0x800dcf58,fgtext+0xa788,text+0x3594,text+0x362c,text+0x2548):
 u.hook_add(UC_HOOK_CODE,native,begin=pc,end=pc)
def call(pc,*args):
 u.reg_write(r.UC_PPC_REG_1,0x817ff000);u.reg_write(r.UC_PPC_REG_MSR,0x2000);u.reg_write(r.UC_PPC_REG_LR,0x80923000)
 for i,v in enumerate(args,3):u.reg_write(r.UC_PPC_REG_0+i,v)
 u.emu_start(pc,0x80923000,count=10000);assert u.reg_read(r.UC_PPC_REG_1)==0x817ff000
option=0x80810000+word(0x80810000+60)
module_setup(150,0x563c)
u.mem_write(select+0x13e0,struct.pack('>H',0x9964))
for kind in (3,4,5,6,7,8,11,12,13,17,18,19,20,21,23,24,31,52,56,57,76,78):
 for answer in ((13,32) if kind in (7,8) else (2,)):
  u.mem_write(select+0x930,be(1));u.mem_write(select+0x2f8,struct.pack('>H',answer));words.clear()
  call(option,select,answer,text+0x4000)
  assert word(select+0x930)==2 and words==[select+0x478]
  assert int.from_bytes(u.mem_read(select+0x438,2),'big')==0x23
  assert int.from_bytes(u.mem_read(select+0x2f8,2),'big')==answer
  call(option,select,answer,text+0x4000);assert word(select+0x930)==2 and len(words)==1
for kind,answer,offset in ((7,16,0x4000),(9,2,0x4000),(3,2,0x3000)):
 u.mem_write(select+0x930,be(1));call(option,select,answer,text+offset);assert word(select+0x930)==1
kind=7;scene=1;u.mem_write(select+0x930,be(1));call(option,select,13,text+0x4000);assert word(select+0x930)==1;scene=0
# Execute the actual DOL hook to its original epilogue, checking the caller
# stack offset and nonvolatile this/answer registers used by the old hook.
u.mem_write(select+0x930,be(1));stack=0x817fe000;caller=text+0x4000
u.mem_write(stack+0x114,be(caller));u.reg_write(r.UC_PPC_REG_1,stack);u.reg_write(r.UC_PPC_REG_28,select);u.reg_write(r.UC_PPC_REG_29,13)
u.reg_write(r.UC_PPC_REG_LR,0x80923000);u.emu_start(0x8015e498,0x8015e49c,count=10000)
assert word(select+0x930)==2 and u.reg_read(r.UC_PPC_REG_0)==caller and u.reg_read(r.UC_PPC_REG_1)==stack
assert u.reg_read(r.UC_PPC_REG_28)==select and u.reg_read(r.UC_PPC_REG_29)==13
print('PASS: packaged Drop-independent fish/bug menu entry, wearable/art/flower/umbrella display kinds, original answer retention, duplicate/present/indoor/unrelated-menu guards and actual DOL hook ABI')

module_setup(134,0x3bac);select=menu+0x484;u.mem_write(text+0x2544,be(0x9421ffe0))
u.mem_write(select+0x930,be(2));call(option,select,7,text+0x299c)
assert word(select+0x930)==3 and word(select+0x960)&4
assert int.from_bytes(u.mem_read(select+0x578,2),'big')==5
target=text+0x2544;delta=word(target)&0x3fffffc;delta=delta-0x4000000 if delta&0x2000000 else delta
assert target+delta==0x80810000+word(0x80810000+64)
for category,index in ((0,0x235),(1,0x215),(2,0x255),(3,0x275)):
 for player in range(4):
  for order in (0,7):
   u.mem_write(menu+0x17dc,be(8+order));call(target,menu,category)
   assert indices[-1]==index+player*8+order
   assert placements[-1]==(0,0x10,(0x9000+((indices[-1]+0x10b)<<2))|3)
   assert word(menu+0x1ee0)==9 and bytes(u.mem_read(menu+0x68,1))==bytes([19]) and waits[-1]==menu
request=-1;call(target,menu,0);assert errors[-1]==(menu,0x8c,1)
alone=0;before=len(placements);call(target,menu,0);assert len(placements)==before and errors[-1]==(menu,0x130,0)
scene=1;call(target,menu,2);assert original==[(menu,2)]
print('PASS: packaged design submenu and original indoor trampoline; all four display forms, four player owners, first/last design order, marked foreground transaction, request polling, safe failure and native company restriction')
