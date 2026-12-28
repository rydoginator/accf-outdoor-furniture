/* One turn per stick deflection; only neutral rearms the latch. */
static int turn_allowed(int *latch,int *neutral_frames,int dir,int neutral,int busy){
 if(busy)return 0;
 if(neutral){if(*neutral_frames<3)++*neutral_frames;if(*neutral_frames>=3)*latch=0;return 0;}
 *neutral_frames=0;
 if(dir<0||dir>=4)return 0;
 if(dir!=1&&dir!=3)return 1;
 if(*latch)return 0;
 *latch=1;return 1;
}
/* Read synthesized controller input rather than action-local speed, which
 * can temporarily be zero while a furniture animation is running. */
static int stick_neutral(void){
 if(FN(0x800fa714,u16(*)(void))()&15)return 0;
 float x=FN(0x800fa6fc,float(*)(void))(),y=FN(0x800fa704,float(*)(void))();
 float dead=frame_float(1)/frame_float(8);
 return x*x+y*y<dead*dead;
}
static float motion_progress(int elapsed,int duration){
 if(elapsed<=0||duration<=0)return frame_float(0);
 if(elapsed>=duration)return frame_float(1);
 return frame_float((u32)elapsed)/frame_float((u32)duration);
}
/* Rational quarter-circle interpolation: orthonormal at every sample,
 * exact quarter-turn endpoints, no absolute floating-point data relocations. */
static void quarter_turn(float t,int dir,float *co,float *si){
 float one=frame_float(1),tt=t*t,den=one+tt;
 *co=(one-tt)/den;*si=(t+t)/den;if(dir==1)*si=-*si;
}
/* Outdoor root translation is already applied by myMdlCallback::timingA.
 * Project the actual animated root onto the tile vector, not a timer. */
static float root_progress(float x,float z,float sx,float sz,float ex,float ez,float last){
 float dx=ex-sx,dz=ez-sz,den=dx*dx+dz*dz;
 if(den<=frame_float(0))return last;
 float t=((x-sx)*dx+(z-sz)*dz)/den;
 if(!(t>=frame_float(0)&&t<=frame_float(2)))return last;
 if(t>frame_float(1))t=frame_float(1);
 return t>last?t:last;
}
/* A stale timingB root can report the destination on the first tick or
 * stay at the origin. Bound its lead and lag, converging at clip end. */
static float translation_progress(float observed,float last,int elapsed,int duration){
 float t=motion_progress(elapsed,duration),slack=t*(frame_float(1)-t);
 float limit=last+frame_float(2)/frame_float(duration);
 if(observed>limit)observed=limit;
 if(observed<t-slack)observed=t-slack;
 if(observed>t+slack)observed=t+slack;
 return observed>last?observed:last;
}
static float grab_visual_progress(Cache*c){return c->grab_root_progress;}
/* daFTR_c::initRotate / executeRotate. Resolve the original chaseAngle
 * import and the engine YrotS used by dActor_c::makeMtx. The indoor
 * unit map must never receive town coordinates. */
static void begin_turn(Cache*c){
 u32 mgr=display_module(115,0x5694),actor=display_module(15,0x91cc);
 unsigned speed=26,wait=6;
 if(mgr&&WORD(mgr,0x2ec)==0xa0630084u&&WORD(mgr,0x2fc)==0xa0630082u&&
    WORD(mgr,0x2f0)==0x4e800020u&&WORD(mgr,0x300)==0x4e800020u){
  unsigned s=FN(mgr+0x2e4,u16(*)(void))(),w=FN(mgr+0x2f4,u16(*)(void))();
  if(s&&s<=120&&w<=60){speed=s;wait=w;}
 }
 u32 chase=actor&&WORD(actor,0x2760)==0x7ca01bd6u&&WORD(actor,0x2788)==0xb01f007eu?
  rel_native_import(actor,0x2774):0;
 c->turn_chase=chase&&WORD(chase,0)==0xa8030000u&&WORD(chase,4)==0x7c002000u?chase:0;
 u32 mul=rel_native_import(OF_NATIVE(0x8000bf3cu),0x60);
 c->turn_matrix=mul&&WORD(mul,12)==0xa8040000u&&WORD(mul,0x30)==0x4bffff1du?
  rel_native_import(mul,0x30):0;
 c->turn_angle=0;c->turn_step=0x4000/speed;c->turn_wait=wait;
 c->turn_cos=frame_float(1);c->turn_sin=frame_float(0);
 c->grab_duration=(wait?wait-1:0)+(0x3fff/c->turn_step)+1;
}
/* Advance once per player update, independent of draw calls, LOD and
 * actor residency. A parent and every child consume the same matrix. */
static void advance_turn(Cache*c){
 if(c->turn_wait){
  if(!--c->turn_wait)FN(native_export(73),void(*)(int,int,int,int))(c->grab_x,c->grab_z,c->grab_direction==1,1);
  return;
 }
 int left=c->grab_direction==1,target=left?-0x4000:0x4000;
 if(c->turn_angle==target)return;
 FN(native_export(73),void(*)(int,int,int,int))(c->grab_x,c->grab_z,left,0);
 if(c->turn_chase)FN(c->turn_chase,int(*)(short*,short,short))(&c->turn_angle,target,c->turn_step);
 else{
  int v=(left?-c->turn_angle:c->turn_angle)+c->turn_step;
  if(v>0x4000)v=0x4000;
  c->turn_angle=left?-v:v;
 }
 if(c->turn_matrix){
  float matrix[12];
  FN(c->turn_matrix,void(*)(float*,short*))(matrix,&c->turn_angle);
  c->turn_cos=matrix[0];c->turn_sin=matrix[2];
 }else{
  float t=frame_float(left?-c->turn_angle:c->turn_angle)/frame_float(0x4000);
  quarter_turn(t,c->grab_direction,&c->turn_cos,&c->turn_sin);
 }
}
static int motion_busy(Cache*c){
 return c->motion_sound_initialized && WORD(c->motion_sound,0x2c)!=0;
}
static void motion_stop(Cache*c){
 if(motion_busy(c))FN(0x801df45c,void(*)(void*,int))(c->motion_sound,0);
}
/* Group 145 contains the rotation and grass-scrape sequences and banks.
 * Use a private heap, not the native stage or television sound heap. */
/* Fixed backing storage is reserved by the Riivolution DOL arena guard.
 * A room change must not free an archive buffer still registered with snd. */
#define MOTION_HEAP ((void*)0x807711a0u)
#define MOTION_HEAP_FLAG (*(volatile u32*)0x80771200u)
#define MOTION_BUFFER 0x80771220u
#define MOTION_BUFFER_SIZE 0x4ee60u
static int motion_audio_prepare(Cache*c,u32 id){
 u32 mgr=0x805641e0;
 if(FN(0x801cfca4,int(*)(u32,u32))(mgr,id))return 1;
 if(c&&c->motion_audio_attempt)return 0;
 u32 state=WORD(mgr,0x37c);if(state!=0&&state!=3)return 0;
 if(c)c->motion_audio_attempt=1;
 if(!MOTION_HEAP_FLAG){
  FN(0x8026d310,void(*)(void*))(MOTION_HEAP);
  if(!FN(0x8026d3c8,int(*)(void*,u32,u32))(MOTION_HEAP,MOTION_BUFFER,MOTION_BUFFER_SIZE)){
   FN(0x8026d358,void(*)(void*,int))(MOTION_HEAP,0);return 0;
  }
  MOTION_HEAP_FLAG=1;
 }else FN(0x8026d4b4,void(*)(void*))(MOTION_HEAP);
 FN(0x801e2cc8,void(*)(u32,u32,u32,void*))(mgr+0x35c,145,mgr+0x1b8,MOTION_HEAP);
 return FN(0x801cfca4,int(*)(u32,u32))(mgr,id);
}
/* SE_kagu_open/close share the rotation sequence and bank (group 145).
 * This path also works before any native furniture actor has been created. */
int transfer_audio_ready(u32 id,const float*pos){
 Cache*c=*(Cache**)0x8081000cu;
 if(!FN(0x801cfca4,int(*)(u32,u32))(0x805641e0,id)){
  if(c&&motion_busy(c))return 0;
  if(!motion_audio_prepare(0,id))return 0;
 }
 if(!pos)return 1;
 /* Use the furniture's dSndObjSimple path, with a separate lifetime from
  * the movement loop. A ready sequence alone does not imply playback. */
 if(c){
  if(!c->transfer_sound_initialized){
   FN(0x80010f1c,void(*)(void*))(c->transfer_sound);c->transfer_sound_initialized=1;
  }
  for(int i=0;i<3;i++)c->transfer_pos[i]=pos[i];
  FN(0x80010fa4,void(*)(void*,float*))(c->transfer_sound,c->transfer_pos);
  FN(0x80010ff8,void(*)(void*,u32))(c->transfer_sound,id);
  u32 h=WORD(c->transfer_sound,0x2c);
  if(mem(h)&&WORD(h,0x98)==id)return 1;
 }
 /* The first placement can precede creation of the model cache. Detach
  * the temporary handle before its storage goes out of scope. */
 u32 handle=0;
 FN(0x801cf820,int(*)(u32,void*,u32))(0x805641e0,&handle,id);
 if(!handle)return 0;
 int started=mem(handle)&&WORD(handle,0x98)==id;
 FN(0x80267afc,void(*)(void*))(&handle);
 return started;
}
static void motion_update(Cache*c,float y){
 if(!c->motion_sound_id)return;
 if(!c->motion_sound_initialized){
  FN(0x80010f1c,void(*)(void*))(c->motion_sound);c->motion_sound_initialized=1;
 }
 float pos[3];int w,h;dimensions(footprint(c->grab_id),angle_for(c,c->grab_tile),&w,&h);
 pos[0]=frame_float((u32)(c->grab_x*32+w*16));pos[1]=y;pos[2]=frame_float((u32)(c->grab_z*32+h*16));
 if(!(c->grab_direction&1)){
  float t=grab_visual_progress(c);
  pos[0]+=(c->grab_end_x-c->grab_start_x)*t;pos[2]+=(c->grab_end_z-c->grab_start_z)*t;
 }
 FN(0x80010fa4,void(*)(void*,float*))(c->motion_sound,pos);
 if(c->motion_sound_started||c->grab_elapsed>30)return;
 if(!motion_audio_prepare(c,c->motion_sound_id))return;
 FN(0x80010ff8,void(*)(void*,u32))(c->motion_sound,c->motion_sound_id);
 /* If the positional object declines playback, ask the native manager
  * directly using the very same tracked handle. Never start twice. */
 if(!motion_busy(c))FN(0x801cf820,int(*)(u32,void*,u32))(0x805641e0,(u8*)c->motion_sound+0x2c,c->motion_sound_id);
 if(motion_busy(c))c->motion_sound_started=1;
}
static void motion_start(Cache*c,float y,int dir){
 motion_stop(c);c->motion_audio_attempt=0;c->motion_sound_id=(dir&1)?0x1838:0x1884;c->motion_sound_started=0;motion_update(c,y);
}
/* One absolute trajectory for the player and furniture. Never add a
 * second tile delta to a position already changed by the native animator. */
static float motion_lerp(float from,float to,float t){return from+(to-from)*t;}
static void set_grab_pos(Cache*c,void*player,float t){
 (void)player;
 c->grab_hold_x=motion_lerp(c->grab_start_x,c->grab_end_x,t);
 c->grab_hold_z=motion_lerp(c->grab_start_z,c->grab_end_z,t);
 c->grab_sync=1;
}
/* Reassert the shared trajectory after native movement and terrain collision.
 * Preserve native terrain height; the grid delta commits exactly once. */
static int grab_active(Cache*c,void*player,u32 base){
 return c&&town()&&c->player_rel==base&&c->grab_player==player&&c->grab_sync&&WORD(player,0x222c)<=1;
}
static void pin_player(void*player,float x,float z,u16 yaw){
 float *pos=(float*)((u8*)player+0x64),*target=(float*)((u8*)player+0x2068);
 pos[0]=target[0]=x;pos[2]=target[2]=z;target[1]=pos[1];
 *(u16*)((u8*)player+0x7e)=yaw;*(u16*)((u8*)player+0x84)=yaw;*(u16*)((u8*)player+0x2052)=yaw;
 WORD(player,0x88)=0;WORD(player,0x21bc)=0;
 WORD(player,0x94)=0;WORD(player,0x9c)=0;
 float *prev=(float*)((u8*)player+0x70);prev[0]=pos[0];prev[2]=pos[2];
}
static void grab_pin(Cache*c,void*player){pin_player(player,c->grab_hold_x,c->grab_hold_z,c->grab_yaw);}
static int lock_active(Cache*c,void*p,u32 base){
 return c&&town()&&c->player_rel==base&&WORD(p,0x2240)==FN(0x800dcf58,u32(*)(void))()&&WORD(p,0x222c)<=1&&c->music_menu_active;
}
static void lock_pin(Cache*c,void*p){
 if(c->music_menu_active){if(WORD(p,0x222c)>=0x32&&WORD(p,0x222c)<=0x34)return;pin_player(p,c->menu_lock_x,c->menu_lock_z,c->menu_lock_yaw);}
}
void grab_calc_move(Cache **cp,void *player,u32 base){
 Cache*c=*cp;int active=grab_active(c,player,base),locked=lock_active(c,player,base);
 if(locked)lock_pin(c,player);else if(active)grab_pin(c,player);
 FN(base+0x24000,void(*)(void*))(player);
 if(locked)lock_pin(c,player);else if(active)grab_pin(c,player);
}
void grab_bg_check(Cache **cp,void *player,u32 base){
 Cache*c=*cp;int active=grab_active(c,player,base),locked=lock_active(c,player,base);
 if(locked)lock_pin(c,player);else if(active)grab_pin(c,player);
 FN(base+0x10bc,void(*)(void*))(player);
 if(locked&&lock_active(c,player,base))lock_pin(c,player);
 if(active&&grab_active(c,player,base)){
  grab_pin(c,player);c->grab_commit=0;
  if(!c->grab_tile){c->grab_sync=0;c->grab_player=0;}
 }
 pointer_box_update(c,player,base);
}
/* At minimum, play the visual step to completion; defer a repeat while
 * the native one-shot animation or sound is still active. Timeout prevents
 * a stale audio handle or looping player animation from trapping the player. */
static int step_finished(int elapsed,int duration,int anim_busy,int sound_busy){
 return elapsed>=duration && ((!anim_busy&&!sound_busy)||elapsed>=240);
}
/* Call the same animation setter used by the indoor hold action at C174.
 * Resource availability is checked before entering the animation routine. */
static int grab_animate(Cache*c,void*p,u32 base,int id,int once){
 if(!once && c->grab_anim==id && WORD(p,0x2220)==(u32)id)return 1;
 if(!FN(0x800b63ec,u32(*)(int))(id))return 0;
 FN(base+0x24668,int(*)(void*,int,int,int,float,float,float,float))(p,id,once,0,frame_float(id==44||id==45?16:10),frame_float(0),frame_float(1),frame_float(16));
 c->grab_anim=id;return WORD(p,0x2220)==(u32)id;
}
static void grab_release(Cache*c,void*p,u32 base){
 /* Native endFtrGrab clears POINTER_FTR; don't leak it into walking. */
 WORD(p,0x2274)&=~0x4000u;c->grab_pointer=0;
 if(c->grab_anim>=39&&c->grab_anim<=45&&WORD(p,0x2220)==(u32)c->grab_anim){
  FN(base+0x24628,int(*)(void*,int,int))(p,0,0);
 }
 if(c->grab_sync){grab_pin(c,p);c->grab_commit=1;}
 if(c->motion_sound_id!=0x1838)motion_stop(c);c->grab_tile=0;if(!c->grab_sync)c->grab_player=0;c->grab_frames=0;c->grab_step=0;c->grab_pause=0;c->grab_anim=-1;c->grab_turn_lock=0;c->grab_neutral=0;c->a_held=0;
}
/* Moving the real field item uses the native setItem API, never a raw grid
 * write. Keep the old item until the destination is known to have accepted it. */
static int can_move_grab(Cache*c,void*field,int dx,int dz,int px,int pz){
 int x=c->grab_x,z=c->grab_z,nx=x+dx,nz=z+dz;
 u16 *old=c->grab_tile,*dst=tile_at(field,nx,nz);if(!old||!dst||old==dst||*old!=c->grab_id||*dst!=0xfff1)return 0;
 Rotation*r=rotation_for(c,old,1);if(!r)return 0;
 int w,h;dimensions(footprint(*old),r->angle&3,&w,&h);
 if(!footprint_clear(c,field,nx,nz,w,h,old,px,pz))return 0;
 for(int j=0;j<h;j++)for(int i=0;i<w;i++){
  if(nx+i>=x&&nx+i<x+w&&nz+j>=z&&nz+j<z+h)continue;
  if(!FN(0x8008cee4,int(*)(void*,int,int))(field,nx+i,nz+j))return 0;
 }
 return 1;
}
/* Rotate the 2x1 footprint around the actual tile touched by the player.
 * NW remains the storage anchor, not the pivot. Positive d=1 turns +X toward +Z. */
static void turn_plan(int x,int z,int w,int h,int px,int pz,int dx,int dz,int d,int *nx,int *nz,int *hx,int *hz){
 *nx=x;*nz=z;*hx=x;*hz=z;
 if(w==h)return;
 int tx=px+dx,tz=pz+dz;
 if(tx<x||tx>=x+w||tz<z||tz>=z+h)return;
 *hx=tx;*hz=tz;*nx=tx;*nz=tz;
 int ox=(w==2?(tx==x?1:-1):0),oz=(h==2?(tz==z?1:-1):0);
 int rx=d==1?-oz:oz,rz=d==1?ox:-ox;
 if(rx<0)*nx+=rx;if(rz<0)*nz+=rz;
}
static int can_rotate_grab(Cache*c,void*field,int d,int px,int pz){
 u16 *tile=c->grab_tile;Rotation*r=rotation_for(c,tile,1);if(!r)return 0;
 /* Keep a single starting angle until the whole turn commits. A render
  * or a streaming pass may refresh the shared rotation cache mid-turn. */
 if(c->grab_step!=1)c->turn_from=r->angle&3;
 int next=(c->turn_from+(d==1?3:1))&3,w,h,ow,oh;
 int sz=footprint(*tile);dimensions(sz,next,&w,&h);dimensions(sz,c->turn_from,&ow,&oh);
 int nx,nz,hx,hz;turn_plan(c->grab_x,c->grab_z,ow,oh,px,pz,c->grab_dx,c->grab_dz,d,&nx,&nz,&hx,&hz);
 if(!footprint_clear(c,field,nx,nz,w,h,tile,px,pz))return 0;
 for(int j=0;j<h;j++)for(int i=0;i<w;i++){
  if(nx+i>=c->grab_x&&nx+i<c->grab_x+ow&&nz+j>=c->grab_z&&nz+j<c->grab_z+oh)continue;
  if(!FN(0x8008cee4,int(*)(void*,int,int))(field,nx+i,nz+j))return 0;
 }
 c->turn_pivot_x=hx;c->turn_pivot_z=hz;c->turn_anchor_x=nx;c->turn_anchor_z=nz;
 return 1;
}
static int commit_turn(Cache*c,void*field,int d,int px,int pz){
 if(!can_rotate_grab(c,field,d,px,pz))return 0;
 int x=c->grab_x,z=c->grab_z,nx=c->turn_anchor_x,nz=c->turn_anchor_z;
 u16 *old=c->grab_tile,*dst=tile_at(field,nx,nz);if(!old||!dst)return 0;
 Rotation*r=rotation_for(c,old,1);if(!r)return 0;
 u16 id=*old,empty=0xfff1;
 if(dst!=old){
  if(*dst!=empty)return 0;
  FN(0x8008c970,int(*)(void*,u16*,int,int,int))(field,&id,nx,nz,0);
  if(*dst!=id)return 0;
  FN(0x8008c970,int(*)(void*,u16*,int,int,int))(field,&empty,x,z,0);
  if(*old!=empty){FN(0x8008c970,int(*)(void*,u16*,int,int,int))(field,&empty,nx,nz,0);return 0;}
  for(int i=0;i<ROT_COUNT;i++)if(c->rotations+i!=r&&c->rotations[i].tile==dst)c->rotations[i].tile=0;
  FurnitureState *st=state_find(x,z,id,0);state_clear(nx,nz);if(st){st->x=nx;st->z=nz;}
  r->tile=dst;c->grab_tile=dst;c->grab_x=nx;c->grab_z=nz;
  int i=(int)(r-c->rotations);c->tv_coords[i][0]=nx;c->tv_coords[i][1]=nz;
 }
 int next=(c->turn_from+(d==1?3:1))&3;
 FN(native_export(21),void(*)(int,int,int,int,int))(x,z,nx,nz,next);
 r->angle=(r->angle&12)|next;
 FurnitureState *st=state_find(nx,nz,id,1);if(st){st->angle=(st->angle&~3u)|(r->angle&3u);r->angle=st->angle;}
 return 1;
}
static int move_grab(Cache*c,void*field,int dx,int dz,int px,int pz){
 if(!can_move_grab(c,field,dx,dz,px,pz))return 0;
 int x=c->grab_x,z=c->grab_z,nx=x+dx,nz=z+dz;
 u16 *old=c->grab_tile,*dst=tile_at(field,nx,nz);
 Rotation*r=rotation_for(c,old,1);int angle=r->angle;
 u16 id=*old,empty=0xfff1;
 FN(0x8008c970,int(*)(void*,u16*,int,int,int))(field,&id,nx,nz,0);
 if(*dst!=id)return 0;
 FN(0x8008c970,int(*)(void*,u16*,int,int,int))(field,&empty,x,z,0);
 if(*old!=empty){FN(0x8008c970,int(*)(void*,u16*,int,int,int))(field,&empty,nx,nz,0);return 0;}
 for(int i=0;i<ROT_COUNT;i++)if(c->rotations+i!=r&&c->rotations[i].tile==dst)c->rotations[i].tile=0;
 FurnitureState *state=state_find(x,z,id,0);state_clear(nx,nz);if(state){state->x=nx;state->z=nz;}
 FN(native_export(21),void(*)(int,int,int,int,int))(x,z,nx,nz,angle&3);
 r->tile=dst;r->id=id;r->angle=angle;c->grab_tile=dst;c->grab_x=nx;c->grab_z=nz;
 int i=(int)(r-c->rotations);c->tv_coords[i][0]=nx;c->tv_coords[i][1]=nz;

 return 1;
}
/* Native function category, not a localized furniture name. */
