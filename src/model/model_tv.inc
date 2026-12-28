/* tvPlayer_c layout and call sites verified against the original manager REL:
 * ctor +3b38, execute +3e00, remove +4110, shared loader +2d0.
 * The normal create() declines town scenes. Construct the same two native
 * frame heaps via its relocated createFrmHeap import, without patching REL
 * instructions or forcing the complete indoor furniture manager to run.
 */
#define TV_NATIVE_HEAP_BYTES 0x32000u
#define TV_ARCHIVE_HEAP_BYTES 0x100000u
#define TV_NATIVE_IDLE 0u
#define TV_NATIVE_ACTIVE 1u
#define TV_NATIVE_FALLBACK 2u
#define TV_NATIVE_DRAIN 3u
static u32 tv_native_loader(u32 base){
 /* Relocated lis/addi pair in deleteRes() addresses sLoader. */
 u32 hi=WORD(base,0x740),lo=WORD(base,0x744);
 if((hi&0xffff0000u)!=0x3c600000u||(lo&0xffff0000u)!=0x38630000u)return 0;
 u32 loader=(hi<<16)+(s32)(short)lo;
 if(!mem(loader)||!mem(loader+0x73)||(loader&3))return 0;
 return loader;
}
static int tv_native_layout(u32 b){
 return b&&WORD(b,0x3b38)==0x9421fff0u&&WORD(b,0x3d30)==0x9421ffe0u&&
  WORD(b,0x3e00)==0x9421ff40u&&WORD(b,0x4110)==0x9421ffd0u&&
  WORD(b,0x3db0)==0x387d2000u&&WORD(b,0x3db8)==0x38c00020u&&
  WORD(b,0x3e14)==0x88030000u&&WORD(b,0x3e34)==0xa8030006u&&
  WORD(b,0x4038)>>16==0x3c60u&&WORD(b,0x4040)>>16==0x3863u&&
  WORD(b,0x3a80)==0x38800000u&&rel_native_import(b,0x3dc0)&&rel_native_import(b,0x41f0)&&
  rel_native_import(b,0x4144)&&rel_native_import(b,0x748)&&rel_native_import(b,0x3a84)&&rel_native_import(b,0x3aac);
}
static u32 tv_make_heap(u32 base,u32 parent,u32 bytes){
 u32 fn=rel_native_import(base,0x3dc0);if(!fn)return 0;
 /* No static string or data relocation is introduced into the payload. */
 return ((u32(*)(u32,u32,const char*,u32,u32))fn)(bytes,parent,0,32,0);
}
static int tv_heap_reserve(u32 heap,u32 bytes){
 u32 free=0,largest=0;
 return heap_stats(heap,&free,&largest)&&free>=MIN_HEAP_FREE+bytes&&
  largest>=bytes+0x1000u;
}
static int tv_bank_failed(u32 bank){
 /* dDvd::bank_c: a loading bank with neither data nor command has failed
  * to submit/complete its request. Do not spin forever retrying it. */
 return *(u8*)(bank+0x14)&&!WORD(bank,8)&&!WORD(bank,0x10);
}
static int tv_bank_cancel_failed(u32 base,u32 bank){
 if(!tv_bank_failed(bank))return 1;
 u32 fn=rel_native_import(base,0x4144);return fn&&((int(*)(void*,int))fn)((void*)bank,1);
}
static int tv_archive_release(Cache*c){
 if(!c->tv_archive_owned)return 1;
 u32 base=c->tv_manager_base,loader=c->tv_shared_loader;
 if(!base||!loader)return 0;
 /* Keep the shared resource alive until all native outdoor actors are gone.
  * Never close a loader that was already owned by the game/actor bridge. */
 if(!tv_bank_cancel_failed(base,loader))return 0;
 u32 close=rel_native_import(base,0x748),destroy=rel_native_import(base,0x41f0);
 if(!close||!destroy||!((int(*)(void*))close)((void*)loader))return 0;
 if(c->tv_archive_heap)((void(*)(u32))destroy)(c->tv_archive_heap);
 c->tv_archive_heap=0;c->tv_archive_owned=0;c->tv_shared_loader=0;
 return 1;
}
static int tv_native_remove(Cache*c){
 if(!c->tv_native_constructed)return 1;
 u32 base=c->tv_manager_base,obj=(u32)c->tv_native;
 if(!base)return 0;
 for(int i=0;i<2;i++)if(!tv_bank_cancel_failed(base,obj+0x28+i*0x58))return 0;
 /* Native remove waits for pending audio groups. If a group could not
  * load at all, dispose of the never-started wrapper once I/O is idle;
  * otherwise remove would retry that failed request forever. */
 u32 loader_state=WORD(0x805641e0,0x37c);
 if(loader_state==0||loader_state==3)for(int i=0;i<2;i++){
  u32 snd=obj+0x10+i*8,ptr=WORD(snd,0);
  if(mem(ptr)&&!*(u8*)(snd+4)&&!FN(0x801cfb88,int(*)(u32,u32))(0x805641e0,WORD(ptr,0x34)))
   FN(0x80011b3c,void(*)(void*))((void*)snd);
 }
 if(!FN(base+0x4110,int(*)(void*))(c->tv_native))return 0;
 /* The private group heap is ours only when the outdoor native player
  * supplied it. Stop/clear both native sound objects before freeing it. */
 if(c->tv_native_audio_program!=0xffffffffu){tv_audio_release(c);c->tv_native_audio_program=0xffffffffu;}
 c->tv_native_wait=0;c->tv_native_constructed=0;
 for(unsigned i=0;i<sizeof(c->tv_native)/4;i++)c->tv_native[i]=0;
 return 1;
}
static int tv_native_fail(Cache*c){
 c->tv_native_mode=TV_NATIVE_DRAIN;
 if(!tv_native_remove(c))return 1;
 c->tv_native_mode=TV_NATIVE_FALLBACK;
 return 0;
}
/* Return 1 while the native TV owns this frame (including asynchronous
 * initialization), or 0 when the existing field-safe playback adapter may
 * run. It always uses the native schedule, even on the fallback path. */
static int tv_native_tick(Cache*c,u32 heap,int program){
 u32 base=tv_manager(c),obj=(u32)c->tv_native;
 if(c->tv_native_mode==TV_NATIVE_DRAIN)return tv_native_fail(c);
 if(c->tv_native_mode==TV_NATIVE_FALLBACK)return 0;
 if(!base||program<0)return 1;
 if(!c->tv_native_mode){
  if(!tv_native_layout(base)){
   c->tv_native_reason=1;c->tv_native_mode=TV_NATIVE_FALLBACK;return 0;
  }
  u32 loader=tv_native_loader(base);
  if(!loader){c->tv_native_reason=2;c->tv_native_mode=TV_NATIVE_FALLBACK;return 0;}
  c->tv_shared_loader=loader;
  if(!WORD(loader,0x10)&&!c->tv_archive_owned){
   if(WORD(loader,8)||*(u8*)(loader+0x14)||
      !tv_heap_reserve(heap,TV_ARCHIVE_HEAP_BYTES+2*TV_NATIVE_HEAP_BYTES+0x10000u)){
    c->tv_native_reason=3;c->tv_native_mode=TV_NATIVE_FALLBACK;return 0;
   }
   c->tv_archive_heap=tv_make_heap(base,heap,TV_ARCHIVE_HEAP_BYTES);
   if(!c->tv_archive_heap){c->tv_native_reason=3;c->tv_native_mode=TV_NATIVE_FALLBACK;return 0;}
   c->tv_archive_owned=1;
  }else if(WORD(loader,0x10)&&!*(u8*)(loader+0x56)){
   c->tv_native_reason=2;c->tv_native_mode=TV_NATIVE_FALLBACK;return 0;
  }
  c->tv_native_mode=TV_NATIVE_ACTIVE;
 }
 u32 loader=c->tv_shared_loader;
 if(!loader)return tv_native_fail(c);
 if(!WORD(loader,0x10)){
  if(!c->tv_archive_owned||!c->tv_archive_heap)return tv_native_fail(c);
  if(!FN(base+0x2d0,int(*)(void*,u32))((void*)loader,c->tv_archive_heap)){
   if(tv_bank_failed(loader)){
    /* The failed archive never supplied any native actor resource. */
    if(!tv_archive_release(c))return 1;
    c->tv_native_reason=4;return tv_native_fail(c);
   }
   return 1;
  }
 }
 if(!*(u8*)(loader+0x56))return tv_native_fail(c);
 if(!c->tv_native_constructed){
  if(!tv_heap_reserve(heap,2*TV_NATIVE_HEAP_BYTES+0x10000u)){c->tv_native_reason=3;return tv_native_fail(c);}
  /* Check the exact shared dummy resource used by native execute() before
   * allowing its unchecked texture-copy routine to run. */
  volatile u32 name[7];name[0]=0x696e745f;name[1]=0x6b6f625f;name[2]=0x6f74685f;
  name[3]=0x64756d6d;name[4]=0x7974762e;name[5]=0x62727265;name[6]=0x73000000;
  u32 dummy=FN(base+0x2ac,u32(*)(void*,const char*))((void*)loader,(const char*)name);
  if(!mem(dummy)||WORD(dummy,0)!=0x62726573u||WORD(dummy,8)<0x40){c->tv_native_reason=5;return tv_native_fail(c);}
  u32 get_tex=rel_native_import(base,0x3a84),get_pal=rel_native_import(base,0x3aac);
  u32 tex=((u32(*)(u32*,int))get_tex)(&dummy,0),pal=((u32(*)(u32*,int))get_pal)(&dummy,0);
  if(!span(dummy,tex,0x24)||!span(dummy,pal,0x20)||WORD(tex,0)!=0x54455830u||WORD(pal,0)!=0x504c5430u){c->tv_native_reason=5;return tv_native_fail(c);}
  for(unsigned i=0;i<sizeof(c->tv_native)/4;i++)c->tv_native[i]=0;
  FN(base+0x3b38,void(*)(void*))(c->tv_native);c->tv_native_constructed=1;
  c->tv_native[0x20/4]=tv_make_heap(base,heap,TV_NATIVE_HEAP_BYTES);
  c->tv_native[0x24/4]=tv_make_heap(base,heap,TV_NATIVE_HEAP_BYTES);
  if(!c->tv_native[0x20/4]||!c->tv_native[0x24/4]){c->tv_native_reason=3;return tv_native_fail(c);}
  *(u8*)obj=1; /* Native create() sets mEnabled after the scene predicate. */
 }
 /* A failed native sound allocation would otherwise reach isReady() with
  * a null mObj. Use its actual constructor before handing off to execute. */
 int pending=*(short*)(obj+6),current=*(short*)(obj+8);
 if(pending>=0||program!=current){
  int next=( *(u8*)(obj+1)+1)&1;
  u32 snd=obj+0x10+next*8,bank=obj+0x28+next*0x58;
  if(tv_bank_failed(bank)){c->tv_native_reason=6;return tv_native_fail(c);}
  int p=pending>=0?pending:program;
  /* If the scene did not create a TV-group heap, pre-load the exact
   * native group's data using the established private SoundHeap. The
   * native isReady() then takes its ordinary already-loaded branch.
   * Never replace the game's own SoundHeap or free an active group. */
  if(!WORD(0x805641e0,0x314)){
   u32 group=p==255?0xadu:0xa2u+(u32)p;
   if(c->tv_native_audio_program!=(u32)p){
    if(c->tv_native_audio_program!=0xffffffffu){
     u32 old=obj+0x10+(*(u8*)(obj+1)&1)*8;
     if(WORD(old,0)){
      FN(0x80011c08,void(*)(void*))((void*)old);
      FN(0x80011b3c,void(*)(void*))((void*)old);
     }
     tv_audio_release(c);
    }
    c->tv_native_audio_program=(u32)p;
   }
   if(!FN(0x801cfb88,int(*)(u32,u32))(0x805641e0,group)){
    if(!tv_heap_reserve(heap,0x18400u+0x1000u)){c->tv_native_reason=7;return tv_native_fail(c);}
    tv_audio_prepare(c,heap,(unsigned)p);
    if(!FN(0x801cfb88,int(*)(u32,u32))(0x805641e0,group)){
     if(c->tv_audio_attempt||++c->tv_native_wait>=600u){c->tv_native_reason=7;return tv_native_fail(c);}
     return 1;
    }
   }
  }
  if(!WORD(snd,0)){
   if(!tv_heap_reserve(heap,0x1000)||!FN(0x800115bc,int(*)(void*,u32,int))((void*)snd,heap,p)||!WORD(snd,0)){
    c->tv_native_reason=7;return tv_native_fail(c);
   }
  }
  if(++c->tv_native_wait>=600u){c->tv_native_reason=8;return tv_native_fail(c);}
 }else c->tv_native_wait=0;
 /* Actual native double-buffered loader, channel selection, weather/region
  * path choice, PAT0 calculation, sound readiness and transition handling. */
 FN(base+0x3e00,int(*)(void*))(c->tv_native);
 if(*(short*)(obj+6)<0)c->tv_native_wait=0;
 /* Indoor executeTv scans the room-only actor list. Keep our outdoor
  * nearest-TV position and use the same native dSndTv calls and frame. */
 u32 snd=obj+0x10+(*(u8*)(obj+1)&1)*8;
 if(WORD(snd,0)&&*(short*)(obj+8)>=0){
  int frame=(int)WORD(obj,0xd8)-1;if(frame<0)frame=0;
  FN(0x80011cd0,void(*)(void*,int))((void*)snd,0);
  FN(0x80011c50,void(*)(void*,u32,const float*))((void*)snd,(u32)frame,c->tv_pos);
 }
 return 1;
}
void tv_tick(Cache **cp,u32 caller){
 /* The city creates FG_DRAW with mDrawFurniture off. The next native
  * instructions load sManager for draw(view,DRAW_MODEL). Enable its
  * furniture pass even before a first draw has allocated our cache. */
 if(CITY_BANK && town() && mem(caller)){
  u32 hi=WORD(caller,0),lo=WORD(caller,8);
  if((hi>>16)==0x3c60 && (lo>>16)==0x3863 && WORD(caller,12)==0x38a00000u){
   u32 manager=(hi<<16)+(s32)(short)lo;
   if(mem(manager)&&!(manager&3))*(u8*)manager=1;
  }
 }
 Cache *c=*cp;if(!c||!town())return;
#ifdef OF_POINTER_DEBUG
 c->prev_draw_ticks=c->draw_ticks;c->prev_draw_calls=c->draw_calls;c->prev_fallback=c->draw_fallback;c->prev_native=c->draw_native;
 c->prev_proxy=c->draw_proxy;c->draw_proxy=0;
 c->prev_gpu_waits=c->gpu_waits;c->prev_gpu_wait_ticks=c->gpu_wait_ticks;c->gpu_waits=c->gpu_wait_ticks=0;
 c->draw_ticks=c->draw_calls=c->draw_fallback=c->draw_native=0;
#endif
#ifdef OF_POINTER_DEBUG
 if(!c->pointer_closing)pointer_debug_queue(c);
#endif
 FN(native_export(25),int(*)(int,int,int))(0,0,2);
 if(c->grab_tile)FN(native_export(25),int(*)(int,int,int))(c->grab_x,c->grab_z,1);
 if(c->rest_phase)FN(native_export(25),int(*)(int,int,int))(c->rest_x,c->rest_z,1);
 if(c->rest_phase==NATIVE_BED_ACTIVE&&c->rest_roll_tile)FN(native_export(25),int(*)(int,int,int))(c->rest_roll_x,c->rest_roll_z,1);
 if(c->music_menu_active)FN(native_export(25),int(*)(int,int,int))(c->music_menu_x,c->music_menu_z,1);
 FN(native_export(17),void(*)(void))();
 FN(native_export(28),void(*)(u32))(c->fg_manager);
 install_grab_hook(c);
 void *field=outdoor_field();
 void *player=FN(0x800fbc7c,void*(*)(int))(4);float *pp=player?(float*)((u8*)player+0x64):0;
 /* Refresh diagnostics and reconcile removed tile state. Model resources
  * stay warm until a new allocation actually needs the memory. */
 if(++c->fg_ticks>=15){
  c->fg_ticks=0;
  if(field)for(int i=0;i<STATE_COUNT;i++)if(STATES[i].id){u16*t=tile_at(field,STATES[i].x,STATES[i].z);if(t&&*t!=STATES[i].id)STATES[i].id=0;}
  u16 ids[FG_ACTIVE_MAX+1];int n=0;
  int ok=active_ids(c,field,ids,&n,0);MODEL_DIAG[15]=ok;
  if(ok){MODEL_DIAG[10]=n;slot_diag(c);diag_heap(field_heap());}
 }
 ++c->anim_tick;hnw_tick(c,field,pp);special_audio_tick(c,field,pp);
 music_tick(c,field,pp);
 if(player&&c->player_rel)storage_tick(c,player,c->player_rel);
 int best=-1;float bestdist;
 for(int i=0;i<ROT_COUNT;i++){
  Rotation*r=c->rotations+i;if(!r->tile||!(r->angle&4))continue;
  int x=c->tv_coords[i][0],z=c->tv_coords[i][1];u16 *t=tile_at(field,x,z);
  if(!t||t!=r->tile||*t!=r->id){r->angle&=3;continue;}
  float fx=frame_float(x*32+16),fz=frame_float(z*32+16);float dist=fx;
  if(pp){float dx=fx-pp[0],dz=fz-pp[2];dist=dx*dx+dz*dz;}
  if(best<0||dist<bestdist){best=i;bestdist=dist;}
 }
 TableLayer*l=table_layer();TableItem*screen=0;
 if(l)for(int i=0;i<128;i++){
  TableItem*t=l->slots+i;
  if(!t->item||t->song!=EMPTY_ITEM||!(t->flags&4))continue;
  float x=frame_float((t->x+t->dx)*32+16),z=frame_float((t->z+t->dz)*32+16);
  float dx=pp?x-pp[0]:x,dz=pp?z-pp[2]:z,dist=dx*dx+dz*dz;
  if(best<0||dist<bestdist){best=ROT_COUNT;screen=t;bestdist=dist;c->tv_pos[0]=x;c->tv_pos[2]=z;}
 }
 c->tv_active=best>=0;
 if(best<0){
  if(tv_native_remove(c)){
   if(c->tv_sound[0]||c->tv_audio_buffer)tv_stop(c);
   if(c->tv_native_mode!=TV_NATIVE_FALLBACK)c->tv_native_mode=TV_NATIVE_IDLE;
  }else c->tv_native_mode=TV_NATIVE_DRAIN;
  return;
 }
 if(screen)c->tv_pos[1]=FN(native_export(70),float(*)(int,int))(screen->x+screen->dx,screen->z+screen->dz);
 else {c->tv_pos[0]=frame_float(c->tv_coords[best][0]*32+16);c->tv_pos[1]=c->tv_y[best];c->tv_pos[2]=frame_float(c->tv_coords[best][1]*32+16);}
 u32 heap=WORD(0x8074e440,0);if(!mem(heap))return;
 int native_program=tv_program_native(c);if(native_program<0)return;
 if(tv_native_tick(c,heap,native_program))return;
 unsigned weather=0;int selected=select_program(native_program,&weather);if(selected<0)return;
 unsigned program=(unsigned)selected;
 if(c->tv_program!=program||c->tv_weather!=weather){
  if(c->tv_sound[0]||c->tv_audio_buffer)tv_stop(c);
  if(c->tv_status){
   if(!FN(0x8008605c,int(*)(void*))(c->tv_loader))return;
   FN(0x80086000,void(*)(void*))(c->tv_loader);
   if(!FN(0x80085fac,int(*)(void*))(c->tv_loader))return;
  }
  c->tv_status=0;c->tv_file=0;c->tv_anim=0;c->tv_frame=0;
  if(!set_program_path(c,program,weather))return;
  c->tv_program=program;c->tv_weather=weather;
 }
 if(c->tv_status==0||c->tv_status==1){
  c->tv_status=1;
  u32 file=FN(0x80085ef4,u32(*)(void*,const void*,u8,u32))(c->tv_loader,c->tv_path,0,heap);
  if(!file)return;
  u32 size=c->tv_loader[0];c->tv_status=3;
  if(!mem(file)||size<0x40||size>0x200000||WORD(file,0)!=0x62726573||WORD(file,8)>size||WORD(file,8)<0x40)return;
  c->tv_file=file;
  FN(0x80234ec4,void(*)(u32*))(&file);
  FN(0x80234cc4,void(*)(u32*))(&file);
  u32 copy=file;FN(0x80234a90,void(*)(u32*,u32*))(&file,&copy);
  u32 anim=FN(0x80234368,u32(*)(u32*,u32))(&file,0);
  if(!span(file,anim,0x38)||WORD(anim,0)!=0x50415430)return;
  u32 dict=WORD(anim,0x10);if(dict>WORD(anim,4)||!span(file,anim+dict,40)||!WORD(anim+dict,4))return;
  c->tv_frames=*(u16*)(anim+0x30);if(!c->tv_frames)return;
  c->tv_anim=anim;c->tv_status=2;c->tv_frame=0;
 }
 if(c->tv_status!=2)return;
 /* Native picture counter advances regardless of audio readiness. */
 if(!c->tv_sound_tried){c->tv_sound_tried=1;FN(0x800115bc,int(*)(void*,u32,int))(c->tv_sound,heap,program);}
 if(c->tv_sound[0]){
  tv_audio_prepare(c,heap,program);
  if(!c->tv_started&&FN(0x80011ba4,int(*)(void*))(c->tv_sound)){
   FN(0x80011bb8,void(*)(void*))(c->tv_sound);c->tv_started=1;
   /* A newly started adapter needs the initial cue, but do not reset
    * it on subsequent picture cycles. */
   c->tv_frame=1;
  }
  if(c->tv_started){FN(0x80011cd0,void(*)(void*,int))(c->tv_sound,0);
   FN(0x80011c50,void(*)(void*,u32,const float*))(c->tv_sound,c->tv_frame,c->tv_pos);}
 }
 /* Indoor manager wraps its PAT0 counter independently of audio state.
  * Do not call the reset method again simply because the picture wraps. */
 if(++c->tv_frame>=c->tv_frames)c->tv_frame=0;
}
/* Bind an actual PAT0 frame's CI4 image and palette to the screen.
 * Validate all returned data pointers before passing them to GX. */
static int tv_frame_texture(Cache*c,u8*screen){
 u32 tex=0,pal=0,file=0;
 if(c->tv_native_mode==TV_NATIVE_ACTIVE){
  if(!c->tv_native_constructed||*(short*)((u8*)c->tv_native+8)<0)return 0;
  /* Native texPatAnm_c::calc already copied the current picture/palette
   * into the shared dummy. Bind that very same resource outdoors. */
  file=c->tv_native[0xdc/4];if(!mem(file)||WORD(file,0)!=0x62726573u)return 0;
  u32 get_tex=rel_native_import(c->tv_manager_base,0x3a84),get_pal=rel_native_import(c->tv_manager_base,0x3aac);
  if(!get_tex||!get_pal)return 0;
  tex=((u32(*)(u32*,int))get_tex)(&file,0);pal=((u32(*)(u32*,int))get_pal)(&file,0);
 }else{
  if(c->tv_status!=2)return 0;
  u32 result[17];for(int i=0;i<17;i++)result[i]=0;
  u32 anim=c->tv_anim;file=c->tv_file;
  FN(0x80239f8c,void(*)(u32*,u32*,u32,float))(&anim,result,0,frame_float(c->tv_frame));
  tex=result[1];pal=result[9];
 }
 if(!span(file,tex,0x24)||!span(file,pal,0x20)||WORD(tex,0)!=0x54455830||WORD(pal,0)!=0x504c5430)return 0;
 u32 w=*(u16*)(tex+0x1c),h=*(u16*)(tex+0x1e),fmt=WORD(tex,0x20),pf=WORD(pal,0x18),pn=*(u16*)(pal+0x1c);
 if(!w||!h||w>512||h>512||(w&7)||(h&7)||fmt!=8||pf>2||pn<16)return 0;
 u32 to=WORD(tex,0x10),po=WORD(pal,0x10);
 if(to>WORD(tex,4)||po>WORD(pal,4)||!span(file,tex+to,w*h/2)||!span(file,pal+po,32)||((tex+to)&31)||((pal+po)&31))return 0;
 FN(0x80396d50,void(*)(void*,void*,u16,u16,u32,u32,u32,u8,u32))(screen+0x44,(void*)(tex+to),w,h,8,1,1,0,0);
 FN(0x80397224,void(*)(void*,void*,u32,u16))(screen+0x148,(void*)(pal+po),pf,16);
 WORD(screen,0x40)|=1;WORD(screen,0x144)|=1;return 1;
}
