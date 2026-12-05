"""Run the packaged startup code in Unicorn with matching and mismatching hook words."""
from pathlib import Path
import json
import struct
import sys
import xml.etree.ElementTree as ET
from unicorn import Uc, UC_ARCH_PPC, UC_MODE_PPC32, UC_MODE_BIG_ENDIAN
from unicorn.ppc_const import UC_PPC_REG_3, UC_PPC_REG_LR

root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'src'))
from regional_build import profile
from build import HOOKS


def run(package, revision, mismatch):
    layout=profile(revision)
    targets=layout['targets']
    xml=ET.parse(next(package.glob('*.xml')))
    assert xml.find('id').get('game')==revision[:4]
    assert int(xml.find('id').get('version'))==layout['revision']
    image=bytearray(layout['size'])
    for entry in xml.findall('./patch/file'):
        pos=int(entry.get('offset'),0)
        data=(package/entry.get('external')).read_bytes()
        image[pos:pos+len(data)]=data
    u=Uc(UC_ARCH_PPC, UC_MODE_PPC32|UC_MODE_BIG_ENDIAN)
    u.mem_map(0x80000000,0x1800000)
    def put(a,v): u.mem_write(a,struct.pack('>I',v))
    def word(a): return struct.unpack('>I',u.mem_read(a,4))[0]
    for i in range(18):
        pos,addr,size=(struct.unpack_from('>I',image,base+4*i)[0] for base in (0,72,144))
        if size:u.mem_write(addr,bytes(image[pos:pos+size]))
    for pos,addr,size in layout['sections'][:7]:
        if size:u.mem_write(addr,bytes(image[pos:pos+size]))
    checks=json.loads((root/'src/entry_checks.json').read_text())
    for key,(value,mask) in checks.items():put(targets[key],value)
    put(0x8000421c,0x3c200000|(layout['stack']>>16))
    put(0x80004220,0x60210000|(layout['stack']&65535))
    for name,_,_ in HOOKS:put(targets[name],layout['words'][name])
    if mismatch:put(targets[mismatch],0)
    before=[word(targets[n]) for n,_,_ in HOOKS]
    incoming=layout['arena']
    u.reg_write(UC_PPC_REG_3,incoming)
    u.emu_start(targets['arena_call'],targets['arena_set'],count=15000)
    after=[word(targets[n]) for n,_,_ in HOOKS]
    assert u.reg_read(UC_PPC_REG_LR)==targets['arena_call']+4
    if mismatch:
        assert after==before and u.reg_read(UC_PPC_REG_3)==incoming
    else:
        assert all(w>>26==18 for w in after)
        assert u.reg_read(UC_PPC_REG_3)==sum(struct.unpack_from('>I',image,k)[0] for k in (80,152))


if __name__=='__main__':
    revision=sys.argv[2]
    for mismatch in (None,'draw','call_80004338'):
        run(Path(sys.argv[1]),revision,mismatch)
    print(f'PASS {revision}: packaged bootstrap, all 24 hooks, late mismatch rollback, native entry mismatch')
