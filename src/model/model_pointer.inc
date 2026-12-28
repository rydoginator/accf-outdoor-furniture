/* The existing menu_available hook feeds native dAcUitag::canOpenTab.
 * Bit 0 remains the storage/music menu lock; bit 1 is a furniture grab.
 * The native tab state handles hiding, input suppression and restoration. */
#define FURNITURE_GRAB_HUD WORD(0x807ff8f0u,0)
static void grab_hud(int active){
 if(active)FURNITURE_GRAB_HUD|=2u;
 else FURNITURE_GRAB_HUD&=~2u;
}
/* The original player input decoder calls isConfirmHeld (A or C). */
static int a_pressed(void){return FN(0x800fa754,int(*)(void))();}
/* Decode already-relocated BL imports in a verified native REL. The upper
 * bound is expressed as a span so regional_build.py does not try to relocate
 * a numeric MEM1 range limit as a native symbol. */
static u32 rel_native_import(u32 base,u32 off){
 if(!base)return 0;
 u32 call=base+off,insn=WORD(call,0);
 if((insn&0xfc000003u)!=0x48000001u)return 0;
 s32 delta=(s32)((insn&0x03fffffcu)<<6)>>6;
 u32 target=call+delta;
 return target-0x80004000u<0x006fc000u?target:0;
}
/* Integer to float without absolute compiler constant pools. */
static float frame_float(u32 n){volatile union {u32 i;float f;} v;v.i=0;if(n){u32 sh=31-__builtin_clz(n);v.i=((127+sh)<<23)|((n<<(23-sh))&0x7fffff);}return v.f;}
static int install_pickup_hooks(u32 base){
 u32 entry=base+0x256b4,call=base+0x3580;
 u32 target=0x80810000u+WORD(0x80810000u,72),bubble=0x80810000u+WORD(0x80810000u,80);
 u32 patch=0x48000000u|((target-entry)&0x03fffffcu);
 u32 bubble_patch=0x48000001u|((bubble-call)&0x03fffffcu);
 u32 original=0x48000001u|((0x801b0a5cu-call)&0x03fffffcu);
 if((WORD(entry,0)!=0x9421ffd0u&&WORD(entry,0)!=patch)||
    (WORD(call,0)!=original&&WORD(call,0)!=bubble_patch)||
    WORD(base,0x3440)!=0x7c7d1b78u||WORD(base,0x3578)!=0xb061000cu||WORD(base,0x357c)!=0x3861000cu)return 0;
 u32 stub=0x80810000u+WORD(0x80810000u,76);
 WORD(stub,4)=0x48000000u|((entry+4-stub-4)&0x03fffffcu);display_flush(stub+4);
 if(WORD(entry,0)!=patch){WORD(entry,0)=patch;display_flush(entry);}
 if(WORD(call,0)!=bubble_patch){WORD(call,0)=bubble_patch;display_flush(call);}
 return 1;
}
/* Hook only the room-pointer hold queries and the local input decoder.
 * Native checkPointerTarget still owns ray type, range, direction, offset,
 * no-talk and confirmation. All indoor calls use their original imports. */
static int pointer_hold_scene(void) __attribute__((used,noinline));
static void *pointer_hold_get(void*,int) __attribute__((used,noinline));
static void pointer_pad(void*) __attribute__((used,noinline));
static u32 pointer_bl(u32 call,u32 target){
 s32 d=(s32)(target-call);
 return (d&3)||d<-(1<<25)||d>=(1<<25)?0:0x48000001u|((u32)d&0x03fffffcu);
}
/* Native shovel swing classification (state 0x3e) runs before the
 * state 0x3f initializer allocates a foreground dig request. Use the
 * game's existing hard-obstacle result (7 -> state 0x41, anim 0x44)
 * rather than rejecting a hole after state 0x40 has started. */
static u32 shovel_bl_target(u32 call){
 u32 word=WORD(call,0);
 if((word&0xfc000003u)!=0x48000001u)return 0;
 return call+((s32)((word&0x03fffffcu)<<6)>>6);
}
static u16 *shovel_furniture_tile(void *player){
 if(!town())return 0;
 Cache *c=*(Cache**)(0x80810000u+12);
 if(c&&!mem((u32)c))c=0;
 int x=(s32)WORD(player,0x2190),z=(s32)WORD(player,0x2194);
 void *field=outdoor_field();
 u16 *raw=tile_at(field,x,z);
 if(!raw)return 0;
 if(footprint(*raw)>=0)return raw;
 return resolve_secondary(c,field,x,z,0);
}
static void shovel_classify(void *player) __attribute__((used,noinline));
static void shovel_classify(void *player){
 u32 call=(u32)__builtin_return_address(0)-4;
 /* Preserve native target calculation, tool state and terrain checks. */
 FN(call+0x560u,void(*)(void*))(player);
 /* 9 = valid flat-ground dig. Other outcomes (actor, water, slope)
  * retain their native priority. 7 selects the native obstacle swing
  * before the dig request can be allocated. */
 if(WORD(player,0x2208)==9u&&shovel_furniture_tile(player))
  WORD(player,0x2208)=7u;
}
/* The existing state-0x41 animation calls this native impact routine
 * twice at its own animation markers. For furniture, suppress the early
 * ground interaction and use the exact native hard-impact sound and
 * reaction calls at the second marker. No extra sound in the dig path. */
static void shovel_hit(void *player,u32 phase,u32 extra) __attribute__((used,noinline));
static void shovel_hit(void *player,u32 phase,u32 extra){
 u32 call=(u32)__builtin_return_address(0)-4;
 u32 original=call-(phase?0xa23cu:0xa1ecu);
 if(shovel_furniture_tile(player)){
  if(phase==1u){
   FN(original-0x3f24u,void(*)(void*,u32))(player,extra?0x1805u:0x1804u);
   FN(original+0x21b48u,void(*)(void*,u32))(player,19u);
  }
  return;
 }
 FN(original,void(*)(void*,u32,u32))(player,phase,extra);
}
static void install_shovel_hooks(u32 base,u32 bytes){
 /* Match the classifier caller, not an absolute REL load address. */
 u32 call=of_rel_site(base,bytes,4,0x801f2208u,0x2c000009u,0x40820018u);
 if(!call||call-base<0x100u||call-base+0xb5cu>=bytes)return;
 u32 classify=call+0x560u;
 u32 hit0=call+0xb08u,hit1=call+0xb58u,impact=call-0x96e4u;
 if(call-base<0x96e4u||WORD(call,-4)!=0x7fe3fb78u||
    WORD(call,4)!=((0x801fu<<16)|0x2208u)||WORD(call,8)!=0x2c000009u||
    WORD(call,12)!=0x40820018u||WORD(classify,0)!=0x9421ffc0u||
    WORD(classify,0x14)!=((0x8003u<<16)|0x2208u)||WORD(classify,0x1c)!=0x2c00000au||
    WORD(classify,0x190)!=0x38000009u||WORD(classify,0x198)!=0x901f2208u||
    WORD(hit0,-12)!=0x3805ffffu||WORD(hit0,-8)!=0x7c000034u||
    WORD(hit0,-4)!=0x5405d97eu||WORD(hit0,4)!=0x48000080u||
    WORD(hit1,-16)!=0x38800001u||WORD(hit1,-4)!=0x5405d97eu||WORD(hit1,4)!=0x48000030u||
    WORD(impact,0)!=0x9421ffd0u||WORD(impact,0x138)!=0x38801804u||
    shovel_bl_target(impact+0x13c)!=impact-0x3f24u||
    shovel_bl_target(impact+0x148)!=impact+0x21b48u||WORD(impact,0x144)!=0x38800013u)return;
 /* Verify the exact stock result-to-state mapping and its request
  * allocation guard: 9 allocates; 7 branches to state 0x41. */
 if(WORD(call,0x780)!=0x2c000009u||WORD(call,0x784)!=0x4082002cu||
    WORD(call,0x828)!=0x7fc3f378u||WORD(call,0x82c)!=0x38800041u)return;
 u32 stubs;
 __asm__ volatile("bl 1f\n b shovel_classify\n b shovel_hit\n1: mflr %0":"=r"(stubs)::"lr","memory");
 u32 pc=pointer_bl(call,stubs),p0=pointer_bl(hit0,stubs+4),p1=pointer_bl(hit1,stubs+4);
 if(!pc||!p0||!p1||
    (WORD(call,0)!=pointer_bl(call,classify)&&WORD(call,0)!=pc)||
    (WORD(hit0,0)!=pointer_bl(hit0,impact)&&WORD(hit0,0)!=p0)||
    (WORD(hit1,0)!=pointer_bl(hit1,impact)&&WORD(hit1,0)!=p1))return;
 if(WORD(call,0)!=pc){WORD(call,0)=pc;display_flush(call);}
 if(WORD(hit0,0)!=p0){WORD(hit0,0)=p0;display_flush(hit0);}
 if(WORD(hit1,0)!=p1){WORD(hit1,0)=p1;display_flush(hit1);}
}
static int install_pointer_hooks(u32 base){
 u32 table;
 /* Relative branch stubs, not absolute pointers in the relocated payload. */
 __asm__ volatile("bl 1f\n b pointer_hold_scene\n b pointer_hold_get\n b pointer_pad\n1: mflr %0":"=r"(table)::"lr","memory");
 u32 scene=rel_native_import(base,0x25090),get=rel_native_import(base,0x250a4);
 if(!scene||!get||WORD(base,0xd00)!=0x7fc3f378u||WORD(base,0xd08)!=0x4800000cu||
    WORD(base,0x2d588)!=0x408000d8u||WORD(base,0x2d590)!=0x2c030000u||
    WORD(base,0x2d594)!=0x418200ccu||WORD(base,0x2d59c)!=0x38800000u||
    WORD(base,0x2d5a4)!=0x2c030000u||WORD(base,0x2d5cc)!=0xabbe0038u||
    WORD(base,0x2d604)!=0x60000802u||WORD(base,0x2d62c)!=0x981f2302u)return 0;
 u32 a=base+0x2d58c,b=base+0x2d5a0,d=base+0xd04;
 u32 aa=pointer_bl(a,table),bb=pointer_bl(b,table+4),dd=pointer_bl(d,table+8);
 if(!aa||!bb||!dd||
    (WORD(a,0)!=pointer_bl(a,scene)&&WORD(a,0)!=aa)||
    (WORD(b,0)!=pointer_bl(b,get)&&WORD(b,0)!=bb)||
    (WORD(d,0)!=0x4802bb0du&&WORD(d,0)!=dd))return 0;
 if(WORD(a,0)!=aa){WORD(a,0)=aa;display_flush(a);}
 if(WORD(b,0)!=bb){WORD(b,0)=bb;display_flush(b);}
 if(WORD(d,0)!=dd){WORD(d,0)=dd;display_flush(d);}
 return 1;
}
/* Resolve the player REL via OS's linked module list; section 1 is text.
 * Patch only the two known BLs into the idle/walk input dispatcher.
 * A fresh scene can reload the module at a different address. */
static void install_grab_hook(Cache *c){
 u32 m=WORD(0x800030c8,0);
 for(int i=0;i<128 && mem(m);i++,m=WORD(m,4)){
  if(WORD(m,0)!=80)continue;
  u32 st=WORD(m,0x10);if(!mem(st)||WORD(m,0xc)<2)return;
  u32 base=WORD(st,8)&~3u;if(!mem(base)||WORD(st,12)!=0x2de00||!of_rel_layout(80,base,0x2de00))return;
  u32 call=base+0x204;
  u32 original=0x48000001u|((0x801625d0u-call)&0x03fffffcu);
  u32 target=0x80810000u+WORD(0x80810000u,52);
  u32 replacement=0x48000001u|((target-call)&0x03fffffcu);
  if(WORD(base,0xc0)!=0x7c7c1b78u || (WORD(call,0)!=original&&WORD(call,0)!=replacement))return;
  if(WORD(call,0)!=replacement){WORD(call,0)=replacement;__asm__ volatile("dcbst 0,%0; sync; icbi 0,%0; sync; isync"::"r"(call):"memory");}
  if(WORD(base,0x24a84)!=0x9421fff0||WORD(base,0x24628)!=0x3ce00000 && (WORD(base,0x24628)&0xffff0000u)!=0x3ce00000)return;
  if(WORD(base,0x33c0)!=0x2c030000||WORD(base,0x33c4)!=0x4182000c||WORD(base,0x398c)!=0x2c030000||WORD(base,0x3990)!=0x408201dc)return;
  u32 a=base+0x33bc,b=base+0x3988,move=base+0xd98,bg=base+0xdc8;
 if(WORD(base,0xd9c)!=0x801e2270||WORD(base,0xda0)!=0x540000c7||WORD(base,0x24000)!=0x9421fff0)return;
 u32 vm=0x48000001u|((0x80081b10u-move)&0x03fffffcu);
 u32 vb=0x48000001u|((0x80081b10u-bg)&0x03fffffcu);
 if(WORD(base,0xdcc)!=0x819e02a0||WORD(base,0xdd0)!=0x387e02a0||WORD(base,0x10bc)!=0x9421ffe0)return;
 if(WORD(bg,0)!=0x480002f5&&WORD(bg,0)!=vb)return;
 if(WORD(move,0)!=0x48023269&&WORD(move,0)!=vm)return;
 if(WORD(bg,0)!=vb){WORD(bg,0)=vb;__asm__ volatile("dcbst 0,%0; sync; icbi 0,%0; sync; isync"::"r"(bg):"memory");}
 if(WORD(move,0)!=vm){WORD(move,0)=vm;__asm__ volatile("dcbst 0,%0; sync; icbi 0,%0; sync; isync"::"r"(move):"memory");}
  u32 v1=0x48000001u|((0x80081b10u-a)&0x03fffffcu),v2=0x48000001u|((0x80081b10u-b)&0x03fffffcu);
  if((WORD(a,0)!=0x480216c9&&WORD(a,0)!=v1)||(WORD(b,0)!=0x480210fd&&WORD(b,0)!=v2))return;
  if(WORD(a,0)!=v1||WORD(b,0)!=v2){
   WORD(a,0)=v1;WORD(b,0)=v2;
   __asm__ volatile("dcbst 0,%0; dcbst 0,%1; sync; icbi 0,%0; icbi 0,%1; sync; isync"::"r"(a),"r"(b):"memory");
  }
  u32 ro=WORD(st,32)&~3u;
  u32 wait=ro+0x138+0x2e*36+12;
  u32 waiter=0x80810000u+WORD(0x80810000u,56);
  if(!mem(ro)||WORD(st,36)!=0x27e0||WORD(wait,0)!=0||WORD(wait,4)!=0xffffffffu||
     (WORD(wait,8)!=base+0xdc64&&WORD(wait,8)!=waiter))return;
  WORD(wait,8)=waiter;
  /* Same member-function ABI as BED_WAIT. Use its existing trampoline;
   * dispatch by mState, preserving the original indoor chair and bed calls. */
  u32 chair=ro+0x138+0x38*36+12;
  c->chair_wait_hook=0;
  if(WORD(chair,0)==0&&WORD(chair,4)==0xffffffffu&&
     (WORD(chair,8)==base+0xec84||WORD(chair,8)==waiter)){
   WORD(chair,8)=waiter;c->chair_wait_hook=1;
  }
  if(!install_pickup_hooks(base))return;
  /* initPickUpItem: use the layer accepted by applyFieldTask. */
  if(WORD(base,0x131e8)==0x38800000&&WORD(base,0x131ec)==0x48014129&&WORD(base,0x27358)==0x7fa6eb78){
   WORD(base,0x131e8)=0x889f22dc;display_flush(base+0x131e8);
   if(WORD(base,0x13440)==0x38e00000&&WORD(base,0x13458)==0xa083218c){
    WORD(base,0x13440)=0x88e322dc;display_flush(base+0x13440);
   }
  }
  install_shovel_hooks(base,WORD(st,12));
  if(c->player_rel!=base)c->pointer_hooks=0;
  c->player_rel=base;if(!c->pointer_hooks||WORD(base,0xd04)==0x4802bb0du)c->pointer_hooks=install_pointer_hooks(base);return;
 }
}
/* Grab only the tile immediately across a cardinal face. No diagonal
 * ray extension: a remote corner is not a valid handle. */
static int cardinal_face(u16 yaw,int px,int pz,int ax,int az,int w,int h,int *dx,int *dz){
 int q=((yaw+0x2000u)>>14)&3; int delta=(short)(yaw-(q<<14));
 if(delta < -0x0800 || delta > 0x0800)return 0;
 *dx=q==1?1:q==3?-1:0;*dz=q==0?1:q==2?-1:0;
 int x=px+*dx,z=pz+*dz;
 return !(px>=ax&&px<ax+w&&pz>=az&&pz<az+h) && x>=ax&&x<ax+w&&z>=az&&z<az+h;
}
/* A tile alone does not describe a handle: reject lateral corner approaches. */
static int face_centerline(float x,float z,int px,int pz,int dx,int dz){
 float lateral=dx?z-frame_float((u32)(pz*32+16)):x-frame_float((u32)(px*32+16));
 float limit=frame_float(8);return lateral>=-limit&&lateral<=limit;
}
static u16 *grab_target(Cache *cache,void *player,int pointer_confirm,void *field,int *anchor){
 float *pp=(float*)((u8*)player+0x64);
 int px=((int)pp[0])>>5,pz=((int)pp[2])>>5;
 u16 yaw=*(u16*)((u8*)player+0x7e);int q=((yaw+0x2000u)>>14)&3;
 int dx=q==1?1:q==3?-1:0,dz=q==0?1:q==2?-1:0;
 u16 *tile=resolve_anchor(cache,field,px+dx,pz+dz,anchor);if(!tile||!native_interactable(anchor[0],anchor[1]))return 0;
 if(FN(native_export(51),int(*)(u32,u32))(anchor[0],anchor[1]))return 0;
 int w,h;dimensions(footprint(*tile),angle_for(cache,tile),&w,&h);
 if(!cardinal_face(pointer_confirm?(u16)(q<<14):yaw,px,pz,anchor[0],anchor[1],w,h,&dx,&dz))return 0;
 /* Accept the full cardinal face, including off-center approaches. */
 u16 desired=*(u16*)((u8*)player+0x2052);
 if(!pointer_confirm&&WORD(player,0x222c)==1&&!cardinal_face(desired,px,pz,anchor[0],anchor[1],w,h,&dx,&dz))return 0;
 return tile;
}
/* calcPadInput's own relocated load of mPad::g_currentCore. The native
 * EGG::CoreController::getDpdValidFlag accessor reads the signed byte at
 * +0x72. A live pointer can have neither a ground intersection nor a hit
 * near the screen edge; do not mistake that case for button-only input. */
static int native_pointer_valid(u32 base){
 u32 hi=WORD(base,0x2c904),lo=WORD(base,0x2c90c);
 if((hi&0xffff0000u)!=0x3f400000u||(lo&0xffff0000u)!=(0x807au<<16)||WORD(base,0x2c910)!=0x81830000u)return -1;
 u32 slot=(hi<<16)+(s32)(short)lo;
 if(!mem(slot)||(slot&3))return -1;
 u32 core=WORD(slot,0);
 if(!mem(core)||!mem(core+0x72)||(core&3))return -1;
 return *(volatile signed char*)(core+0x72)>0;
}
/* The header's cache pointer is the same one used by the draw hooks. */
static Cache *pointer_cache(u32 base){
 Cache*c=*(Cache**)(0x80810000u+12);
 return c&&mem((u32)c)&&c->player_rel==base&&!c->pointer_closing?c:0;
}
static int pointer_hold_scene(void){
 u32 base=(u32)__builtin_return_address(0)-0x2d590;
 Cache*c=pointer_cache(base);
 if(c&&c->pointer_decoding)return c->pointer_tile!=0;
 u32 fn=rel_native_import(base,0x25090);
 return fn?((int(*)(void))fn)():0;
}
static void *pointer_hold_get(void*list,int layer){
 u32 base=(u32)__builtin_return_address(0)-0x2d5a4;
 Cache*c=pointer_cache(base);
 if(c&&c->pointer_decoding){
  if(layer||!c->pointer_tile)return 0;
  c->pointer_decoded=1;return c->pointer_hold;
 }
 u32 fn=rel_native_import(base,0x250a4);
 return fn?((void*(*)(void*,int))fn)(list,layer):0;
}
/* executeMain invokes calcPadInput only for the local player. Its native
 * decoder shifts the current confirmation into 0x2303 before action dispatch.
 * Keep just the provenance of that confirmation, never synthesize a press. */
static void pointer_pad(void*p){
 u32 base=(u32)__builtin_return_address(0)-0xd08;
 Cache*c=pointer_cache(base);
 if(!c||!town()){
  grab_hud(0);FN(base+0x2c810,void(*)(void*))(p);return;
 }
 /* Also release the tab lock when an external native state interrupts a
  * grab and the outdoor interaction dispatcher no longer runs. */
 if(!c->grab_tile||c->grab_player!=p||WORD(p,0x222c)>1)grab_hud(0);
 c->pointer_previous=c->pointer_current;
 c->pointer_previous_tile=c->pointer_current_tile;
 c->pointer_current=0;c->pointer_current_tile=0;c->pointer_decoded=0;
 u32 cc=rel_native_import(base,0x2da14),dpd=rel_native_import(base,0x2ca24);
 u32 hitfn=rel_native_import(base,0x2d2a0),owner=rel_native_import(base,0x2d368);
 int c_trigger=cc&&((int(*)(void))cc)();
 int valid=native_pointer_valid(base);
 int has_pos=dpd&&((const void*(*)(void))dpd)()!=0;
 c->pointer_decoding=1;
 /* Native calcPointerSpeed and calcPadInput use mPointerOffset in FTR_HOLD.
  * Supply that input context only while decoding an existing outdoor grab;
  * never execute the indoor hold state with a field item. */
 u32 state=WORD(p,0x222c);
 int held=c->grab_tile&&c->grab_player==p&&c->grab_pointer&&state<=1;
 if(held){
  WORD(p,0x2274)|=0x4000u; /* ACTOR_FLAG2_POINTER_FTR (initFtrGrab) */
  WORD(p,0x222c)=0x24; /* native pointer offset calculation for FTR_HOLD */
 }
 FN(base+0x2c810,void(*)(void*))(p);
 if(held)WORD(p,0x222c)=state;
 c->pointer_decoding=0;
 if(!*(u8*)((u8*)p+0x2302))return;
 if(c_trigger||(!has_pos&&valid==0))c->pointer_current=1;
 else if(c->pointer_decoded&&(WORD(p,0x2274)&0x802u)==0x802u){
  /* Only the actual native furniture hold query owns this confirmation.
   * Delayed tool turns can raise the same flags without a furniture hit. */
  c->pointer_current=2;c->pointer_current_tile=c->pointer_tile;
 }else if(has_pos&&hitfn&&owner&&*(u8*)((u8*)p+0x22e8)==1){
  const u8*hit=((const u8*(*)(void))hitfn)();
  /* checkPointerTarget's TYPE_PLAYER branch confirms a self-click and
   * records mPointerOffset even when the furniture ray box was not hit.
   * Indoor checkFtrGrabInput then uses the facing hold, not the ray box.
   * Preserve that distinction; do not require a cached furniture hit. */
  if(hit&&WORD(hit,4)==0x80000001u&&((void*(*)(const void*))owner)(hit)==p){
   c->pointer_current=3;
  }
 }
}
static int furniture_start_confirm(Cache*c,void*p,u32 base){
 if(!*(u8*)((u8*)p+0x2303)||(WORD(p,0x2274)&0x10u))return 0;
 if(c->pointer_hooks)return c->pointer_previous;
 /* An unexpected REL must not turn a pointer click into a grab. */
 return native_pointer_valid(base)==0&&!(WORD(p,0x2274)&2u)&&!(WORD(p,0x2270)&0x40000000u);
}
static int pointer_box_registered(Cache*c){
 for(int i=0;i<10;i++)if(((u8*)c->pointer_box)[i*0x58+0x41])return 1;
 return 0;
}
/* Use the native box constructor, set and regist routines. The outdoor
 * field lookup replaces only the indoor collision hold record. Registration
 * is local to the facing furniture; no full-field pointer scan is needed. */
#ifdef OF_POINTER_DEBUG
#include "pointer_debug.h"
#endif
static void pointer_box_update(Cache*c,void*p,u32 base){
 if(!c||!town()||c->player_rel!=base||!c->pointer_hooks||c->pointer_closing||
    WORD(p,0x2240)!=FN(0x800dcf58,u32(*)(void))())return;
 if(pointer_box_registered(c))return; /* dObjc::calc owns this list until consumed. */
 c->pointer_tile=0;
 if(WORD(p,0x222c)>1||c->grab_tile||c->rest_phase||c->music_menu_active||c->music_close_guard)return;
 void*field=outdoor_field();
 int a[2];u16*t=grab_target(c,p,1,field,a);if(!t||furniture_walk_on(*t))return;
 u32 ftr=display_module(15,0x91cc),manager=display_module(115,0x5694);
 if(!ftr||!manager||WORD(ftr,0x3878)!=0x387f04b8u||WORD(ftr,0x3880)!=0x3cc08004u||
    WORD(ftr,0x388c)!=0x387f04b8u)return;
 u32 set=rel_native_import(ftr,0x3888),reg=rel_native_import(ftr,0x3890);
 if(!set||!reg)return;
 if(!c->pointer_constructed){
  /* The Korean REL moves the weak quad constructor. Locate its native
   * array-construction sequence, not a region-specific hardcoded address. */
  u32 ctor=0;
  for(u32 off=0x8fc0;off<0x9050;off+=4){
   if(WORD(ftr,off)!=0x9421fff0u||WORD(ftr,off+4)!=0x7c0802a6u||
      WORD(ftr,off+0x14)!=0x38c00058u||WORD(ftr,off+0x28)!=0x38e00002u||
      (WORD(ftr,off+0x2c)&0xfc000003u)!=0x48000001u||WORD(ftr,off+0x44)!=0x4e800020u)continue;
   if(ctor)return;ctor=ftr+off;
  }
  if(!ctor)return;
  for(int i=0;i<5;i++)FN(ctor,void(*)(void*))((u8*)c->pointer_box+i*0xb0);
  c->pointer_constructed=1;
 }
 int size=footprint(*t);if(size<0)return;
 int rotation=angle_for(c,t),w,h;dimensions(size,rotation,&w,&h);
 float pos[3]={frame_float(a[0]*32+w*16),((float*)((u8*)p+0x64))[1],frame_float(a[1]*32+h*16)};
 pos[1]=FN(0x80074974,float(*)(const float*,int))(pos,0);
 float height=FN(manager+0x388,float(*)(void))();
 if(FN(native_export(68),int(*)(int,int))(a[0],a[1])){
  float surface=FN(native_export(70),float(*)(int,int))(a[0],a[1]);
  if(surface>pos[1])height+=surface-pos[1];
 }
 /* daFTR_c::setDpdBox uses local 32/64-unit dimensions and native rotation.
  * Outdoor camera usability: add 8 world units of pointer-only padding
  * on each horizontal edge. Do not change the hold record or collision. */
 int pad=8;
#ifdef OF_POINTER_DEBUG
 pad=pointer_debug_adjust(c,base);
#endif
 ((void(*)(void*,const float*,float,float,float,short,u32,void*,u32))set)
  (c->pointer_box,pos,frame_float((size==0?32:64)+2*pad),
   frame_float((size==2?64:32)+2*pad),height,(short)(rotation<<14),0x80000000u|0x40000u,0,0);
 ((void(*)(void*))reg)(c->pointer_box);
 /* checkPointerTarget only reads mPushAngle (0x38) from this record. */
 *(u16*)((u8*)c->pointer_hold+0x38)=(u16)(((*(u16*)((u8*)p+0x7e)+0x2000u)>>14)<<14);
 c->pointer_tile=t;
#ifdef OF_POINTER_DEBUG
 pointer_debug_report(c,t,a[0],a[1]);
#endif
}
/* Use the original indoor findPutUnit direction order, 48-unit floor reach
 * and canPass geometry, replacing only its masked indoor unit-map lookup. */
static u16 *pickup_target(Cache*c,void*p,void*field,int*out){
 u32 manager=display_module(115,0x5694);if(!manager)return 0;
 float*pos=(float*)((u8*)p+0x64);u16 yaw=*(u16*)((u8*)p+0x7e);
 int px=((int)pos[0])>>5,pz=((int)pos[2])>>5;
 for(int direction=0;direction<4;direction++){
  int x,z;
  if(!FN(manager+0x2398,int(*)(int*,int*,const float*,const u16*,int))(&x,&z,pos,&yaw,direction))continue;
  u16*raw=tile_at(field,x,z);
  if(direction==0&&raw&&*raw!=0xfff1&&footprint(*raw)<0)return 0;
  int anchor[2];u16*t=resolve_anchor(c,field,x,z,anchor);if(!t)continue;
  float dx=frame_float(x*32+16)-pos[0],dz=frame_float(z*32+16)-pos[2];
  if(dx*dx+dz*dz>frame_float(48*48))continue;
  if(!FN(manager+0x197c,int(*)(int,int,int,int))(px,pz,x,z))continue;
  if(!FN(native_export(47),int(*)(int,int))(anchor[0],anchor[1]))continue;
  if(FN(native_export(68),int(*)(int,int))(anchor[0],anchor[1])){
   out[0]=x;out[1]=z;out[2]=1;
  }else{out[0]=anchor[0];out[1]=anchor[1];out[2]=0;}
  return t;
 }
 return 0;
}
void native_bubble(Cache**cp,const u16*item,void*p){
 u16 hidden=0xfff1;
 if(town()&&p){void*field=outdoor_field();
  if(resolve_anchor(*cp,field,(int)WORD(p,0x2190),(int)WORD(p,0x2194),0))item=&hidden;
 }
 FN(0x801b0a5c,void(*)(const u16*))(item);
}
