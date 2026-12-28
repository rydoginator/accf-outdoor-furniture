/* Visual ownership follows successful native foreground task commits.
 * These transient records never enter fg_furniture.dat. Native actors execute
 * their original APPEAR/REMOVE states; model-only furniture has a scale adapter. */
typedef struct FurnitureTransfer {
 struct FurnitureTransfer *next;
 unsigned heap,item,x,z,kind,mode,frames,identity,generation,actor_id,rotation,width,depth;
 unsigned layer,cue_pending,cue_attempts;
 float position[3],scale;
} FurnitureTransfer;
enum { TRANSFER_PLACE=1,TRANSFER_REMOVE=2,TRANSFER_NATIVE=1,TRANSFER_MODEL=2 };
static FurnitureTransfer *bridge_transfer_find(unsigned item,unsigned x,unsigned z){
 for(FurnitureTransfer*t=(FurnitureTransfer*)BRIDGE->transfers;t;t=t->next)
  if(t->item==item&&t->x==x&&t->z==z)return t;
 return 0;
}
static NativeInstance *bridge_transfer_owner(FurnitureTransfer*t){
 for(NativeInstance*p=BRIDGE->registry.instances;p;p=p->next)
  if(p->identity==t->identity&&p->generation==t->generation)return p;
 return 0;
}
static int bridge_transfer_pin(NativeInstance*p){
 for(FurnitureTransfer*t=(FurnitureTransfer*)BRIDGE->transfers;t;t=t->next)
  if(t->kind==TRANSFER_PLACE){if(p->field==1&&p->layer==t->layer&&p->item==t->item&&p->x==t->x&&p->z==t->z)return 1;}
  else if(t->identity==p->identity&&t->generation==p->generation&&p->actor_id)return 1;
 return 0;
}
static int bridge_transfer_item_pin(unsigned item){
 for(FurnitureTransfer*t=(FurnitureTransfer*)BRIDGE->transfers;t;t=t->next)if((t->item&0xfffc)==item)return 1;
 return 0;
}
static void bridge_transfer_pose(NativeInstance*p){
 FurnitureTransfer*t=bridge_transfer_find(p->item,p->x,p->z);
 if(t&&t->mode==TRANSFER_MODEL&&t->kind==TRANSFER_PLACE){
  float*scale=(float*)(p->actor+0x370);scale[0]=scale[1]=scale[2]=t->scale;
 }
}
unsigned bridge_transfer_appear_item(unsigned item,unsigned pos){
 if(BRIDGE->suppress_transfer_leaf&&bridge_scene()==0)return 0;
 unsigned manager=bridge_manager_module();
 unsigned fn=manager?of_rel_site(manager,0x5694,8,0x7c852378u,0x2c060000u,0x4d820020u):0;
 return fn?BCALL(fn,unsigned(*)(unsigned,unsigned))(item,pos):0;
}
static int bridge_transfer_audio_prepare(unsigned id);
static int bridge_transfer_audio(unsigned,const float*);
/* Keep the native drop physics and pocket transaction, but do not play
 * the generic toss, impact or pickup cues over a furniture transition.
 * Each wrapper is reached only from its checked BL. Recover the original
 * callee from that live return address, including after REL reloads. */
#define TRANSFER_CODE __attribute__((section(".extra"),noinline))
static int furniture_cue(unsigned item){return tagged(item)&&bridge_scene()==0;}
TRANSFER_CODE void transfer_drop_sound(unsigned obj){
 if(furniture_cue(BHALF(obj,0x10))){
  bridge_transfer_audio_prepare(0x1839);return;
 }
 unsigned call=(unsigned)__builtin_return_address(0)-0x17fc+0x12b8;
 BCALL(call,void(*)(unsigned))(obj);
}
TRANSFER_CODE void transfer_land_sound(unsigned obj){
 if(furniture_cue(BHALF(obj,0x10)))return;
 unsigned call=(unsigned)__builtin_return_address(0)-0x37e8+0x1180;
 BCALL(call,void(*)(unsigned))(obj);
}
TRANSFER_CODE void transfer_pick_sound(unsigned player,unsigned id){
 /* setTargetUnitItem keeps the unconverted foreground id in _218C. */
 /* The accepted task's base item remains available when the pocket
  * conversion has already stripped the placed-furniture marker. */
 unsigned base=BHALF(player,0x2262),raw=BHALF(player,0x218c);
 if(furniture_cue(raw)||((base&0xfffc)==(raw&0xfffc)&&furniture_cue(base))){
  bridge_transfer_audio_prepare(0x183a);return;
 }
 unsigned call=(unsigned)__builtin_return_address(0)-0x13a28+0x2a64;
 BCALL(call,void(*)(unsigned,unsigned))(player,id);
}
/* The town task normally chooses PICKUP1 even for layer one. Use the
 * native upper-unit routine for its KAGU_PUTAWAY1 animation, hand path
 * and inventory timing without entering the room furniture hold list. */
TRANSFER_CODE void transfer_pick_state(unsigned player,unsigned state){
 if(BBYTE(player,0x22dc)==1&&bridge_scene()==0&&
    table_at(BWORD(player,0x2190),BWORD(player,0x2194)))state=0x7e;
 unsigned call=(unsigned)__builtin_return_address(0)-0x270d0+0x23de4;
 BCALL(call,void(*)(unsigned,unsigned))(player,state);
}
static TRANSFER_CODE void transfer_sound_install(void){
 unsigned fg=bridge_rel(111,0xc08c),player=bridge_rel(80,0x2de00);
 if(!fg||!player||BWORD(fg,0x17f4)!=0x7fa3eb78||BWORD(fg,0x37e0)!=0x7fc3f378||
    BWORD(player,0x13a20)!=0x3880171d||BWORD(player,0x13a28)!=0x2c1e0000||
    BWORD(player,0x270c8)!=0x38800052||BWORD(player,0x270e0)!=0x3880007e||
    BWORD(player,0x270e4)!=0x4bffcd01)return;
 for(unsigned commit=0;commit<2;commit++){
  BRIDGE->patch_commit=commit;
  if(!bridge_call_patch(fg+0x17f8,74,fg+0x12b8)||
     !bridge_call_patch(fg+0x37e4,75,fg+0x1180)||
     !bridge_call_patch(player+0x13a24,76,player+0x2a64)||
     !bridge_call_patch(player+0x270cc,77,player+0x23de4))break;
 }
 BRIDGE->patch_commit=1;
}
/* Both actor methods use mSndObj at 0x470. Inspect its NW4R handle
 * before falling back, including after initRemove starts its own SE. */
static int transfer_actor_playing(unsigned actor,unsigned id){
 unsigned h=BWORD(actor,0x49c);
 return ((h-0x80004000u<0x017fbf60u)||(h-0x90000000u<0x03ffff60u))&&BWORD(h,0x98)==id;
}
static void bridge_transfer_cue(FurnitureTransfer*t){
 if(!t->cue_pending)return;
 unsigned id=t->kind==TRANSFER_PLACE?0x1839:0x183a;
 if(!bridge_transfer_audio_prepare(id)){
  if(++t->cue_attempts>=12)t->cue_pending=0;
  return;
 }
 t->cue_pending=0;
 if(t->mode==TRANSFER_NATIVE&&t->kind==TRANSFER_PLACE){
  NativeInstance*p=bridge_transfer_owner(t);
  unsigned text=bridge_actor_module(),fn=text+0x716c;
#ifdef OF_KOREAN_WORD
  fn+=0x28;
#endif
  if(p&&p->actor&&bridge_live(p->actor_id)==p->actor&&text&&text==BRIDGE->actor_text&&
     BWORD(fn,0)==0x38801839u&&BWORD(fn,4)==0x38630470u&&
     (BWORD(fn,8)&0xfc000003u)==0x48000000u){
   BCALL(fn,void(*)(unsigned))(p->actor);
   if(transfer_actor_playing(p->actor,id))return;
  }
 }
 if(!bridge_transfer_audio(id,t->position)&&++t->cue_attempts<12)t->cue_pending=1;
}
static int bridge_transfer_start(FurnitureTransfer*t){
 /* Prefer the registered actor's native transition; model scaling is fallback. */
 NativeInstance*p=native_find(&BRIDGE->registry,1,t->x,t->z,t->layer);
 if(BRIDGE->installed&&bridge_actor_module()==BRIDGE->actor_text&&BRIDGE->actor_text&&
    p&&p->item==t->item&&p->actor&&p->lifecycle>=NATIVE_CREATING&&p->lifecycle<=NATIVE_ACTIVE&&
    bridge_live(p->actor_id)==p->actor&&(BWORD(p->actor,0x3b4)&8)){
  if(!bridge_transfer_audio_prepare(t->kind==TRANSFER_PLACE?0x1839:0x183a))return 0;
  BRIDGE->suppress_transfer_leaf=1;
  unsigned ok=BCALL(BRIDGE->actor_text+0x2098,unsigned(*)(unsigned,unsigned))(p->actor,t->kind==TRANSFER_PLACE?0:5);
  BRIDGE->suppress_transfer_leaf=0;
  if(!ok)return 0;
  if(t->kind==TRANSFER_PLACE){
   /* The real foreground drop already completed the traveling-item phase. */
   BHALF(p->actor,0x3f4)=46;
  }else t->cue_pending=!transfer_actor_playing(p->actor,0x183a);
  t->identity=p->identity;t->generation=p->generation;t->actor_id=p->actor_id;
  t->mode=TRANSFER_NATIVE;p->pinned=1;bridge_transfer_cue(t);return 1;
 }
 return 0;
}
static void bridge_transfer_model(FurnitureTransfer*t){
 volatile union {unsigned u;float f;} value;value.u=t->kind==TRANSFER_PLACE?0:0x3f800000;
 t->scale=value.f;t->mode=TRANSFER_MODEL;t->frames=0;
 /* Never execute a cached REL address across a scene transition. The
  * original appearEffect is a leaf tail call using only its position.
  * If this revision does not match its entry, retain the scale/sound fallback. */
 unsigned text=bridge_actor_module();
 unsigned fn=text+0x7098;
#ifdef OF_KOREAN_WORD
 fn+=0x28;
#endif
 if(text&&(BWORD(fn,0)&0xffff0000u)==0x3c600000u&&BWORD(fn,4)==0x38a00000u&&
    (BWORD(fn,8)&0xffff0000u)==0x38630000u&&BWORD(fn,12)==0x38c00000u&&
    (BWORD(fn,16)&0xfc000003u)==0x48000000u)
  BCALL(fn,void(*)(unsigned,const float*))(0,t->position);
 if(t->kind==TRANSFER_REMOVE)t->cue_pending=1;
 bridge_transfer_cue(t);
}
static TRANSFER_CODE void transfer_position(float*pos,unsigned x,unsigned z,const TableItem*top){
 /* Integer to float without an absolute compiler constant pool. */
 volatile union {unsigned u;float f;} value;
 unsigned coords[2]={x*32+16,z*32+16};
 for(unsigned i=0;i<2;i++){unsigned n=coords[i],shift=31-__builtin_clz(n);value.u=((127+shift)<<23)|((n<<(23-shift))&0x7fffff);pos[i*2]=value.f;}
 value.u=0;pos[1]=value.f;
 pos[1]=top?table_height(x,z):BCALL(0x80074974,float(*)(const float*,int))(pos,0);
}
__attribute__((section(".extra"),noinline))
static unsigned bridge_transfer_allocate(unsigned item,unsigned x,unsigned z,unsigned kind,const TableItem*top){
 if(bridge_transfer_find(item,x,z))return 1;
 unsigned short plain=item&0xfffc;
 unsigned char*b=BCALL(0x800c27e0,void*(*)(void*,unsigned short*))(BCALL(0x800c24cc,void*(*)(void))(),&plain);
 if(!b||!outdoor_display_kind(b[0x166]))return 0;
 unsigned heap=BWORD(0x8074e888,0);if(!heap)return 0;
 unsigned total=BCALL(0x80440230,unsigned(*)(unsigned))(heap),largest=BCALL(0x80440238,unsigned(*)(unsigned,int))(heap,32);
 if(!furniture_memory_safe(total,largest,sizeof(FurnitureTransfer)+64))return 0;
 FurnitureTransfer*t=BCALL(0x804401a8,void*(*)(unsigned,unsigned,int))(heap,sizeof(*t),32);if(!t)return 0;
 BCALL(0x8000443c,void*(*)(void*,int,unsigned))(t,0,sizeof(*t));
 t->heap=heap;t->item=item;t->x=x;t->z=z;t->kind=kind;
 t->layer=top!=0;t->cue_pending=kind==TRANSFER_PLACE;
 NativeInstance*p=native_find(&BRIDGE->registry,1,x,z,t->layer);
 if(p&&p->item==item){t->identity=p->identity;t->generation=p->generation;t->rotation=p->rotation;}
 else {SideState*states=(SideState*)LIVE_STATES;for(unsigned i=0;i<128;i++)
  if(states[i].id==item&&states[i].x==x&&states[i].z==z){t->rotation=states[i].angle&3;break;}}
 if(top)t->rotation=top->angle;
 else {unsigned native_id=native_bridge_rotation_get(item,x,z);if(native_id)t->rotation=native_id&3;}
 unsigned size=b[0x179]>>4;t->width=1+(size==2||(size==1&&!(t->rotation&1)));
 t->depth=1+(size==2||(size==1&&(t->rotation&1)));
 transfer_position(t->position,x,z,top);
 t->next=(FurnitureTransfer*)BRIDGE->transfers;BRIDGE->transfers=(unsigned)t;
 if(kind==TRANSFER_REMOVE&&!bridge_transfer_start(t))bridge_transfer_model(t);
 return 1;
}
static TRANSFER_CODE void bridge_transfer_add(unsigned item,unsigned x,unsigned z,unsigned kind,const TableItem*top){
 if(bridge_transfer_allocate(item,x,z,kind,top))return;
 /* A low-memory model skip must not silence a completed transaction. */
 unsigned id=kind==TRANSFER_PLACE?0x1839:0x183a;
 float pos[3];transfer_position(pos,x,z,top);
 bridge_transfer_audio(id,pos);
}
/* phase=0 samples before the original task; bit16 denotes its completed call.
 * Compare actual field contents, so rejected/full-pocket tasks produce no cue. */
unsigned native_bridge_transfer_task(unsigned x,unsigned z,unsigned layer,unsigned phase){
 /* Compare field contents across the native task to ignore rejected actions. */
 if(bridge_scene()!=0||layer||x>=256||z>=256)return 0xfff1;
 unsigned field=BCALL(0x80190c44,unsigned(*)(unsigned))(CITY_ACTIVE?0:1);
 unsigned short*tile=field?BCALL(0x8008c850,unsigned short*(*)(unsigned,unsigned,unsigned,unsigned))(field,x,z,0):0;
 if(!tile)return 0xfff1;
 unsigned now=*tile;if(!(phase&0x10000))return now;
 unsigned old=phase&0xffff;if(now==old)return now;
 if(old>=0x9000&&old<=0xcfff&&(old&3)==3){bridge_transfer_add(old,x,z,TRANSFER_REMOVE,0);bridge_rotation_remove(old,x,z);}
 if(now>=0x9000&&now<=0xcfff&&(now&3)==3){bridge_rotation_commit(now,x,z);bridge_transfer_add(now,x,z,TRANSFER_PLACE,0);}
 return now;
}
unsigned native_bridge_transfer_cell_free(unsigned x,unsigned z){
 for(FurnitureTransfer*t=(FurnitureTransfer*)BRIDGE->transfers;t;t=t->next)
  if(t->kind==TRANSFER_REMOVE&&x>=t->x&&x-t->x<t->width&&z>=t->z&&z-t->z<t->depth)return 0;
 return bridge_rotation_cell_free(x,z);
}
unsigned native_bridge_transfer_busy(unsigned x,unsigned z){
 for(FurnitureTransfer*t=(FurnitureTransfer*)BRIDGE->transfers;t;t=t->next)if(t->x==x&&t->z==z)return 1;
 return 0;
}
/* Returns 1 for a placement, 2 for its explicit model-only removal draw,
 * or 4 to suppress a stale static entry. Other explicit draws remain vanilla. */
unsigned native_bridge_transfer_visual(unsigned entry,float*out,unsigned ready){
 /* Assign one visual owner during the field item's appear/remove transition. */
 float*pos=(float*)(entry+0x14);unsigned x=((int)pos[0])>>5,z=((int)pos[2])>>5;
 if(!TOP_CURRENT&&!(BBYTE(entry,0x44)&1)&&moved_entry(BHALF(entry,0x4a),x,z))return 4;
 FurnitureTransfer*t=bridge_transfer_find(BHALF(entry,0x4a),x,z);if(!t)return 0;
 unsigned explicit_pos=BBYTE(entry,0x44)&1;
 if(t->kind==TRANSFER_REMOVE){
  if(!explicit_pos||t->mode!=TRANSFER_MODEL)return 4;
  if(pos[0]!=t->position[0]||pos[1]!=t->position[1]||pos[2]!=t->position[2])return 0;
 }else if(explicit_pos)return 0;
 if(!t->mode){
  if(!bridge_transfer_start(t)&&ready)bridge_transfer_model(t);
 }
 volatile union {unsigned u;float f;} one;one.u=0x3f800000;
 out[0]=t->mode==TRANSFER_MODEL?t->scale:t->mode==TRANSFER_NATIVE?one.f:one.f-one.f;
 ((unsigned*)out)[1]=t->rotation;
 return t->kind==TRANSFER_REMOVE?2:1;
}
static void bridge_transfer_tick(void){
 FurnitureTransfer**link=(FurnitureTransfer**)&BRIDGE->transfers;
 while(*link){FurnitureTransfer*t=*link;int done=bridge_scene()!=0;
  if(!done)bridge_transfer_cue(t);
  if(!done&&t->mode==TRANSFER_NATIVE){NativeInstance*p=bridge_transfer_owner(t);
   done=!p||!p->actor_id||bridge_live(p->actor_id)!=p->actor||
      (t->kind==TRANSFER_PLACE&&BWORD(p->actor,0x3ac)==1);
  }else if(!done&&t->mode==TRANSFER_MODEL){
   volatile union {unsigned u;float f;} step,one,zero;step.u=0x3d888889;one.u=0x3f800000;zero.u=0;
   t->scale+=t->kind==TRANSFER_PLACE?step.f:-step.f;++t->frames;
   if(t->scale>one.f)t->scale=one.f;if(t->scale<zero.f)t->scale=zero.f;
   if(t->frames>=15){t->scale=t->kind==TRANSFER_PLACE?one.f:zero.f;done=1;}
   if(t->kind==TRANSFER_PLACE){NativeInstance*p=native_find(&BRIDGE->registry,1,t->x,t->z,t->layer);
    if(p&&p->item==t->item&&p->actor&&bridge_live(p->actor_id)==p->actor){
     float*scale=(float*)(p->actor+0x370);scale[0]=scale[1]=scale[2]=t->scale;}}
   else if(!done){unsigned text=bridge_rel(112,0x4384);if(text){
    float scale[3]={one.f,one.f,one.f};short angle[3]={0,0,0};
    BCALL(text+0x2b2c,void(*)(unsigned,const float*,const float*,unsigned,unsigned,const short*))
     (t->item,t->position,scale,0,0,angle);}}
  }else if(!done&&++t->frames>300)done=1; /* missing model/resources: retain placement */
  if(done){*link=t->next;BCALL(0x80440220,void(*)(unsigned,void*))(t->heap,t);}else link=&t->next;
 }
}
static void bridge_transfer_clear(void){
 while(BRIDGE->transfers){FurnitureTransfer*t=(FurnitureTransfer*)BRIDGE->transfers;
  BRIDGE->transfers=(unsigned)t->next;BCALL(0x80440220,void(*)(unsigned,void*))(t->heap,t);}
 BRIDGE->suppress_transfer_leaf=0;
}
