/* CHR0 controller: use original SDK construction, Bind, SetFrame, CalcWorld.
 * No indoor actor or scene-owned model objects are fabricated. */
static void* furniture_loop_chr(Cache*c,FurnitureSlot*f,u32 heap,u32 model,u32 res){
 ChrSlot*a=&f->loop_chr;
 if(!a->attempted){
  a->attempted=1;
  if(!FN(0x80233e80,u32(*)(u32*))(&res))return 0;
  /* Native FTR_FLIP_LOOP uses animation 0 for the opening transition and
   * animation 1 for the sustained on state. Missing CHR0 falls back to the
   * opening animation's last frame; other animation formats need adapters. */
  u32 chr=FN(0x80233d50,u32(*)(u32*,int))(&res,1);
  if(!span(res,chr,0x2c)||WORD(chr,0)!=0x43485230u||WORD(chr,8)!=4)return 0;
  u16 frames=*(u16*)(chr+0x20),nodes=*(u16*)(chr+0x22);
  if(!frames||!nodes||nodes>512)return 0;
  u32 bytes=0,total=0,largest=0;
  FN(0x80241254,void*(*)(void*,u32*,u32*,u32*,int))(0,&bytes,&chr,&model,0);
  if(!bytes||bytes>16384||!heap_stats(heap,&total,&largest)||!furniture_memory_safe(total,largest,bytes+32)){a->attempted=0;return 0;}
  void*obj=FN(0x80241254,void*(*)(void*,u32*,u32*,u32*,int))(c->anim_allocator,&bytes,&chr,&model,0);
  if(!obj){a->attempted=0;return 0;}
  if(!FN(0x802416a8,int(*)(void*,u32*))(obj,&model)){
   FN(0x80241d2c,void(*)(void*,int))(obj,0);
   FN(0x803a447c,void(*)(void*,void*))(c->anim_allocator,obj);
   return 0;
  }
  a->obj=(u32)obj;a->res=chr;a->frames=frames;
 }
 return a->obj?(void*)a->obj:0;
}
/* daFtrTvF plays the door clip in both directions. Keep its cursor across
 * movement and actor eviction. A newly loaded powered TV starts open. */
static unsigned top_tv_frame(Cache*c,const TableItem*top,unsigned frames,int on){
 TableLayer*l=table_layer();
 if(!l||!frames)return 0;
 unsigned i=top-l->slots;if(i>=128)return 0;
 unsigned frame=c->top_anim[i].frame;
 if(c->top_anim[i].item!=top->item)frame=on?frames-1:0;
 else if(c->top_anim[i].tick!=c->anim_tick){
  if(on&&frame+1<frames)++frame;
  else if(!on&&frame)--frame;
 }
 c->top_anim[i].tick=c->anim_tick;c->top_anim[i].item=top->item;
 return c->top_anim[i].frame=frame<frames?frame:frames-1;
}
static void* furniture_chr(Cache*c,Slot*s,u32 heap,u32 model,u16*tile,int x,int z,const TableItem*top){
 int func=furniture_function(s->id);ChrSlot*a=&((FurnitureSlot*)s)->chr;
 int mode=0; /* 1 loop; 2 switch loop; 3 reversible one-shot; 4 gyroid; 5 storage */
 if(func==2||func==0x0e||func==0x11||func==0x14||func==0x1d||func==0x32)mode=1;
 else if(func==5||func==6||func==0x0a||func==0x1f||func==0x20)mode=2;
 else if(func==7||func==9||func==0x22)mode=3;
 else if(func==HNW_FUNC)mode=4;
 else if(func>=0x16&&func<=0x18)mode=5;
 if(!mode)return 0;
 FurnitureState*st=tile?state_find(x,z,*tile,0):0;
 if(mode==4&&(!st||!(st->angle&8)))return 0;
 u32 res=WORD(s,0x10);if(!a->attempted){
  a->attempted=1;
  if(!FN(0x80233e80,u32(*)(u32*))(&res))return 0;
  u32 chr=FN(0x80233d50,u32(*)(u32*,int))(&res,0);
  if(!span(res,chr,0x2c)||WORD(chr,0)!=0x43485230u||WORD(chr,8)!=4)return 0;
  u16 frames=*(u16*)(chr+0x20),nodes=*(u16*)(chr+0x22);if(!frames||!nodes||nodes>512)return 0;
  u32 bytes=0,total=0,largest=0;
  FN(0x80241254,void*(*)(void*,u32*,u32*,u32*,int))(0,&bytes,&chr,&model,0);
  if(!bytes||bytes>16384||!heap_stats(heap,&total,&largest)||!furniture_memory_safe(total,largest,bytes+32)){a->attempted=0;return 0;}
  void*obj=FN(0x80241254,void*(*)(void*,u32*,u32*,u32*,int))(c->anim_allocator,&bytes,&chr,&model,0);
  if(!obj){a->attempted=0;return 0;}
  if(!FN(0x802416a8,int(*)(void*,u32*))(obj,&model)){FN(0x80241d2c,void(*)(void*,int))(obj,0);FN(0x803a447c,void(*)(void*,void*))(c->anim_allocator,obj);return 0;}
  a->obj=(u32)obj;a->res=chr;a->frames=frames;
  if(mode==4)BED_DIAG[8]++;
 }
 if(!a->obj||!a->frames)return 0;
 int on=st&&(st->angle&(func==0x22?4:8));
 if(top)on=func==0x22?(top->flags&4)!=0:(top->flags&1)!=0;
 if(func==0x1f||func==0x20)on=top?(top->song!=EMPTY_ITEM&&(top->flags>>1)):(st&&st->index);
 if(mode==5)on=c->music_menu_active==2&&c->music_menu_x==x&&c->music_menu_z==z;
 u32 frame=0;
 if(mode==1)frame=c->anim_tick%a->frames;
 else if(mode==4&&on){
  frame=c->anim_tick%a->frames;
  for(int k=0;k<HNW_MAX;k++){HnwVoice*v=c->hnw+k;if(v->active&&v->id==*tile&&v->x==x&&v->z==z&&v->phase>frame_float(0)&&v->phase<=frame_float(1)){frame=(int)(frame_float(a->frames)*v->phase);break;}}
 }else if(mode==2&&on)frame=c->anim_tick%a->frames;
 else if(mode==3||mode==5){
  if(top&&func==0x22)frame=top_tv_frame(c,top,a->frames,on);
  if(!st&&mode==5&&tile&&on)st=state_find(x,z,*tile,1);
  if(st){int k=(int)(st-STATES);u32 owner=((u32)st->id<<16)|((u32)st->x<<8)|st->z;
   if(c->anim_owner[k]!=owner){c->anim_owner[k]=owner;c->anim_seen[k]=c->anim_tick;c->anim_frame[k]=0;}
   u32 last=c->anim_seen[k];frame=c->anim_frame[k];
   u32 delta=c->anim_tick-last;if(delta>1)delta=1;
   if(on){if(frame+delta<a->frames)frame+=delta;else frame=a->frames-1;}
   else frame=frame>delta?frame-delta:0;
   c->anim_seen[k]=c->anim_tick;c->anim_frame[k]=frame;
  }
 }
 if(frame>=a->frames)frame=a->frames-1;
 if(func==9&&on&&frame==a->frames-1){
  ChrSlot*loop=&((FurnitureSlot*)s)->loop_chr;
  void*obj=furniture_loop_chr(c,(FurnitureSlot*)s,heap,model,res);
  if(obj&&loop->frames){
   FN(0x80241444,void(*)(void*,float))(obj,frame_float(c->anim_tick%loop->frames));
   return obj;
  }
 }
 FN(0x80241444,void(*)(void*,float))((void*)a->obj,frame_float(frame));
 return (void*)a->obj;
}
/* Match native mannequin/MYOBJ resource binding without an extra actor slot.
 * Design textures reference the vanilla player's design slot. */
static u32 display_model(Cache*c,FurnitureSlot*f,u16 item,int kind,u32 res,u32 heap){
 int design=(kind>=19&&kind<=21)||kind==23||kind==24;
 if(kind!=4&&kind!=24&&!design)return res;
 if(!f->display){
  u32 total=0,largest=0;if(!heap_stats(heap,&total,&largest)||!(heap==c->model_heap?furniture_cache_space(total,largest,sizeof(DisplayResources)+32):furniture_memory_safe(total,largest,sizeof(DisplayResources)+32)))return 0;
  f->display=FN(0x8043fea4,DisplayResources*(*)(u32,u32,int))(sizeof(DisplayResources),heap,32);
  if(!f->display)return 0;
  f->display->archive=f->display->bound=0;FN(0x800c3b40,void(*)(void*))(&f->display->design);
 }
 DisplayResources*d=f->display;u32 texture=res;
 if(design){
  int idx=FN(0x800c303c,int(*)(void*,u16*))(FN(0x800c2b34,void*(*)(void))(),&item);
  if(idx<0||idx>=(kind==24?8:32))return 0;
  u32 pattern=0;
  if(kind==24)pattern=FN(0x80082f30,u32(*)(int,u32))(4,idx&7);
  else{
   u32 town_data=FN(0x8010e1e4,u32(*)(void))();if(!mem(town_data))return 0;
   u32 owner=FN(0x8013b218,u32(*)(u32,int))(town_data+0x20,(idx>>3)&3);if(!mem(owner))return 0;
   pattern=owner+0x1140+(idx&7)*0x880;
  }
  if(!mem(pattern)||!FN(0x800c3d30,int(*)(void*,void*,u32,int,int))(&d->design,(void*)pattern,heap,32,128))return 0;
  texture=WORD(&d->design,0x10);if(!mem(texture))return 0;
 }
 u32 model=res;
 if(kind==4||kind==19||(kind==24&&!res)){
  if(!d->archive)d->archive=FN(native_export(40),u32(*)(u32))(heap);
  model=d->archive;if(!mem(model))return 0;
 }
 if(!d->bound){
  FN(0x80234cc4,void(*)(u32*))(&model);
  FN(0x80234a90,int(*)(u32*,u32*))(&model,&texture);
  FN(0x80234a90,int(*)(u32*,u32*))(&model,&model);d->bound=1;
 }
 return model;
}
/* Draw a small footprint-shaped placeholder when the actual model is not
 * available. The original foreground camera-space matrix already includes
 * world curvature. Direct FIFO vertices have no deferred stack references.
 * No allocation, model archive, actor, texture, or GX completion wait. */
static int furniture_proxy(Cache*c,const float*base,int w,int h,int kind,int ghost){
 if(ghost)return 1; /* Never show a persistent placeholder for a flying icon. */
 float x0=-frame_float(12),z0=-frame_float(12);
 float x1=frame_float(w==2?44:12),z1=frame_float(h==2?44:12);
 float y0=frame_float(1),y1=frame_float(kind==12?25:14);
 float inset=frame_float(kind==12?5:2);
 /* Reuse the native resetMaterial / direct vertex path verified by the
  * debug renderer. Unlike the debug overlay, use normal opaque depth. */
 FN(0x802466e8,void(*)(u32))(0xffffffffu);
 FN(0x802aebd4,void(*)(void))();
 FN(0x8039935c,void(*)(const void*,u32))(base,0);
 FN(0x80399464,void(*)(u32))(0);
 FN(0x80394034,void(*)(void))();
 FN(0x8039476c,void(*)(void))();
 FN(0x803937a4,void(*)(u32,u32))(9,1);
 FN(0x803937a4,void(*)(u32,u32))(11,1);
 FN(0x80394068,void(*)(u32,u32,u32,u32,u32))(0,9,1,4,0);
 FN(0x80394068,void(*)(u32,u32,u32,u32,u32))(0,11,1,5,0);
 FN(0x80396898,void(*)(u32))(1);
 FN(0x803968bc,void(*)(u32,u32,u32,u32,u32,u32,u32))(4,0,0,1,0,0,2);
 FN(0x803949a4,void(*)(u32))(0);
 FN(0x803984f8,void(*)(u32))(1);
 FN(0x80397e9c,void(*)(u32,u32))(0,4);
 FN(0x8039839c,void(*)(u32,u32,u32,u32))(0,255,255,4);
 FN(0x8039825c,void(*)(u32,u32,u32,u32,u32))(0,0,1,2,3);
 FN(0x80398220,void(*)(u32,u32,u32))(0,0,0);
 FN(0x803982d8,void(*)(u32,u32,u32,u32,u32))(7,0,1,7,0);
 FN(0x803989cc,void(*)(u32,u32,u32,u32))(0,1,0,5);
 FN(0x80398a74,void(*)(u32,u32,u32))(1,3,1);
 FN(0x80398aa8,void(*)(u32))(1);
 FN(0x80395704,void(*)(u32))(0);
 FN(0x80398a1c,void(*)(u32))(1);
 FN(0x80398a48,void(*)(u32))(1);
 /* Six quads, 12 triangles. A tapered top distinguishes a gyroid proxy.
  * Colors are deliberately neutral: this is a loading indicator, not an
  * item-specific low-poly asset. GX_QUADS consumes 24 direct vertices. */
 FN(0x8039543c,void(*)(u32,u32,u16))(0x80,0,24);
 volatile float*fifo=(volatile float*)0xcc008000u;
 for(unsigned face=0;face<6;face++){
  unsigned axis=face>>1,side=face&1;
  u32 color=face>=4?(side?0xb3b09affu:0x6f6d60ffu):(axis?0x9a9784ffu:0x858270ffu);
  for(unsigned k=0;k<4;k++){
   unsigned a=k==1||k==2,b=k>=2;
   unsigned xx=axis==0?side:a,zz=axis==1?side:(axis==0?a:b),yy=axis==2?side:b;
   float taper=yy?inset:frame_float(0);
   *fifo=xx?x1-taper:x0+taper;*fifo=yy?y1:y0;*fifo=zz?z1-taper:z0+taper;
   *(volatile u32*)fifo=color;
  }
 }
 FN(0x802466e8,void(*)(u32))(0xffffffffu);
 FN(0x8039476c,void(*)(void))();
#ifdef OF_POINTER_DEBUG
 if(c)++c->draw_proxy;
#else
 (void)c;
#endif
 return 1;
}
int table_budget(u16 item){
 Cache*c=*(Cache**)0x8081000cu;
 if(!c||!c->player_rel||WORD(c->player_rel,0x131e8)!=0x889f22dc||c->grab_tile)return 0;
 WORD(0x8080c120u,0)=c->player_rel;
 return !item||cache_can_place(c,outdoor_field(),item,0,0);
}
int table_motion(int x,int z,int native_w,int native_h,float*pose,float*out_co,float*out_si){
 Cache*c=*(Cache**)0x8081000cu;
  float half=frame_float(16),zero=frame_float(0),co=frame_float(1),si=zero;
  float cx=native_w==2?half:zero,cz=native_h==2?half:zero;
  int yaw=0;
  if(c&&c->grab_tile&&x==c->grab_x&&z==c->grab_z&&c->grab_step==1){
   int d=c->grab_direction;float t=grab_visual_progress(c);
   if(d==1||d==3){
    yaw=c->turn_angle;co=c->turn_cos;si=c->turn_sin;
    if(native_w!=native_h){
     int ox=(c->turn_pivot_x-c->grab_x)*32,oz=(c->turn_pivot_z-c->grab_z)*32;
     float hx=frame_float(ox<0?-ox:ox),hz=frame_float(oz<0?-oz:oz);if(ox<0)hx=-hx;if(oz<0)hz=-hz;
     float dx=cx-hx,dz=cz-hz;cx=hx+dx*co+dz*si;cz=hz+dz*co-dx*si;
    }
   }else{
    float dist=frame_float(32)*t;if(d==2)dist=-dist;
    if(c->grab_dx>0)cx+=dist;if(c->grab_dx<0)cx-=dist;
    if(c->grab_dz>0)cz+=dist;if(c->grab_dz<0)cz-=dist;
   }
  }
  pose[0]+=cx;pose[2]+=cz;
 *out_co=co;*out_si=si;return yaw;
}
#ifdef OF_POINTER_DEBUG
static int draw_furniture_impl(Cache **cache,u32 id,const float *base,u32 heap,void *entry,u32 caller_lr) {
#else
int draw_furniture(Cache **cache,u32 id,const float *base,u32 heap,void *entry,u32 caller_lr) {
#endif
 u16 item=(u16)(id&0xfffc);
 u32 scene=furniture_scene();
 if((scene!=0&&scene!=0x38)||!heap) return 0;
 float transfer[2];int transfer_kind=FN(native_export(45),int(*)(void*,float*,u32))(entry,transfer,0);
 if(transfer_kind&4)return 1;
 /* Native drop/pickup icons have explicit positions. They are transient
  * visuals, never independent persistent furniture or actor candidates. */
 if((*(u8*)((u8*)entry+0x44)&1)&&!(transfer_kind&2))return 0;
 int transfer_ghost=(transfer_kind&2)!=0;
 int kind=FN(0x800a658c,int(*)(void*))(&item);if(!outdoor_display_kind(kind))return 0;
 Cache *c=*cache;
 /* The legacy classifier uses HNW_FUNC=0x100 for gyroids. Native dispatch
  * uses BITM function 0x25, so category 12 must also publish model readiness. */
 u8 *meta=furniture_bitm((u16)id);
 if(meta&&!outdoor_display_kind(meta[0x166]))meta=0;
 int func=kind==12?HNW_FUNC:meta?meta[0x171]:0;
 int sz=kind==12?0:meta&&(meta[0x179]>>4)<=2?meta[0x179]>>4:-1;
 int native_kind=native_render_admitted(func,kind);
 if(!c){u32 free=0,largest=0;int w,h;dimensions(sz,0,&w,&h);
 if(!heap_stats(heap,&free,&largest)||!furniture_memory_safe(free,largest,sizeof(Cache)+32))return furniture_proxy(0,base,w,h,kind,transfer_ghost);
 c=FN(0x8043fea4,Cache*(*)(u32,u32,int))(sizeof(Cache),heap,32);if(!c)return furniture_proxy(0,base,w,h,kind,transfer_ghost);c->furniture=0;c->furniture_count=0;c->furniture_peak=0;for(int i=0;i<ROT_COUNT;i++)c->rotations[i].tile=0;c->a_held=0;c->grab_player=0;c->grab_tile=0;c->grab_anim=-1;c->grab_step=0;c->grab_pause=0;c->grab_sync=0;c->grab_frames=0;c->player_rel=0;c->grab_turn_lock=0;c->grab_neutral=0;c->motion_sound_initialized=c->transfer_sound_initialized=0;c->motion_audio_buffer=0;c->motion_audio_attempt=0;c->motion_sound_id=0;c->motion_sound_started=0;
 c->grab_commit=0;c->rest_contact_frames=0;c->rest_contact_x=-1;c->rest_contact_z=-1;c->rest_contact_q=-1;c->rest_phase=0;c->rest_player=0;c->rest_tile=0;c->rest_roll_tile=0;c->grab_root_progress=frame_float(0);c->music_extra_base=0;c->music_menu_tile=0;c->music_menu_active=0;c->music_close_guard=0;c->music_bgm_handle=0;
 for(int i=0;i<MUSIC_VOICES;i++){MusicVoice*v=c->voices+i;v->handle=0;v->id=0;v->slot=-1;v->retry=0;v->mix=frame_float(0);}
 c->tv_id=0;c->tv_program=0xffffffffu;c->tv_weather=0;c->tv_status=0;c->tv_file=0;c->tv_anim=0;c->tv_frames=0;c->tv_frame=0;c->tv_active=0;c->tv_started=0;c->tv_sound_tried=0;c->tv_sound[0]=0;c->tv_sound[1]=0;c->tv_audio_buffer=0;c->tv_audio_attempt=0;
 FN(0x80085e8c,void(*)(void*))(c->tv_loader);
 c->tv_manager_base=0;c->tv_shared_loader=0;c->tv_archive_heap=0;c->tv_native_mode=TV_NATIVE_IDLE;c->tv_native_constructed=0;c->tv_archive_owned=0;
 c->tv_native_audio_program=0xffffffffu;c->tv_native_wait=0;c->tv_native_reason=0;
 c->pointer_tile=c->pointer_current_tile=c->pointer_previous_tile=0;
 c->pointer_hooks=c->pointer_constructed=c->pointer_closing=c->pointer_decoding=c->chair_wait_hook=0;
 c->pointer_decoded=c->pointer_current=c->pointer_previous=c->grab_pointer=0;
#ifdef OF_POINTER_DEBUG
 c->debug_pad=8;c->debug_repeat=0;c->debug_last_draw=~0u;
 c->debug_self_active=c->debug_ray=c->debug_confirm=0;c->debug_x=c->debug_z=-1;
 for(int i=0;i<0x370/4;i++)c->debug_self_box[i]=0;
#endif
 for(int i=0;i<0x370/4;i++)c->pointer_box[i]=0;
 for(int i=0;i<0x3c/4;i++)c->pointer_hold[i]=0;
 c->pointer_hold[0]=0xffffffffu;

 c->fg_manager=0;c->fg_ticks=0;c->native_ftr_links=0;c->anim_tick=0;c->hnw_request=0;
 c->light_field=c->light_tick=c->light_fade=0;
 for(int i=0;i<32;i++)c->light_profiles[i].base=0;
 c->model_heap=c->model_heap_size=c->model_heap_retry=0;
 c->gpu_matrices=0;c->gpu_used=c->gpu_retry=0;
 c->pressure_tick=0;c->load_stamp=c->load_polls=c->priority_stamp=0;c->priority_count=0;
 for(unsigned i=0;i<64;i++){c->retry[i].item=0;c->slot_index[i]=0;}
#ifdef OF_POINTER_DEBUG
 c->draw_ticks=c->draw_calls=c->draw_fallback=c->draw_native=0;
 c->prev_draw_ticks=c->prev_draw_calls=c->prev_fallback=c->prev_native=c->draw_proxy=c->prev_proxy=0;
 c->gpu_waits=c->gpu_wait_ticks=c->prev_gpu_waits=c->prev_gpu_wait_ticks=0;
#endif
 FN(0x803a448c,void(*)(void*,u32,int))(c->anim_allocator,WORD(heap,0x10),32);

 for(int i=0;i<STATE_COUNT;i++){c->anim_seen[i]=0;c->anim_frame[i]=0;c->anim_owner[i]=0;c->top_anim[i].item=0;c->top_anim[i].frame=0;c->top_anim[i].tick=0;}
 for(int i=0;i<HNW_MAX;i++)c->hnw[i].active=0;
 c->inst_live=c->box_live=0;c->rest_sound_pending=0;
 *cache=c;slot_diag(c);diag_heap(heap);}
 if(scene==0){
  native_ftr_link(c,scene);
  if(c->a_held && !c->grab_tile && !a_pressed())c->a_held=0;
  if(!c->player_rel)install_grab_hook(c);
 }
 if(!c->fg_manager){
  c->fg_manager=fg_manager_from_lr(caller_lr);
  if(c->fg_manager){u16 ids[FG_ACTIVE_MAX+1];int n=0;void*field=outdoor_field();
   if(!active_ids(c,field,ids,&n,entry))c->fg_manager=0;
  }
 }
 /* The scheduler walks ground entries only. Re-entering it from a
  * tabletop draw would register those entries against the child layer. */
 if(!WORD(0x8080c110u,0))FN(native_export(28),void(*)(u32))(c->fg_manager);
 float *native_pos=(float*)((u8*)entry+0x14);
 int native_x=((int)native_pos[0])>>5,native_z=((int)native_pos[2])>>5;
 void *native_field=outdoor_field();
 u8*top=(u8*)WORD(0x8080c110u,0);
 if(top){native_x=top[4]+top[6];native_z=top[5]+top[7];}
 u16 *native_tile=top?0:tile_at(native_field,native_x,native_z);
 int native_angle=top?(top[8]&3):native_tile&&*native_tile==(u16)id?angle_for(c,native_tile):0;
 if(!top&&native_tile&&c->grab_tile==native_tile&&c->grab_step==1&&(c->grab_direction&1))
  native_angle=c->turn_from;
 /* table_draw already transformed the slot position. Compose the child's
  * facing with only the parent's live rotation, never its translation. */
 int top_turn=top&&c->grab_tile&&c->grab_step==1&&(c->grab_direction&1)&&
              c->grab_x==top[4]&&c->grab_z==top[5];
 int native_w,native_h;dimensions(sz,native_angle,&native_w,&native_h);
 /* Keep polling the shared model loader until it completes, even while
  * the native actor RELs or a reservation are unavailable. */
 if(scene==0&&!top&&!transfer_ghost)stream_prioritized(c,heap,native_field,entry);
 FurnitureSlot*warm=slot_find(c,item);
 if(warm)warm->last_used=c->anim_tick;
 u32 pose_actor=0;
 int linked=native_ftr_link(c,scene);
 if(linked&&!transfer_ghost)native_draw((u16)id,native_x,native_z,native_angle,native_pos,native_w,native_h);
 if(!transfer_ghost&&native_kind && FN(native_export(31),int(*)(int,int,int))(native_x,native_z,2)) {
  FN(native_export(45),int(*)(void*,float*,u32))(entry,transfer,1);
  /* The native model keeps its own animation controllers; feed the same
   * interpolated outdoor transform used by the established movement adapter. */
  float pose[3]={native_pos[0],native_pos[1],native_pos[2]};
  float half=frame_float(16),co=top_turn?c->turn_cos:frame_float(1),si=top_turn?c->turn_sin:frame_float(0);
  int yaw=(native_angle<<14)+(top?(top_turn?c->turn_angle:0):table_motion(native_x,native_z,native_w,native_h,pose,&co,&si));

  /* Native setMtx translates a 2x1 model by +16 in its local X axis. */
  if(sz==1){
   float rx=co,rz=-si;
   if(native_angle==1){rx=-si;rz=-co;}else if(native_angle==2){rx=-co;rz=si;}else if(native_angle==3){rx=si;rz=co;}
   pose[0]-=half*rx;pose[2]-=half*rz;
  }
  if((pose_actor=FN(native_export(29),u32(*)(int,int,void*,int))(native_x,native_z,pose,yaw))){
#ifdef OF_POINTER_DEBUG
   ++c->draw_native;
#endif
   goto rendered;
  }
 }
 /* Each town frame may initiate a bounded batch of native asynchronous
  * archive requests. Already-started loaders are still polled once per
  * frame, even if all new-request slots have been used. */
 u32 stamp=c->anim_tick+1u;
 if(scene==0&&c->load_stamp!=stamp){c->load_stamp=stamp;c->load_polls=0;}
 FurnitureSlot*f=warm;
 if(!f){
  /* A valid priority scan owns new admissions. Only unlisted transient
   * visuals or a failed scan can fall back to the normal draw request. */
  if(scene==0&&(c->load_polls>=4||(!transfer_ghost&&id_index(c->priority_ids,c->priority_count,item)>=0)))return furniture_proxy(c,base,native_w,native_h,kind,transfer_ghost);
  f=streaming_slot(c,item,heap,native_field,top?0:entry,scene==0);
  if(!f)return furniture_proxy(c,base,native_w,native_h,kind,transfer_ghost);
 }
 Slot*s=&f->slot;
 if(s->status==2) return furniture_proxy(c,base,native_w,native_h,kind,transfer_ghost);
 if(!s->model) {
  /* Native loader is already asynchronous; coalesce repeated identical
   * draws. Limit new requests, never block polling an in-flight resource. */
  if(!f->archive_ready){
   if(scene==0){
    if(f->poll_stamp==stamp)return furniture_proxy(c,base,native_w,native_h,kind,transfer_ghost);
    if(!f->poll_stamp){if(c->load_polls>=4)return furniture_proxy(c,base,native_w,native_h,kind,transfer_ghost);++c->load_polls;}
    f->poll_stamp=stamp;
   }
   if(!FN(0x800c4054,int(*)(void*,u16*,u32))(s,&item,f->resource_heap))return furniture_proxy(c,base,native_w,native_h,kind,transfer_ghost);
   f->archive_ready=1;
  }
  u32 res=WORD(s,0x10);
  u8*bitm=furniture_bitm(item);
  int no_res=bitm&&!(bitm[0x187]&0x20)&&(kind==19||kind==24);
  if(!no_res&&(!mem(res)||WORD(res,0)!=0x62726573u))return furniture_proxy(c,base,native_w,native_h,kind,transfer_ghost);
  /* Display actors can construct a mannequin/stand from texture-only item
   * archives. Resource readiness must not depend on finding an item MDL0. */
  if(native_kind&&kind!=3)FN(native_export(31),int(*)(int,int,int))(native_x,native_z,1);
  res=display_model(c,f,item,kind,res,f->resource_heap);if(!res)return furniture_proxy(c,base,native_w,native_h,kind,transfer_ghost);
  u32 m=FN(0x80233650,u32(*)(u32*,u32))(&res,kind==57?1:0);
  if(!m&&kind==57)m=FN(0x80233650,u32(*)(u32*,u32))(&res,0);
  if(!m || WORD(m,0)!=0x4d444c30u) {s->status=2;return furniture_proxy(c,base,native_w,native_h,kind,transfer_ghost);}
  s->model=m;
  u32 len=WORD(res,8),flags=0;
#ifdef OF_POINTER_DEBUG
  if(len>=16&&len<=0x200000u){
   /* Inventory aligned, plausible BRRES subfile headers; diagnostic only.
    * CHR0/SRT0/PAT0/VIS0/CLR0/SHP0 are bits 0..5. */
   for(u32 off=16;off<=len-8;off+=4){u32 sig=WORD(res,off),bytes=WORD(res,off+4);
    if(bytes<16||bytes>len-off)continue;
    if(sig==0x43485230u)flags|=1;else if(sig==0x53525430u)flags|=2;
    else if(sig==0x50415430u)flags|=4;else if(sig==0x56495330u)flags|=8;
    else if(sig==0x434c5230u)flags|=16;else if(sig==0x53485030u)flags|=32;
   }
  }
#endif
  f->resource_bytes=len;f->animation_flags=flags;slot_diag(c);diag_heap(heap);
 }
 if(native_kind)FN(native_export(31),int(*)(int,int,int))(native_x,native_z,1);
 u32 model=s->model;
 /* Cache immutable BRRES lookup results once per loaded resource. The
  * cache node is destroyed with the native loader, so no stale pointers. */
 if(!f->draw_count){
  u32 size=WORD(model,4),n=WORD(model,0x68),off=WORD(model,0x70);
  if(size<0x80||!n||n>M||off>size-0x50){s->status=2;return furniture_proxy(c,base,native_w,native_h,kind,transfer_ghost);}
  u32 count=WORD(model,0x4c+off);
  if(!count||count>M||count<n||off+4+count*4>size-0x4c){s->status=2;return furniture_proxy(c,base,native_w,native_h,kind,transfer_ghost);}
  volatile u32 names[4];names[0]=0x44726177;names[1]=0x4f706100;names[2]=0x44726177;names[3]=0x586c7500;
  volatile u32 tree[3];tree[0]=0x4e6f6465;tree[1]=0x54726565;tree[2]=0;
  f->draw_opa=FN(0x80235188,void*(*)(u32*,const void*))(&model,(const void*)&names[0]);
  f->draw_xlu=FN(0x80235188,void*(*)(u32*,const void*))(&model,(const void*)&names[2]);
  f->draw_tree=FN(0x80235188,void*(*)(u32*,const void*))(&model,(const void*)tree);
  if((!f->draw_opa&&!f->draw_xlu)||!f->draw_tree){s->status=2;return furniture_proxy(c,base,native_w,native_h,kind,transfer_ghost);}
  f->draw_screen=tv_material(model,WORD(s,0x10));f->draw_nodes=n;f->draw_count=count;
 }
 u32 n=f->draw_nodes,count=f->draw_count;
 void *opa=f->draw_opa,*xlu=f->draw_xlu,*node=f->draw_tree;
 /* Keep the proven maximum-sized scratch capacity, but pack the arrays at
  * the actual matrix count. Flush only the used, independently aligned data. */
 u8 scratch[48*M*3+36*M+4*M+160];
 u32 matrix_bytes=(48*count+31)&~31u,norm_bytes=(36*count+31)&~31u;
 u32 p=((u32)scratch+31)&~31u;
 void *world=(void*)p;p+=matrix_bytes;
 u32 *attr=(u32*)p;p+=(4*count+31)&~31u;
 /* Keep TV draws on the synchronous path: their temporary screen textures
  * and material overrides must not outlive this stack frame. Likewise the
  * title demo keeps its old path. Ordinary models share a bounded batch. */
 u8 *batch=scene==0&&!f->draw_screen?gpu_reserve(c,heap,2*matrix_bytes+norm_bytes):0;
 if(batch)p=(u32)batch;
 void *view=(void*)p;p+=matrix_bytes;
 void *tex=(void*)p;p+=matrix_bytes;
 void *norm=(void*)p;
#ifdef OF_POINTER_DEBUG
 ++c->draw_fallback;
#endif
 /* CalcWorld needs a root matrix; base is the field renderer's camera-space transform. */
 for(u32 i=0;i<count;i++) { attr[i]=0; FN(0x8039058c,void(*)(void*))((u8*)world+i*48); }
 float root[12];
 transfer_kind=FN(native_export(45),int(*)(void*,float*,u32))(entry,transfer,1);
 float *ep=(float*)((u8*)entry+0x14);
 void *field=outdoor_field();
 u16 *tile=top?0:tile_at(field,((int)ep[0])>>5,((int)ep[2])>>5);
 if(scene==0&&tile&&*tile==(u16)id){
  int x=((int)ep[0])>>5,z=((int)ep[2])>>5;
  FurnitureState *st=state_find(x,z,*tile,0);
  /* A newly encountered gyroid starts switched on, including after a scene
   * load. Keep an existing instance's off state intact. */
  if(!st&&func==HNW_FUNC){st=state_find(x,z,*tile,1);if(st)st->angle|=8;}
  if(st&&(st->angle&7)){Rotation *r=rotation_for(c,tile,1);if(r){r->angle=(st->angle&~3u)|native_angle;int i=(int)(r-c->rotations);c->tv_coords[i][0]=x;c->tv_coords[i][1]=z;c->tv_y[i]=ep[1];}}
 }
 int angle=native_angle;
 if(transfer_ghost)angle=((u32*)transfer)[1]&3;
 int w,h;dimensions(sz,angle,&w,&h);
 float zero=frame_float(0),co=frame_float(1),si=zero,offset[3]={zero,zero,zero};
 if(top_turn){co=c->turn_cos;si=c->turn_sin;}
 else if(!top)table_motion(native_x,native_z,w,h,offset,&co,&si);
 float cx=offset[0],cz=offset[2];
 for(int i=0;i<12;i+=4){float x=base[i],z=base[i+2],rx,rz;root[i+1]=base[i+1];root[i+3]=base[i+3]+cx*x+cz*z;
  if(angle==1){rx=-z;rz=x;}else if(angle==2){rx=-x;rz=-z;}else if(angle==3){rx=z;rz=-x;}else{rx=x;rz=z;}
  root[i]=rx*co-rz*si;root[i+2]=rz*co+rx*si;
 }
 if(transfer_kind)for(int row=0;row<12;row+=4)for(int col=0;col<3;col++)root[row+col]*=transfer[0];
 /* Resident actors return above. A stereo awaiting admission must still
  * advance its CHR0 loop while its song is selected. */
 void*chr=native_kind&&func!=0x1f&&func!=0x20?0:
  furniture_chr(c,s,heap,model,tile&&*tile==(u16)id?tile:0,native_x,native_z,(TableItem*)top);
 FN(0x80249e4c,void(*)(void*,u32*,void*,const void*,u32*,void*,void*,u32))(world,attr,node,root,&model,chr,0,0);
 FN(0x8024a410,void(*)(void*,u32*,u32*,void*))(world,attr,&model,0);
 u32 ident[12]; FN(0x8039058c,void(*)(void*))(ident);
 FN(0x80248f7c,void(*)(void*,void*,void*,u32*,u32,const void*,u32*,void*))(view,norm,world,attr,n,(const void*)ident,&model,tex);
 /* Flush CPU-written GPU-visible arrays. The batched path retains these
  * addresses until a completion fence; the stack fallback still waits. */
 FN(0x8037c35c,void(*)(void*,u32))(view,matrix_bytes*2+norm_bytes);
 FN(0x802466e8,void(*)(u32))(0xffffffffu);
 FN(0x8039476c,void(*)(void))();
 /* Override only the television screen's texture and native lamp color for this draw. */
 u8 *screen=0,*lamp=0;u32 saved[9],tlut[4];u8 pixels_raw[64],lamp_saved[10];
 {
  screen=f->draw_screen;
  if(screen){
   Rotation *r=(tile&&*tile==(u16)id)?rotation_for(c,tile,0):0;
   int on=top?(top[9]&4)!=0:r&&(r->angle&4);
   lamp=tv_lamp_begin(screen,on,lamp_saved);
   for(int i=0;i<9;i++)saved[i]=WORD(screen,0x40+i*4);
   for(int i=0;i<4;i++)tlut[i]=WORD(screen,0x144+i*4);
   if(!(on&&tv_frame_texture(c,screen))){
    u32 *pixels=(u32*)(((u32)pixels_raw+31)&~31u);
    for(int i=0;i<8;i++)pixels[i]=0;
    FN(0x8037c35c,void(*)(void*,u32))(pixels,32);
    WORD(screen,0x144)=tlut[0]&~1u;
    FN(0x80396b44,void(*)(void*,void*,u16,u16,u32,u32,u32,u8))(screen+0x44,pixels,4,4,4,1,1,0);
    WORD(screen,0x40)=saved[0]|1u;
   }
   FN(0x803973b4,void(*)(void))();
  }
 }
 FN(0x8024b4a8,void(*)(u32*,void*,void*,void*,void*,void*,void*,u32))(&model,view,norm,tex,opa,xlu,0,0);
 if(!batch)gpu_complete(c);
 tv_lamp_end(lamp,lamp_saved);
 if(screen){for(int i=0;i<9;i++)WORD(screen,0x40+i*4)=saved[i];for(int i=0;i<4;i++)WORD(screen,0x144+i*4)=tlut[i];}
 FN(0x802466e8,void(*)(u32))(0xffffffffu);
 if(scene==0x38)WORD(0x807ffe98u,0)++;
rendered:
 if(!scene&&!transfer_ghost&&kind==3&&(func==1||func==2||func==10))
  light_seen(c,id,native_x,native_z,native_angle,native_pos,(TableItem*)top,native_field,meta,(u8*)pose_actor);
 return 1;
}

#ifdef OF_POINTER_DEBUG
int draw_furniture(Cache **cache,u32 id,const float *base,u32 heap,void *entry,u32 caller_lr){
 u32 before,after;__asm__ volatile("mftb %0":"=r"(before));
 int result=draw_furniture_impl(cache,id,base,heap,entry,caller_lr);
 __asm__ volatile("mftb %0":"=r"(after));
 Cache*c=*cache;if(c&&result){c->draw_ticks+=after-before;++c->draw_calls;}
 /* Draw once in the existing foreground pass, not only when a particular
  * target furniture model happens to be submitted. */
 if(result&&c&&c->debug_self_active&&town()&&c->debug_last_draw!=c->anim_tick){
  c->debug_last_draw=c->anim_tick;
  pointer_debug_draw(c);
 }
 return result;
}
#endif
