/* World pass only. NW4R imports the scene lights before FG_DRAW draws
 * furniture. Remember visible identities, never an actor or a tile pointer.
 * Recheck lifetime, switch and the current grab transform at import time. */
int table_motion(int,int,int,int,float*,float*,float*);
typedef struct {
 u16 count,sets;
 WorldLightObj *objects;
 void *ambient;
 signed char (*index)[12];
} WorldLighting;
typedef void (*ImportLights)(void*,WorldLighting*);
_Static_assert(sizeof(WorldLightObj)==68 && sizeof(LightProperties)==10,"native lighting layout");

__attribute__((section(".extra"),noinline))
static const LightProperties *light_properties(u8 *bitm){
 u16 base=*(u16*)(bitm+8);
 const LightProperties *p=(const LightProperties*)(0x80810000u+WORD(0x80810000u,100));
 while(p->base && p->base<base)++p;
 if(p->base&&p->base==base)return p;
 /* A new BITM lamp without measured geometry uses the vanilla room tint. */
 unsigned lamp=bitm[0x187]>>6;
 if(lamp==1||lamp==2){while(p->base)++p;return p;}
 return 0;
}

static float light_priority(float score,int active){
 /* 7/8 hysteresis, avoiding a floating divide on Broadway. */
 volatile union {u32 bits;float value;} keep;keep.bits=0x3f600000;
 return active?score*keep.value:score;
}

/* The draw path already resolved BITM. Cache both positive and negative
 * profile lookups. The key is the resource ID, never an actor address. */
__attribute__((section(".extra"),noinline))
static void light_seen(Cache*c,u16 id,int x,int z,int angle,float*pos,TableItem*top,void*field,u8*b,u8*actor){
 if(!b||!field)return;
 if(c->light_field!=(u32)field){
  c->light_worst=c->light_tick=c->light_count=c->light_replay=0;
  for(int i=0;i<2*LIGHT_SLOTS;i++)c->light_order[i]=c->lights+i;
  for(int i=0;i<LIGHT_SLOTS;i++)c->light_batch[i].radius=0;
  c->light_field=(u32)field;c->light_x=pos[0];c->light_z=pos[2];
 }else if(c->light_tick&&!c->light_fade)return;
 u16 base=*(u16*)(b+8);if(!base)return;
 LightProfile *m=c->light_profiles+(base&31);
 if(m->base!=base){
  m->base=base;m->prop=light_properties(b);
  const LightProperties *p=m->prop;
  if(p)m->weight=frame_float(1)/frame_float(p->radius*(p->r?p->r+p->g+p->b:370));
 }
 const LightProperties *p=m->prop;if(!p)return;
 int loop=!p->r&&b[0x171]!=10;
 /* The pose owner is already resident. Do not let dark actors evict
  * lit neighbours. An OFF command can still have a visible fade tail. */
 if(actor&&!loop&&!actor[0x409]&&!(WORD(actor,0x394)&&WORD(actor,0x380))&&
    !(b[0x171]==10&&WORD(actor,0x94c)&&WORD(actor,0x938)))return;
 float dx=pos[0]-c->light_x,dz=pos[2]-c->light_z;
 float score=(dx*dx+dz*dz)*m->weight;
 unsigned count=c->light_count;
 OutdoorLight *worst=c->light_order[c->light_worst];
 if(count==2*LIGHT_SLOTS&&score>worst->score+worst->score)return;
 OutdoorLight *l;unsigned k;
 for(k=0;k<count;k++){
  l=c->light_order[k];
  if(l->x==x&&l->z==z&&l->top==!!top&&l->id==id){
   if(l->y!=pos[1]||l->angle!=angle||l->prop!=p)l->dirty=1;
   goto seen;
  }
 }
 if(count==2*LIGHT_SLOTS){
  if(score>=worst->score)return;
  k=c->light_worst;
 }else c->light_count++;
 l=c->light_order[k];
 l->id=id;l->x=x;l->z=z;l->top=!!top;l->active=0;l->dirty=1;
 l->default_on=!(b[0x188]&1);l->size=b[0x179]>>4;
 l->loop=loop;l->weight=m->weight;
seen:
 l->angle=angle;l->prop=p;l->seen=c->anim_tick;l->y=pos[1];
 l->score=light_priority(score,l->active);
 if(count==2*LIGHT_SLOTS&&l==worst){
  for(int i=0;i<2*LIGHT_SLOTS;i++)if(c->light_order[i]->score>worst->score){worst=c->light_order[i];c->light_worst=i;}
 }else if(!count||l->score>worst->score)c->light_worst=k;
}

/* Model-space offsets rotate about the same centre as the streamed model.
 * Table children inherit support translation and rotation exactly once. */
static int light_position(Cache*c,OutdoorLight*l,int moved){
 int x=l->x,z=l->z,a=l->angle,w,h;
 TableItem*t=l->top?top_at(x,z):0;
 if(l->top&&(!t||t->item!=l->id))return 0;
 int px=t?t->x:x,pz=t?t->z:z;
 u16 *tile=tile_at((void*)c->light_field,px,pz);
 if(!tile||*tile!=(t?t->parent:l->id))return 0;
 unsigned live=FN(native_export(79),unsigned(*)(int,int,int,int,int))(x,z,l->top,l->id,!l->prop->r?1:l->prop->track?2:0);
 l->level=255;
 if(live){
  l->level=live>>8;l->frame=(live&1)?(live>>2)&63:255;
  if(!l->level)return 0;
 }else{
  if(l->seen!=c->anim_tick)return 0;
  l->frame=255;
  if(!l->loop){
   if(t){if(!(t->flags&1))return 0;}
   else {
    FurnitureState *s=state_find(x,z,l->id,0);
    if(s?!(s->angle&8):!l->default_on)return 0;
   }
  }
 }
 int moving=c->grab_tile==tile&&c->grab_step==1;
 if(t&&a!=(t->angle&3)){l->angle=a=t->angle&3;l->dirty=1;}
 /* The drum's horizon correction depends on the view at the far edge.
  * Do not reuse a transformed position there or during a live grab. */
 if(!moving&&!l->dirty&&!moved&&frame_float(32*z+336)>c->light_z)return 1;
 l->dirty=moving;
 int parent=t?angle_for(c,tile):a;
 if(moving&&(c->grab_direction&1))parent=c->turn_from;
 dimensions(t?footprint(*tile):l->size,parent,&w,&h);
 float pos[3]={frame_float(px*32+16),l->y+frame_float(l->prop->y),frame_float(pz*32+16)},co,si;
 table_motion(px,pz,w,h,pos,&co,&si);
 int dx=l->prop->x,dz=l->prop->z;
 for(int i=0;i<(t?a:parent);i++){int save=dx;dx=dz;dz=-save;}
 if(t){dx+=32*t->dx-16*(w-1);dz+=32*t->dz-16*(h-1);}
 float fx=frame_float(dx+128)-frame_float(128),fz=frame_float(dz+128)-frame_float(128);
 pos[0]+=fx*co+fz*si;pos[2]+=fz*co-fx*si;
 FN(0x800829d4,void(*)(float*,const float*))(l->sphere,pos);
 l->sphere[3]=frame_float(4*l->prop->radius);
 return 1;
}

/* Two smooth, differently phased waves at the native field tick rate.
 * No shared RNG and no changes to the actor's animation or effect state. */
static int light_wave(unsigned t){
 int n=t&63;return (n>31?63-n:n)-16;
}
static void light_copy(WorldLightObj*,const WorldLightObj*);
static void light_apply(Cache*c,OutdoorLight*l,int slot,WorldLightObj*light,LightSnapshot*snap){
 float *pos=l->sphere;
 const LightProperties*p=l->prop;
 unsigned r=p->r,g=p->g,b=p->b;
 int radius=p->radius;
 unsigned gain=c->light_fade*l->level;
 if(p->track&&l->frame!=255){
  const u8*track=(const u8*)(p+1)+2*p->track;
  if(l->frame<=*track){
   if(r){
    const u8*key=track+1+3*(l->frame>>3);
    r=key[0];g=key[1];b=key[2];
   }else gain=gain*track[1+l->frame]/255;
  }
 }
 if(!r){
  unsigned seed=l->x*37+l->z*73+l->id*13+l->top*23;
  int wave=light_wave(seed+c->anim_tick*3)+light_wave(seed*7+((c->anim_tick*25)>>2));
  wave+=light_wave((l->frame==255?0:l->frame*4)+seed)/3;
  r=220+wave/2;g=105+wave/2;b=45+wave/4;
  radius+=radius*wave/512;
 }
 unsigned age=c->anim_tick-l->seen;
 if(age>44)gain=gain*(60-age)/16;
 u32 color=(r*gain/12240<<24)|(g*gain/12240<<16)|(b*gain/12240<<8)|255;
 if(snap->radius==radius&&snap->color==color&&snap->pos[0]==pos[0]&&
    snap->pos[1]==pos[1]&&snap->pos[2]==pos[2]){
  light_copy(light,&snap->obj);return;
 }
 snap->radius=radius;snap->color=color;
 for(int j=0;j<3;j++)snap->pos[j]=pos[j];
 light->flags=4|32;
 float inv=frame_float(1)/frame_float(radius);
 /* dLight::PointLight_c::apply, same quadratic K as dEffectLight_c. */
 FN(LIGHT_POINT,int(*)(int,u32*,float*,float,float,float,int))
  (slot,&color,pos,frame_float(1),frame_float(0),inv*inv,0);
 light_copy(&snap->obj,light);
}

/* Only disabled, unreferenced objects can be borrowed. The book camera,
 * native fog, sun/moon, field fill and the weather/firefly light keep their
 * original slots. Import snapshots all data synchronously before returning. */
static void light_copy(WorldLightObj *to,const WorldLightObj *from){
 for(int i=0;i<17;i++)((u32*)to)[i]=((const u32*)from)[i];
}

void furniture_light_import(void *state,WorldLighting *set,Cache*c,ImportLights original){
 if(!c->light_field||!town()||set->count!=16||set->sets!=2||
    set!=FN(LIGHT_SETTING,WorldLighting*(*)(void))()||FN(LIGHT_CAMERA,int(*)(void))()||
    c->light_field!=(u32)outdoor_field()){
  c->light_replay=0;
  original(state,set);return;
 }
 /* The world opaque import precedes FG_DRAW (which advances anim_tick).
  * Replay the same native objects for translucent draw. Never reuse the
  * native slot assignment: the game can change it between passes. */
 int replay=c->light_replay&&c->light_tick==c->anim_tick;
 c->light_replay=!replay;
 int moved=0;
 if(!replay){
  u32 *time=FN(0x8016d2e8,u32*(*)(void))();
  int dark=time&&!FN(LIGHT_CLOSED,int(*)(void))()&&
   (time[2]<6||time[2]>=18||FN(LIGHT_CLOUDY,int(*)(void))());
  if(!c->light_tick)c->light_fade=dark?32:0;
  else if(c->light_tick!=c->anim_tick+1){
   if(dark){if(c->light_fade<32)c->light_fade++;}
   else if(c->light_fade)c->light_fade--;
  }
  c->light_tick=c->anim_tick+1;
  c->light_taken=0;
  if(!c->light_fade)c->light_count=0;
  if(!c->light_count){original(state,set);return;}
  u8 *player=FN(0x800fbc7c,u8*(*)(int))(4);
  if(player){
   float x=*(float*)(player+0x64),z=*(float*)(player+0x6c);
   moved=c->light_x!=x||c->light_z!=z;
   c->light_x=x;c->light_z=z;
  }
 }else if(!c->light_taken){original(state,set);return;}
 if(!replay){
  /* Expire even unselected entries. Refresh stale priorities when walking
   * so a previously full registry cannot block a newly visible acre. */
  for(unsigned i=0;i<c->light_count;){
   OutdoorLight*l=c->light_order[i];
   if(c->anim_tick-l->seen>=60){
    c->light_order[i]=c->light_order[--c->light_count];
    c->light_order[c->light_count]=l;
    continue;
   }
   if(moved&&c->anim_tick!=l->seen){
    float dx=frame_float(32*l->x+16)-c->light_x,dz=frame_float(32*l->z+16)-c->light_z;
    l->score=light_priority((dx*dx+dz*dz)*l->weight,l->active);
   }
   i++;
  }
 }
 unsigned used=0,n=0;
 u8 slots[LIGHT_SLOTS],objects[LIGHT_SLOTS];
 for(int j=0;j<2;j++)for(int i=0;i<LIGHT_SLOTS;i++){
  unsigned idx=set->index[j][i];
  if(idx<16)used|=1u<<idx;
  else if(!j&&set->index[j][i]==-1)slots[n++]=i;
 }
 unsigned capacity=0;
 for(int i=15;i>=0&&capacity<n;i--)
  if(!(used&(1u<<i))&&!(set->objects[i].flags&4))objects[capacity++]=i;

 WorldLightObj saved[LIGHT_SLOTS];
 unsigned taken=0,left=c->light_count;
 u32 camera=0;
 while(taken<capacity){
  LightSnapshot *snap=c->light_batch+taken;
  OutdoorLight*l=0;
  if(replay){
   if(taken>=c->light_taken)break;
  }else{
   if(!left)break;
   /* Extract only as many candidates as the current world set needs.
    * Partition by swapping pointers, never move actor or cache data. */
   unsigned best=0;
   for(unsigned i=1;i<left;i++)
    if(c->light_order[i]->score<c->light_order[best]->score||
       (c->light_order[i]->score==c->light_order[best]->score&&c->light_order[i]<c->light_order[best]))best=i;
   l=c->light_order[best];
   c->light_order[best]=c->light_order[--left];
   c->light_order[left]=l;
   l->active=0;
   unsigned age=c->anim_tick-l->seen;
   if(!light_position(c,l,moved)){
    c->light_order[left]=c->light_order[--c->light_count];
    c->light_order[c->light_count]=l;
    continue;
   }
   /* An emitter outside the view can still light visible surfaces.
    * Four half-intensity distances retain the quadratic falloff to 1/17. */
   if(age){
    if(!camera)camera=FN(0x80162bf8,u32(*)(void))();
    if(camera&&!FN(0x802b7658,int(*)(u32,const float*))(camera+0x254,l->sphere))continue;
   }
   l->active=1;
  }
  unsigned obj=objects[taken],slot=slots[taken];
  WorldLightObj *light=set->objects+obj;
  light_copy(saved+taken,light);
  set->index[0][slot]=obj;
  if(replay)light_copy(light,&snap->obj);
  else light_apply(c,l,slot,light,snap);
  taken++;
 }
 if(!replay){
  c->light_taken=taken;
  unsigned worst=0;
  for(unsigned i=0;i<c->light_count;i++){
   OutdoorLight*l=c->light_order[i];
   if(i<left)l->active=0;
   if(l->score>c->light_order[worst]->score)worst=i;
  }
  c->light_worst=worst;
 }
 original(state,set);
 for(unsigned i=0;i<taken;i++){
  set->index[0][slots[i]]=-1;
  light_copy(set->objects+objects[i],saved+i);
 }
}
