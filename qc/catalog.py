"""Generate native behavior, actor dispatch, sound and item coverage from local evidence."""
import argparse
import json
import re
import struct
from pathlib import Path

ROOT=Path(__file__).resolve().parent.parent
HEADER=ROOT/'cf-decomp/include/game/game/d_item.hpp'
CATALOG=ROOT/'qc/catalog.json'

def enumeration(source,tag,prefix,sentinel):
    """Read a named enum from cf-decomp source and preserve its source order."""
    block=source.split('enum '+tag+' {',1)[1].split(sentinel,1)[0]
    value=-1
    rows=[]
    for name,number in re.findall(r'\b('+prefix+r'\w+)\s*(?:=\s*(0x[\da-fA-F]+|\d+))?\s*[,}]',block):
        value=int(number,0) if number else value+1
        rows.append((name,value))
    return rows

def u8_file(data,name):
    """Extract a named byte file from the game's item archive."""
    if data[:4]!=bytes.fromhex('55aa382d'):raise ValueError('Expected U8 archive')
    root=struct.unpack_from('>I',data,4)[0]
    count=struct.unpack_from('>I',data,root+8)[0]
    names=root+count*12
    for i in range(count):
        kind,offset,size=struct.unpack_from('>III',data,root+i*12)
        pos=names+(kind&0xffffff)
        leaf=data[pos:data.index(0,pos)].decode('ascii')
        if not kind>>24 and leaf==name:return data[offset:offset+size]
    raise ValueError('Missing archive file '+name)

def generate(item_archive=None):
    """Build machine-readable item, behavior, and sound catalogs from local inputs."""
    source=HEADER.read_text(encoding='utf-8',errors='replace')
    funcs=enumeration(source,'FtrFunc','FTR_FUNC_','FTR_FUNC_COUNT')
    sounds=enumeration(source,'FtrSfx','FTR_SFX_','FTR_SFX_NUM')
    if [v for _,v in funcs]!=list(range(65)):raise ValueError('Unexpected behavior enumeration')
    native=(ROOT/'cf-decomp/src/dol/game/d_item.cpp').read_text(encoding='utf-8',errors='replace')
    dispatch=native.split('static const u16 sFtrFuncTypes',1)[1].split('{',1)[1].split('}',1)[0]
    profiles=[int(n,16) for n in re.findall(r'0x[\da-fA-F]+',dispatch)]
    if len(profiles)!=len(funcs):raise ValueError('Incomplete native dispatch')
    executable=(ROOT/'main.dol').read_bytes()
    def dol_bytes(address,size):
        for section in range(18):
            off=struct.unpack_from('>I',executable,section*4)[0]
            va=struct.unpack_from('>I',executable,0x48+section*4)[0]
            length=struct.unpack_from('>I',executable,0x90+section*4)[0]
            if va<=address and address+size<=va+length:return executable[off+address-va:off+address-va+size]
        raise ValueError('Dispatch table not found in original DOL')
    if tuple(profiles)!=struct.unpack('>65H',dol_bytes(0x80471c78,130)):
        raise ValueError('Native source dispatch differs from supplied executable')
    names=(ROOT/'cf-decomp/include/game/framework/f_profile_name.hpp').read_text(encoding='utf-8',errors='replace')
    # Profile constants are explicit in the pinned source.
    names=names.split('enum PROFILE_NAME_e {',1)[1].split('PROFILE_COUNT',1)[0]
    profile_names={}
    for name,value in re.findall(r'\b([A-Z][A-Z0-9_]+)\s*=\s*(0x[\da-fA-F]+|\d+)',names):
        profile_names[int(value,0)]=name
    implementations={}
    paths=[ROOT/'cf-decomp/src/d_a_ftrNP/d_a_ftr.cpp',ROOT/'cf-decomp/src/d_a_ftr_actNP/d_a_ftr_act.cpp']
    for path in paths:
        text=path.read_text(encoding='utf-8',errors='replace')
        for profile,actor in re.findall(r'CUSTOM_BASE_PROFILE\((\w+),\s*(\w+),',text):
            implementations[profile]=(actor,path.relative_to(ROOT).as_posix())
    old={r['id']:r for r in json.loads(CATALOG.read_text())} if CATALOG.exists() else {}
    admitted={int(n,16) for n in re.findall(r'case (0x[0-9a-f]+):',(ROOT/'src/native_behaviors.h').read_text())}
    rows=[]
    for (name,value),profile in zip(funcs,profiles):
        row=old.get(f'ftr-{value:02x}',{})
        pname=profile_names.get(profile,'')
        actor,path=implementations.get(pname,('unresolved','cf-decomp/src/dol/game/d_item.cpp'))
        row.update(id=f'ftr-{value:02x}',native_function=name,value=f'0x{value:02x}',
                   category=name.removeprefix('FTR_FUNC_').lower().replace('_',' '),
                   actor_profile=f'0x{profile:02x}',actor_class=actor,actor_source=path,
                   dispatch_source='cf-decomp/src/dol/game/d_item.cpp:sFtrFuncTypes',
                   source='cf-decomp/include/game/game/d_item.hpp:enum FtrFunc')
        row.setdefault('implementation','not investigated')
        row.setdefault('gameplay_verification','not tested')
        row.setdefault('interaction','Native '+row['category'])
        row.setdefault('expected','Reproduce the native actor state machine.')
        row.setdefault('test_ids',[row['id']])
        row.setdefault('known_issues',[])
        row.setdefault('last_tested_revision',None)
        row['native_bridge']='experimental' if value in admitted else 'existing adapter or context guard'
        if value in admitted:
            row['implementation']='partially implemented'
            row['expected']='Native '+actor+' execution, switching, animation and sound transitions at this full-world placement.'
        row['native_evidence']={
            'factory':'dFtrm_c::createFtr, d_ftr_managerNP text+0x14C8; BITM dispatch 0x800C1CA8',
            'construction':'dActor_c::construct 0x8000BE34, parent outdoor furniture manager',
            'context':'full-world instance key and actor ID; original packed coordinates are not used as identity',
            'remaining_adapter':'field transactions, player holding/movement and footprint collision',
            'verification':'native dispatch verified against original DOL; gameplay QC pending'}
        row['test_ids']=list(dict.fromkeys(row['test_ids']+['furniture-place-animation','furniture-pickup-animation']))
        row['test_ids']=list(dict.fromkeys(row['test_ids']+['indoor-pickup-target','placed-item-bubble','pass-through-grab','initial-rotation','rotation-item-id-save']))
        row['native_evidence']['pickup']='Native dFtrm_c::getDirUnit text+0x2398 (angle by address), 48-unit floor reach and canPass text+0x197C feed full-world footprint lookup. Native FG pickUp text+0x9D80 and original player PICK_UP_REACH retain inventory/full-pocket transactions. Only player town bubble BL text+0x3580 to dObjBal::show 0x801B0A5C is adapted (this=r29); ordinary drops and indoor call unchanged. BITM pass-through rejects A grab but allows Y pickup. This is an outdoor adapter to native indoor targeting, not wholesale execution of the indoor house/unit-map routine; gameplay QC pending.'
        row['native_evidence']['initial_rotation']='Native findPutPos text+0x1F98 uses getDir(facing+0x8000), getDir text+0x2444 and order 0/2/1/3. New preflight encodes (item&0xFFFC)|(rot&3) and checks rotated normalized outdoor footprints. The native item ID commits only after the successful field task, drives model/actor orientation and is stored in fg_furniture.dat. Bank reserved ROT1 identifies native ID encoding without changing v2 bank size; legacy marker/state rotations migrate, moves update canonical IDs, and interaction rows can reclaim rotations already stored there. Dynamic 12,800-byte town-cell map is independent of the 64 native slots; gameplay QC pending.'
        row['native_evidence']['transactions']='Post-commit observation of fgMngTask_procAt(x,z,layer), DOL 0x800A2F7C. Original field flight and player floor pickup retained. Ready native actors enter daFTR_c::sendEvent text+0x2098 APPEAR(0)/REMOVE(5), with original native bounce/shrink execution. APPEAR call text+0x2214 to manager+0x33F8 is suppressed only while starting a post-flight outdoor transition; timer +0x3F4 starts at 46 because field flight already completed. Model-only furniture uses a custom 15-update uniform-scale adapter and explicit removal draw; it does not execute the native bounce. Transient full-world/item/generation ownership pins resources and retiring actors; no sidecar changes. Gameplay QC pending.'
        if value in admitted:
            row['native_evidence']['streaming']='native curved foreground camera frustum; dWorld::curvePosition 0x800829D4 then dCamera::worldToScreen 0x8018A16C (DOL, original prologue checked); actor and shared-model priority by normalized screen-center distance with player-footprint contact boost and pinned interactions; lower-priority visible model resources yield under actual allocation pressure and their actors retire; maximum 64 reservations including deletion; gameplay QC pending'
            row['test_ids']=list(dict.fromkeys(row['test_ids']+['viewport-center','viewport-memory-pressure']))
            row['native_evidence']['audio']='src/native_audio.c selective native RSAR sequence/bank/wave lookup; native SoundObj playback retained; audible results unverified'
            row['test_ids']=list(dict.fromkeys(row['test_ids']+['AUDIO-002','AUDIO-003']))
            if value==0x2d:row['test_ids']=list(dict.fromkeys(row['test_ids']+['AUDIO-001','AUDIO-004']))
        if value==0x16:
            row['test_ids']=list(dict.fromkeys(row['test_ids']+['storage-close-position']))
            row['native_evidence']['storage_close']='Storage close retains the menu interaction anchor after ownership clears; storage crash snapshot contained NaN in stale rest coordinates.'
        if value==0x18:
            row['test_ids']=list(dict.fromkeys(row['test_ids']+['storage-close-position']))
            row['native_evidence']['storage_close']='Storage close retains the menu interaction anchor after ownership clears; storage crash snapshot contained NaN in stale rest coordinates.'
        if value==0x33:
            row['test_ids']=list(dict.fromkeys(row['test_ids']+['cannon-flight']))
            row['native_evidence']['outdoor_projectile']='REL16 executeOn text+0xD0F0 called dBGCF::canPutItem at +0xD18C; only the owned outdoor cannon callsite is adapted to permit flight over terrain. The actor is pinned during native ON flight and released on native OFF; animation completion remains unchanged.'
        if 0x0d<=value<=0x12:
            row['test_ids']=list(dict.fromkeys(row['test_ids']+['froggy-chair-sound']))
            row['native_evidence']['seat_audio']='Retained chair player adapter prepares BITM m_ftrSfx through native selective sequence/bank/wave loader during entry and updates; pending sit/stand cues retry once loaded. Original DOL profile 4 at 0x8047F120 contains SE_BU_BU_SIT 0x1B84 and SE_BU_BU_STANDUP 0x1B85. Established one-shot dispatch and chair geometry retained; no native chair actor integration claimed; audible QC pending.'
        related=[]
        if value in (1,2):related+=['display-kinds']
        if 0x27<=value<=0x2c:
            related+=['wearable-displays']
            row['native_evidence']['display']='Native mannequin/MYOBJ/Able/accessory/umbrella/flower profiles admitted from BITM. Texture-only and no-resource design items can publish native resource readiness. Private shared mannequin and design texture binding provide model-only fallback without an extra actor; accessory stand/sex-specific model-only composition remains incomplete. Gameplay QC pending.'
        if value in (0x28,0x29):
            related+=['design-displays']
            row['native_evidence']['design_placement']='REL134 native design Place submenu retained; putInRoom text+2544 delegates outdoors to REL111 putItem +A788, kind10. Native getOrder +1BD4 and bank getItemId 800C2998 use original player/design-slot references; original SUB_WAIT_PUT +3594 polls the request. Original indoor entry uses a checked trampoline; sidecar format remains v2.'
        if 0x13<=value<=0x15:
            related+=['bed-root']
            row['native_evidence']['bed_callback']='Player REL timingA text+0x204 room predicate, callback this in r28, player callback +0x608; original animation flags preserved for active outdoor bed only.'
            row['native_evidence']['player_states']='Player REL80 setState text+23DE4; original states 2B entry, 2D exit, 2E wait, 30 roll, 31 blocked. BED_WAIT execute PMF at rodata+138+2E*36+12 replaces only the native indoor lookup with full-world geometry/occupancy checks; other players/indoors delegate to original text+DC64. No custom bed root pinning, interpolation or completion timer. Entry/roll/exit init/execute/end remain original; visual gameplay unverified.'
            related+=['bed-entry','bed-roll','bed-exit','seat-walkable']
        if 0x16<=value<=0x1a:
            related+=['storage-animation','storage-close-position']
            row['native_evidence']['player_states']='For chest types 0..2 use player REL80 setState text+23DE4 with native states 32/33/34; original init/execute/end own opening/wait/reverse-close. initChestClose text+19A64 starts REVERSE_ONCE at frameMax-1; executeChestClose +19B3C waits isStop before native idle. Closet/cooler have no native chest pose; retain model/menu adapter. Gameplay QC pending.'
        if value in (0x1f,0x20):
            related+=['stereo-transfer','inventory-handoff-latency','stereo-state-pressure']
            row['native_evidence']['state_admission']='The unchanged 128-record interaction-state/sidecar table can reclaim records identical to native BITM default switches. Protect all selected/stopped songs, rotations, altered switches and unknown metadata. Paired snapshots reproduced full-table silent selection failure; original packaged music hooks are regression-tested under pressure. Spatial gain, source synchronization and one-voice playback policy are unchanged; gameplay QC pending.'
            row['native_evidence']['menu_handoff']='DOL dAcUitag::canOpenTab 8017FAF4 is suppressed only while existing furniture menu HUD ownership flag is set. Original native UI checks execute outside ownership. The native catalog/pocket-picker transaction path is unchanged; gameplay QC pending.'
        if value in (0x21,0x22):related+=['tv-vcr']
        if value==0x25:
            row['native_evidence']['tap']='Native setSwitch OFF/PLAY via verified alwaysAc secondary vtable; original gyroid sound/animation state machine retained.'
        row['test_ids']=list(dict.fromkeys(row['test_ids']+related))
        rows.append(row)
    CATALOG.write_text(json.dumps(rows,indent=2)+'\n',encoding='utf-8')
    sound_rows=[{'id':f'ftr-sfx-{value:02x}','native_identifier':name,'value':value,
                 'source':'cf-decomp/include/game/game/d_item.hpp:enum FtrSfx',
                 'gameplay_verification':'not tested'} for name,value in sounds]
    (ROOT/'qc/sounds.json').write_text(json.dumps(sound_rows,indent=2)+'\n',encoding='utf-8')
    items=json.loads((ROOT/'qc/items.json').read_text(encoding='utf-8')) if not item_archive and (ROOT/'qc/items.json').exists() else []
    if item_archive:
        data=u8_file(Path(item_archive).read_bytes(),'item.bin')
        for offset in range(32,len(data)-0x18b,0x18c):
            b=data[offset:offset+0x18c]
            if b[:4]!=b'BITM':continue
            base=struct.unpack_from('>h',b,8)[0]
            func=b[0x171]
            if base<0 or func>=65 or not func:continue
            items.append({'id':f'item-{0x9000+(base<<2):04x}',
                          'item_id':f'0x{0x9000+(base<<2):04x}',
                          'name':b[0x34:0x56].decode('utf-16-be').split(chr(0))[0],
                          'behavior_id':f'ftr-{func:02x}','sound_id':f'ftr-sfx-{b[0x173]:02x}',
                          'footprint':b[0x179]>>4,'light_type':b[0x187]>>6,
                          'source':'Item/item.arc:item/item.bin BITM',
                          'gameplay_verification':'not tested'})
        (ROOT/'qc/items.json').write_text(json.dumps(items,indent=2)+'\n',encoding='utf-8')
    readme=ROOT/'README.md'
    text=readme.read_text(encoding='utf-8',errors='replace')
    start='<!-- native-catalog:start -->'
    end='<!-- native-catalog:end -->'
    table=start+'\n<details><summary>Native behavior dispatch catalog</summary>\n\n| Function | Actor | Profile | Outdoor coverage |\n|---|---|---|---|\n'
    table+=''.join(f"| {r['value']} {r['native_function']} | {r['actor_class']} | {r['actor_profile']} | {r['native_bridge']} |\n" for r in rows)
    table+='\n</details>\n'+end
    if start in text:text=text[:text.index(start)]+table+text[text.index(end)+len(end):]
    else:text+='\n'+table+'\n'
    readme.write_text(text,encoding='utf-8')
    return rows,sound_rows,items

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--item-archive',type=Path);a=p.parse_args()
    rows,sounds,items=generate(a.item_archive)
    print(f'Generated {len(rows)} behaviors, {len(sounds)} sound profiles, {len(items)} item records')
