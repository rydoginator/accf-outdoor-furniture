static int is_music_player(u16 id){
 u16 item=id&0xfffc;u8*b=FN(0x800c27e0,u8*(*)(void*,u16*))(FN(0x800c24cc,void*(*)(void))(),&item);
 return b&&b[0x166]==3&&(b[0x171]==0x1f||b[0x171]==0x20);
}
/* Smoothstep in squared world distance: full near 2 tiles, zero beyond 6.
 * This avoids a dependency on libm and is monotonic. */
static float music_weight(float dist2){
 float inner=frame_float(4096),outer=frame_float(36864),one=frame_float(1);
 if(dist2<=inner)return one;if(dist2>=outer)return frame_float(0);
 float t=(outer-dist2)/(outer-inner);return t*t*(frame_float(3)-frame_float(2)*t);
}
#define BGM_HANDLE WORD(0x80564964,0x44)
/* Keep the sound heap inside its existing boot reservation. One extra group
 * heap is allocated lazily from the native scene heap only with enough space.
 * The native heap vtable slots are the same ones used by operator new:
 * alloc at +0x14 and getAllocatableSize at +0x28. Preflight leaves headroom. */
#define MUSIC_HEAP_BASE 0x807c0080u
#define MUSIC_HEAP_STRIDE 0x40000u
/* Read-only runtime counters in the overlay's reserved MEM1 region. */
#define AUDIO_DIAG ((volatile u32*)0x807ff800u)
#define FURNITURE_MENU_HUD WORD(0x807ff8f0u,0)
/* One fixed heap, one voice; no second allocation or group eviction. */
static int music_audio_prepare(Cache*c,u32 id){
 (void)c;u32 mgr=0x805641e0,base=MUSIC_HEAP_BASE;void*heap=(void*)base;
 if(id<6598||id>6672)return 0;
 if(FN(0x801cfca4,int(*)(u32,u32))(mgr,id))return 1;
 u32 state=WORD(mgr,0x37c);if(state!=0&&state!=3)return 0;
 if(!WORD(base,0x60)){
  FN(0x8026d310,void(*)(void*))(heap);
  if(!FN(0x8026d3c8,int(*)(void*,u32,u32))(heap,base+0x80,0x3f000)){
   FN(0x8026d358,void(*)(void*,int))(heap,0);return 0;
  }
  WORD(base,0x60)=1;
 }else FN(0x8026d4b4,void(*)(void*))(heap);
 WORD(base,0x64)=id;
 FN(0x801e2cc8,void(*)(u32,u32,u32,void*))(mgr+0x35c,id-6568,mgr+0x1b8,heap);
 return FN(0x801cfca4,int(*)(u32,u32))(mgr,id);
}
static void music_extra_release(Cache*c){(void)c;}
/* Native catalog lookup is zero-based; stored state reserves zero for stop. */
static unsigned song_state_index(int native_index){return native_index>=0&&native_index<75?(unsigned)(native_index+1):0;}
static unsigned song_sound_id(unsigned state_index){return state_index>=1&&state_index<=75?0x19c5u+state_index:0;}
static void music_volume(u32 handle,float gain){
 if(mem(handle))FN(0x8025fe1c,void(*)(void*,int,float))((void*)handle,0,gain);
}
static void music_restore_bgm(Cache*c){
 if(c->music_bgm_handle&&BGM_HANDLE==c->music_bgm_handle&&mem(BGM_HANDLE)&&WORD(BGM_HANDLE,0x98)==c->music_bgm_id)
  music_volume(BGM_HANDLE,c->music_bgm_level);
 c->music_bgm_handle=0;
}
static void voice_stop(MusicVoice*v){
 if(mem(v->handle)){
  if(v->handle!=BGM_HANDLE)FN(0x8025ed4c,void(*)(void*,int))((void*)v->handle,0);
  FN(0x80267afc,void(*)(void*))(&v->handle);
 }
 v->handle=0;v->id=0;v->slot=-1;v->retry=0;v->mix=frame_float(0);
}
static void music_stop(Cache*c){
 music_restore_bgm(c);for(int i=0;i<MUSIC_VOICES;i++)voice_stop(c->voices+i);
}
/* Hooked only while our outdoor music menu is active; native indoor calls
 * fall through to their original functions and room state. */
int music_select(Cache**cp,const u16*item){
 Cache*c=*cp;if(!c||!town()||c->music_menu_active!=1)return 0;
 void*field=outdoor_field();
 TableItem*top=top_at(c->music_menu_x,c->music_menu_z);
 u16*t=top?&top->item:tile_at(field,c->music_menu_x,c->music_menu_z);
 if(t!=c->music_menu_tile||!t||*t!=c->music_menu_item)return 0;
 FurnitureState local;
 FurnitureState *r=top?&local:state_find(c->music_menu_x,c->music_menu_z,*t,1);if(!r)return 1;
 if(top){r->x=c->music_menu_x;r->z=c->music_menu_z;if(!item){top->song=EMPTY_ITEM;top->flags&=1;}}
 if(!item){r->index=0;return 1;}
 if(!mem((u32)item))return 1;
 u16 song=*item;
 if(FN(0x800a658c,int(*)(void*))(&song)!=14)return 1;
 int index=FN(0x800c303c,int(*)(void*,u16*))(FN(0x800c2b34,void*(*)(void))(),&song);
 unsigned stored=song_state_index(index);if(!stored)return 1;
 r->song=song;r->index=(u16)stored;
 if(top){top->song=song;top->flags=(top->flags&1)|(stored<<1);}
 for(int j=0;j<STATE_COUNT;j++){
  FurnitureState*other=STATES+j;if(other==r||!other->id||!other->index)continue;
  int dx=(int)other->x-r->x,dz=(int)other->z-r->z;
  if(dx*dx+dz*dz>36)continue;
  u16*ot=tile_at(field,other->x,other->z);if(!ot||*ot!=other->id)continue;
  other->song=song;other->index=(u16)stored;
 }
 if(c->voices[0].id&&c->voices[0].id!=song_sound_id(stored))voice_stop(c->voices);
 return 1;
}
/* The native menu initializes its title and selected list row from this query.
 * MWCC passes a hidden pointer to the returned two-byte Item. */
int music_current(Cache**cp,u16*out){
 Cache*c=*cp;if(!c||!town()||c->music_menu_active!=1||!out)return 0;
 void*field=outdoor_field();
 TableItem*top=top_at(c->music_menu_x,c->music_menu_z);
 u16*t=top?&top->item:tile_at(field,c->music_menu_x,c->music_menu_z);
 if(!t||t!=c->music_menu_tile||*t!=c->music_menu_item)return 0;
 if(top){*out=top->song;return 1;}
 FurnitureState*r=state_find(c->music_menu_x,c->music_menu_z,*t,0);
 *out=(r&&r->index)?r->song:0xfff1;return 1;
}
static int furniture_sound(Cache*c,u16 id,int on);
static int furniture_function(u16 id);
static int storage_kind(u16 id);
static void music_open(Cache*c,u16*tile,int x,int z,int storage){
 if(!FN(0x8019a5e4,int(*)(void))())return;
 c->music_menu_tile=tile;c->music_menu_item=*tile;c->music_menu_x=x;c->music_menu_z=z;
 /* Native catalog/pocket-picker handoffs require the UI tag's hidden
  * state and NO_BGM guard, rather than opening catalog directly. */
 if(!storage){c->music_menu_active=5;c->music_close_guard=6;FURNITURE_MENU_HUD=1;return;}
 if(FN(0x8019a608,int(*)(u8,int))(0x5e,0)){c->music_menu_active=2;c->music_close_guard=6;FURNITURE_MENU_HUD=1;}
}
/* Keep the existing storage transaction/menu adapter. The actual chest player
 * states own opening, waiting and reverse closing, including completion. */
static int storage_begin(Cache*c,void*p,u32 base,u16*tile,int x,int z){
 int type=furniture_function(*tile)-0x16;if(type<0||type>4)return 0;
 /* Native getChestType returns -1 for closet/cooler: model and menu only. */
 if(type>2){
  c->music_menu_tile=tile;c->music_menu_item=*tile;c->music_menu_x=x;c->music_menu_z=z;
  FN(native_export(38),int(*)(int,int,int))(x,z,1);music_open(c,tile,x,z,1);return 1;
 }
 c->music_menu_tile=tile;c->music_menu_item=*tile;c->music_menu_x=x;c->music_menu_z=z;
 c->music_menu_active=3;c->grab_elapsed=0;FURNITURE_MENU_HUD=1;
 WORD(p,0x2254)=type;
 float*target=(float*)((u8*)p+0x2068);target[0]=c->menu_lock_x;target[1]=((float*)((u8*)p+0x64))[1];target[2]=c->menu_lock_z;
 *(u16*)((u8*)p+0x22c4)=c->menu_lock_yaw;
 if(!FN(native_export(38),int(*)(int,int,int))(x,z,1))furniture_sound(c,*tile,1);
 if(FN(0x800b63ec,u32(*)(int))(0x74+type*2))FN(base+0x23de4,void(*)(void*,int))(p,0x32);
 else music_open(c,tile,x,z,1);
 return 1;
}
static void storage_tick(Cache*c,void*p,u32 base){
 if(c->music_menu_active!=3&&c->music_menu_active!=4)return;
 int type=furniture_function(c->music_menu_item)-0x16;if(type<0||type>4)return;
 if(type>2){
  if(c->music_menu_active==4){FN(native_export(38),int(*)(int,int,int))(c->music_menu_x,c->music_menu_z,3);
   c->music_menu_active=0;c->music_close_guard=6;FURNITURE_MENU_HUD=0;c->a_held=1;}
  return;
 }
 unsigned state=WORD(p,0x222c);
 if(c->music_menu_active==3){
  if(state==0x33)music_open(c,c->music_menu_tile,c->music_menu_x,c->music_menu_z,1);
 }else {
  if(!c->grab_elapsed){
   if(!FN(native_export(38),int(*)(int,int,int))(c->music_menu_x,c->music_menu_z,3))furniture_sound(c,c->music_menu_item,0);
   c->grab_elapsed=1;
   FN(base+0x23de4,void(*)(void*,int))(p,0x34);
  }else if(state==0){
   /* executeChestClose owns the reverse endpoint and native idle transition. */
   c->music_menu_active=0;c->music_close_guard=6;FURNITURE_MENU_HUD=0;c->a_held=1;
  }
 }
}
static int menu_player_tick(Cache*c,void*p,u32 base){
 if(!c->music_menu_active)return 0;
 storage_tick(c,p,base);
 if(WORD(p,0x222c)>=0x32&&WORD(p,0x222c)<=0x34)return 1;
 /* storage_tick can finish the close and clear menu ownership. Keep this
  * final update anchored to the menu; never fall through to stale bed data. */
 pin_player(p,c->menu_lock_x,c->menu_lock_z,c->menu_lock_yaw);
 return 1;
}
static int song_valid(void*field,FurnitureState*r){
 if(!r->id||!r->index||r->index>75)return 0;
 u16*t=tile_at(field,r->x,r->z);if(!t)return 0;
 if(*t!=r->id){r->id=0;return 0;}return 1;
}
static float song_gain(FurnitureState*r,float*pp,float*dx){
 int w,h;dimensions(footprint(r->id),r->angle&3,&w,&h);
 *dx=frame_float(r->x*32+w*16)-pp[0];float dz=frame_float(r->z*32+h*16)-pp[2];
 return music_weight((*dx)*(*dx)+dz*dz);
}
/* Voice slots 128..255 identify tabletop records independently of actors.
 * The upper flag bits store the catalog row only for an assigned song. */
static FurnitureState*song_source(TableLayer*l,int i,FurnitureState*tmp){
 if(i<STATE_COUNT)return STATES+i;
 if(!l||i>=STATE_COUNT+128)return 0;
 TableItem*t=l->slots+i-STATE_COUNT;
 if(!t->item||t->song==EMPTY_ITEM||!(t->flags>>1)||(t->flags>>1)>75)return 0;
 tmp->id=t->item;tmp->x=t->x+t->dx;tmp->z=t->z+t->dz;tmp->angle=0;
 tmp->song=t->song;tmp->index=t->flags>>1;return tmp;
}
static void music_tick(Cache*c,void*field,float*pp){
 if(c->music_menu_active==5){
  u32 tag=WORD(0x8074e978u,0); /* dAcUitag::l_this */
  if(!mem(tag)||!FN(0x8019a5e4,int(*)(void))())return;
  /* Native openMenuB accepts STATE_HIDDEN only. Close the idle tab through
   * its own APIs before requesting the catalog, even with the pointer shown. */
  FN(0x801802ac,void(*)(void))();
  FN(0x801803c4,void(*)(void*))((void*)tag);
  if(FN(0x801801f8,int(*)(int))(2))c->music_menu_active=1;
  return;
 }
 if(c->music_menu_active==1||c->music_menu_active==2){c->music_close_guard=6;if(FN(c->music_menu_active==1?0x8019a76c:0x8019a5e4,int(*)(void))()){
  if(c->music_menu_active==2){c->music_menu_active=4;c->grab_elapsed=0;}
  else {c->music_menu_active=0;FURNITURE_MENU_HUD=0;}
 }}
 else if(c->music_close_guard&&!FN(0x800fa754,int(*)(void))()&&!FN(0x800fa76c,int(*)(void))())--c->music_close_guard;
 if(!field||!pp)return;
 AUDIO_DIAG[0]=0x4f463137u;
 float zero=frame_float(0),one=frame_float(1),peak=zero;
 /* Keep current song while it has any audible source. Transfer the
  * same handle to another emitter with the same song; no restart at handoff.
  * Different selections remain independent and wait until current song is
  * out of range, stopped, removed or explicitly changed. */
 MusicVoice *active=c->voices;int best=-1,same=-1;float bestgain=zero,samegain=zero;
 TableLayer*l=table_layer();FurnitureState tmp;
 for(int j=0;j<STATE_COUNT+(l?128:0);j++){
  FurnitureState*r=song_source(l,j,&tmp);if(!r||(j<STATE_COUNT&&!song_valid(field,r)))continue;
  float dx,g=song_gain(r,pp,&dx);
  if(g>bestgain){bestgain=g;best=j;}
  if(active->id==song_sound_id(r->index)&&g>samegain){samegain=g;same=j;}
 }
 if(active->slot>=0){
  FurnitureState*r=song_source(l,active->slot,&tmp);
  /* Selection changes are handled in music_select, not inferred from slot reuse. */
  if(same>=0){if(active->slot!=same)AUDIO_DIAG[29]++;active->slot=same;}
  else if(best>=0)voice_stop(active);
  else if(!r||!active->handle||active->mix<one/frame_float(100)||(active->slot<STATE_COUNT&&!song_valid(field,r))||active->id!=song_sound_id(r->index))voice_stop(active);
 }
 if(active->slot<0&&best>=0){active->slot=best;active->id=song_sound_id(song_source(l,best,&tmp)->index);}
 for(int i=0;i<MUSIC_VOICES;i++){
  MusicVoice*v=c->voices+i;if(v->slot<0)continue;
  FurnitureState*source=song_source(l,v->slot,&tmp);if(!source){voice_stop(v);continue;}
  float dx,target=song_gain(source,pp,&dx);
  if(v->retry>0)--v->retry;
  if(!mem(v->handle)&&target>zero&&!v->retry&&mem(BGM_HANDLE)){
   u32 bg=BGM_HANDLE;v->retry=60;v->handle=0;
   int prepared=music_audio_prepare(c,v->id);AUDIO_DIAG[20+i*4]++;AUDIO_DIAG[21+i*4]=prepared;AUDIO_DIAG[22+i*4]=0;
   if(prepared&&BGM_HANDLE==bg){
    AUDIO_DIAG[22+i*4]=FN(0x801cf820,int(*)(u32,void*,u32))(0x805641e0,&v->handle,v->id);AUDIO_DIAG[23+i*4]=v->handle;
    int duplicate=v->handle==bg;
    for(int j=0;j<MUSIC_VOICES;j++)if(j!=i&&v->handle&&v->handle==c->voices[j].handle)duplicate=1;
    if(duplicate){FN(0x80267afc,void(*)(void*))(&v->handle);v->handle=0;}
    if(mem(v->handle)&&BGM_HANDLE!=bg){voice_stop(v);continue;}
    if(mem(v->handle))music_volume(v->handle,zero);
   }
  }
  if(!mem(v->handle)){v->mix=zero;continue;}
  if(v->handle==BGM_HANDLE){FN(0x80267afc,void(*)(void*))(&v->handle);v->handle=0;v->mix=zero;continue;}
  v->mix+=(target-v->mix)/frame_float(20);
  music_volume(v->handle,v->mix);if(v->mix>peak)peak=v->mix;
  float pan=dx/frame_float(192);if(pan>one)pan=one;if(pan< -one)pan=-one;
  FN(0x8025fec8,void(*)(void*,float))((void*)v->handle,pan);
 }
 AUDIO_DIAG[5]=c->music_extra_base;AUDIO_DIAG[6]=BGM_HANDLE;
 for(int i=0;i<MUSIC_VOICES;i++){MusicVoice*v=c->voices+i;AUDIO_DIAG[8+i*5]=(u32)v->slot;AUDIO_DIAG[9+i*5]=v->id;AUDIO_DIAG[10+i*5]=v->handle;AUDIO_DIAG[11+i*5]=v->retry;union{float f;u32 u;}m;m.f=v->mix;AUDIO_DIAG[12+i*5]=m.u;}
 if(!mem(BGM_HANDLE)||peak<=zero){music_restore_bgm(c);return;}
 if(c->music_bgm_handle!=BGM_HANDLE||c->music_bgm_id!=WORD(BGM_HANDLE,0x98)){
  c->music_bgm_handle=BGM_HANDLE;c->music_bgm_id=WORD(BGM_HANDLE,0x98);
  c->music_bgm_level=*(float*)(BGM_HANDLE+0xa0);
  if(c->music_bgm_level<zero||c->music_bgm_level>one)c->music_bgm_level=one;
 }
 music_volume(BGM_HANDLE,c->music_bgm_level*(one-peak));
}
