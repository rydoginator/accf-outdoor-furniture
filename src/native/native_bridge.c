#include "region_rel.h"
#include "regional_calls.h"
/* Outdoor native actors retain fManager ownership. The existing outdoor
 * adapter owns field transactions and collision while this bridge owns the
 * native actor's model, animation controllers, positional sounds and effects. */
#include "native_instances.h"
#include "native_behaviors.h"
#include "memory_policy.h"
#define BWORD(p,n) (*(unsigned *)((unsigned)(p)+(n)))
#define BHALF(p,n) (*(unsigned short *)((unsigned)(p)+(n)))
#define BBYTE(p,n) (*(unsigned char *)((unsigned)(p)+(n)))
#define BCALL(a,t) ((t)(OF_NATIVE(a)))
#define TABLE_NET ((TableSession*)0x8080c480u)
static void table_net_tick(void);
static unsigned table_net_rotation(unsigned,unsigned,unsigned);
#define TOP_CURRENT (*(TableItem**)0x8080c110u)
/* A foreground draw list can outlive the move that changed its anchor.
 * This slot ends before the occupancy map at c140. */
typedef struct {unsigned tick,item;unsigned char x,z,nx,nz;} LastMove;
#define LAST_MOVE ((LastMove*)0x8080c128u)
#define BRIDGE_CODE 0x80800240u
#define BRIDGE_TRAMPOLINES 0x8080d000u
typedef struct {
    NativeRegistry registry;
    unsigned manager,manager_id,actor_text,manager_text,installed,ticks,failure;
    NativeInstance *creating;
    unsigned record_bank,patch_commit,schedule_tick,scheduled,streaming,suppress_create,creating_manager;
    unsigned audio_files,audio_load_tick,audio_retry_tick,audio_failure;
    unsigned transfers,suppress_transfer_leaf;
    unsigned native_items,native_item_heap,native_item_land,placement_plans;
    NativeInstance *actor_cache[8], *anchor_cache[16];
    unsigned admission_tick, admission_count;
    unsigned stereo_create,stereo_change,stereo_play,stereo_ready,light_frame;
} NativeBridge;
#define BRIDGE ((NativeBridge *)0x8080c000u)
_Static_assert(sizeof(NativeBridge)<0x100,"bridge header bounds");
typedef unsigned (*BridgeCall)(unsigned,unsigned,unsigned,unsigned,unsigned,unsigned);
static unsigned bridge_scene(void) { unsigned scene=BCALL(0x80162548,unsigned (*)(void))()&255;
    return scene==0x2d && CITY_ACTIVE ? 0 : scene; }
static int bridge_outdoors(void) { unsigned scene=bridge_scene();return scene==0||scene==0x38; }
static unsigned bridge_export(unsigned index) { return BRIDGE_CODE+BWORD(BRIDGE_CODE,24+index*4); }
static unsigned bridge_original(unsigned index,unsigned a,unsigned b,unsigned c,unsigned d,unsigned e,unsigned f) {
    return BCALL(BRIDGE_TRAMPOLINES+index*8,BridgeCall)(a,b,c,d,e,f);
}
static void bridge_flush(unsigned address) {
    __asm__ volatile("dcbst 0,%0; sync; icbi 0,%0; sync; isync"::"r"(address):"memory");
}
static unsigned bridge_rel(unsigned id,unsigned size) {
    for(unsigned p=BWORD(0x800030c8,0),i=0;p>=0x80004000&&p<0x81800000&&i<256;p=BWORD(p,4),++i) {
        if(BWORD(p,0)!=id) continue;
        unsigned sections=BWORD(p,0x10);
        if(BWORD(sections,12)==size && of_rel_layout(id,BWORD(sections,8)&~3u,size)) return BWORD(sections,8)&~3u;
    }
    return 0;
}
/* Resolve REL lifetimes through the live linker list. The regional compiler
 * adjusts the actor module size for Korean builds in this translation unit. */
static unsigned bridge_actor_module(void) {return bridge_rel(15,0x91cc);}
static unsigned bridge_manager_module(void) {return bridge_rel(115,0x5694);}
/* Small positive-only caches. The linked list remains authoritative. The
 * key is checked on every hit (moves/retirement), and free invalidates all
 * references to that node. No native actor or registry layout is modified. */
static NativeInstance *bridge_find(unsigned field,unsigned x,unsigned z,unsigned layer) {
    unsigned k=(x*13u+z*7u+layer*3u+field)&15u;
    NativeInstance *p=BRIDGE->anchor_cache[k];
    if(p&&p->field==field&&p->x==x&&p->z==z&&p->layer==layer)return p;
    p=native_find(&BRIDGE->registry,field,x,z,layer);
    BRIDGE->anchor_cache[k]=p;return p;
}
static void bridge_forget(NativeInstance *p) {
    for(unsigned i=0;i<16;++i){
        if(i<8&&BRIDGE->actor_cache[i]==p)BRIDGE->actor_cache[i]=0;
        if(BRIDGE->anchor_cache[i]==p)BRIDGE->anchor_cache[i]=0;
    }
}
static NativeInstance *bridge_actor(unsigned actor) {
    if(BRIDGE->creating&&(!BRIDGE->creating->actor||BRIDGE->creating->actor==actor)) {
        BRIDGE->creating->actor=actor;return BRIDGE->creating;
    }
    if(!actor)return 0;
    unsigned k=((actor>>5)^(actor>>10)^(actor>>16))&7u;
    NativeInstance *p=BRIDGE->actor_cache[k];
    if(p&&p->actor==actor)return p;
    for(p=BRIDGE->registry.instances;p;p=p->next)
        if(p->actor==actor){BRIDGE->actor_cache[k]=p;return p;}
    return 0;
}
unsigned native_bridge_visible_entry(unsigned);
unsigned native_bridge_entry_priority(unsigned);
unsigned native_bridge_transfer_cell_free(unsigned,unsigned);
unsigned native_bridge_transfer_busy(unsigned,unsigned);
unsigned native_bridge_rotation_get(unsigned,unsigned,unsigned);
static void bridge_rotation_commit(unsigned,unsigned,unsigned);
static void bridge_rotation_remove(unsigned,unsigned,unsigned);
static void bridge_rotation_tick(void);
static void table_move(unsigned,unsigned,unsigned,unsigned,unsigned,unsigned);
static void table_install(void);
static TableItem *table_at(unsigned,unsigned);
static void bridge_rotation_move(unsigned,unsigned,unsigned,unsigned,unsigned);
static int moved_entry(unsigned,unsigned,unsigned);
static void bridge_transfer_tick(void);
static void transfer_sound_install(void);
float table_height(unsigned,unsigned);
static void bridge_transfer_clear(void);
static int bridge_transfer_pin(NativeInstance *);
static int bridge_transfer_item_pin(unsigned);
static void bridge_transfer_pose(NativeInstance *);
static int bridge_audio_prepare(unsigned);
static void bridge_audio_trim(void);
static void bridge_audio_release(void);
static unsigned bridge_audio_profile(unsigned,const unsigned char *,unsigned);
static unsigned bridge_live(unsigned id) {
    return id?BCALL(0x802ad070,unsigned (*)(unsigned))(id):0;
}
unsigned bridge_scene_check(unsigned a,unsigned b,unsigned c,unsigned d,unsigned e,unsigned f) {
    return bridge_outdoors()?1:bridge_original(0,a,b,c,d,e,f);
}
#define OUTDOOR_SKIP(name,index) \
unsigned name(unsigned a,unsigned b,unsigned c,unsigned d,unsigned e,unsigned f) { \
    if((BRIDGE->creating_manager&&bridge_outdoors()) || a==BRIDGE->manager || bridge_actor(a)) return 0; return bridge_original(index,a,b,c,d,e,f); }
OUTDOOR_SKIP(bridge_children,1)
unsigned native_bridge_tick(void);
unsigned bridge_check_ftr(unsigned a,unsigned b,unsigned c,unsigned d,unsigned e,unsigned f) {
    /* Town lifecycle is driven once by the outdoor field update (tv_tick).
     * The native manager also invokes this callback, so advancing here in
     * town doubled all registry, collision, transfer and audio work and
     * advanced streaming timers twice per frame. The title demo has no
     * town update and must retain this native manager-driven path. */
    unsigned scene=bridge_scene();
    if(scene==0||scene==0x38||a==BRIDGE->manager) {
        if(scene!=0)native_bridge_tick();
        return 0;
    }
    return bridge_original(2,a,b,c,d,e,f);
}
OUTDOOR_SKIP(bridge_check_talk,3)
unsigned bridge_tv_create(unsigned a,unsigned b,unsigned c,unsigned d,unsigned e,unsigned f) {
    if((BRIDGE->creating_manager&&bridge_outdoors()) || a==BRIDGE->manager+0x13c) { BBYTE(a,0)=0;return 1; }
    return bridge_original(4,a,b,c,d,e,f);
}
unsigned bridge_init_pos(unsigned a,unsigned b,unsigned c,unsigned d,unsigned e,unsigned f) {
    NativeInstance *p=bridge_actor(a);
    if(!p) return bridge_original(5,a,b,c,d,e,f);
    union {unsigned u;float f;} one;one.u=0x3f800000;
    float *scale=(float *)(a+0x370);
    scale[0]=scale[1]=scale[2]=one.f;*(float *)(a+0x3b0)=one.f;
    BHALF(a,0x7e)=p->rotation<<14;
    /* Match native adjustPos and setMtx's local 2x1 translation. */
    volatile union {unsigned u;float f;} half;half.u=0x41800000;
    float *position=(float *)(a+0x64);
    if(p->width==2)position[0]+=half.f;
    if(p->depth==2)position[2]+=half.f;
    if(p->width!=p->depth) {
        if(p->rotation==0)position[0]-=half.f;
        else if(p->rotation==1)position[2]+=half.f;
        else if(p->rotation==2)position[0]+=half.f;
        else position[2]-=half.f;
    }
    BWORD(a,0x3b4)|=0x1000;
    /* Native demo nodes have a profile namespace and 16-bit instance ID.
     * Town coordinates need seven bits each; indoor masked units alias acres. */
    BCALL(0x80081a68,void (*)(unsigned,unsigned))(a,(p->z<<7)|p->x|(p->layer<<14));
    BCALL(BRIDGE->actor_text+0x4ad8,void (*)(unsigned,int))(a,1);
    BCALL(BRIDGE->actor_text+0x2098,int (*)(unsigned,int))(a,1);
    return 0;
}
unsigned bridge_init_switch(unsigned a,unsigned b,unsigned c,unsigned d,unsigned e,unsigned f) {
    NativeInstance *p=bridge_actor(a);
    if(!p) return bridge_original(6,a,b,c,d,e,f);
    unsigned func=BBYTE(BWORD(a,0x3a0),0x171);
    if(func>=0x16&&func<=0x1a)p->switch_state=1; /* native chest starts closed */
    BBYTE(a,0x408)=BBYTE(a,0x409)=p->switch_state&1;
    return 0;
}
OUTDOOR_SKIP(bridge_save_switch,7)
OUTDOOR_SKIP(bridge_put_units,8)
OUTDOOR_SKIP(bridge_remove_units,9)
OUTDOOR_SKIP(bridge_add_bg,10)
OUTDOOR_SKIP(bridge_calc_bg,11)
OUTDOOR_SKIP(bridge_remove_bg,12)
unsigned bridge_delete(unsigned a,unsigned b,unsigned c,unsigned d,unsigned e,unsigned f) {
    NativeInstance *p=bridge_actor(a);
    unsigned result=bridge_original(13,a,b,c,d,e,f);
    if(p&&result==1) native_retired(&BRIDGE->registry,p,p->generation);
    return result;
}
unsigned bridge_capacity(unsigned scene,unsigned b,unsigned c,unsigned d,unsigned e,unsigned f) {
    if((scene==0||scene==0x38||(scene==CITY_SCENE&&CITY_ACTIVE))&&BRIDGE->installed) return 64;
    return BCALL(0x801627f4,BridgeCall)(scene,b,c,d,e,f);
}
static int bridge_patch(unsigned address,unsigned index,unsigned expected) {
    unsigned replacement=0x48000000u|((bridge_export(index)-address)&0x03fffffcu);
    if(BWORD(address,0)==replacement) return 1;
    if(BWORD(address,0)!=expected) return 0;
    if(!BRIDGE->patch_commit) return 1;
    unsigned t=BRIDGE_TRAMPOLINES+index*8;
    BWORD(t,0)=expected;
    BWORD(t,4)=0x48000000u|((address+4-(t+4))&0x03fffffcu);
    bridge_flush(t);bridge_flush(t+4);
    BWORD(address,0)=replacement;bridge_flush(address);
    return 1;
}
/* Patch a REL import call while retaining its link semantics. The narrow
 * callee adapter falls back to the original native function for indoor actors. */
static int bridge_call_patch(unsigned address,unsigned index,unsigned target) {
    unsigned expected=0x48000001u|((target-address)&0x03fffffcu);
    unsigned replacement=0x48000001u|((bridge_export(index)-address)&0x03fffffcu);
    if(BWORD(address,0)==replacement)return 1;
    if(BWORD(address,0)!=expected)return 0;
    if(BRIDGE->patch_commit){BWORD(address,0)=replacement;bridge_flush(address);}
    return 1;
}
/* daFtrAudio's model uses native CHR/material animation controllers. Its
 * indoor song manager, sound emitter and demo/menu ownership are NOT used
 * for outdoor instances. Keep native indoor calls on their trampolines. */
enum { STEREO_INIT_EXPORT=53, STEREO_MAIN_EXPORT=54, STEREO_DELETE_EXPORT=55 };
static int bridge_is_stereo(NativeInstance*p) {
    unsigned func=p->audio_profile>>24;return func==0x1f||func==0x20;
}
static int bridge_stereo_on(NativeInstance*p) {
    if(p->layer){TableItem*t=table_at(p->x,p->z);return t&&t->song!=EMPTY_ITEM&&(t->flags>>1);}
    SideState *states=(SideState *)LIVE_STATES;
    if(p->state_hint&&p->state_hint<=128){
        SideState*s=states+p->state_hint-1;
        if(s->id==p->item&&s->x==p->x&&s->z==p->z)return s->index&&s->index<=75;
    }
    p->state_hint=0;
    for(unsigned i=0;i<128;++i){
        SideState*s=states+i;
        if(s->id==p->item&&s->x==p->x&&s->z==p->z){p->state_hint=i+1;return s->index&&s->index<=75;}
    }
    return 0;
}
/* The original model init creates animation zero with all five groups.
 * FTR_AUDIO2 switches material groups (mask 30) between index 0 and 1;
 * FTR_AUDIO animates all groups (31) only when its song is selected. */
unsigned bridge_stereo_init(unsigned a,unsigned b,unsigned c,unsigned d,unsigned e,unsigned f) {
    NativeInstance*p=bridge_actor(a);
    if(!p||!bridge_is_stereo(p))return bridge_original(STEREO_INIT_EXPORT,a,b,c,d,e,f);
    volatile union {unsigned u;float f;} rate;rate.u=0x3f800000u;
    BCALL(BRIDGE->stereo_create,void (*)(unsigned,float,unsigned,int,unsigned short,int))(a,rate.f,0,0,0,31);
    BBYTE(a,0x8cd)=0; /* native audio selection byte, unused by outdoor audio */
    return 1;
}
unsigned bridge_stereo_main(unsigned a,unsigned b,unsigned c,unsigned d,unsigned e,unsigned f) {
    NativeInstance*p=bridge_actor(a);
    if(!p||!bridge_is_stereo(p))return bridge_original(STEREO_MAIN_EXPORT,a,b,c,d,e,f);
    unsigned on=bridge_stereo_on(p),dual=(p->audio_profile>>24)==0x20;
    volatile union {unsigned u;float f;} rate;rate.u=0x3f800000u;
    if(dual&&on!=BBYTE(a,0x8cd))
        BCALL(BRIDGE->stereo_change,void (*)(unsigned,float,unsigned,int,unsigned short,int))(a,rate.f,on,0,0,30);
    BBYTE(a,0x8cd)=on;
    /* Native executeOff advances the off material group only for AUDIO2;
     * executeOn advances all groups. -1 is the original playAnm operand. */
    rate.u=0xbf800000u;
    if(on||dual)BCALL(BRIDGE->stereo_play,void (*)(unsigned,float,int))(a,rate.f,on?31:30);
    return 1;
}
unsigned bridge_stereo_delete(unsigned a,unsigned b,unsigned c,unsigned d,unsigned e,unsigned f) {
    NativeInstance*p=bridge_actor(a);
    if(!p||!bridge_is_stereo(p))return bridge_original(STEREO_DELETE_EXPORT,a,b,c,d,e,f);
    /* Base doDelete still frees the native model and animation heap. */
    return 1;
}
static int bridge_stereo_install(unsigned actor,unsigned specialized) {
    /* Locate unrelocated instruction signatures, not regional fixed addresses.
     * Missing or ambiguous signatures disable only stereo admission. */
    unsigned create=of_rel_site(actor,0x91cc,4,0x7c0802a6u,0x90010074u,0xdbe10060u);
    unsigned change=of_rel_site(actor,0x91cc,28,0x54e007bdu,0x3d004330u,0x800302ccu);
    unsigned play=of_rel_site(actor,0x91cc,32,0x93e1001cu,0x7c9f2378u,0xfc000800u);
    unsigned init=of_rel_site(specialized,0x19588,8,0x90010044u,0x93e1003cu,0x93c10038u);
    unsigned main=of_rel_site(specialized,0x19588,20,0x8003088cu,0x2c000000u,0x41820010u);
    unsigned del=of_rel_site(specialized,0x19588,8,0x90010014u,0x93e1000cu,0x80a303acu);
    if(!create||!change||!play||!init||!main||!del)return 0;
    for(unsigned phase=0;phase<2;++phase){
        BRIDGE->patch_commit=phase;
        if(!bridge_patch(init,STEREO_INIT_EXPORT,0x9421ffc0u)||!bridge_patch(main,STEREO_MAIN_EXPORT,0x9421fff0u)||
           !bridge_patch(del,STEREO_DELETE_EXPORT,0x9421fff0u)){BRIDGE->patch_commit=1;return 0;}
    }
    BRIDGE->stereo_create=create;BRIDGE->stereo_change=change;BRIDGE->stereo_play=play;
    return 1;
}
/* Outdoor BED_WAIT owns collision; native player code owns the pose and
 * rejection sound. Use the native clip ID as the pending marker. Keep this
 * small adapter in the sidecar code bank rather than growing the draw bank. */
unsigned bridge_bed_reject(unsigned p,unsigned base,int dir) {
    unsigned clip=BWORD(p,0x2220);
    if(!dir){
        if(clip!=0x38&&clip!=0x39)return 0;
        unsigned anim=BWORD(p,0x3c8);
        volatile union {unsigned u;float f;} threshold;threshold.u=0x40a00000u;
        if(!anim||BCALL(0x802b0a08,int(*)(unsigned))(p+0x3c4)||
           BCALL(0x802b0980,float(*)(unsigned))(p+0x3c4)>=threshold.f)
            BCALL(base+0x23de4,void(*)(unsigned,int))(p,0x31);
        return 1;
    }
    if(dir!=1&&dir!=3)return 0;
    if(BWORD(base,0xe270)!=0x9421ffd0u||BWORD(base,0xe360)!=0x3880003cu||
       BWORD(base,0xe374)!=0x3880003du||(BWORD(base,0x24628)&0xffff0000u)!=0x3ce00000u)return 0;
    int attempt=dir==1?0x38:0x39, rejected=dir==1?0x3c:0x3d;
    if(!BCALL(0x800b63ec,unsigned(*)(int))(attempt)||!BCALL(0x800b63ec,unsigned(*)(int))(rejected))return 0;
    BWORD(p,0x2248)=dir;
    BCALL(base+0x24628,void(*)(unsigned,int,int))(p,attempt,0);
    return 1;
}
static void bridge_capacity_calls(unsigned base,unsigned start,unsigned end) {
    for(unsigned off=start;off<end;off+=4) {
        unsigned address=base+off,word=BWORD(address,0);
        if((word&0xfc000003u)!=0x48000001u) continue;
        int delta=(int)(word<<6)>>6;
        if(address+(delta&~3u)!=0x801627f4) continue;
        BWORD(address,0)=0x48000001u|((bridge_export(14)-address)&0x03fffffcu);
        bridge_flush(address);
    }
}
static int bridge_install(void) {
    /* Resolve the loaded RELs first, then validate every patch before writing. */
    unsigned actor=bridge_actor_module(),manager=bridge_manager_module(),specialized=bridge_rel(16,0x19588);
    if(!actor||!manager||!specialized) return 0;
    BRIDGE->actor_text=actor;BRIDGE->manager_text=manager;
    for(unsigned module=BWORD(0x800030c8,0),n=0;module && n<256;module=BWORD(module,4),++n)
        if(BWORD(module,0)==115) {
            BRIDGE->record_bank=(BWORD(BWORD(module,0x10),48)&~3u)+0x20;break;
        }
    /* Optional daFTR_c::getAnmFrame. The field tick remains available
     * if the linked module has no unique match. */
    BRIDGE->light_frame=of_rel_site(actor,0x91cc,12,0x93e1000cu,0x7c7f1b78u,0x386301c8u);
    /* Resolve the complete patch set before the first write. */
    unsigned actor_3ddc=of_rel_site(actor,0x91cc,28,0x93a10024u,0x93810020u,0x7c7c1b78u);
    if(!actor_3ddc)return 0;
    unsigned actor_7d4=of_rel_site(actor,0x91cc,8,0x90010024u,0x93e1001cu,0x3be00001u);
    if(!actor_7d4)return 0;
    unsigned actor_91c=of_rel_site(actor,0x91cc,20,0x93a10024u,0x7c7d1b78u,0x81830060u);
    if(!actor_91c)return 0;
    unsigned actor_52e4=of_rel_site(actor,0x91cc,4,0x7c0802a6u,0x900100e4u,0x396100e0u);
    if(!actor_52e4)return 0;
    unsigned actor_5598=of_rel_site(actor,0x91cc,20,0x81830060u,0x7c761b78u,0x7c972378u);
    if(!actor_5598)return 0;
    unsigned actor_46cc=of_rel_site(actor,0x91cc,12,0x93e1003cu,0x93c10038u,0x7c7e1b78u);
    if(!actor_46cc)return 0;
    unsigned actor_4798=of_rel_site(actor,0x91cc,32,0x93c10028u,0x7c7e1b78u,0x386303b0u);
    if(!actor_4798)return 0;
    unsigned actor_4870=of_rel_site(actor,0x91cc,36,0x2c030000u,0x40820038u,0x819f0060u);
    if(!actor_4870)return 0;
    unsigned actor_33cc=of_rel_site(actor,0x91cc,56,0x819f0060u,0x7fe3fb78u,0x818c022cu);
    if(!actor_33cc)return 0;
    unsigned actor_335c=of_rel_site(actor,0x91cc,12,0x93e1000cu,0x7c7f1b78u,0x8003088cu);
    if(!actor_335c)return 0;
    unsigned actor_2214=of_rel_site(actor,0x91cc,4,0x83e1001cu,0x38600001u,0x83c10018u);
    if(!actor_2214)return 0;
    unsigned manager_3c0=of_rel_site(manager,0x5694,4,0x7c0802a6u,0x38600000u,0x90010014u);
    if(!manager_3c0)return 0;
    unsigned manager_10a0=of_rel_site(manager,0x5694,24,0x93c10018u,0x7c7e1b78u,0x48003d79u);
    if(!manager_10a0)return 0;
    unsigned manager_770=of_rel_site(manager,0x5694,4,0x7c0802a6u,0x90010054u,0x39610050u);
    if(!manager_770)return 0;
    unsigned manager_a20=of_rel_site(manager,0x5694,44,0x2c030000u,0x408200e0u,0x38600000u);
    if(!manager_a20)return 0;
    unsigned manager_3d30=of_rel_site(manager,0x5694,4,0x7c0802a6u,0x90010024u,0x39610020u);
    if(!manager_3d30)return 0;
    unsigned manager_33f8=of_rel_site(manager,0x5694,8,0x7c852378u,0x2c060000u,0x4d820020u);
    if(!manager_33f8)return 0;
    unsigned specialized_d18c=of_rel_site(specialized,0x19588,4,0x2c030000u,0x4082001cu,0x7fc3f378u);
    if(!specialized_d18c)return 0;
    for(unsigned phase=0;phase<2;++phase) {
    BRIDGE->patch_commit=phase;
    int ok=1;
    ok&=bridge_patch(manager_3c0,0,0x9421fff0);
    ok&=bridge_patch(manager_10a0,1,0x9421ffe0);
    ok&=bridge_patch(manager_770,2,0x9421ffb0);
    ok&=bridge_patch(manager_a20,3,0x9421ff70);
    ok&=bridge_patch(manager_3d30,4,0x9421ffe0);
    ok&=bridge_patch(actor_3ddc,5,0x9421ffd0);
    ok&=bridge_patch(actor_7d4,6,0x9421ffe0);
    ok&=bridge_patch(actor_91c,7,0x9421ffd0);
    ok&=bridge_patch(actor_52e4,8,0x9421ff20);
    ok&=bridge_patch(actor_5598,9,0x9421ff70);
    ok&=bridge_patch(actor_46cc,10,0x9421ffc0);
    ok&=bridge_patch(actor_4798,11,0x9421ffd0);
    ok&=bridge_patch(actor_4870,12,0x9421fff0);
    ok&=bridge_patch(actor_33cc,13,0x9421ffd0);
    ok&=bridge_patch(actor_335c,30,0x9421fff0);
    ok&=bridge_patch(0x800a9bf0,15,0x9421ffd0);
    ok&=bridge_patch(0x801067b4,22,0x9421ffe0);
    ok&=bridge_patch(0x80106678,23,0xa0040000);
    ok&=bridge_patch(0x80106724,24,0x9421ffe0);
    ok&=bridge_patch(0x8026ba84,33,0x9421ffb0);
    ok&=bridge_patch(0x8026bbd4,34,0x9421ffb0);
    ok&=bridge_patch(0x801cee24,35,0x9421ff50);
    ok&=bridge_patch(0x800a9a28,37,0x9421ffd0);
    ok&=bridge_call_patch(specialized_d18c,39,0x80073158);
    ok&=bridge_call_patch(actor_2214,44,manager_33f8);
    if(!ok) {BRIDGE->failure=1;return 0;}
    }
    bridge_capacity_calls(0,0x800a90fc,0x800a93bc);
    bridge_capacity_calls(manager,0xfd4,0x10a0);
    BRIDGE->stereo_ready=bridge_stereo_install(actor,specialized);
    BRIDGE->installed=1;
    return 1;
}
unsigned bridge_bank_get(unsigned,unsigned,unsigned,unsigned,unsigned,unsigned);
unsigned bridge_bank_release(unsigned,unsigned,unsigned,unsigned,unsigned,unsigned);
unsigned native_bridge_consider(unsigned item,unsigned x,unsigned z,unsigned rotation,unsigned pos,unsigned extent) {
    /* Attach one actor to a full-world placement record; repeated draws reuse it. */
    if(!bridge_outdoors()) return 0;
    NativeInstance *p=bridge_find(1,x,z,TOP_CURRENT!=0);
    /* An already registered actor does not need BITM or gyroid sequence
     * metadata resolved for each foreground draw. Keep native liveness checks. */
    if(p&&p->item==item&&p->actor&&BRIDGE->installed&&BRIDGE->manager_id&&
       bridge_live(BRIDGE->manager_id)==BRIDGE->manager&&bridge_live(p->actor_id)==p->actor){
        if(!BRIDGE->streaming)p->last_seen=BRIDGE->ticks;
        return 1;
    }
    unsigned short plain=item&0xfffc;
    void *bank=BCALL(0x800c24cc,void *(*)(void))();
    unsigned char *bitm=BCALL(0x800c27e0,void *(*)(void *,unsigned short *))(bank,&plain);
    if(!bitm) return 0;
    unsigned func=bitm[0x171];
    if(!native_behavior_admitted(func)&&func!=0x1f&&func!=0x20)return 0;
    if(!BRIDGE->installed&&!bridge_install()) return 0;
    if((func==0x1f||func==0x20)&&!BRIDGE->stereo_ready)return 0;
    if(BRIDGE->manager_id && bridge_live(BRIDGE->manager_id)!=BRIDGE->manager) { BRIDGE->manager_id=0;BRIDGE->manager=0;BRIDGE->installed=0;BRIDGE->actor_text=BRIDGE->manager_text=0;return 1; }
    if(!BRIDGE->manager_id) {
        unsigned parent=BCALL(0x80162c08,unsigned (*)(void))();
        BRIDGE->creating_manager=1;
        unsigned manager=BCALL(0x802acee8,unsigned (*)(unsigned,unsigned,unsigned,unsigned))(0x47,parent,0,0);
        BRIDGE->creating_manager=0;
        if(!manager) {BRIDGE->failure=2;return 0;}
        BRIDGE->manager=manager;BRIDGE->manager_id=BWORD(manager,0);
    }
    if(p&&p->item!=item) {
        if(p->actor_id) return 1;
        p->item=item;p->rotation=rotation;p->switch_state=!(bitm[0x188]&1);p->model_ready=p->requested_until=0;p->attempt_tick=0;p->state_hint=0;p->unwanted_since=0;p->audio_profile=bridge_audio_profile(func,bitm,item);
    }
    if(!p) {
        void *heap=*(void **)0x8074f054;
        unsigned total=BCALL(0x80440230,unsigned (*)(void *))(heap);
        unsigned largest=BCALL(0x80440238,unsigned (*)(void *,int))(heap,32);
        if(!furniture_memory_safe(total,largest,sizeof(*p)+32))return 1;
        p=BCALL(0x804401a8,void *(*)(void *,unsigned,int))(heap,sizeof(*p),4);
        if(!p) return 1;
        BCALL(0x8000443c,void *(*)(void *,int,unsigned))(p,0,sizeof(*p));
        p->layer=TOP_CURRENT!=0;p->identity=++BRIDGE->registry.next_identity;p->field=1;p->item=item;
        p->x=x;p->z=z;p->rotation=rotation;p->width=extent>>16;p->depth=extent&0xffff;
        p->switch_state=!(bitm[0x188]&1);p->audio_profile=bridge_audio_profile(func,bitm,item);
        p->next=BRIDGE->registry.instances;BRIDGE->registry.instances=p;
    }
    if(TOP_CURRENT)p->switch_state=TOP_CURRENT->flags&1;
    else if(p->lifecycle<NATIVE_RESERVED) {
        SideState *states=(SideState *)LIVE_STATES;
        for(unsigned i=0;i<128;++i)
            if(states[i].id==item&&states[i].x==x&&states[i].z==z) {p->switch_state=(states[i].angle>>3)&1;break;}
    }
    if(!BRIDGE->streaming)p->last_seen=BRIDGE->ticks;
    if(BRIDGE->suppress_create) {if(p->lifecycle==NATIVE_UNLOADED)p->lifecycle=NATIVE_PENDING;return 1;}
    /* Ranking still chooses the same actors. Admit prepared candidates over
     * subsequent foreground frames instead of constructing the whole batch
     * during one streaming scan. Pinned actors retain the existing priority. */
    if(!TOP_CURRENT&&!BRIDGE->streaming&&!p->actor&&!p->pinned&&
       !(p->requested_until&&(int)(p->requested_until-BRIDGE->ticks)>0))return 1;
    if(p->actor_id&&bridge_live(p->actor_id)!=p->actor)
        native_retired(&BRIDGE->registry,p,p->generation);
    if(p->actor) return 1; /* Draw adapter supplies the interpolated pose. */
    if(!p->model_ready)return 1;
    if(p->lifecycle<NATIVE_RESERVED&&BRIDGE->registry.reserved>=NATIVE_ACTOR_CAPACITY)return 1;
    if(BRIDGE->admission_tick!=BRIDGE->ticks){BRIDGE->admission_tick=BRIDGE->ticks;BRIDGE->admission_count=0;}
    /* Cool down a failed/pending candidate so that it cannot starve others.
     * This is an admission work budget, not a limit on live furniture. */
    if(BRIDGE->admission_count>=4|| (p->attempt_tick&&(int)(BRIDGE->ticks-p->attempt_tick)<0))return 1;
    ++BRIDGE->admission_count;p->attempt_tick=BRIDGE->ticks+16;
    if(!bridge_audio_prepare(p->audio_profile))return 1;
    if(!p->layer&&bridge_scene()==0 && !p->actor && !(bitm[0x188]&2)) {
        unsigned player=BCALL(0x800fbc7c,unsigned (*)(unsigned))(4);
        float *position=(float *)pos;
        if(player) {
            float *at=(float *)(player+0x64);
            unsigned px=((int)at[0])>>5,pz=((int)at[2])>>5;
            if(px>=x && pz>=z && px-x<p->width && pz-z<p->depth)return 1;
        }
        volatile union {unsigned bits;float value;} radius,step,zero;
        radius.bits=0x41000000;step.bits=0x42000000;zero.bits=0;
        for(unsigned dz=0;dz<p->depth;++dz)for(unsigned dx=0;dx<p->width;++dx) {
            float point[3]={position[0],position[1],position[2]};
            if(dx) point[0]+=step.value;
            if(dz) point[2]+=step.value;
            if(!BCALL(BRIDGE->actor_text+0x5980,int (*)(float *,int,float,float,float,float))
                (point,1,radius.value,radius.value,radius.value,zero.value))return 1;
        }
    }
    if(!native_reserve(&BRIDGE->registry,p)) return 1;
    if(BBYTE(BRIDGE->manager,0x0a)!=1) return 1;
    unsigned profile=BCALL(0x800c1ca8,unsigned (*)(unsigned))(func);
    unsigned short resource_slot=0xffff;
    unsigned resource=bridge_bank_get(BRIDGE->record_bank,(unsigned)&resource_slot,0,0,0,0);
    if(!resource) {native_retired(&BRIDGE->registry,p,p->generation);p->failure=4;return 1;}
    p->resource_slot=resource_slot;
    p->lifecycle=NATIVE_CREATING;BRIDGE->creating=p;
    unsigned info=(plain<<16)|((x&31)<<11)|((rotation&3)<<9)|((z&63)<<2);
    unsigned actor=BCALL(0x8000be34,unsigned (*)(unsigned,unsigned,unsigned,void *,void *))
        (profile,BRIDGE->manager,info,(void *)pos,0);
    BRIDGE->creating=0;
    if(!actor) {bridge_bank_release(BRIDGE->record_bank,(unsigned)&resource_slot,0,0,0,0);native_retired(&BRIDGE->registry,p,p->generation);p->failure=3;return 1;}
    /* createChild constructs now, but native create() can run on a later frame.
     * Bind mRecSlot before the deferred getHeap() call. */
    BHALF(actor,0x3a4)=resource_slot;
    p->actor=actor;p->actor_id=BWORD(actor,0);return 1;
}
/* Private mannequin copies for the shared model-only display cache. */
unsigned native_bridge_display_file(unsigned heap){
 if(!BRIDGE->installed||!BRIDGE->manager_id||bridge_live(BRIDGE->manager_id)!=BRIDGE->manager||BBYTE(BRIDGE->manager,0xa)!=1)return 0;
 unsigned loader=0;
 for(unsigned m=BWORD(0x800030c8,0),n=0;m>=0x80004000&&m<0x81800000&&n<256;m=BWORD(m,4),++n)
  if(BWORD(m,0)==115){loader=(BWORD(BWORD(m,0x10),48)&~3u)+0x44;break;}
 if(!loader)return 0;
 volatile unsigned name[6];name[0]=0x696e745f;name[1]=0x6d616e6e;name[2]=0x65717569;name[3]=0x6e2e6272;name[4]=0x72657300;name[5]=0;
 if(!BCALL(BRIDGE->manager_text+0x2ac,unsigned (*)(unsigned,const void*))(loader,(const void*)name))return 0;
 return BCALL(BRIDGE->manager_text+0x204,unsigned (*)(unsigned,const void*,unsigned))(loader,(const void*)name,heap);
}
static unsigned short *bridge_tile(unsigned field,NativeInstance*p){
 if(p->layer){
  TableItem*t=table_at(p->x,p->z);
  if(!t)p->field=0;
  return t?&t->item:0;
 }
 return field?BCALL(0x8008c850,unsigned short *(*)(unsigned,int,int,int))(field,p->x,p->z,0):0;
}
unsigned native_bridge_tick(void) {
    /* Finish lifecycle transitions and retry pending placements each frame. */
    ++BRIDGE->ticks;
    table_net_tick();
    if(bridge_scene()==0){
        if((BRIDGE->ticks&15)==1)transfer_sound_install();
        table_install();
    }
    bridge_rotation_tick();
    bridge_transfer_tick();
    unsigned talk_actor=BCALL(0x8018f470,unsigned (*)(void))();
    BRIDGE->registry.pending=0;
    unsigned retiring=0;
    for(NativeInstance *p=BRIDGE->registry.instances;p;p=p->next)if(p->lifecycle==NATIVE_DELETING)++retiring;
    unsigned field=BCALL(0x80190c44,unsigned (*)(unsigned))(CITY_ACTIVE?0:1);
    for(NativeInstance *p=BRIDGE->registry.instances;p;p=p->next) {
        if(p->actor && p->actor==talk_actor)p->pinned=1;
        if(!native_recently_visible(p,BRIDGE->ticks))p->model_ready=0;
        if(!p->actor_id) {
            unsigned short *tile=bridge_tile(field,p);
            if(tile && *tile!=p->item) p->field=0;
            /* A manager that is still creating can reserve a slot before
             * there is an actor or heap. Release it if eligibility changes. */
            if(p->lifecycle==NATIVE_RESERVED&&!p->pinned&&
               (!p->field||(BRIDGE->scheduled&&!p->wanted&&!native_recently_visible(p,BRIDGE->ticks))))
                native_retired(&BRIDGE->registry,p,p->generation);
            if(p->field && p->lifecycle<NATIVE_RESERVED && native_recently_visible(p,BRIDGE->ticks))++BRIDGE->registry.pending;
            continue;
        }
        unsigned actor=bridge_live(p->actor_id);
        if(actor!=p->actor) {native_retired(&BRIDGE->registry,p,p->generation);continue;}
        if(p->lifecycle==NATIVE_CREATING&&(BWORD(actor,0x3b4)&8))
            {
            native_publish(&BRIDGE->registry,p,p->generation,actor,p->actor_id);
            if(p->requested_until && (int)(p->requested_until-BRIDGE->ticks)>0) {
                if(p->requested_switch) {
                    unsigned ac=actor+0x158,fn=BWORD(BWORD(ac,0),0x1c);
                    BCALL(fn,unsigned (*)(unsigned,unsigned,unsigned))(ac,p->requested_switch-1,0xff);
                }else BWORD(actor,0x3b4)|=0x40;
            }
            p->requested_until=p->requested_switch=0;
        }
        unsigned short *tile=bridge_tile(field,p);
        int removed=!p->field || (tile && *tile!=p->item);
        if(removed&&!p->pinned)p->field=0;
        /* executeLamp updates the material outdoors but only sets its target
         * in a lamp room. Supply the missing dSTR::light_c::set call without
         * triggering indoor switch counting, home flags or room lighting. */
        if(!removed&&p->lifecycle==NATIVE_ACTIVE&&BWORD(actor,0x394)){
            unsigned bitm=BWORD(actor,0x3a0),lamp=bitm?BBYTE(bitm,0x187)>>6:0;
            if((lamp==1||lamp==2)&&!!BWORD(actor,0x384)!=!!BBYTE(actor,0x409)){
                volatile union {unsigned bits;float value;} speed;speed.bits=0x3dcccccd;
                BCALL(LIGHT_SWITCH,int(*)(unsigned,int,int,int,float))
                    (actor+0x380,BBYTE(actor,0x409)!=0,1,lamp==1,speed.value);
            }
        }
        if(p->layer){
            TableItem*t=table_at(p->x,p->z);
            if(!t)removed=1;
            else if(TABLE_NET->role!=2&&!removed&&p->lifecycle==NATIVE_ACTIVE)t->flags=(t->flags&~1u)|(BBYTE(actor,0x409)!=0);
        }else if(!removed && (BWORD(actor,0x3b4)&8)&&!bridge_is_stereo(p)) {
            SideState *states=(SideState *)LIVE_STATES,*state=0,*empty=0;
            if(p->state_hint&&p->state_hint<=128){
                SideState *hint=states+p->state_hint-1;
                if(hint->id==p->item&&hint->x==p->x&&hint->z==p->z)state=hint;
            }
            if(!state)for(unsigned i=0;i<128;++i) {
                if(states[i].id==p->item&&states[i].x==p->x&&states[i].z==p->z) {state=states+i;break;}
                if(!states[i].id&&!empty) empty=states+i;
            }
            if(!state&&empty) {state=empty;state->id=p->item;state->x=p->x;state->z=p->z;state->angle=0;state->song=0xfff1;state->index=0;}
            p->switch_state=BBYTE(actor,0x409)!=0;
            p->state_hint=state?(unsigned)(state-states)+1:0;
            if(state){unsigned angle=(state->angle&~11u)|(p->rotation&3)|(p->switch_state?8:0);if(state->angle!=angle)state->angle=angle;}
        }
        /* Removed items retire immediately; ordinary streaming retires at
         * most two in flight, independently from archive requests. */
        if((removed||(!native_recently_visible(p,BRIDGE->ticks)&&retiring<2u))&&!p->pinned&&p->lifecycle!=NATIVE_DELETING) {
            ++retiring;p->lifecycle=NATIVE_DELETING;BCALL(0x802ac8d8,void (*)(unsigned))(actor);
        }
    }
    NativeInstance **link=&BRIDGE->registry.instances;
    while(*link) {
        NativeInstance *p=*link;
        if(!p->field&&!p->actor_id&&p->lifecycle<NATIVE_RESERVED) {
            *link=p->next;bridge_forget(p);
            BCALL(0x80440220,void (*)(void *,void *))(*(void **)0x8074f054,p);
        }else link=&p->next;
    }
    bridge_audio_trim();
    return BRIDGE->registry.reserved;
}
unsigned bridge_request_switch(unsigned,unsigned,unsigned,unsigned,unsigned,unsigned);
__attribute__((section(".extra"))) unsigned native_bridge_tap(unsigned x,unsigned z,unsigned query,unsigned tx,unsigned tz) {
    TableItem*t=table_at(tx,tz);
    NativeInstance *p=t&&t->x==x&&t->z==z?bridge_find(1,tx,tz,1):bridge_find(1,x,z,0);
    if(!p)return 0;
    if(bridge_is_stereo(p))return 0; /* existing outdoor catalog tap owns music */
    if((p->audio_profile>>24)>=0x16 && (p->audio_profile>>24)<=0x1a)return 0;
    if(query)return 1;
    /* Gyroid executeDance waits for an acknowledged OFF switch. Dispatch the
     * native transition directly instead of leaving its toggle request on
     * the indoor room-map relay path. */
    if((p->audio_profile>>24)==0x25){
        unsigned sw=!(p->actor?BBYTE(p->actor,0x409):p->switch_state);
        if(p->lifecycle==NATIVE_ACTIVE)return bridge_request_switch(p->actor,sw,0xff,0,0,0);
        p->requested_switch=sw+1;p->requested_until=BRIDGE->ticks+120;p->wanted=1;return 1;
    }
    if(p->lifecycle!=NATIVE_ACTIVE) {p->requested_until=BRIDGE->ticks+120;p->wanted=1;return 1;}
    BWORD(p->actor,0x3b4)|=0x40;return 1;
}


unsigned bridge_request_switch(unsigned actor,unsigned sw,unsigned param,unsigned arg,unsigned send,unsigned unused) {
    NativeInstance *p=bridge_actor(actor);
    if(!p) return bridge_original(15,actor,sw,param,arg,send,unused);
    if(bridge_is_stereo(p))return 0; /* never dispatch indoor audio switch */
    unsigned ac=actor+0x158;
    unsigned fn=BWORD(BWORD(ac,0),0x1c);
    unsigned result=BCALL(fn,unsigned (*)(unsigned,unsigned,unsigned))(ac,sw,param);
    /* A cannon actor carries the off-screen projectile animation. Keep its
     * native owner alive for the entire ON state; executeOn switches it off
     * at the original animation end, which releases the pin. */
    if(result && BBYTE(BWORD(actor,0x3a0),0x171)==0x33 && sw<=1)p->pinned=(sw==1);
    return result;
}
unsigned bridge_set_switch(unsigned actor,unsigned sw,unsigned param,unsigned arg,unsigned send,unsigned unused) {
    if(!bridge_actor(actor))return bridge_original(37,actor,sw,param,arg,send,unused);
    return bridge_request_switch(actor,sw,param,arg,send,unused);
}
unsigned native_bridge_cannon_ground(unsigned x,unsigned z,unsigned actor) {
    /* Placement eligibility is an indoor wall boundary test in executeOn.
     * Outdoors rivers/cliffs/acre scenery must not stop an airborne Bullet
     * Bill. Keep the original animation and its normal completion/reset. */
    if(bridge_actor(actor))return 1;
    return BCALL(0x80073158,unsigned (*)(unsigned,unsigned))(x,z);
}
unsigned native_bridge_storage(unsigned x,unsigned z,unsigned sw) {
    NativeInstance *p=bridge_find(1,x,z,0);
    if(!p || (sw!=1&&sw!=3))return 0;
    unsigned func=p->actor?BBYTE(BWORD(p->actor,0x3a0),0x171):(p->audio_profile>>24);
    if(func<0x16||func>0x1a)return 0;
    if(p->lifecycle==NATIVE_ACTIVE)return bridge_request_switch(p->actor,sw,0xff,0,0,0);
    p->requested_switch=sw+1;p->requested_until=BRIDGE->ticks+180;p->wanted=1;return 1;
}
unsigned native_bridge_preflight(void) {return BRIDGE->registry.reserved<64;}
unsigned native_bridge_shutdown(void) {
    if(BRIDGE->manager_id && bridge_live(BRIDGE->manager_id)==BRIDGE->manager) {
        BCALL(0x802ac8d8,void (*)(unsigned))(BRIDGE->manager);
        return 0;
    }
    NativeInstance *p=BRIDGE->registry.instances;
    while(p) {
        bridge_forget(p);
        NativeInstance *next=p->next;
        BCALL(0x80440220,void (*)(void *,void *))(*(void **)0x8074f054,p);
        p=next;
    }
    BCALL(0x8000443c,void *(*)(void *,int,unsigned))(&BRIDGE->registry,0,sizeof(BRIDGE->registry));
    bridge_audio_release();
    bridge_transfer_clear();LAST_MOVE->item=0;
    BRIDGE->manager_id=BRIDGE->manager=0;
    BRIDGE->installed=0;BRIDGE->stereo_ready=0;
    BRIDGE->actor_text=BRIDGE->manager_text=0;
    return 1;
}

unsigned native_bridge_move(unsigned x,unsigned z,unsigned nx,unsigned nz,unsigned rotation) {
    bridge_rotation_move(x,z,nx,nz,rotation);
    NativeInstance *p=bridge_find(1,x,z,0);
    if(!p) return 0;
    NativeInstance *target=bridge_find(1,nx,nz,0);
    if(target && target!=p) {
        /* A previously unloaded placement at the destination must not steal
         * the moved instance's identity or leave two owners of one anchor. */
        target->field=0;target->wanted=target->pinned=0;
        if(target->actor_id&&target->lifecycle!=NATIVE_DELETING) {
            target->lifecycle=NATIVE_DELETING;
            if(bridge_live(target->actor_id)==target->actor)
                BCALL(0x802ac8d8,void (*)(unsigned))(target->actor);
        }
    }
    if((p->rotation^rotation)&1) {unsigned w=p->width;p->width=p->depth;p->depth=w;}
    p->x=nx;p->z=nz;p->rotation=rotation;p->requested_until=p->requested_switch=0;p->state_hint=0;
    if(p->actor&&bridge_live(p->actor_id)==p->actor){
        BHALF(p->actor,0x7e)=rotation<<14;
        BCALL(0x80081a68,void (*)(unsigned,unsigned))(p->actor,(nz<<7)|nx|(p->layer<<14));
    }
    return 1;
}

unsigned bridge_bank_create(unsigned bank,unsigned heap,unsigned size,unsigned num,unsigned e,unsigned f) {
    if(bank!=BRIDGE->record_bank) return bridge_original(22,bank,heap,size,num,e,f);
    if(BWORD(bank,4)) return BWORD(bank,8);
    if(num>64) return 0;
    unsigned descriptor_heap=BWORD(0x8074f054,0);
    if(!heap)heap=descriptor_heap;
    unsigned entries=BCALL(0x804401a8,unsigned (*)(unsigned,unsigned,int))(descriptor_heap,num*8,32);
    if(!entries) return 0;
    BCALL(0x8000443c,void *(*)(void *,int,unsigned))((void *)entries,0,num*8);
    BWORD(bank,0)=descriptor_heap;BWORD(bank,4)=heap;
    BWORD(bank,8)=num;BWORD(bank,12)=entries;BWORD(bank,16)=0;BHALF(bank,20)=0;
    return num;
}
unsigned bridge_bank_get(unsigned bank,unsigned slot,unsigned c,unsigned d,unsigned e,unsigned f) {
    if(bank!=BRIDGE->record_bank) return bridge_original(23,bank,slot,c,d,e,f);
    unsigned entries=BWORD(bank,12),count=BWORD(bank,8),index=BHALF(slot,0);
    if(BRIDGE->creating && index==0xffff) {
        index=BRIDGE->creating->resource_slot;BHALF(slot,0)=index;
    }
    if(index<count) return BWORD(entries,index*8);
    for(unsigned i=0;i<count;++i) if(!BBYTE(entries,i*8+4)) {
        unsigned parent=BWORD(bank,4);
        unsigned cost=BCALL(0x802adea8,unsigned (*)(unsigned,unsigned))(0x8400,32);
        unsigned total=BCALL(0x80440230,unsigned (*)(unsigned))(parent);
        unsigned largest=BCALL(0x80440238,unsigned (*)(unsigned,int))(parent,32);
        /* The town already consumes most of localHeap_p. Use unreserved
         * root MEM2 space for the same native child heap when necessary;
         * never spill optional actors into the small MEM1 game heap. */
        if(!furniture_memory_safe(total,largest,cost)) {
            parent=BWORD(0x8074e888,0);
            if(!parent)return 0;
            total=BCALL(0x80440230,unsigned (*)(unsigned))(parent);
            largest=BCALL(0x80440238,unsigned (*)(unsigned,int))(parent,32);
        }
        if(!furniture_memory_safe(total,largest,cost))return 0;
        unsigned name[2];name[0]=0x4f464e00;name[1]=0;
        unsigned heap=BCALL(0x802add18,unsigned (*)(unsigned,unsigned,void *,unsigned,unsigned))
            (0x8400,parent,name,32,0);
        if(!heap) return 0;
        BWORD(entries,i*8)=heap;BBYTE(entries,i*8+4)=1;
        BHALF(slot,0)=i;++BWORD(bank,16);return heap;
    }
    return 0;
}
unsigned bridge_bank_release(unsigned bank,unsigned slot,unsigned c,unsigned d,unsigned e,unsigned f) {
    if(bank!=BRIDGE->record_bank) return bridge_original(24,bank,slot,c,d,e,f);
    unsigned i=BHALF(slot,0),entries=BWORD(bank,12);
    if(i>=BWORD(bank,8)) return 0;
    unsigned heap=BWORD(entries,i*8);
    if(heap) BCALL(0x802ade28,void (*)(unsigned))(heap);
    BWORD(entries,i*8)=0;BBYTE(entries,i*8+4)=0;BHALF(slot,0)=0xffff;
    if(BWORD(bank,16)) --BWORD(bank,16);
    return 0;
}

unsigned native_bridge_pin(unsigned x,unsigned z,unsigned pin) {
    if(pin==2) {for(NativeInstance *p=BRIDGE->registry.instances;p;p=p->next)
        p->pinned=bridge_transfer_pin(p)||(p->actor&&bridge_live(p->actor_id)==p->actor&&
            (p->audio_profile>>24)==0x33&&BBYTE(p->actor,0x409)==1);
        return 1;}
    NativeInstance *p=bridge_find(1,x,z,0);
    if(p) p->pinned=pin;
    return p!=0;
}
unsigned native_bridge_interactable(unsigned x,unsigned z) {
    (void)x;(void)z;return 1; /* Physical furniture does not disappear at a view boundary. */
}
unsigned native_bridge_pickup_ready(unsigned x,unsigned z){
 NativeInstance*p=bridge_find(1,x,z,0);
 if(native_bridge_transfer_busy(x,z)||!native_bridge_transfer_cell_free(x,z))return 0;
 if(!p)return 1;
 if(p->pinned||(p->requested_until&&(int)(p->requested_until-BRIDGE->ticks)>0))return 0;
 if(p->lifecycle==NATIVE_DELETING)return 0;
 return !p->actor_id||(bridge_live(p->actor_id)==p->actor&&BWORD(p->actor,0x3ac)==1);
}
unsigned native_bridge_owned(unsigned x,unsigned z) {
    NativeInstance *p=bridge_find(1,x,z,0);
    return p!=0;
}

/* Foreground eligibility with a common screen-center priority for actor and
 * shared-model admission. Active interactions/contact precede ordinary views. */
unsigned native_bridge_stream(unsigned manager) {
    /* Rank visible field entries once per interval and admit at most 64 actors. */
    if(!manager || !BRIDGE->installed || BRIDGE->ticks-BRIDGE->schedule_tick<8)return 0;
    unsigned list=manager+0x10,count=BHALF(list,8);
    if(count>640 || BHALF(list,10)!=0)return 0;
    unsigned chosen[64],scores[64],used=0,entry=0;
    BRIDGE->streaming=1;BRIDGE->suppress_create=1;
    for(unsigned i=0;i<count;++i) {
        entry=BCALL(0x8022a3f0,unsigned (*)(unsigned,unsigned))(list,entry);
        if(!((entry>=0x80004000u&&entry<0x81800000u-0x88u)||(entry>=0x90000000u&&entry<0x94000000u-0x88u))||(entry&3u)){
            /* A partial foreground traversal is not evidence of invisibility. */
            BRIDGE->suppress_create=BRIDGE->streaming=0;return 0;
        }
        unsigned item=BHALF(entry,0x4a);
        if(BBYTE(entry,0x44)&1)continue; /* flying icons/transfer draws are not placements */
        if(item<0x9000||item>0xcfff||(item&3)!=3)continue;
        float *position=(float *)(entry+0x14);
        unsigned x=((int)position[0])>>5,z=((int)position[2])>>5;
        unsigned short plain=item&0xfffc;
        void *bank=BCALL(0x800c24cc,void *(*)(void))();
        unsigned char *bitm=BCALL(0x800c27e0,void *(*)(void *,unsigned short *))(bank,&plain);
        if(!bitm || !outdoor_display_kind(bitm[0x166]))continue;
        if(moved_entry(item,x,z))continue;
        unsigned rotation=native_bridge_rotation_get(item,x,z)&3;
        unsigned size=bitm[0x179]>>4;
        unsigned width=1+(size==2||(size==1&&!(rotation&1)));
        unsigned depth=1+(size==2||(size==1&&(rotation&1)));
        if(!native_bridge_consider(item,x,z,rotation,(unsigned)position,(width<<16)|depth))continue;
        NativeInstance *p=bridge_find(1,x,z,0);
        if(!p || (!p->pinned&&!native_bridge_visible_entry(entry)))continue;
        /* Native frustum visibility is authoritative even if a particular
         * foreground entry skipped its draw (e.g. native actor owns it). */
        p->last_seen=BRIDGE->ticks;
        unsigned score=native_bridge_entry_priority(entry);
        unsigned at=0;
        while(at<used) {
            unsigned other=chosen[at];float *op=(float *)(other+0x14);
            unsigned ox=((int)op[0])>>5,oz=((int)op[2])>>5;
            if(score<scores[at] || (score==scores[at] && (z<oz||(z==oz&&x<ox))))break;
            ++at;
        }
        if(at>=64)continue;
        if(used<64)++used;
        for(unsigned j=used-1;j>at;--j) {chosen[j]=chosen[j-1];scores[j]=scores[j-1];}
        chosen[at]=entry;scores[at]=score;
    }
    if(BCALL(0x8022a3f0,unsigned (*)(unsigned,unsigned))(list,entry)){
        BRIDGE->suppress_create=BRIDGE->streaming=0;return 0;
    }
    BRIDGE->suppress_create=0;
    for(NativeInstance *p=BRIDGE->registry.instances;p;p=p->next)p->wanted=p->pinned||(p->layer&&native_recently_visible(p,BRIDGE->ticks));
    for(unsigned i=0;i<used;++i) {
        float *position=(float *)(chosen[i]+0x14);
        NativeInstance *p=bridge_find(1,((int)position[0])>>5,((int)position[2])>>5,0);
        if(p)p->wanted=1;
    }
    BRIDGE->scheduled=1;BRIDGE->schedule_tick=BRIDGE->ticks;
    for(NativeInstance *p=BRIDGE->registry.instances;p;p=p->next){
        if(p->wanted)p->unwanted_since=0;
        else if(!p->unwanted_since)p->unwanted_since=BRIDGE->ticks;
    }
    unsigned need=0;
    for(NativeInstance *p=BRIDGE->registry.instances;p;p=p->next)
        if(p->wanted&&p->model_ready&&p->lifecycle<NATIVE_RESERVED&&
           (!p->attempt_tick||(int)(BRIDGE->ticks-p->attempt_tick)>=0))++need;
    unsigned free_slots=BRIDGE->registry.reserved<NATIVE_ACTOR_CAPACITY?NATIVE_ACTOR_CAPACITY-BRIDGE->registry.reserved:0;
    unsigned replace=need>free_slots?need-free_slots:0;
    unsigned retiring=0;
    for(NativeInstance *p=BRIDGE->registry.instances;p;p=p->next)if(p->lifecycle==NATIVE_DELETING)++retiring;
    for(NativeInstance *p=BRIDGE->registry.instances;p&&retiring<2u;p=p->next)
        if(p->actor_id&&!p->wanted&&!p->pinned&&p->lifecycle!=NATIVE_DELETING&&
           (!native_recently_visible(p,BRIDGE->ticks)||
            (replace&&p->unwanted_since&&BRIDGE->ticks-p->unwanted_since>=60u))) {
            if(replace)--replace;
            ++retiring;
            p->lifecycle=NATIVE_DELETING;
            unsigned actor=bridge_live(p->actor_id);
            if(actor==p->actor)BCALL(0x802ac8d8,void (*)(unsigned))(actor);
        }
    /* One slow/failed model must not stall every independent actor. Each
     * candidate still checks its own model and audio readiness before reserving. */
    for(unsigned i=0;i<used;++i) {
        float *position=(float *)(chosen[i]+0x14);
        NativeInstance *p=bridge_find(1,((int)position[0])>>5,((int)position[2])>>5,0);
        if(p)native_bridge_consider(p->item,p->x,p->z,p->rotation,(unsigned)position,(p->width<<16)|p->depth);
    }
    BRIDGE->streaming=0;return used;
}

/* Position is already adjusted for native model pivot by the movement adapter. */
unsigned native_bridge_pose(unsigned x,unsigned z,unsigned position,unsigned yaw) {
    NativeInstance *p=bridge_find(1,x,z,TOP_CURRENT!=0);
    if(!p||!p->actor||p->lifecycle!=NATIVE_ACTIVE)return 0;
    BCALL(0x80004338,void *(*)(void *,const void *,unsigned))((void *)(p->actor+0x64),(void *)position,12);
    BHALF(p->actor,0x7e)=yaw;
    bridge_transfer_pose(p);
    BCALL(BRIDGE->actor_text+0x4ad8,void (*)(unsigned,int))(p->actor,0);
    /* Return the already validated pose owner for immediate draw-time
     * filtering only. No pointer survives the draw. */
    return p->actor;
}

/* Indoor actors use flat matrices. Outdoor models must follow the same world
 * curvature as foreground entries (dFgDraw::entry_c::drawModel). Keep the
 * actor's logical matrix flat for interactions; curve only model submission. */
unsigned bridge_calc_model(unsigned actor,unsigned matrix,unsigned c,unsigned d,unsigned e,unsigned f) {
    if(matrix || !bridge_actor(actor))return bridge_original(30,actor,matrix,c,d,e,f);
    float curved[12];
    /* MWCC passes mAng by address; the caller loads it with lhz from r30. */
    BCALL(0x8000bf3c,void (*)(float *,const float *,const short *))
        (curved,(const float *)(actor+0x64),(const short *)(actor+0x7e));
    unsigned bitm=BWORD(actor,0x3a0);
    if(bitm && (BBYTE(bitm,0x179)>>4)==1) {
        volatile union {unsigned bits;float value;} half;half.bits=0x41800000;
        /* Preserve daFTR_c::setMtx's local +16 X offset for 2x1 models. */
        for(unsigned row=0;row<12;row+=4)curved[row+3]+=curved[row]*half.value;
    }
    return bridge_original(30,actor,(unsigned)curved,c,d,e,f);
}

/* A lighting sample never grants ownership or wakes a retired actor.
 * Return zero for model-only. Pack the native KCOLOR3 alpha above the
 * presence bit and the low six bits of the instance's animation frame. */
unsigned native_bridge_light(unsigned x,unsigned z,unsigned layer,unsigned item,unsigned flame) {
    NativeInstance *p=bridge_find(1,x,z,layer);
    if(!p||p->item!=item||!p->actor||p->lifecycle!=NATIVE_ACTIVE||
       bridge_live(p->actor_id)!=p->actor)return 0;
    unsigned actor=p->actor,bitm=BWORD(actor,0x3a0);
    unsigned func=bitm?BBYTE(bitm,0x171):0;
    unsigned level=BBYTE(actor,0x409)?255:0,frame=0;
    /* daFTR_c::lamp_c::update uses the live value, even during fade-out.
     * daFtrFaw_c owns a separate fr_m at mLamps.mLamp[4]. */
    unsigned channel=actor+0x380;
    if(flame&&func==10&&BWORD(actor,0x94c))channel=actor+0x938;
    if(flame==1&&func!=10)level=255;
    else if(BWORD(channel,0x14)){
        volatile union {unsigned bits;float value;} scale;scale.bits=0x437f0000;
        level=(int)(*(float*)channel*scale.value);
    }
    if(level&&flame&&BRIDGE->actor_text&&BRIDGE->light_frame){
        frame=(int)BCALL(BRIDGE->light_frame,float(*)(unsigned))(actor);
        return 3|(level<<8)|((frame&63u)<<2);
    }
    return 2|(level<<8);
}

/* ready=2 queries ownership without changing resource readiness. */
unsigned native_bridge_model_ready(unsigned x,unsigned z,unsigned ready) {
    NativeInstance *p=bridge_find(1,x,z,TOP_CURRENT!=0);
    if(!p)return 0;
    if(ready!=2)p->model_ready=ready!=0;
    return p->actor && p->lifecycle==NATIVE_ACTIVE && bridge_live(p->actor_id)==p->actor && (BWORD(p->actor,0x3b4)&8);
}
/* Same camera/frustum/curvature path as dFgDraw::entry_c::draw, with a
 * one-tile resource margin to avoid cache churn at the viewport edge. */
unsigned native_bridge_visible_entry(unsigned entry) {
    if(!entry)return 0;
    float *pos=(float *)(entry+0x14);
    NativeInstance *p=bridge_find(1,((int)pos[0])>>5,((int)pos[2])>>5,0);
    if(p&&p->pinned)return 1;
    if(BBYTE(entry,0x44)&4)return 0;
    unsigned player=BCALL(0x800fbc7c,unsigned (*)(unsigned))(4);
    if(player){
        float *at=(float *)(player+0x64),dx=at[0]-pos[0],dz=at[2]-pos[2];
        volatile union {unsigned bits;float value;} near_sq;near_sq.bits=0x45c80000; /* 80 units squared */
        if(dx*dx+dz*dz<=near_sq.value)return 1;
    }
    unsigned camera=BCALL(0x80162bf8,unsigned (*)(void))();
    if(!camera)return 1; /* Unknown view must not trigger destructive eviction. */
    float point[3]={pos[0],pos[1],pos[2]},sphere[4];
    volatile union {unsigned bits;float value;} offset,margin;
    offset.bits=0x4119999a; margin.bits=0x42000000;
    float radius=*(float *)(entry+0x34);
    point[1]+=radius-offset.value;
    BCALL(0x800829d4,unsigned (*)(float *,const float *))(sphere,point);
    sphere[3]=radius+margin.value;
    return BCALL(0x802b7658,int (*)(unsigned,const float *))(camera+0x254,sphere)!=0;
}
/* dCamera::worldToScreen normalizes the curved scene coordinates to [0,1].
 * Use the same foreground bounding center as native frustum culling. */
unsigned native_bridge_entry_priority(unsigned entry){
    float *pos=(float *)(entry+0x14);
    unsigned x=((int)pos[0])>>5,z=((int)pos[2])>>5;
    NativeInstance *p=bridge_find(1,x,z,0),fallback;
    if(!p){fallback.pinned=fallback.requested_until=fallback.lifecycle=0;fallback.width=fallback.depth=0;p=&fallback;}
    if(p->pinned||(p->requested_until&&(int)(p->requested_until-BRIDGE->ticks)>0))return 0;
    unsigned player=BCALL(0x800fbc7c,unsigned (*)(unsigned))(4),camera=BCALL(0x80162bf8,unsigned (*)(void))();
    volatile union {unsigned bits;float value;} half,scale,offset,limit,tile,reach,unit_half,twotiles,zero;
    half.bits=0x3f000000;scale.bits=0x44800000;offset.bits=0x4119999a;
    limit.bits=0x46000000;tile.bits=0x42000000;reach.bits=0x44100000; /* 24 squared */
    unit_half.bits=0x41800000;twotiles.bits=0x42800000;zero.bits=0;
    unsigned score=0x3fffffff;int contact=0;
    if(camera){
        float point[3]={pos[0],pos[1]+*(float *)(entry+0x34)-offset.value,pos[2]},curved[3],sx,sy;
        BCALL(0x800829d4,unsigned (*)(float*,const float*))(curved,point);
        BCALL(0x8018a16c,void (*)(unsigned,float*,float*,const float*))(camera,&sx,&sy,curved);
        float dx=(sx-half.value)*scale.value,dy=(sy-half.value)*scale.value;
        if(dx>-limit.value&&dx<limit.value&&dy>-limit.value&&dy<limit.value)score=(unsigned)(int)(dx*dx+dy*dy);
    }
    if(player){
        float *at=(float *)(player+0x64);
        float pdx=at[0]-pos[0],pdz=at[2]-pos[2];
        volatile union {unsigned bits;float value;} weight;weight.bits=0x40800000;
        float distance=(pdx*pdx+pdz*pdz)*weight.value;
        if(distance>=zero.value&&distance<limit.value*limit.value){unsigned ps=(unsigned)(int)distance;if(ps<score)score=ps;}
        unsigned w=p->width,h=p->depth;
        if(!w||!h){
            unsigned short plain=BHALF(entry,0x4a)&0xfffc;
            unsigned char *b=BCALL(0x800c27e0,void*(*)(void*,unsigned short*))(BCALL(0x800c24cc,void*(*)(void))(),&plain);
            unsigned rotation=native_bridge_rotation_get(plain|3,x,z)&3;
            unsigned size=b?b[0x179]>>4:0;
            w=1+(size==2||(size==1&&!(rotation&1)));h=1+(size==2||(size==1&&(rotation&1)));
        }
        float left=pos[0]-unit_half.value,top=pos[2]-unit_half.value;
        float right=left+(w==2?twotiles.value:tile.value),bottom=top+(h==2?twotiles.value:tile.value);
        float dx=at[0]<left?left-at[0]:at[0]>right?at[0]-right:zero.value;
        float dz=at[2]<top?top-at[2]:at[2]>bottom?at[2]-bottom:zero.value;
        contact=dx*dx+dz*dz<=reach.value;
    }
    return native_priority(p,score,contact,BRIDGE->ticks);
}
/* Model resources are private cache copies. Retire their unpinned actors and
 * clear readiness so they cannot immediately reclaim a lower-priority slot. */
unsigned native_bridge_unload_model(unsigned item,unsigned commit){
    if(bridge_transfer_item_pin(item))return 0;
    for(NativeInstance*p=BRIDGE->registry.instances;p;p=p->next)
        if((p->item&0xfffc)==item&&(p->pinned||(p->requested_until&&(int)(p->requested_until-BRIDGE->ticks)>0)))return 0;
    if(!commit)return 1;
    for(NativeInstance*p=BRIDGE->registry.instances;p;p=p->next)if((p->item&0xfffc)==item){
        /* The foreground cache is a separate native loader. The actor
         * owns its own resource heap (bridge_bank_get); never retire a
         * live/creating actor just because a foreground copy was evicted. */
        if(!p->actor_id){
            p->model_ready=0;
            if(p->lifecycle==NATIVE_RESERVED)native_retired(&BRIDGE->registry,p,p->generation);
        }
    }
    return 1;
}
#include "furniture_rotations.c"
#include "furniture_transfers.c"
#include "native_audio.c"
#include "tabletop.c"
#include "table_session.c"
