/* Cardinal directions: +Z, +X, -Z, -X. Native animation IDs. */
static int rest_entry_plan(int func,int q,int angle,int kind,int *in,int *out,u16 *yaw){
 int relative=(q-angle+4)&3;
 *in=0x2e;*out=0x32;*yaw=(u16)(angle<<14);
 if(kind==1){
  if(relative==0||(func<=0x0f&&relative!=2))return 0;
  if(relative==1){*in=0x2f;*out=0x33;}
  else if(relative==3){*in=0x30;*out=0x34;}
 }else if(kind==2){
  int bed_yaw=(angle+1)&3;
  if(((q-bed_yaw)&1)==0)return 0;
  int side=q==((bed_yaw+1)&3);
  *in=side?0x35:0x36;*out=side?0x3e:0x3f;*yaw=(u16)(bed_yaw<<14);
 }else return 0;
 return 1;
}
/* Native daFtrBed_c::getHeadUnits uses local +X for the head half.
 * Rotate that axis with the renderer (angle zero is +X). */
static int rest_head_tile(int x,int z,int w,int h,int yaw,int *sx,int *sz){
 int hx=*sx,hz=*sz;
 /* yaw=(angle+1)&3 points along the rendered local +X axis. */
 if(yaw==1)hx=x+w-1;else if(yaw==3)hx=x;
 else if(yaw==0)hz=z+h-1;else hz=z;
 return hx==*sx&&hz==*sz;
}
/* These native leaf helpers do not dereference the indoor furniture manager.
 * Verify their original linked instruction words before invoking them. */
static void bed_head_offset(int yaw,float amount,float *x,float *z){
 switch(yaw&3){case 0:*z+=amount;break;case 1:*x+=amount;break;case 2:*z-=amount;break;case 3:*x-=amount;break;}
}
/* Native onHit/hold center -> lieOnBed -> setBedPos places the player root on
 * the bed's long-axis center. The short-axis row selects the double-bed side. */
static void bed_rest_origin(int x,int z,int w,int h,int yaw,int sx,int sz,float *rx,float *rz){
 *rx=frame_float(sx*32+16);*rz=frame_float(sz*32+16);
 if(yaw&1)*rx=frame_float(x*32+w*16);
 else *rz=frame_float(z*32+h*16);
}
/* Native daFTR_c::onHit uses the wall intersection (from the player's
 * previous position), clamped to 16..48 on a 64-unit face; short faces
 * use their midpoint. daFtrChair_c::getSeatPos carries this lateral
 * position into the seat, rather than snapping to either unit center.
 * Outdoor walls are cardinal, so the intersection's tangent coordinate
 * is just the previous player's X or Z. */
static float chair_face_coordinate(float contact,int anchor,int span){
 float lo=frame_float(anchor*32+16),hi=frame_float((anchor+span)*32-16);
 return contact<lo?lo:contact>hi?hi:contact;
}
static int rest_native_ready(u32 base){
 return WORD(base,0xd688)==0x9421ffe0u && WORD(base,0xd68c)==0x7c0802a6u && WORD(base,0xf208)==0xc063205cu && WORD(base,0xdbb4)==0x80032248u && WORD(base,0xdc20)==0x9421fff0u && WORD(base,0xdc28)==0x38800037u;
}
static int rest_space_free(const float*point);
static int rest_floor_point_clear(Cache*c,void*field,const float*point);
static int rest_begin(Cache*c,void*p,u32 base,u16*tile,int x,int z,int kind,int q){
 float *pos=(float*)((u8*)p+0x64);int px=((int)pos[0])>>5,pz=((int)pos[2])>>5;
 int angle=angle_for(c,tile),w,h;dimensions(footprint(*tile),angle,&w,&h);
 int dx=q==1?1:q==3?-1:0,dz=q==0?1:q==2?-1:0;
 int sx=px+dx,sz=pz+dz;
 if(sx<x||sx>=x+w||sz<z||sz>=z+h)return 0;
 /* BITM sofa 0x0d..0x0f front only, chair 0x10..0x12 also sides;
  * native chair side and bed entry animation IDs. Model rotation determines face. */
 int in,out;u16 yaw,entry=(u16)(q<<14);
 if(!rest_entry_plan(furniture_function(*tile),q,angle,kind,&in,&out,&yaw))return 0;
 if(kind==2&&((w>h&&dx)||(h>w&&dz)))return 0;
 if(kind==2&&!rest_native_ready(base))return 0;
 if(kind==1&&!c->chair_wait_hook)return 0;
 /* Native daFtrBed_c::getNearUnit chooses the nearest of the two
  * head-side floor units, not the tile that the player happens to touch.
  * Preserve that clearance check while accepting either half of the bed. */
 if(kind==2){
  int hx=sx,hz=sz;
  switch(yaw>>14){case 0:hz=z+h-1;break;case 1:hx=x+w-1;break;
                  case 2:hz=z;break;case 3:hx=x;break;}
  hx-=dx;hz-=dz;
  if(hx<0||hz<0||hx>=256||hz>=256)return 0;
  float head[3]={frame_float(hx*32+16),pos[1],frame_float(hz*32+16)};
  if(!rest_floor_point_clear(c,outdoor_field(),head))return 0;
 }
 if(!FN(0x800b63ec,u32(*)(int))(kind==1?0x31:0x37)||!FN(0x800b63ec,u32(*)(int))(out))return 0;
 if(!FN(0x800b63ec,u32(*)(int))(in))return 0;
 float seat[3]={frame_float(sx*32+16),pos[1],frame_float(sz*32+16)};
 if(kind==2)bed_rest_origin(x,z,w,h,yaw>>14,sx,sz,seat,seat+2);
 else {
  const float*last=(const float*)((u8*)p+0x70);
  if(dx)seat[2]=chair_face_coordinate(last[2],z,h);
  else seat[0]=chair_face_coordinate(last[0],x,w);
 }
 if(!rest_space_free(seat))return 0;
 if(kind==2){
  float rx=seat[0],rz=seat[2];
  c->rest_player=p;c->rest_tile=tile;c->rest_id=*tile;c->rest_x=x;c->rest_z=z;
  c->rest_kind=2;c->rest_phase=NATIVE_BED_ACTIVE;c->rest_roll_tile=0;
  /* Beds use the same native BITM sound row as chairs. Prepare the
   * archive before the entry clip; cue once when native BED_WAIT begins. */
  c->rest_sound_pending=1;seat_audio_prepare(*tile);
  c->rest_seat_x=rx;c->rest_seat_z=rz;c->rest_floor_y=pos[1];c->rest_yaw=yaw;
  c->grab_sync=0;c->grab_player=0;c->grab_commit=0;
  float*target=(float*)((u8*)p+0x2068);
  target[0]=rx;target[1]=pos[1];target[2]=rz;
  if(dx)target[0]-=dx>0?frame_float(32):-frame_float(32);
  if(dz)target[2]-=dz>0?frame_float(32):-frame_float(32);
  *(u16*)((u8*)p+0x22c4)=entry;WORD(p,0x224c)=in==0x35?2:1;
  /* Native initGetIntoBed chases the target; native endGetIntoBed commits
   * its root exactly once, then initBedWait selects the resting clip. */
  FN(base+0x23de4,void(*)(void*,int))(p,0x2b);
  if(WORD(p,0x222c)==0x2b)return 1;
  c->rest_phase=0;c->rest_player=0;c->rest_tile=0;c->rest_sound_pending=0;return 0;
 }
 /* Native initSitDown normally backs the hold target away by one unit
  * and waits for the indoor lock. Outdoor field furniture has no indoor
  * hold record; use the already-validated outdoor seat and enter the
  * accepted native state directly. init/execute/end then chase position
  * and angle, play the real animation and settle the root themselves. */
 c->rest_player=p;c->rest_tile=tile;c->rest_id=*tile;c->rest_x=x;c->rest_z=z;
 c->rest_kind=1;c->rest_phase=NATIVE_CHAIR_ACTIVE;c->rest_roll_tile=0;
 c->rest_floor_y=pos[1];c->rest_seat_x=seat[0];c->rest_seat_z=seat[2];c->rest_yaw=yaw;
 c->rest_sound_pending=1;seat_audio_prepare(*tile);
 c->grab_sync=0;c->grab_player=0;c->grab_commit=0;
 float*target=(float*)((u8*)p+0x2068);
 target[0]=seat[0];target[1]=seat[1];target[2]=seat[2];
 if(dx)target[0]-=dx>0?frame_float(32):-frame_float(32);
 if(dz)target[2]-=dz>0?frame_float(32):-frame_float(32);
 *(u16*)((u8*)p+0x22c4)=entry;
 WORD(p,0x224c)=in==0x2e?0:(((q+1)&3)==(yaw>>14)?2:1);
 int state=in==0x2e?0x36:0x37;
 /* STATE_SIT_DOWN normally stops locomotion before the accepted state. */
 FN(base+0x24a4c,void(*)(void*))(p);
 FN(base+0x23de4,void(*)(void*,int))(p,state);
 if(WORD(p,0x222c)==(u32)state)return 1;
 c->rest_phase=0;c->rest_player=0;c->rest_tile=0;c->rest_sound_pending=0;return 0;
}

static u32 furniture_actor_text(void){
 for(u32 m=WORD(0x800030c8,0),n=0;mem(m)&&n<256;m=WORD(m,4),++n){
  if(WORD(m,0)==15){u32 s=WORD(m,0x10);if(mem(s)&&WORD(s,12)==0x91cc && of_rel_layout(15,WORD(s,8)&~3u,0x91cc))return WORD(s,8)&~3u;}
 }
 return 0;
}
static int rest_space_free(const float*point){
 u32 text=furniture_actor_text();
 return text&&FN(text+0x5980,int(*)(const float*,int,float,float,float,float))
  (point,1,frame_float(8),frame_float(8),frame_float(8),frame_float(0));
}
/* Native checkStand checks terrain, foreground collision and actor occupancy,
 * not item-placement eligibility. Dropped/buried items and flowers can be walked on. */
static int rest_floor_point_clear(Cache*c,void*field,const float*point){
 int x=((int)point[0])>>5,z=((int)point[2])>>5;
 if(!tile_at(field,x,z))return 0;
 int buried;u16*other=resolve_collision_anchor(c,field,x,z,0,&buried);
 if(other&&!furniture_walk_on(*other))return 0;
 float radius=frame_float(0),height=frame_float(0);int attr=0;
 if(FN(0x8008d3a0,int(*)(void*,float*,float*,int*,int,int))(field,&radius,&height,&attr,x,z)&&radius>frame_float(0))return 0;
 if(FN(0x80074974,float(*)(const float*,int))(point,0)!=point[1])return 0;
 return FN(0x80075d3c,int(*)(const float*))(point)==-1 && rest_space_free(point);
}
static int rest_floor_clear(Cache*c,void*field,int x,int z){
 float point[3]={frame_float(x*32+16),c->rest_floor_y,frame_float(z*32+16)};
 if(x<0||z<0||x>=256||z>=256)return 0;
 return rest_floor_point_clear(c,field,point);
}
/* Native checkSeat probes 32 units sideways and 16 toward the pillow.
 * Use dFtrm_c::getOfsPos for the original angle/offset math. Outdoors the
 * field replaces the indoor unit map; also validate the foot/landing cell
 * because outdoor obstacles and buried items can occupy either half. */
enum { OUTDOOR_SEAT_BLOCKED, OUTDOOR_SEAT_BED, OUTDOOR_SEAT_FLOOR, OUTDOOR_SEAT_INVALID };
static int bed_roll_probe(Cache*c,void*field,int dir,int*out,u16**target){
 u32 manager=display_module(115,0x5694);if(!manager||!field)return OUTDOOR_SEAT_INVALID;
 u16 *source=tile_at(field,c->rest_x,c->rest_z);
 if(!source||source!=c->rest_tile||*source!=c->rest_id)return OUTDOOR_SEAT_INVALID;
 void(*offset)(float*,const float*,const u16*,float)=FN(manager+0x3374,void(*)(float*,const float*,const u16*,float));
 float pos[3]={c->rest_seat_x,c->rest_floor_y,c->rest_seat_z},root[3],head[3],foot[3];
 u16 side=c->rest_yaw+(dir==1?0x4000u:0xc000u),back=c->rest_yaw+0x8000u;
 offset(root,pos,&side,frame_float(32));
 offset(head,root,&c->rest_yaw,frame_float(16));
 offset(foot,root,&back,frame_float(16));
 int x=((int)head[0])>>5,z=((int)head[2])>>5;
 int fx=((int)foot[0])>>5,fz=((int)foot[2])>>5;
 if(!tile_at(field,x,z)||!tile_at(field,fx,fz))return OUTDOOR_SEAT_BLOCKED;
 int buried;u16*t=resolve_collision_anchor(c,field,x,z,out,&buried);
 if(!t||furniture_walk_on(*t)){
  if(rest_floor_point_clear(c,field,head)&&rest_floor_point_clear(c,field,foot)&&
     rest_floor_point_clear(c,field,root))return OUTDOOR_SEAT_FLOOR;
  return OUTDOOR_SEAT_BLOCKED;
 }
 int func=furniture_function(*t);if(func<0x13||func>0x15)return OUTDOOR_SEAT_BLOCKED;
 int angle=angle_for(c,t),w,h;dimensions(footprint(*t),angle,&w,&h);
 if(((angle+1)&3)!=(c->rest_yaw>>14)||!rest_head_tile(out[0],out[1],w,h,c->rest_yaw>>14,&x,&z))return OUTDOOR_SEAT_BLOCKED;
 float rx,rz;bed_rest_origin(out[0],out[1],w,h,c->rest_yaw>>14,x,z,&rx,&rz);
 if(rx!=root[0]||rz!=root[2]||resolve_collision_anchor(c,field,fx,fz,0,&buried)!=t)return OUTDOOR_SEAT_BLOCKED;
 if(!native_interactable(out[0],out[1])||!rest_space_free(head)||!rest_space_free(foot)||!rest_space_free(root))return OUTDOOR_SEAT_BLOCKED;
 if(FN(0x80074974,float(*)(const float*,int))(head,0)!=pos[1]||
    FN(0x80074974,float(*)(const float*,int))(foot,0)!=pos[1]||
    FN(0x80075d3c,int(*)(const float*))(head)!=-1||FN(0x80075d3c,int(*)(const float*))(foot)!=-1)return OUTDOOR_SEAT_BLOCKED;
 *target=t;return OUTDOOR_SEAT_BED;
}
/* Outdoor adapter for native executeChairWait: only the indoor unit-map
 * collision and hold request are substituted. The native stand-up and
 * side-turn state handlers keep the original animations and root commits. */
static void outdoor_chair_wait(Cache*c,void*p,u32 base){
 float*pos=(float*)((u8*)p+0x64);void*field=outdoor_field();
 c->rest_seat_x=pos[0];c->rest_seat_z=pos[2];c->rest_floor_y=pos[1];c->rest_yaw=*(u16*)((u8*)p+0x7e);
 u16*t=tile_at(field,c->rest_x,c->rest_z);
 int valid=t&&t==c->rest_tile&&*t==c->rest_id;
 if(valid){seat_audio_prepare(*t);seat_audio_cue(c,*t);}
 int dir=FN(base+0x2cf14,int(*)(void*))(p);
 if(dir!=0&&dir!=1&&dir!=3)return;
 if(valid&&dir!=0){
  int func=furniture_function(*t);if(func<=0x0f)return; /* sofas: front only */
  int w,h;dimensions(footprint(*t),angle_for(c,t),&w,&h);
  if(w!=h){
   u32 manager=display_module(115,0x5694);if(!manager)return;
   float d=w>h?pos[0]-frame_float(c->rest_x*32+w*16):pos[2]-frame_float(c->rest_z*32+h*16);
   float margin=FN(manager+0x324,float(*)(void))();
   if(d>=-margin&&d<=margin)return;
  }
 }
 int q=((c->rest_yaw>>14)+dir)&3;
 float point[3]={pos[0],pos[1],pos[2]};
 bed_head_offset(q,frame_float(32),point,point+2);
 /* Native canStandLeft/Right snap the probe to the unit center;
  * canSit (front exit) keeps the continuous seat offset. */
 if(dir==0?!rest_floor_point_clear(c,field,point):
    !rest_floor_clear(c,field,((int)point[0])>>5,((int)point[2])>>5))return;
 WORD(p,0x2248)=dir;
 if(valid){c->rest_sound_pending=2;seat_audio_cue(c,*t);}
 FN(base+0x23de4,void(*)(void*,int))(p,dir==0?0x3a:0x3b);
}
static u32 native_player_text(void){
 for(u32 m=WORD(0x800030c8,0),n=0;mem(m)&&n<128;m=WORD(m,4),++n){
  if(WORD(m,0)==80){u32 st=WORD(m,0x10);if(mem(st)&&WORD(st,12)==0x2de00 && of_rel_layout(80,WORD(st,8)&~3u,0x2de00))return WORD(st,8)&~3u;}
 }
 return 0;
}
int native_pickup(Cache**cp,void*p){
 Cache*c=*cp;u32 base=native_player_text();
 u32 original=0x80810000u+WORD(0x80810000u,76);
 if(!c||!base||!town()||base!=c->player_rel||WORD(p,0x2240)!=FN(0x800dcf58,u32(*)(void))())
  return FN(original,int(*)(void*))(p);
 if(c->music_menu_active||c->music_close_guard||c->rest_phase||c->grab_tile)return 0;
 void*field=outdoor_field();int anchor[3];
 if(!pickup_target(c,p,field,anchor))return FN(original,int(*)(void*))(p);
 u32 fg=display_module(111,0xc08c);if(!fg)return FN(original,int(*)(void*))(p);
 u32 pickup=CITY_BANK?FN(native_export(60),u32(*)(void))():fg+0x9d80;
 if(!pickup)return 0;
 int request=anchor[2]?FN(native_export(66),int(*)(u32,u32,int,int))(fg,WORD(p,0x2240),anchor[0],anchor[1]):FN(pickup,int(*)(int,int,int))((int)WORD(p,0x2240),anchor[0],anchor[1]);
 WORD(p,0x2190)=anchor[0];WORD(p,0x2194)=anchor[1];WORD(p,0x229c)=request;
 if(request==-1)return 0;
 FN(base+0x23de4,void(*)(void*,int))(p,0x51);
 return 1;
}
/* Shared BED_WAIT/CHAIR_WAIT execute adapter. All entry/exit animations
 * use the original player init/execute/end state table entries. */
void native_bed_wait(Cache**cp,void*p){
 Cache*c=*cp;u32 base=native_player_text();if(!base)return;
 if(WORD(p,0x222c)==0x38){
  if(c&&town()&&c->rest_phase==NATIVE_CHAIR_ACTIVE&&c->rest_player==p)outdoor_chair_wait(c,p,base);
  else FN(base+0xec84,void(*)(void*))(p);
  return;
 }
 if(!c||!town()||c->rest_phase!=NATIVE_BED_ACTIVE||c->rest_player!=p){
  FN(base+0xdc64,void(*)(void*))(p);return;
 }
 /* Entry cue belongs to the original bed, never a subsequent roll. */
 if(c->rest_sound_pending)seat_audio_cue(c,c->rest_id);
 /* Finish a pending native outward clip before accepting another input. */
 if(FN(native_export(56),int(*)(void*,u32,int))(p,base,0))return;
 float*pos=(float*)((u8*)p+0x64);
 if(c->rest_roll_tile){
  c->rest_tile=c->rest_roll_tile;c->rest_id=c->rest_roll_id;
  c->rest_x=c->rest_roll_x;c->rest_z=c->rest_roll_z;c->rest_roll_tile=0;
 }
 c->rest_seat_x=pos[0];c->rest_floor_y=pos[1];c->rest_seat_z=pos[2];c->rest_yaw=*(u16*)((u8*)p+0x7e);
 int dir=FN(base+0x2cf14,int(*)(void*))(p);if(dir!=1&&dir!=3)return;
 void*field=outdoor_field();int out[2];u16*t=0;
 int result=bed_roll_probe(c,field,dir,out,&t);
 if(result==OUTDOOR_SEAT_INVALID)return;
 /* Do not replay a delayed entry cue after the player starts rolling. */
 c->rest_sound_pending=0;
 if(result==OUTDOOR_SEAT_BLOCKED){
  FN(native_export(56),int(*)(void*,u32,int))(p,base,dir);return;
 }
 WORD(p,0x2248)=dir;
 if(result==OUTDOOR_SEAT_BED){
  c->rest_roll_tile=t;c->rest_roll_id=*t;c->rest_roll_x=out[0];c->rest_roll_z=out[1];
  /* The indoor requestMove cannot reserve a field-only bed. The validated
   * outdoor transfer enters its native accepted state directly. */
  FN(base+0x23de4,void(*)(void*,int))(p,0x30);
  if(WORD(p,0x222c)!=0x30)c->rest_roll_tile=0;
 }else FN(base+0x23de4,void(*)(void*,int))(p,0x2d);
}
/* Native checkWalkTransition calls the same action dispatcher after move input.
 * Outdoor contact adapter: require held forward movement close to a seat face.
 * Do not invoke indoor requestHold/requestPull on field-item-only furniture. */
static int walk_rest(Cache*c,void*p,u32 base,void*field){
 int pointer=(WORD(p,0x2270)&0x40000000u)!=0;
 u32 state=WORD(p,0x222c);
 if((state!=1&&!(pointer&&state==0))||(!pointer&&(stick_neutral()||a_pressed()))||c->music_close_guard||!FN(0x8019a5e4,int(*)(void))())goto no_contact;
 /* POINTER_NO_TALK suppresses speech, not seating contact. The native
  * decoder already distinguishes a confirmed click from pointer walking. */
 if(!pointer&&(WORD(p,0x2274)&2))goto no_contact;
 int dir=FN(base+0x2cf14,int(*)(void*))(p);
 if(dir<0||dir>=4||(!pointer&&dir!=0))goto no_contact;
 float*pos=(float*)((u8*)p+0x64);int px=((int)pos[0])>>5,pz=((int)pos[2])>>5;
 u16 yaw=*(u16*)((u8*)p+0x7e);
 short input=FN(base+0x2d1bc,short(*)(void*))(p);
 /* The pointer's world direction can lead the player's turning animation.
  * Use the native directional classifier to choose the approached face. */
 int q=FN(base+0x2cf6c,int(*)(void*,short))(p,pointer?input:(short)yaw);
 int dx=q==1?1:q==3?-1:0,dz=q==0?1:q==2?-1:0;
 int a[2];u16*t=resolve_anchor(c,field,px+dx,pz+dz,a);
 if(!t||!native_interactable(a[0],a[1])||FN(native_export(51),int(*)(u32,u32))(a[0],a[1]))goto no_contact;
 int f=furniture_function(*t),kind=f>=0x0d&&f<=0x12?1:f>=0x13&&f<=0x15?2:0;
 if(!kind)goto no_contact;
 u32 manager=display_module(115,0x5694);if(!manager)goto no_contact;
 /* daFTR_c::onHit uses getPushAngle, not the grab adapter's 11-degree
  * lock. Check actual native input angle against the contact face as well,
  * so a pointer walking away cannot enter the seat. */
 int limit=FN(manager+0x398,short(*)(void))();
 int facing=(short)(yaw-(q<<14));
 if(facing<=-limit||facing>=limit)goto no_contact;
 if(FN(base+0x2cf6c,int(*)(void*,short))(p,(short)(input-(q<<14)))!=0)goto no_contact;
 int in,out;u16 seat_yaw;
 if(!rest_entry_plan(f,q,angle_for(c,t),kind,&in,&out,&seat_yaw))goto no_contact;
 float dist=q==0?frame_float((pz+1)*32)-pos[2]:q==1?frame_float((px+1)*32)-pos[0]:q==2?pos[2]-frame_float(pz*32):pos[0]-frame_float(px*32);
 if(dist>frame_float(20))goto no_contact;
 if(c->rest_contact_x!=a[0]||c->rest_contact_z!=a[1]||c->rest_contact_q!=q){c->rest_contact_frames=0;c->rest_contact_x=a[0];c->rest_contact_z=a[1];c->rest_contact_q=q;}
 if(++c->rest_contact_frames<FN(manager+(kind==2?0x314:0x304),u16(*)(void))())return 0;
 c->rest_contact_frames=0;return rest_begin(c,p,base,t,a[0],a[1],kind,q);
 no_contact:
 c->rest_contact_frames=0;return 0;
}
