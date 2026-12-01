"""Validate the menu/display ABI against the original RUUE01 files."""
from _paths import ROOT, SOURCE, QC
import struct,sys
from pathlib import Path
from verify_native_actor_bridge import rel_text,word,dol_word
root,dol=map(Path,sys.argv[1:]);exe=dol.read_bytes()
def imports(data):
 out={}
 for e in range(word(data,0x28),word(data,0x28)+word(data,0x2c),8):
  module,p=struct.unpack_from('>II',data,e);section=offset=0
  while p+8<=len(data):
   delta,kind,target,addend=struct.unpack_from('>HBBI',data,p);p+=8
   if kind==203:break
   if kind==202:section=target;offset=0;continue
   offset+=delta;out[section,offset]=(module,kind,target,addend)
 return out
for name,identity,size,entries in (
 ('d_menu_item00NP',150,0x563c,{0x3f10:0x9421fff0}),
 ('d_menu_desi00NP',134,0x3bac,{0x2544:0x9421ffe0,0x3594:0x9421fff0,0x362c:0x9421ffe0}),
 ('d_fgobj_managerNP',111,0xc08c,{0xa788:0x9421ffc0}),
 ('d_ftr_managerNP',115,0x5694,{0x204:0x9421ffe0,0x2ac:0x9421fff0})):
 b,text=rel_text(root/(name+'.rel'),identity,size)
 for off,expected in entries.items():assert word(b,text+off)==expected,(name,hex(off),hex(word(b,text+off)))
 if identity==134:
  refs=imports(b)
  for off,target in ((0x25c8,0x2370),(0x25d4,0x2348),(0x25e0,0x2384),(0x25ec,0x235c)):
   assert refs[1,off]==(115,10,1,target)
  assert refs[1,0x2390]==(111,10,1,0xaa00)
b,text=rel_text(root/'d_a_ftr_actNP.rel',16,0x19588);refs=imports(b)
for off,address in ((0xddf8,0x800c2b34),(0xde00,0x800c303c),(0xde14,0x8010e1e4),(0xde20,0x8013b218),(0xde44,0x800c3d30),(0xdf1c,0x80234cc4),(0xdf30,0x80234a90),(0xdf44,0x80234a90)):
 assert refs[1,off]==(0,10,4,address)
assert refs[1,0xdd66]==(115,6,6,0x44) and refs[1,0xdd72]==(115,4,6,0x44)
for off,expected in ((0xdf28,0x38810020),(0xdf2c,0x90010020)):
 assert word(b,text+off)==expected # ResFile by-reference second argument
for address,expected in ((0x800c2998,0x9421fff0),(0x800c3d30,0x9421ffe0),(0x80234cc4,0x9421ffc0),(0x80234a90,0x9421ffa0),(0x801017b8,0x9421fff0),(0x80082f30,0x9421fff0)):
 assert dol_word(exe,address)==expected
print('PASS: original pocket/design/foreground menu modules, design placement dispatch, private mannequin loader, native design lookup/binding ABI and DOL entry guards')
