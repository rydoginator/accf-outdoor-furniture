"""Exercise the transfer hooks with the game's callers and audio system mocked."""
import os
from pathlib import Path
import subprocess
import tempfile
from _paths import SOURCE

src = (SOURCE / "native/furniture_transfers.c").read_text()
code = r"""
#include <assert.h>
#include <stdio.h>
#define TRANSFER_CODE
static unsigned item,scene,layer,lr,ready,prepared,played,seen,slot,base_id,handle_id,reject;
static int tagged(unsigned v){return v>=0x9000&&v<=0xcfff&&(v&3)==3;}
#define CITY_SCENE 0x2d
static unsigned CITY_ACTIVE,stage,pending=~0u;
#define BCALL(a,t) ((t)current_scene)
static unsigned current_scene(void){return scene;}
#define BWORD(p,n) ((n)==0x778?stage:pending)
"""
bridge_src = (SOURCE/"native/native_bridge.c").read_text()
audio_src = (SOURCE/"native/native_audio.c").read_text()
code += bridge_src[bridge_src.index("static unsigned bridge_scene(void)"):bridge_src.index("static int bridge_outdoors")]
code += audio_src[audio_src.index("static int outdoor_audio_ready"):audio_src.index("static int bridge_audio_prepare")]
code += r"""
#undef BCALL
#undef BWORD
static int table_at(unsigned x,unsigned z){return slot&&x==29&&z==31;}
static int bridge_transfer_audio_prepare(unsigned id){prepared=id;return ready;}
static void sound(unsigned value){seen=value;played++;}
static int bridge_transfer_audio(unsigned id,const float*pos){
 if(reject)return 0;
 assert(pos);sound(id);return 1;
}
static void player_call(unsigned player,unsigned value){assert(player==123);sound(value);}
typedef struct {unsigned actor,actor_id;} NativeInstance;
static NativeInstance instance={456,7};
static struct {unsigned actor_text;} bridge={0x10000};
#define BRIDGE (&bridge)
#define BHALF(p,n) ((n)==0x2262?base_id:item)
#define BBYTE(p,n) layer
#define BWORD(p,n) ((n)==0x49c?0x91c63c8cu:(n)==0x98?handle_id:(n)==0x2190?29u:(n)==0x2194?31u:(n)==0?0x38801839u:(n)==4?0x38630470u:0x48000000u)
#define BCALL(a,t) ((t)target(a))
static void (*target(unsigned addr))(void){
 if(addr==0x2a64||addr==0x23de4)return (void(*)(void))player_call;
 assert(addr==0x12b8||addr==0x1180||addr==0x8000f828||addr==0x1716c);
 return (void(*)(void))sound;
}
#define bridge_transfer_owner(t) (&instance)
#define bridge_actor_module() bridge.actor_text
#define bridge_live(id) 456
"""
code += src[src.index('typedef struct FurnitureTransfer'):src.index('static FurnitureTransfer *bridge_transfer_find')]
code += src[src.index('static int furniture_cue'):src.index('static TRANSFER_CODE void transfer_sound_install')].replace(
    '(unsigned)__builtin_return_address(0)', 'lr')
code += src[src.index('static int transfer_actor_playing'):src.index('static int bridge_transfer_start')]
motion = (SOURCE / "model/model_motion.inc").read_text()
code += r"""
typedef unsigned u32;
typedef struct {u32 transfer_sound[12],transfer_sound_initialized;float transfer_pos[3];} Cache;
static Cache cache,*current;
static unsigned accepted,manager,detached,attempts;
static int available(unsigned mgr,unsigned id){return 1;}
static void make_obj(void *obj){assert(obj==cache.transfer_sound);}
static void set_pos(void *obj,float *pos){assert(pos[1]==42);}
static void positional(void *obj,unsigned id){
 attempts++;handle_id=id;((u32*)obj)[11]=accepted?0x91c63c8c:0;
}
static int direct(unsigned mgr,u32*h,unsigned id){manager++;*h=0x91c63c8c;handle_id=id;return 1;}
static void detach(u32*h){assert(*h);detached++;*h=0;}
static void (*game_call(unsigned addr))(void){
 switch(addr){
 case 0x801cfca4:return (void(*)(void))available;
 case 0x80010f1c:return (void(*)(void))make_obj;
 case 0x80010fa4:return (void(*)(void))set_pos;
 case 0x80010ff8:return (void(*)(void))positional;
 case 0x801cf820:return (void(*)(void))direct;
 case 0x80267afc:return (void(*)(void))detach;
 default:assert(0);return 0;
 }
}
#define FN(a,t) ((t)game_call(a))
#define mem(h) ((h)==0x91c63c8c)
#define WORD(p,n) ((n)==0x98?handle_id:cache.transfer_sound[11])
#define motion_busy(c) 0
#define motion_audio_prepare(c,id) 0
"""
code += motion[motion.index("int transfer_audio_ready"):motion.index("static void motion_update")].replace(
    "*(Cache**)0x8081000cu", "current")
code += r"""
static void generic(unsigned v,unsigned room,unsigned expected){
 item=v;scene=room;played=0;
 lr=0x17fc;transfer_drop_sound(123);
 lr=0x37e8;transfer_land_sound(123);
 lr=0x13a28;transfer_pick_sound(123,0x171d);
 assert(played==expected&&(!expected||seen==0x171d));
}
int main(void){
 CITY_ACTIVE=1;stage=CITY_SCENE;
 generic(0x9003,CITY_SCENE,0);assert(outdoor_audio_ready());
 generic(0x1234,CITY_SCENE,3);stage=0;assert(!outdoor_audio_ready());
 CITY_ACTIVE=0;generic(0x9003,CITY_SCENE,3);
 generic(0x9003,0,0);assert(outdoor_audio_ready());
 generic(0x9003,1,3);
 generic(0x1234,0,3);
 generic(0x9000,0,3);
 base_id=0x9003;transfer_pick_sound(123,0x171d);assert(played==3);
 base_id=0;
 lr=0x270d0;slot=1;layer=0;transfer_pick_state(123,0x52);assert(seen==0x52);
 layer=1;transfer_pick_state(123,0x52);assert(seen==0x7e);
 slot=0;transfer_pick_state(123,0x52);assert(seen==0x52);
 FurnitureTransfer t={.kind=TRANSFER_PLACE,.cue_pending=1};
 played=0;bridge_transfer_cue(&t);assert(!played&&prepared==0x1839);
 ready=1;reject=1;bridge_transfer_cue(&t);assert(!played&&t.cue_pending);
 reject=0;bridge_transfer_cue(&t);bridge_transfer_cue(&t);assert(played==1&&seen==0x1839);
 t.mode=TRANSFER_NATIVE;bridge_transfer_cue(&t);assert(played==1);
 handle_id=0x1839;t.cue_pending=1;bridge_transfer_cue(&t);assert(played==2&&seen==456);
 assert(transfer_actor_playing(456,0x1839)&&!transfer_actor_playing(456,0x183a));
 t.kind=TRANSFER_REMOVE;bridge_transfer_cue(&t);assert(played==2);
 t.mode=TRANSFER_MODEL;t.cue_pending=1;bridge_transfer_cue(&t);bridge_transfer_cue(&t);
 assert(played==3&&seen==0x183a);
 float position[3]={100,42,200};
 assert(transfer_audio_ready(0x1839,position)&&manager==1&&detached==1);
 current=&cache;accepted=1;
 assert(transfer_audio_ready(0x183a,position)&&attempts==1&&manager==1&&handle_id==0x183a);
 accepted=0;
 assert(transfer_audio_ready(0x1839,position)&&attempts==2&&manager==2&&detached==2);
 puts("PASS furniture cues, handle checks, rejected positional sound, cold cache, loose drops and pickup state");
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "transfer.c"
    path.write_text(code)
    exe = path.with_suffix(".exe" if os.name == "nt" else "")
    subprocess.run([os.environ.get("CC","clang"), "-std=c11", str(path), "-o", str(exe)],check=True)
    subprocess.run([exe],check=True)
