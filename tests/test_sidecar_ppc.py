"""Execute installed PowerPC hook bytes against an isolated in-memory NAND.
Run with Python's unicorn package and a built Riivolution package directory.
Only the OS, item catalog, allocation and native save entry points are mocked.
"""
from _paths import ROOT, SOURCE, QC
from pathlib import Path, PurePosixPath
import struct
import sys
import xml.etree.ElementTree as ET
import zlib
from unicorn import Uc, UC_ARCH_PPC, UC_MODE_PPC32, UC_MODE_BIG_ENDIAN, UC_HOOK_CODE
from unicorn import ppc_const as reg

TOWN, SIDE = 'rvforest.dat', 'fg_furniture.dat'
STAGE = '/tmp/' + SIDE
TITLE_DIR = '/title/00010000/52555545/data'
RAW, STATES = 0x81000000, 0x807ff120
ITEMS, CRC, EXTRA = 0x68476, 0x5ec60, 0x735e0
META, ITEM, PATH = 0x80900000, 0x80900200, 0x80900300
EMPTY, FURN, HANIWA, PAPER, LEAF = 0xfff1, 0xb9d7, 0xa003, 0xa007, 0xb9d4
DISPLAY_KINDS=(3,4,5,6,7,8,11,12,13,17,18,19,20,21,23,24,31,52,56,57,76,78)
DISPLAY_FIXTURES={0x9203+i*4:kind for i,kind in enumerate(DISPLAY_KINDS)}
be = lambda n: struct.pack('>I',n)
half = lambda n: struct.pack('>H',n)

def stamp(image):
    image[CRC:CRC+4] = be(zlib.crc32(image[CRC+4:EXTRA]))

def run(package, dol):
    u = Uc(UC_ARCH_PPC, UC_MODE_PPC32 | UC_MODE_BIG_ENDIAN)
    u.mem_map(0x80000000,0x1800000)
    image = bytearray(dol.read_bytes())
    xml = next(package.glob('*.xml'))
    for part in ET.parse(xml).findall('./patch/file'):
        data = (package / part.get('external')).read_bytes()
        offset = int(part.get('offset'),0)
        image[offset:offset+len(data)] = data
    for i in range(18):
        offset, va, length = [struct.unpack_from('>I',image,base+4*i)[0] for base in (0,0x48,0x90)]
        if length: u.mem_write(va,bytes(image[offset:offset+length]))
    u.mem_write(0x8074f054,be(0x80910000))
    u.mem_write(0x8074e888,be(0x80910000))
    u.mem_write(PATH,TOWN.encode()+bytes(1))
    u.mem_write(PATH+64,b'banner.bin'+bytes(1))
    files = {}
    pending = bytearray()
    opened = {}
    failure = None
    writes = 0
    def read(p,n): return bytes(u.mem_read(p,n))
    def string(p): return read(p,64).split(bytes(1))[0].decode()
    def native(cpu,pc,size,user):
        nonlocal pending, writes
        a,b,c,d = [cpu.reg_read(reg.UC_PPC_REG_0+j) for j in range(3,7)]
        result = 1
        if pc in (0x8010dc3c,0x8010e234): result = RAW
        elif pc == 0x804401a8:
            assert a==0x80910000 and c==32 and 0<b<0x20000
            result = 0x808a0000 if b==12800 else 0x80880000
        elif pc in (0x80440230,0x80440238):result=4*1024*1024
        elif pc == 0x80440220: pass
        elif pc == 0x802a98fc: result = zlib.crc32(read(a,b))
        elif pc == 0x8000443c: cpu.mem_write(a,bytes([b])*c)
        elif pc == 0x80004338: cpu.mem_write(a,read(b,c))
        elif pc == 0x800c24cc: result = META
        elif pc == 0x800c27e0:
            id_ = int.from_bytes(read(b,2),'big')
            cpu.mem_write(META+0x166,bytes([{FURN:3,LEAF:3,HANIWA:12,PAPER:9,**DISPLAY_FIXTURES}.get(id_,0)]))
            result = META
        elif pc == 0x800d332c:
            blob = files.get(string(a))
            if blob is None: result=4
            elif len(blob)<b+d: result=3
            else:
                assert c%32==0
                cpu.mem_write(c,blob[b:b+d])
        elif pc == 0x803a8a2c:
            assert string(a)==STAGE and c==2 and b not in opened
            opened[b]=STAGE
            result=0
        elif pc == 0x800d2cac:
            assert opened.pop(a)==STAGE
            if failure=='stage-close': result=6
        elif pc == 0x803aa3f8:
            cpu.mem_write(a,(TITLE_DIR+'/'+string(b)).encode()+bytes(1))
        elif pc == 0x803f4e04:
            src,dst=string(a),string(b)
            assert dst==TITLE_DIR+'/'+SIDE and not opened
            # Dolphin IOS HostFileSystem::Rename rejects changing a file's leaf.
            if PurePosixPath(src).name != PurePosixPath(dst).name: result=0xffffff9b
            elif failure=='side' or (failure=='promote' and writes==2): result=0xffffffff
            else:
                assert src==STAGE
                files[SIDE]=files.pop(src)
                result=0
        elif pc == 0x800d2a50:
            assert string(a) in (TOWN,STAGE)
            files.setdefault(string(a),b'')
        elif pc == 0x800d2acc:
            assert string(b)==TOWN
            pending = bytearray()
        elif pc == 0x800d2f3c:
            if a in opened:
                assert c==28768 and b%32==0
                if failure=='stage-write': result=6
                else: files[opened[a]]=read(b,c)
            elif failure=='town': result=6
            else:
                assert b%32==0 and c%32==0
                pending.extend(read(b,c))
        elif pc == 0x800d2b78: pending.clear()
        elif pc == 0x800d2bd4:
            files[TOWN]=bytes(pending)+files.get(TOWN,b'')[len(pending):]
            writes+=1
        elif pc == 0x800d340c: raise AssertionError('Shared readAll must execute, not be mocked')
        elif pc == 0x800d3464: files.pop(TOWN,None)
        elif pc == 0x800d34c4: result=1 if string(a) in files else 4
        elif pc == 0x800d2e5c: files.pop(string(a))
        else: raise AssertionError(hex(pc))
        cpu.reg_write(reg.UC_PPC_REG_3,result)
        cpu.reg_write(reg.UC_PPC_REG_PC,cpu.reg_read(reg.UC_PPC_REG_LR))
    for pc in (0x8010dc3c,0x8010e234,0x804401a8,0x80440220,0x80440230,0x80440238,0x802a98fc,0x8000443c,0x80004338,
               0x800c24cc,0x800c27e0,0x800d332c,0x803a8a2c,0x800d2cac,0x803aa3f8,0x803f4e04,
               0x800d2a50,0x800d2acc,0x800d2f3c,0x800d2b78,0x800d2bd4,
               0x800d3464,0x800d34c4,0x800d2e5c):
        u.hook_add(UC_HOOK_CODE,native,begin=pc,end=pc)
    def hook(pc,*args,end=None):
        for j,v in enumerate(args,3): u.reg_write(reg.UC_PPC_REG_0+j,v)
        u.reg_write(reg.UC_PPC_REG_1,0x817f0000)
        stop = end or pc+4
        u.emu_start(pc,stop,count=3000000)
        assert u.reg_read(reg.UC_PPC_REG_PC)==stop,hex(pc)
        return u.reg_read(reg.UC_PPC_REG_3)
    initial = bytearray(0x40f340)
    initial[ITEMS:ITEMS+12800] = half(EMPTY)*6400
    initial[0x683fe:0x68400] = half(0x9123)
    def tile(i): return ITEMS+i*2
    for i in range(200): initial[tile(i):tile(i)+2]=half(FURN)
    for i,id_ in ((210,HANIWA),(211,PAPER),(212,LEAF),(213,FURN),(6399,FURN)):
        initial[tile(i):tile(i)+2]=half(id_)
    buried = ITEMS+12800+(213//16)*2
    initial[buried:buried+2]=half(1<<(213%16))
    initial[-10:] = b'last bytes'
    stamp(initial)
    state = struct.pack('>6H',FURN,16,16,5,0xfff1,0)
    state += b''.join(struct.pack('>6H',FURN,17+i,16,i,0xfff1,0) for i in range(4))
    state += bytes(1536-len(state))
    files[TOWN]=bytes(initial)
    u.mem_write(0x8074b010,be(PATH))
    u.mem_write(0x80749b70,be(PATH+64))
    u.mem_write(0x80750ad0,be(len(initial)))
    u.mem_write(0x80750330,be(32))
    u.reg_write(reg.UC_PPC_REG_13,0x807516c0)
    u.reg_write(reg.UC_PPC_REG_2,0x80757d40)
    def load():
        files['banner.bin']=bytes(32)
        stop=0x80900600
        u.reg_write(reg.UC_PPC_REG_LR,stop)
        return hook(0x800d340c,end=stop)
    def save(full=False,failed=False):
        pc=0x800d3138 if full else 0x800d3314
        return hook(pc,PATH,0,RAW,len(initial) if full else 0x20f320,
                    end=0x800d3158 if full and failed else None)
    assert load()==1 and SIDE not in files
    u.mem_write(STATES,state)
    assert save()==1 and writes==1
    book=files[SIDE];bank_size=14368;active=int.from_bytes(book[8:12],'big');bank=32+active*bank_size
    assert len(book)==28768 and int.from_bytes(book[4:6],'big')==2
    assert book[bank+8:bank+12]==be(0x524f5431)
    assert [int.from_bytes(book[bank+1568+i*2:bank+1570+i*2],'big') for i in range(5)]==[(FURN&0xfffc)|r for r in (1,0,1,2,3)]
    # Read an actual legacy bank (tagged IDs plus separate state rotations).
    legacy=bytearray(book)
    for base in (32,32+bank_size):
        legacy[base+8:base+12]=bytes(4)
        for i in range(6400):
            at=base+1568+i*2;item=int.from_bytes(legacy[at:at+2],'big')
            if item:legacy[at:at+2]=half((item&0xfffc)|3)
    legacy[12:16]=be(zlib.crc32(legacy[32:]));legacy[28:32]=be(zlib.crc32(legacy[:28]));files[SIDE]=bytes(legacy)
    assert load()==1 and read(STATES,len(state))==state
    entry=0x80800240+int.from_bytes(read(0x80800240+24+50*4,4),'big')
    for i,rotation in enumerate((1,0,1,2,3)):
        u.reg_write(reg.UC_PPC_REG_LR,0x80900600)
        assert hook(entry,FURN,16+i,16,end=0x80900600)==(FURN&0xfffc)|rotation
    files[SIDE]=book
    clean = bytearray(initial)
    for i in [*range(200),210,6399]: clean[tile(i):tile(i)+2]=half(EMPTY)
    stamp(clean)
    assert files[TOWN]==clean and read(RAW,len(initial))==initial
    u.mem_write(STATES,bytes(len(state)))
    assert load()==1 and read(RAW,len(initial))==initial and read(STATES,len(state))==state
    for pc in (0x80092314,0x800927ec):
        for id_,expected in ((FURN,0),(HANIWA,0),(LEAF,META),(PAPER,META)):
            u.mem_write(ITEM,half(id_))
            assert hook(pc,META,ITEM)==expected
    # Move one placement, pick up another, and commit through the full-save path.
    u.mem_write(RAW+tile(0),half(EMPTY)*2)
    u.mem_write(RAW+tile(300),half(FURN))
    u.mem_write(RAW+0x73522,b'new-save')
    old = files[TOWN]
    before=files[SIDE]
    for failure in ('stage-write','stage-close','side'):
        assert save(True,True)==6 and files[TOWN]==old and files[SIDE]==before
    failure='town'
    assert save(True,True)==6 and files[TOWN]==old
    failure=None
    assert load()==1 and read(RAW+tile(0),4)==half(FURN)*2
    u.mem_write(RAW+tile(0),half(EMPTY)*2)
    u.mem_write(RAW+tile(300),half(FURN))
    u.mem_write(RAW+0x73522,b'new-save')
    failure="promote"
    assert save(True,True)==6 and writes==2
    failure=None
    assert load()==1 and save(True)==1 and load()==1
    assert read(RAW+tile(0),4)==half(EMPTY)*2 and read(RAW+tile(300),2)==half(FURN)
    # An ordinary item placed there by vanilla wins the live tile. The
    # sidecar keeps the covered placement until vanilla frees the tile.
    edited=bytearray(files[TOWN])
    edited[tile(300):tile(300)+2]=half(LEAF)
    stamp(edited)
    files[TOWN]=bytes(edited)
    assert load()==1 and read(RAW+tile(300),2)==half(LEAF) and save()==1
    edited[tile(300):tile(300)+2]=half(EMPTY)
    stamp(edited)
    files[TOWN]=bytes(edited)
    assert load()==1 and read(RAW+tile(300),2)==half(FURN)
    # A foreign town must never inherit placements. A corrupt vanilla
    # checksum must stay corrupt so the game's validation still rejects it.
    foreign=bytearray(files[TOWN])
    foreign[0x683fe:0x68400]=half(0xa234)
    stamp(foreign)
    files[TOWN]=bytes(foreign)
    assert load()==1 and read(RAW+tile(300),2)==half(EMPTY)
    foreign[EXTRA-1]^=1
    files[TOWN]=bytes(foreign)
    assert load()==1 and read(RAW,len(foreign))==foreign
    files[TOWN]=bytes(edited)
    book=files[SIDE]
    files[SIDE]=book[:-1]
    assert load()!=1 and files[SIDE]==book[:-1]
    files[SIDE]=book
    assert hook(0x800d2550)==1 and TOWN not in files and SIDE not in files
    files[TOWN]=bytes(initial)
    assert load()==1 and save(True)==1 and load()==1
    assert files[TOWN]==clean and read(RAW,len(initial))==initial
    # Newly supported display kinds use the identical v2 bank and rating path.
    for cell,id_ in enumerate(DISPLAY_FIXTURES,400):
        u.mem_write(RAW+tile(cell),half(id_))
    assert save()==1
    for cell,id_ in enumerate(DISPLAY_FIXTURES,400):
        assert files[TOWN][tile(cell):tile(cell)+2]==half(EMPTY)
    assert load()==1
    for cell,id_ in enumerate(DISPLAY_FIXTURES,400):
        assert read(RAW+tile(cell),2)==half(id_)
    for id_,kind in DISPLAY_FIXTURES.items():
        for pc in (0x80092314,0x800927ec):
            u.mem_write(ITEM,half(id_));assert hook(pc,META,ITEM)==0
        u.mem_write(ITEM,half(id_));u.reg_write(reg.UC_PPC_REG_30,ITEM)
        hook(0x800a7004,kind)
        assert read(ITEM,2)==half(id_&0xfffc)
    for kind in range(122):
        u.mem_write(ITEM,half(0x9c83));u.reg_write(reg.UC_PPC_REG_30,ITEM);hook(0x800a7004,kind)
        assert read(ITEM,2)==half(0x9c80 if kind in DISPLAY_KINDS else 0x9c83)
    print('PASS: every admitted display category v2 sidecar round trip, vanilla-save exclusion, both rating hooks and full pickup classifier agreement, including wearables/designs (synthetic metadata fixtures)')
    print('PASS: packaged PowerPC current-format save/load, both rating hooks, town/full save, pickup, move, conflict, failure recovery, delete')

if __name__=='__main__':
    run(Path(sys.argv[1]),Path(sys.argv[2]))
