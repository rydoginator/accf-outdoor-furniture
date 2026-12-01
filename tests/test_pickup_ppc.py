"""Execute native Y input, indoor targeting geometry and the scoped bubble hook.
Inventory requests, world collision and renderer/UI APIs are mocked boundaries.
"""
from _paths import ROOT, SOURCE, QC
from pathlib import Path
import os,re,shutil,struct,subprocess,sys,tempfile,xml.etree.ElementTree as E
from unicorn import Uc,UC_ARCH_PPC,UC_MODE_PPC32,UC_MODE_BIG_ENDIAN,UC_HOOK_CODE
from unicorn import ppc_const as r
package,dol,rels=map(Path,sys.argv[1:]);u=Uc(UC_ARCH_PPC,UC_MODE_PPC32|UC_MODE_BIG_ENDIAN);u.mem_map(0x80000000,0x1800000)
image=bytearray(dol.read_bytes())
for part in E.parse(next(package.glob('*.xml'))).findall('./patch/file'):
 b=(package/part.get('external')).read_bytes();off=int(part.get('offset'),0);image[off:off+len(b)]=b
for i in range(18):
 off,va,n=[struct.unpack_from('>I',image,b+i*4)[0] for b in (0,0x48,0x90)]
 if n:u.mem_write(va,bytes(image[off:off+n]))
be=lambda n:struct.pack('>I',n&0xffffffff)
word=lambda p:int.from_bytes(u.mem_read(p,4),'big')
model=0x80810000;export=lambda i:0x80800240+word(0x80800240+24+i*4)
def load(name,start,ident,ranges):
 b=(rels/name).read_bytes();v=lambda p:struct.unpack_from('>I',b,p)[0];table=v(0x10)
 bases={i:start+i*0x40000 for i in range(v(0xc))}
 for i,base in bases.items():
  off=v(table+i*8)&~3;n=v(table+i*8+4)
  if off and n:u.mem_write(base,b[off:off+n])
 for q in range(v(0x28),v(0x28)+v(0x2c),8):
  module,p=struct.unpack_from('>II',b,q);section=offset=0
  while p+8<=len(b):
   delta,kind,target,addend=struct.unpack_from('>HBBI',b,p);p+=8
   if kind==203:break
   if kind==202:section=target;offset=0;continue
   offset+=delta
   if section!=1 or not any(a<=offset<z for a,z in ranges):continue
   if module not in (0,ident):continue
   value=addend if module==0 else bases[target]+addend;pc=bases[1]+offset
   if kind==10:u.mem_write(pc,be((word(pc)&0xfc000003)|((value-pc)&0x03fffffc)))
   elif kind in (4,6):u.mem_write(pc,struct.pack('>H',((value+0x8000)>>16 if kind==6 else value)&0xffff))
   else:raise AssertionError(kind)
 return bases[1]
playertext=load('d_a_playerNP.rel',0x80a00000,80,((0x253d0,0x25448),(0x3428,0x35a0)))
manager=load('d_ftr_managerNP.rel',0x80c00000,115,((0x2398,0x248c),))
fg=0x80f00000;headers=0x80950000
for i,(ident,text,size) in enumerate(((80,playertext,0x2de00),(115,manager,0x5694),(111,fg,0xc08c))):
 p=headers+i*128;table=p+32;u.mem_write(p,be(ident));u.mem_write(p+4,be(p+128 if i<2 else 0));u.mem_write(p+0x10,be(table));u.mem_write(table+8,be(text|1));u.mem_write(table+12,be(size))
u.mem_write(0x800030c8,be(headers))
# Ask the target compiler for actual PPC Cache offsets, avoiding host pointer widths.
fields=('player_rel','music_menu_active','music_close_guard','rest_phase','grab_tile','a_held')
source=(SOURCE/'model.c').read_text();prefix=source[:source.index('static int mem(')]
prefix=prefix[:prefix.index('static u32 native_export(int);')]
compiler=shutil.which('clang') or next(str(p) for p in (Path('C:/msys64/clang64/bin/clang.exe'),Path('C:/devkitPro/msys2/clang64/bin/clang.exe')) if p.is_file())
with tempfile.TemporaryDirectory() as d:
 c=Path(d)/'layout.c';ll=Path(d)/'layout.ll'
 c.write_text(prefix+'\nconst unsigned cache_offsets[] = {'+','.join('__builtin_offsetof(Cache,'+f+')' for f in fields)+'};\n')
 subprocess.run([compiler,'-target','powerpc-unknown-linux-gnu','-S','-emit-llvm','-I',str(SOURCE),str(c),'-o',str(ll)],check=True)
 line=next(x for x in ll.read_text().splitlines() if x.startswith('@cache_offsets ='))
 offsets=dict(zip(fields,map(int,re.findall(r'i32 (\d+)',line))))
cache,player,field,bank,bitm,grid=0x80900000,0x80904000,0x80908000,0x80909000,0x80909200,0x80910000
u.mem_write(model+12,be(cache));u.mem_write(cache+offsets['player_rel'],be(playertext));u.mem_write(grid,bytes.fromhex('fff1')*65536)
def cell(x,z):
 return grid+((((z-16)//16)*1280+((x-16)//16)*256+((z-16)%16)*16+(x-16)%16)*2) if 16<=x<96 and 16<=z<96 else grid+12800+(z*256+x)*2
def place(x,z,item):u.mem_write(cell(x,z),struct.pack('>H',item))
blocks=0x80940000;u.mem_write(field+4,be(blocks));u.mem_write(field+8,be(7));u.mem_write(field+12,be(7))
for bz in range(1,6):
 for bx in range(1,6):u.mem_write(blocks+(bx+bz*7)*36+4,be(grid+((bz-1)*5+bx-1)*512))
u.mem_write(player+0x2240,be(0));u.mem_write(player+0xc34,be(0x80907000))
target=model+word(model+72);u.mem_write(playertext+0x256b4,be(0x48000000|((target-playertext-0x256b4)&0x03fffffc)))
bubble=model+word(model+80);pc=playertext+0x3580;u.mem_write(pc,be(0x48000001|((bubble-pc)&0x03fffffc)))
original=model+word(model+76);requests=[];states=[];labels=[];paths=[];fallback=[];request_result=2;scene=0;pass_through=False;blocked=False;front=(60,73)
heap=0x809070c0;cursor=0x80f40000;allocated=set()
u.mem_write(0x8074e888,be(heap));u.mem_write(0x8074f054,be(heap));u.mem_write(heap,be(0x80561470));u.mem_write(heap+0x10,be(heap))
u.reg_write(r.UC_PPC_REG_13,0x807516c0)
def service(cpu,pc,n,data):
 global cursor
 a,b,c,d=[cpu.reg_read(r.UC_PPC_REG_0+i) for i in (3,4,5,6)];result=1
 if pc==0x80162548:result=scene
 elif pc==0x801625d0:result=int(scene==0 and a in (1,5))
 elif pc==0x800dcf58:result=0
 elif pc==0x800fbc7c:assert a==4;result=player
 elif pc==0x80190c44:result=field
 elif pc==0x8008c850:assert a==field;result=cell(b,c) if b<256 and c<256 else 0
 elif pc==0x800c24cc:result=bank
 elif pc==0x800c27e0:
  cpu.mem_write(bitm+0x166,bytes([3]));cpu.mem_write(bitm+0x179,bytes([0x10]));cpu.mem_write(bitm+0x188,bytes([2 if pass_through else 0]));result=bitm
 elif pc==0x800a658c:result=3
 elif pc==manager+0x197c:paths.append((a,b,c,d));result=int(not blocked)
 elif pc==fg+0x9d80:requests.append((a,b,c));result=request_result
 elif pc==playertext+0x23de4:states.append(b);cpu.mem_write(player+0x222c,be(b))
 elif pc==original:fallback.append(1);result=7
 elif pc==0x801b0a5c:labels.append(int.from_bytes(cpu.mem_read(a,2),'big'))
 elif pc==playertext+0x268fc:
  assert a==player;cpu.mem_write(player+0x2190,be(front[0]));cpu.mem_write(player+0x2194,be(front[1]));cpu.mem_write(b,struct.pack('>3f',front[0]*32+16,0,front[1]*32+16))
 elif pc==playertext+0x27f5c:result=int.from_bytes(cpu.mem_read(cell(*front),2),'big')
 elif pc in (0x800fa754,0x800fa748):result=1
 elif pc==0x800ba888:result=0
 elif pc in (0x80440230,0x80440238):assert a==heap;result=4*1024*1024
 elif pc==0x804401a8:assert a==heap;result=cursor;cursor+=(b+31)&~31;allocated.add(result)
 elif pc==0x80440220:assert a==heap and b in allocated;allocated.remove(b)
 elif pc==0x8000443c:cpu.mem_write(a,bytes([b])*c);result=a
 elif pc==0x80074974:cpu.reg_write(r.UC_PPC_REG_FPR1,0)
 elif pc==0x8000f828:pass
 else:raise AssertionError(hex(pc))
 cpu.reg_write(r.UC_PPC_REG_3,result&0xffffffff);cpu.reg_write(r.UC_PPC_REG_PC,cpu.reg_read(r.UC_PPC_REG_LR))
for pc in (0x80162548,0x801625d0,0x800dcf58,0x800fbc7c,0x80190c44,0x8008c850,0x800c24cc,0x800c27e0,0x800a658c,manager+0x197c,fg+0x9d80,playertext+0x23de4,original,0x801b0a5c,playertext+0x268fc,playertext+0x27f5c,0x800fa754,0x800fa748,0x800ba888,0x80440230,0x80440238,0x804401a8,0x80440220,0x8000443c,0x80074974,0x8000f828):
 u.hook_add(UC_HOOK_CODE,service,begin=pc,end=pc)
def run(pc,*args):
 u.reg_write(r.UC_PPC_REG_1,0x817ff000);u.reg_write(r.UC_PPC_REG_MSR,0x2000);u.reg_write(r.UC_PPC_REG_LR,0x80907080)
 for i,a in enumerate(args,3):u.reg_write(r.UC_PPC_REG_0+i,a)
 u.emu_start(pc,0x80907080,count=1000000);assert u.reg_read(r.UC_PPC_REG_1)==0x817ff000
 return u.reg_read(r.UC_PPC_REG_3)
place(60,73,0xb91f);u.mem_write(player+0x64,struct.pack('>3f',61*32+29,0,72*32+20))
u.mem_write(player+0x7e,struct.pack('>H',0));u.mem_write(player+0x2301,bytes([0]))
assert run(playertext+0x253d0,player)==0 and not requests # native Y edge required
u.mem_write(player+0x2301,bytes([1]));assert run(playertext+0x253d0,player)==1
assert requests==[(0,60,73)] and states==[0x51] and word(player+0x229c)==2
assert paths[-1]==(61,72,61,73) # secondary cell selects full-world anchor
blocked=True;n=len(requests);assert run(target,player)==7 and len(requests)==n;blocked=False
request_result=-1;assert run(target,player)==0 and states==[0x51];request_result=2
u.mem_write(cache+offsets['music_menu_active'],be(1));n=len(requests);assert run(target,player)==0 and len(requests)==n;u.mem_write(cache+offsets['music_menu_active'],be(0))
place(61,73,0xb9d4);assert run(target,player)==7 # actual dropped item retains selection
place(61,73,0xfff1)
front=(61,73);run(playertext+0x3428,player);assert labels[-1]==0xfff1 # covered cell bubble hidden
place(61,73,0xb9d4);run(playertext+0x3428,player);assert labels[-1]==0xb9d4
place(61,73,0xfff1)
# Walk-through furniture is still picked up with Y, but cannot acquire A grab.
pass_through=True;assert run(target,player)==1
u.mem_write(player+0x222c,be(0));u.mem_write(player+0x64,struct.pack('>3f',60*32+16,0,72*32+20))
u.mem_write(player+0x22ff,bytes([1]));u.mem_write(player+0x2302,bytes([1]));u.mem_write(player+0x2052,bytes(2))
assert run(model+word(model+24),model+12,player,playertext)==0 and not word(cache+offsets['grab_tile'])
pass_through=False;assert run(model+word(model+24),model+12,player,playertext)==1 and word(cache+offsets['grab_tile'])==cell(60,73)
print('PASS: original native Y input gate and indoor getDirUnit PPC, full-world secondary-cell pickup, native request/reach-state handoff and rejection, menu ownership, dropped-item priority, actual town bubble call with r29 ownership, pass-through pickup retained and A grab rejected (inventory/collision/UI APIs mocked)')
slot=0x80970000;u.mem_write(cache,be(slot));u.mem_write(slot+0x70,struct.pack('>H',0xb91c));u.mem_write(cache+offsets['grab_tile'],be(0))
def facing(q,x,z):
 u.mem_write(player+0x7e,struct.pack('>H',q<<14));u.mem_write(player+0x64,struct.pack('>3f',x*32+16,0,z*32+16))
for q in range(4):
 x,z=70+q*3,75;facing(q,x-(q==1)+(q==3),z-(q==0)+(q==2))
 assert run(model+word(model+20),model+12,field,x,z,0xb91f)==1
 assert run(export(50),0xb91f,x,z)==0 # planning never changes saved/live orientation
 place(x,z,0xb91f);run(export(43),x,z,0,0x1fff1)
 encoded=0xb91c|((q+2)&3)
 stored,visual=run(export(50),0xb91f,x,z),run(export(49),cell(x,z),0)
 assert stored==encoded and visual==(encoded&3),(q,hex(stored),hex(encoded),visual)
assert word(0x8080800c)==0 # orientation records consume no actor reservations
# Vertical initial orientation is blocked; original 0,2,1,3 rotation order finds horizontal.
facing(1,81,75);place(82,76,0xb9d4)
assert run(model+word(model+20),model+12,field,82,75,0xb91f)==1
place(82,75,0xb91f);run(export(43),82,75,0,0x1fff1);assert run(export(50),0xb91f,82,75)==0xb91c
place(85,76,0xb9d4);place(86,75,0xb9d4);facing(1,84,75)
assert run(model+word(model+20),model+12,field,85,75,0xb91f)==0 and run(export(50),0xb91f,85,75)==0
# Existing orientation follows move/rotate commits; changing player facing never resets it.
place(70,75,0xfff1);place(70,78,0xb91f);run(export(21),70,75,70,78,2)
assert run(export(50),0xb91f,70,75)==0 and run(export(50),0xb91f,70,78)==0xb91e
run(export(21),70,78,70,78,3);assert run(export(49),cell(70,78),0)==3
song_rows=b''.join(struct.pack('>6H',0xc04b,16+i%32,80+i//32,i&3,0x9578,51) for i in range(128))
u.mem_write(0x807ff120,song_rows);facing(0,90,29)
assert run(model+word(model+20),model+12,field,90,30,0xb91f)==1
place(90,30,0xb91f);run(export(43),90,30,0,0x1fff1)
assert run(export(50),0xb91f,90,30)==0xb91e and bytes(u.mem_read(0x807ff120,1536))==song_rows
for i in range(140):
 x,z=16+(i%40)*2,20+(i//40)*2;encoded=0xbde0|(i&3)
 assert run(export(48),encoded,x,z)==1
 place(x,z,0xbde3);run(export(43),x,z,0,0x1fff1)
 assert run(export(50),0xbde3,x,z)==encoded
assert word(0x8080800c)==0 and bytes(u.mem_read(0x807ff120,1536))==song_rows
print('PASS: original getDir opposite-facing rotation, native encoded item IDs in four directions, rotated rectangle preflight and native fallback order, rejected footprints, canonical visual lookup through native acre buffers, and move/rotate preservation without actor reservations')
print('PASS: rotated placement with all 128 interaction records occupied; 140 independent canonical item-ID orientations without consuming native actor slots or overwriting selected songs')
