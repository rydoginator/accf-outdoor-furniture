from _paths import ROOT, SOURCE, QC
from pathlib import Path
import sys,struct,re
from build_overlay import build
original=Path(sys.argv[1]).read_bytes()
new,base,end=build(original)
assert (base,end)==(0x80766000,0x807fff00)
s=(SOURCE / 'model.c').read_text()
assert '#define MUSIC_VOICES 1' in s
assert '#define MUSIC_HEAP_BASE 0x807c0080u' in s
assert 'heap,base+0x80,0x3f000' in s
assert '#define MOTION_BUFFER 0x80771220u' in s
assert 'MOTION_BUFFER_SIZE 0x4ee60u' in s
assert 0x80771220+0x4ee60==0x807c0080
assert 0x807c0080+0x80+0x3f000<=0x807ff100
assert 0x807ff120+128*12<=0x807ff800
assert 0x807ff800+28*4<=end
u=lambda off:struct.unpack_from('>I',new,off)[0]
assert any(u(0x48+4*i)==base and u(0x90+4*i)==end-base for i in range(7))
assert bytes.fromhex('3c80807f6084ff007c032040408000087c832378') in new[len(original):]
print('PASS: embedded baseline overlay reconstruction; unchanged audio and sidecar state bounds')
