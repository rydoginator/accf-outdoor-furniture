"""Check original RUUE01 actor/manager entry points before outdoor bridge work."""
from _paths import ROOT, SOURCE, QC
import struct
import sys
from pathlib import Path


def word(data, offset):
    return struct.unpack_from('>I', data, offset)[0]


def rel_text(path, module_id, size):
    data = Path(path).read_bytes()
    assert word(data, 0) == module_id, (path, 'REL module ID')
    section = word(data, 0x10) + 8
    offset = word(data, section) & ~3
    assert word(data, section + 4) == size, (path, 'REL text size')
    return data, offset


def dol_word(data, address):
    for section in range(7):
        offset = word(data, section * 4)
        virtual = word(data, 0x48 + section * 4)
        size = word(data, 0x90 + section * 4)
        if virtual <= address and address + 4 <= virtual + size:
            return word(data, offset + address - virtual)
    raise AssertionError(f'DOL address {address:08X} is outside text')


def main(rels, dol):
    manager, manager_text = rel_text(rels / 'd_ftr_managerNP.rel', 115, 0x5694)
    actor, actor_text = rel_text(rels / 'd_a_ftrNP.rel', 15, 0x91CC)
    specialized, specialized_text = rel_text(rels / 'd_a_ftr_actNP.rel', 16, 0x19588)
    executable = dol.read_bytes()
    for offset, expected in {
        0x3C0: 0x9421FFF0,   # dFtrm_c::isFtrScene
        0x414: 0x9421FFF0,   # dFtrm_c::create
        0x480: 0x9421FFF0,   # dFtrm_c::execute
        0xFD4: 0x9421FFF0,   # dFtrm_c::init
        0x10A0: 0x9421FFE0,  # dFtrm_c::createChildren
        0x14C8: 0x9421FFE0,  # dFtrm_c::createFtr(info)
        0x477C: 0x9421FFD0,  # dFtrm_c::createAllFtr
    }.items():
        assert word(manager, manager_text + offset) == expected, ('manager', hex(offset))
    for offset, expected in {
        0x39AC: 0x9421FFD0,  # daFTR_c::initFtr
        0x3DDC: 0x9421FFD0,  # daFTR_c::initPos
        0x2FFC: 0x9421FFF0,  # daFTR_c::create
        0x3100: 0x9421FFF0,  # daFTR_c::execute
        0x322C: 0x9421FFC0,  # daFTR_c::draw
    }.items():
        assert word(actor, actor_text + offset) == expected, ('actor', hex(offset))
    for offset, expected in {
        0x368C: 0x9421FFF0,  # daFtrFsw_c::initModel
        0xBA60: 0x9421FFE0,  # daFtrHnw_c::initModel
        0xBBD0: 0x9421FFF0,  # daFtrHnw_c::executeMain
        0xF200: 0x9421FFF0,  # daFtrInstrument_c::initModel
    }.items():
        assert word(specialized, specialized_text + offset) == expected, ('specialized', hex(offset))
    for address, expected in {
        0x801627F4: 0x28030044,  # dScene::getSceneParamA
        0x80086DD0: 0x808DCBE8,  # dDyl::isLinked
        0x80086E00: 0x808DCBE8,  # dDyl::unlink
        0x80086E20: 0x9421FFF0,  # dDyl::linkASync
        0x800A8EB4: 0x9421FFE0,  # dFTR::unitMap_c::set
        0x800A8F24: 0x9421FFE0,  # dFTR::unitMap_c::remove
        0x800A90FC: 0x9421FFF0,  # dFTR::list_c::add
        0x800A92E0: 0x9421FFF0,  # dFTR::list_c::find
        0x800A9354: 0x9421FFF0,  # dFTR::list_c::get
    }.items():
        assert dol_word(executable, address) == expected, ('DOL', hex(address))
    # Sidecar save worker call sites and native NAND entry points.
    for address, expected in {
        0x80092314: 0x480304CD,  # dFdAsBlock_c::assess -> getBITM(*item)
        0x800927EC: 0x4802FFF5,  # assessLive's unburied, non-shell path
        0x80092320: 0x88630166,  # BITM::m_kind (same load in assessLive)
        0x800927F8: 0x88630166,
        0x800D3138: 0x4BFFFE95,  # writeAll -> rvforest write (before banner)
        0x800D3158: 0x80010014,  # writeAll common epilogue
        0x800D3314: 0x4BFFFCB9,  # writeTown -> writeFile
        0x800D2438: 0x48000CE1,  # writeAllThread -> writeAll
        0x800D2500: 0x48000DE5,  # writeTownThread -> writeTown
        0x800D3450: 0x4BFFFEDD,  # readAll banner read, shared by Rover and worker
        0x800D2550: 0x48000F15,  # deleteAllThread -> deleteAllFiles
        0x800D2FCC: 0x542B06FE,  # dNand::writeFile
        0x800D332C: 0x9421FF50,  # dNand::readFile
        0x800D2E5C: 0x9421FFF0,  # dNand::deleteFile
        0x803A8A2C: 0x9421FFE0,  # NANDOpen(staged_path, info, NAND_ACCESS_WRITE)
        0x800D2F3C: 0x9421FFF0,  # dNand::write
        0x800D2CAC: 0x9421FFF0,  # dNand::close
        0x803AA3F8: 0x9421FFF0,  # nandGenerateAbsPath
        0x803F4E04: 0x9421FFE0,  # ISFS_Rename
    }.items():
        assert dol_word(executable, address) == expected, ('NAND', hex(address))
    # Every dynamic entry replacement is checked against the supplied originals.
    import re
    bridge = (SOURCE / 'native_bridge.c').read_text()
    bases = {'actor': (actor, actor_text), 'manager': (manager, manager_text)}
    rel_hooks = re.findall(
            r'bridge_patch\(\s*(actor|manager)\s*\+\s*(0x[0-9a-f]+)\s*,\s*\d+\s*,\s*(0x[0-9a-f]+)\s*\)', bridge)
    assert len(rel_hooks)==15, 'All REL hook guards must be verified'
    assert re.findall(r'bridge_call_patch\(specialized\+(0x[0-9a-f]+),39,(0x[0-9a-f]+)\)',bridge)==[('0xd18c','0x80073158')]
    assert word(specialized,specialized_text+0xd104)==0x7c7e1b78, 'cannon this is r30; r31 is node ID'
    imports={}
    for at in range(word(specialized,0x28),word(specialized,0x28)+word(specialized,0x2c),8):
        module,pointer=struct.unpack_from('>II',specialized,at);section=offset=0
        while pointer+8<=len(specialized):
            delta,kind,target,addend=struct.unpack_from('>HBBI',specialized,pointer);pointer+=8
            if kind==203:break
            if kind==202:section=target;offset=0;continue
            offset+=delta;imports[section,offset]=(module,kind,target,addend)
    assert imports[1,0xd18c]==(0,10,4,0x80073158), 'cannon placement/room-wall predicate import'
    actor_imports={}
    for at in range(word(actor,0x28),word(actor,0x28)+word(actor,0x2c),8):
        module,pointer=struct.unpack_from('>II',actor,at);section=offset=0
        while pointer+8<=len(actor):
            delta,kind,target,addend=struct.unpack_from('>HBBI',actor,pointer);pointer+=8
            if kind==203:break
            if kind==202:section=target;offset=0;continue
            offset+=delta;actor_imports[section,offset]=(module,kind,target,addend)
    assert actor_imports[1,0x2214]==(115,10,1,0x33f8), 'native APPEAR traveling-item call'
    for offset,expected in {0x2144:0x9421ffe0,0x2234:0x9421ffb0,0x2b6c:0x9421ffe0,0x2bcc:0x9421ffe0}.items():
        assert word(actor,actor_text+offset)==expected,('native furniture transfer',hex(offset))
    assert actor[actor_text+0x7098:actor_text+0x70ac]==bytes.fromhex('3c60000038a000003863000038c000004bff8fb0'), 'appearEffect uses position r4; does not dereference this'
    assert dol_word(executable,0x800a2f7c)==0x9421ffe0, 'native x/z/layer foreground task commit'
    assert word(manager,manager_text+0x2398)==0xc0050000
    assert word(manager,manager_text+0x23b0)==0xa9060000, 'native getDirUnit angle is passed by address'
    assert manager[(word(manager,word(manager,0x10)+32)&~3)+0x38:][:8]==bytes.fromhex('4240000042466666'), 'original floor/top reach 48.0/49.6'
    for base, offset, expected in rel_hooks:
        data, start = bases[base]
        assert word(data, start+int(offset,16)) == int(expected,16), ('bridge',base,offset)
    for address, expected in re.findall(
            r'bridge_patch\(\s*(0x[0-9a-f]+)\s*,\s*\d+\s*,\s*(0x[0-9a-f]+)\s*\)', bridge):
        assert dol_word(executable,int(address,16)) == int(expected,16), ('bridge DOL',address)
    assert word(actor,actor_text+0x708)==0x388403a4, 'getHeap mRecSlot offset'
    assert dol_word(executable,0x8000bf3c)==0x9421ffd0
    assert dol_word(executable,0x8000bf60)==0x48076a75  # native world curvePosition
    assert dol_word(executable,0x8000bf8c)==0xa01e0000  # yaw is passed by address
    # MWCC puts fBase's vtable after its data. Lifecycle is +0x0A.
    assert dol_word(executable,0x802ac6d4)==0x8803000a
    # Verify the native virtual setSwitch call's secondary base and vtable slot.
    assert dol_word(executable,0x800a9b68)==0x3be30158
    assert dol_word(executable,0x800a9b7c)==0x818c001c
    for address,expected in {0x80081a68:0xa0030008,0x8018f470:0x9421fff0,
                             0x8008d3a0:0x9421ffb0,0x80074974:0x9421ff00,
                             0x80075d3c:0x9421fff0,0x802b0980:0x80630004}.items():
        assert dol_word(executable,address)==expected,('demo/seat/animation',hex(address))
    # The scene table is a byte array. Scene 0 has no native furniture capacity.
    assert executable[dol_offset(executable, 0x80479D78)] == 0
    print('PASS: native actor bridge entry points match RUUE01 Rev 0 originals')


def dol_offset(data, address):
    for section in range(18):
        offset = word(data, section * 4)
        virtual = word(data, 0x48 + section * 4)
        size = word(data, 0x90 + section * 4)
        if virtual <= address < virtual + size:
            return offset + address - virtual
    raise AssertionError(f'DOL address {address:08X} is outside sections')


if __name__ == '__main__':
    main(Path(sys.argv[1]), Path(sys.argv[2]))
