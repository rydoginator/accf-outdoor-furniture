/* Outdoor adapter. Layer 1 is deliberately private to field tasks. The
 * stock FG renderer otherwise replaces the supporting entry with its top. */
#define TOP_FG (*(unsigned*)0x8080c114u)
#define TOP_EMPTY (*(unsigned short*)0x8080c118u)

/* One bit per parent in the bridge scratch gap. Rebuild only after a
 * change, so drawing an empty table never walks the 128 save records. */
#define TOP_INDEX ((unsigned char*)0x8080c140u)
#define TOP_DIRTY (*(unsigned*)0x8080c124u)
TableLayer *table_layer(void){return CITY_ACTIVE?city_tops():TABLE_NET->role==2?&TABLE_NET->layer:town_tops();}
static TableItem *table_at(unsigned x,unsigned z){
 TableLayer*l=table_layer();if(!l)return 0;
 for(unsigned i=0;i<128;i++){
  TableItem*t=l->slots+i;
  if(t->item&&t->x+t->dx==x&&t->z+t->dz==z)return t;
 }
 return 0;
}
unsigned table_occupied(unsigned x,unsigned z){
 TableLayer*l=table_layer();if(!l)return 0;
 int index=rotation_index(x,z);if(index<0)return 0;
 if(TOP_DIRTY){
  ZERO(TOP_INDEX,CELLS/8);
  for(unsigned i=0;i<128;i++){
   TableItem*t=l->slots+i;if(!t->item)continue;
   int cell=rotation_index(t->x,t->z);
   if(cell>=0)TOP_INDEX[cell>>3]|=1u<<(cell&7);
  }
  TOP_DIRTY=0;
 }
 return (TOP_INDEX[index>>3]>>(index&7))&1;
}
static TableItem *table_free(void){
 TableLayer*l=table_layer();if(l)for(unsigned i=0;i<128;i++)if(!l->slots[i].item)return l->slots+i;
 return 0;
}
static unsigned short *table_ground(unsigned x,unsigned z){
 unsigned field=BCALL(0x80190c44,unsigned(*)(unsigned))(CITY_ACTIVE?0:1);
 return field?BCALL(0x8008c850,unsigned short*(*)(unsigned,int,int,int))(field,x,z,0):0;
}
/* dFtrm_c::checkPut, using the world grid instead of the indoor unit map. */
static unsigned table_parent(unsigned x,unsigned z){
 if(!table_layer()||rotation_index(x,z)<0)return 0;
 for(unsigned dz=0;dz<2;dz++)for(unsigned dx=0;dx<2;dx++){
  if(x<dx||z<dz)continue;
  unsigned ax=x-dx,az=z-dz;
  unsigned short*q=table_ground(ax,az);
  if(!q||!tagged(*q))continue;
  unsigned char*b=rotation_bitm(*q);
  if(!b||(b[0x186]&3)!=1)continue;
  unsigned sz=b[0x179]>>4,r=native_bridge_rotation_get(*q,ax,az)&1;
  if((dx&&sz!=2&&(sz!=1||r))||(dz&&sz!=2&&(sz!=1||!r)))continue;
  return ((unsigned)*q<<16)|(ax<<8)|az;
 }
 return 0;
}
unsigned short *table_read(unsigned field,unsigned x,unsigned z,unsigned layer,unsigned caller){
 if(!TOP_FG||(caller!=TOP_FG+0x8df0&&caller!=BWORD(0x8080c120u,0)+0x27360)||bridge_scene()!=0)return 0;
 TableItem*t=table_at(x,z);TOP_EMPTY=EMPTY_ITEM;
 return t?&t->item:&TOP_EMPTY;
}
void table_apply(unsigned task){
 unsigned scene=BBYTE(task,12);
 int outdoor=scene==(CITY_ACTIVE?CITY_SCENE:0);
 if(!(BBYTE(task,2)&64)||!outdoor){
  /* Queued drops can call apply directly. Observe that commit as well as
   * procAt. A synchronous procAt sees the same transfer and reuses it. */
  unsigned watch=outdoor&&tagged(BHALF(task,8))&&bridge_scene()==0;
  unsigned x=BBYTE(task,4),z=BBYTE(task,5);
  unsigned before=watch?native_bridge_transfer_task(x,z,0,0):0;
  bridge_original(63,task,0,0,0,0,0);
  if(watch)native_bridge_transfer_task(x,z,0,before|0x10000);
  return;
 }
 if(TABLE_NET->role==2)return;
 unsigned x=BBYTE(task,4),z=BBYTE(task,5),id=BHALF(task,8);
 TableItem*t=table_at(x,z);
 TOP_DIRTY=1;
 if(id==EMPTY_ITEM){
  if(t){
   if(tagged(t->item))bridge_transfer_add(t->item,x,z,TRANSFER_REMOVE,t);
   t->item=0;
  }
  return;
 }
 unsigned parent=table_parent(x,z);
 if(!parent||t||!(t=table_free()))return;
 t->parent=parent>>16;t->x=parent>>8;t->z=parent;
 t->dx=x-t->x;t->dz=z-t->z;t->flags=0;t->song=EMPTY_ITEM;
 t->angle=0;
 if(tagged(id)){
  unsigned char*b=rotation_bitm(id);
  if(b&&!(b[0x188]&1))t->flags=1;
  t->angle=bridge_take_plan(id,x,z)&3;
 }
 t->item=id;
 if(tagged(id))bridge_transfer_add(id,x,z,TRANSFER_PLACE,t);
}
static int table_offline(unsigned fg){
 /* sendRequest's relocated dNet::isSessionActive import. */
 unsigned op=BWORD(fg,0x8f10);
 if((op&0xfc000003)!=0x48000001)return 0;
 unsigned fn=fg+0x8f10+((int)(op<<6)>>6&~3);
 return fn-0x80004000u<0x700000&&!BCALL(fn,int(*)(void))();
}
static void city_drop_install(void);
static void table_install(void){
 if(!table_layer()||(BRIDGE->ticks&15)!=1)return;
 unsigned fg=bridge_rel(111,0xc08c);
 if(!fg||BWORD(fg,0xa848)!=0x89410010||BWORD(fg,0xa84c)!=0x4bffe3e5||
    BWORD(fg,0x8de4)!=0x88df001c||BWORD(fg,0xaea4)!=0x9421ffb0)return;
 /* The same TU layout on all seven profiles. Verify both town and
  * indoor branches before installing the task adapter. */
 unsigned apply=0x800a9bf0u-0x72d8;
 if(BWORD(apply,0x18)!=0x8863000c||BWORD(apply,0x90)!=0x881f0002||
    BWORD(apply,0x9c)!=0x5407d7fe)return;
 unsigned ground=0x800a9bf0u+0xb1c;
 if(BWORD(ground,0x28)!=0x7f84e378||BWORD(ground,0x30)!=0x38c00000||
    BWORD(fg,0xaaec)!=0x418201a4||BWORD(fg,0xacb0)!=0x891e001c)return;
 BRIDGE->patch_commit=1;
 if(bridge_patch(apply,63,0x9421ffe0)&&bridge_patch(ground,70,0x9421ff50)&&
    bridge_call_patch(fg+0xaae4,69,CITY_D_SCENE_IS_SCENE_ATTR)&&
    bridge_call_patch(fg+0xa7c4,64,fg+0xaea4)){
  TOP_FG=fg;
  if(CITY_ACTIVE)city_drop_install();
 }
}
static int table_try_spot(unsigned fg,int*x,int*z,unsigned char*layer,unsigned id){
 if(!fg||fg!=TOP_FG||bridge_scene()!=0||!table_free()||!table_offline(fg))return 0;
 unsigned manager=bridge_manager_module(),player=BCALL(0x800fbc7c,unsigned(*)(int))(4);
 if(!manager||!player)return 0;
 unsigned char*b=tagged(id)?rotation_bitm(id):0;
 if(tagged(id)&&(!b||(b[0x186]&3)!=2||(b[0x179]>>4)))return 0;
 unsigned short yaw=BHALF(player,0x7e);
 if(!BCALL(manager+0x2398,int(*)(int*,int*,void*,void*,int))(x,z,(void*)(player+0x64),&yaw,0))return 0;
 unsigned parent=table_parent(*x,*z);
 if(!parent||native_bridge_transfer_busy(*x,*z)||!BCALL(0x80073158,int(*)(int,int))(*x,*z)||table_at(*x,*z)||!native_bridge_pickup_ready((parent>>8)&255,parent&255))return 0;
 if(!BCALL(0x80810000u+BWORD(0x80810000u,88),int(*)(unsigned))(b?id:0))return 0;

 if(b){
  unsigned short opposite=yaw+0x8000;
  unsigned angle=BCALL(manager+0x2444,unsigned(*)(void*))(&opposite);
  if(!native_bridge_rotation_plan((id&~3u)|(angle&3),*x,*z))return 0;
 }
 *layer=1;return 1;
}
int table_spot(unsigned kind,int*x,int*z,unsigned char*layer,unsigned id,unsigned lr){
 if(kind!=16)return 0;
 if(table_try_spot(lr-0xa7c8,x,z,layer,id))return 1;
 /* The plaza has no persistent loose ground layer. Revalidate at commit
  * and leave an ordinary drop in the pocket if its surface is gone. */
 return CITY_ACTIVE&&!tagged(id)?-1:0;
}
/* Enable the original Drop answer only in front of a free city surface.
 * canDrop still checks flags, job restrictions and the native item kind. */
__attribute__((section(".extra"))) unsigned city_drop_scene(unsigned scene,unsigned mask){
 if(scene!=CITY_SCENE||mask!=5||!CITY_ACTIVE)
  return BCALL(CITY_D_SCENE_IS_SCENE_ATTR,unsigned(*)(unsigned,unsigned))(scene,mask);
 int x,z;unsigned char layer;
 return table_try_spot(TOP_FG,&x,&z,&layer,0);
}
static __attribute__((section(".extra"),noinline)) void city_drop_install(void){
 unsigned menu=bridge_rel(4,0x3448),answers=bridge_rel(150,0x563c);
 if(!menu||!answers||BWORD(menu,0x2cd8)!=0x38800005||
    BWORD(answers,0x4020)!=0x38800005||BWORD(answers,0x4038)!=0x38a00002)return;
 if(bridge_call_patch(answers+0x4024,58,CITY_D_SCENE_IS_SCENE_ATTR))
  bridge_call_patch(menu+0x2cdc,78,CITY_D_SCENE_IS_SCENE_ATTR);
}
int table_pick(unsigned fg,unsigned player,unsigned x,unsigned z){
 TableItem*t=table_at(x,z);
 if(!t||native_bridge_transfer_busy(x,z)||fg!=TOP_FG||!table_offline(fg)||table_parent(x,z)!=
    (((unsigned)t->parent<<16)|(t->x<<8)|t->z)||
    !BCALL(0x80810000u+BWORD(0x80810000u,88),int(*)(unsigned))(0))return -1;
 /* A full-pocket swap is a separate layer-zero town action. Leave the
  * child intact until a pocket is free, including on secondary tiles. */
 unsigned current=BWORD(fg,0x8cd0),empty=BWORD(fg,0x8cd8);
 if((current&0xfc000003)!=0x48000001||(empty&0xfc000003)!=0x48000001||
    BWORD(fg,0x8cd4)!=0x38800000||BWORD(fg,0x8ce0)!=0x40800020)return -1;
 unsigned pd=BCALL(fg+0x8cd0+((int)(current<<6)>>6&~3),unsigned(*)(void))();
 if(!pd||BCALL(fg+0x8cd8+((int)(empty<<6)>>6&~3),int(*)(unsigned,int))(pd,0)<0)return -1;
 unsigned a=BWORD(fg,0xa80c),b=BWORD(fg,0xa82c);
 if((a>>16)!=0x3c60||(b>>16)!=0x3863)return -1;
 unsigned state=(a<<16)+(short)b;
 int pos[2]={x,z};
 typedef int(*Request)(unsigned,int,int,int*,unsigned,unsigned,int,int,int,int);
 return BCALL(fg+0x8c30,Request)(state,player,3,pos,EMPTY_ITEM,t->item,0,1,0,-1);
}
static void table_move(unsigned x,unsigned z,unsigned nx,unsigned nz,unsigned item,unsigned rotation){
 if(!table_occupied(x,z))return;
 TOP_DIRTY=1;
 unsigned char*b=rotation_bitm(item);if(!b)return;
 unsigned sz=b[0x179]>>4,w=sz==2||(sz==1&&!(item&1)),h=sz==2||(sz==1&&(item&1));
 unsigned turn=(rotation-item)&3;
 TableLayer*l=table_layer();
 for(unsigned i=0;i<128;i++){
  TableItem*t=l->slots+i;if(!t->item||t->x!=x||t->z!=z)continue;
  unsigned dx=t->dx,dz=t->dz;
  NativeInstance*p=bridge_find(1,x+dx,z+dz,1);
  if(turn==3){t->dx=h-dz;t->dz=dx;}
  if(turn==1){t->dx=dz;t->dz=w-dx;}
  t->x=nx;t->z=nz;
  /* Only placed furniture has an orientation. Loose drops use topItem_c::draw. */
  t->angle=tagged(t->item)?(t->angle+turn)&3:0;
  if(p){p->state_hint=i+1;p->rotation=t->angle;}
 }
 for(NativeInstance*p=BRIDGE->registry.instances;p;p=p->next)if(p->layer&&p->state_hint){
  TableItem*t=l->slots+p->state_hint-1;
  p->x=t->x+t->dx;p->z=t->z+t->dz;p->state_hint=0;
  if(p->actor&&bridge_live(p->actor_id)==p->actor){
   BHALF(p->actor,0x7e)=p->rotation<<14;
   BCALL(0x80081a68,void(*)(unsigned,unsigned))(p->actor,(p->z<<7)|p->x|0x4000);
  }
 }
}
/* daFTR_c::executeRotate sends these virtual events to the support and
 * its live children. A streamed-out child needs no replacement actor. */
__attribute__((section(".extra")))
void table_turn_event(unsigned x,unsigned z,unsigned left,unsigned start){
 unsigned actor=BRIDGE->actor_text;
 if(!actor||!BRIDGE->installed||BWORD(actor,0x257c)!=0x818c01fc||
    BWORD(actor,0x2674)!=0x818c0200)return;
 for(NativeInstance*p=BRIDGE->registry.instances;p;p=p->next){
  if(!p->field||!p->actor||p->lifecycle!=NATIVE_ACTIVE)continue;
  if(p->layer){
   if(p->x-x>1||p->z-z>1)continue;
   TableItem*t=table_at(p->x,p->z);
   if(!t||t->item!=p->item||t->x!=x||t->z!=z)continue;
  }else if(p->x!=x||p->z!=z)continue;
  if(bridge_live(p->actor_id)!=p->actor)continue;
  unsigned fn=BWORD(BWORD(p->actor,0x60),start?0x1fc:0x200);
  BCALL(fn,void(*)(unsigned,int))(p->actor,left);
 }
}
/* The native drop arc and pickup hand animation query this with world
 * coordinates. Keep the stock indoor ground calculation on its trampoline. */
static float table_elevation(unsigned x,unsigned z,unsigned char*b,float ground){
 volatile union {unsigned u;float f;} one;one.u=0x3f800000;
 int height=(signed char)b[0x175];
 NativeInstance*support=bridge_find(1,x,z,0);
 if(support&&support->actor&&support->lifecycle==NATIVE_ACTIVE&&BRIDGE->actor_text&&
    BWORD(BRIDGE->actor_text,0x664)==0x88030186)
  return BCALL(BRIDGE->actor_text+0x608,float(*)(unsigned))(support->actor);
 unsigned n=height<0?-height:height;float step=height<0?-one.f:one.f;
 for(;n;n>>=1,step+=step)if(n&1)ground+=step;
 return ground;
}
float table_height(unsigned x,unsigned z){
 unsigned parent=bridge_scene()==0?table_parent(x,z):0;
 if(parent){
  unsigned ax=(parent>>8)&255,az=parent&255;
  volatile union {unsigned u;float f;} half;half.u=0x41800000;
  float pos[3]={half.f,half.f,half.f};
  for(float step=half.f+half.f;ax||az;ax>>=1,az>>=1,step+=step){
   if(ax&1)pos[0]+=step;
   if(az&1)pos[2]+=step;
  }
  ax=(parent>>8)&255;az=parent&255;
  return table_elevation(ax,az,rotation_bitm(parent>>16),BCALL(0x80074974,float(*)(float*,int))(pos,0));
 }
 return BCALL(BRIDGE_TRAMPOLINES+70*8,float(*)(unsigned,unsigned))(x,z);
}
/* Re-enter FG_DRAW with an explicit, elevated position and the untouched
 * camera view. This gives leaves and non-furniture drops their native model.
 * Keep the logical grid key separate from the interpolated draw position. */
__attribute__((section(".extra"))) void table_draw(unsigned entry,unsigned view,unsigned lr){
 if(TOP_CURRENT||!table_layer()||(BBYTE(entry,0x44)&1))return;
 float*pos=(float*)(entry+0x14);
 unsigned x=(int)pos[0]>>5,z=(int)pos[2]>>5;
 unsigned item=BHALF(entry,0x4a);
 int moved=moved_entry(item,x,z);
 if((!moved&&!table_occupied(x,z))||bridge_scene()!=0)return;
 unsigned fg=lr-0x1b6c;
 if(BWORD(fg,0x1144)!=0x9421ffc0||BWORD(fg,0x17f0)!=0x9421fe70||
    BWORD(fg,0x1814)!=0x7c992378)return;
 if(moved){
  /* Do not render a queued entry at zero yaw on a now empty tile.
   * Re-enter drawModel at the committed anchor so it curves and draws
   * both layers with their final rotations. Never edit the FG list. */
  unsigned copy[0x88/4];COPY(copy,(void*)entry,sizeof(copy));
  transfer_position((float*)((unsigned char*)copy+0x14),LAST_MOVE->nx,LAST_MOVE->nz,0);
  BCALL(fg+0x17f0,void(*)(void*,unsigned))(copy,view);
  return;
 }
 unsigned char*b=rotation_bitm(item);if(!b)return;
 unsigned sz=b[0x179]>>4,r=native_bridge_rotation_get(item,x,z)&1;
 int w=sz==2||(sz==1&&!r),h=sz==2||(sz==1&&r);
 float center[3]={pos[0],pos[1],pos[2]},co,si;
 typedef int(*Motion)(int,int,int,int,float*,float*,float*);
 BCALL(0x80810000u+BWORD(0x80810000u,84),Motion)(x,z,w+1,h+1,center,&co,&si);
 volatile union {unsigned u;float f;} one,half;
 one.u=0x3f800000;half.u=0x41800000;
 float scale[3]={one.f,one.f,one.f};
 center[1]=table_elevation(x,z,b,pos[1]);
 TableLayer*l=table_layer();
 for(unsigned i=0;i<128;i++){
  TableItem*t=l->slots+i;
  if(!t->item||t->parent!=item||t->x!=x||t->z!=z)continue;
  float dx=w?(t->dx?half.f:-half.f):one.f-one.f,dz=h?(t->dz?half.f:-half.f):one.f-one.f;
  float at[3]={center[0]+dx*co+dz*si,center[1],center[2]+dz*co-dx*si};
  short rot[3]={0,0,0};
  unsigned child[0x88/4];ZERO(child,sizeof(child));
  typedef void(*Init)(void*,unsigned,float*,float*,int,int,short*);
  BCALL(fg+0x1144,Init)(child,t->item,at,scale,0,0,rot);
  if(tagged(t->item))BBYTE(child,0x44)&=~1u;
  TOP_CURRENT=t;
  BCALL(fg+0x17f0,void(*)(void*,unsigned))(child,view);
  TOP_CURRENT=0;
 }
}
