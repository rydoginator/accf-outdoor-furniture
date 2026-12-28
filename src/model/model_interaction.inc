/* dFTR::holdList_c::startHold gates the switch on BITM::_188_2
 * and the contacted side. daFtrChest_c and daFtrTv(F)_c also require
 * SIDE_FRONT in their switch handlers. Outdoor tiles have no indoor
 * hold-list entry, so supply its side using the original REL getDir. */
static const LightProperties *light_properties(u8 *);
static int furniture_tap_allowed(Cache*c,u16*tile,int facing){
 u8*b=furniture_bitm(*tile);if(!b)return 1;
 unsigned f=b[0x171];
 /* Looping fire models have no extinguished animation. Do not synthesize
  * a switch request on a short grab. FAW actors own their own switches. */
 if(f==1||f==2){const LightProperties*p=light_properties(b);if(p&&!p->r)return 0;}
 if(!(b[0x188]&4u)&&!(f>=0x16&&f<=0x1a)&&f!=0x21&&f!=0x22)return 1;
 u32 manager=display_module(115,0x5694);
 if(!manager||WORD(manager,0x2444)!=0xa0830000u||WORD(manager,0x2448)!=0x2804e000u)return 0;
 /* daFTR_c::onHit: side = getDir(wallAngle - mAngle.y), where
  * wallAngle is opposite the player's push angle. */
 u16 angle=(u16)(c->grab_yaw+0x8000u-(facing<<14));
 return FN(manager+0x2444,int(*)(const u16*))(&angle)==0;
}
/* Native executeFtrGrab uses the one-shot KAGU_HOLD1 clip to distinguish
 * release (startHold at frame 5 or later) from a completed grab (FTR_HOLD).
 * Reuse that clip for the outdoor tap dispatch instead of playing it twice. */
#define GRAB_CLIP_END 16
static int grab_tap_pose(Cache*c,void*p,u32 base){
 if(c->grab_anim==39&&WORD(p,0x2220)==39&&mem(WORD(p,0x3c8))&&
    !FN(0x802b0a08,int(*)(void*))((u8*)p+0x3c4))return 1;
 return grab_animate(c,p,base,39,1);
}
/* Local initFtrGrab/executeFtrGrab use the native position adjustment
 * import at BE78/BEEC with a 0.5 factor while KAGU_HOLD1 plays.
 * Outdoor hold records have no indoor target position, so use the existing
 * adjacent-cell centerline only for partial (off-center) contact. Never
 * correct the forward axis or run an additional alignment animation. */
static void grab_contact_align(Cache*c,void*p,u32 base){
 if(c->grab_hold_x==c->grab_align_x&&c->grab_hold_z==c->grab_align_z)return;
 /* Verify the original position/target argument instructions before
  * following the relocated native call; unknown layouts remain stationary. */
 if(WORD(base,0xbe70)!=0x387d0064u||WORD(base,0xbe74)!=0x389d2068u)return;
 u32 fn=rel_native_import(base,0xbe78);if(!fn)return;
 float y=*(float*)((u8*)p+0x68);
 float pos[3]={c->grab_hold_x,y,c->grab_hold_z};
 float target[3]={c->grab_align_x,y,c->grab_align_z};
 ((void(*)(float*,const float*,float))fn)(pos,target,frame_float(1)/frame_float(2));
 if(c->grab_dx)c->grab_hold_z=pos[2];else c->grab_hold_x=pos[0];
}
/* A tap targets the contacted unit. A sustained grab still owns the base. */
static __attribute__((noinline)) int tabletop_tap(Cache*c,void*player,float*pp,u32 base){
 int x=((int)c->grab_start_x>>5)+c->grab_dx,z=((int)c->grab_start_z>>5)+c->grab_dz;
 TableItem*t=top_at(x,z);
 if(!t||t->x!=c->grab_x||t->z!=c->grab_z)return 0;
 if(((TableSession*)0x8080c480u)->role==2||footprint(t->item)<0||!furniture_tap_allowed(c,&t->item,t->angle)){
  grab_release(c,player,base);return 1;
 }
 if(is_music_player(t->item)){
  grab_release(c,player,base);
  c->menu_lock_x=pp[0];c->menu_lock_z=pp[2];c->menu_lock_yaw=*(u16*)((u8*)player+0x7e);
  music_open(c,&t->item,x,z,0);return 1;
 }
 if(is_tv(c,t->item)){
  t->flags^=4;
  furniture_sound(c,t->item,(t->flags&4)!=0);
  if(grab_tap_pose(c,player,base)){c->grab_step=4;c->grab_elapsed=0;}
  else grab_release(c,player,base);
  return 1;
 }
 if(FN(native_export(18),int(*)(int,int,int,int,int))(t->x,t->z,1,x,z)){
  if(grab_tap_pose(c,player,base)){c->grab_step=4;c->grab_elapsed=0;c->grab_moved=2;return 1;}
  FN(native_export(18),int(*)(int,int,int,int,int))(t->x,t->z,0,x,z);
 }else special_tap(c,t->item,x,z,pp[1]);
 grab_release(c,player,base);return 1;
}
static int tap_target(Cache*c,int query){
 return FN(native_export(18),int(*)(int,int,int,int,int))(c->grab_x,c->grab_z,query,
   ((int)c->grab_start_x>>5)+c->grab_dx,((int)c->grab_start_z>>5)+c->grab_dz);
}
__attribute__((section(".extra"))) int rotate_furniture(Cache **cp,void *player,u32 relbase){
 Cache*c=*cp;if(!c||!town()||relbase!=c->player_rel)return 0;
 if(WORD(player,0x2240)!=FN(0x800dcf58,u32(*)(void))())return 0;
 if((c->rest_phase==NATIVE_BED_ACTIVE||c->rest_phase==NATIVE_CHAIR_ACTIVE)&&c->rest_player==player){
  if(WORD(player,0x222c)!=0)return 1;
  c->rest_phase=0;c->rest_player=0;c->rest_tile=0;c->rest_roll_tile=0;c->rest_sound_pending=0;c->a_held=1;c->music_close_guard=6;
 }
 if(WORD(player,0x222c)>1){if(c->rest_player==player){c->rest_phase=0;c->rest_player=0;c->rest_tile=0;}if(c->grab_player==player){motion_stop(c);grab_hud(0);WORD(player,0x2274)&=~0x4000u;c->grab_pointer=0;c->grab_tile=0;c->grab_player=0;c->grab_sync=0;c->grab_step=0;c->a_held=0;}return 0;}
 /* executeFtrGrab/executeFtrHold both read _22FE[1], which is the
  * native calcPadInput confirmation-held byte (A or C). */
 int pressed=*(u8*)((u8*)player+0x22ff)!=0;
 void *field=outdoor_field();
 float *pp=(float*)((u8*)player+0x64);int px=((int)pp[0])>>5,pz=((int)pp[2])>>5;
 if(menu_player_tick(c,player,relbase))return 1;
 if(c->grab_tile && c->grab_player==player){
  u16 *tile=tile_at(field,c->grab_x,c->grab_z);
  if(tile!=c->grab_tile||!tile||*tile!=c->grab_id){grab_release(c,player,relbase);return 0;}
  if(c->grab_step==4){
   ++c->grab_elapsed;
   int stopped=mem(WORD(player,0x3c8))&&FN(0x802b0a08,int(*)(void*))((u8*)player+0x3c4);
   float frame=mem(WORD(player,0x3c8))?FN(0x802b0980,float(*)(void*))((u8*)player+0x3c4):frame_float(0);
   /* executeFtrGrab leaves on the update following startHold at frame 5;
    * it does not wait through the rest of the 16-frame grab clip. */
   if(c->grab_moved==4&&(frame>=frame_float(5)||stopped)){
    int x=c->grab_x,z=c->grab_z,q=c->grab_yaw>>14;
    int f=furniture_function(*tile),kind=f>=0x13&&f<=0x15?2:1;
    grab_release(c,player,relbase);
    rest_begin(c,player,relbase,tile,x,z,kind,q);return 1;
   }
   if(c->grab_moved==3 || c->grab_elapsed>=180 ||
      (c->grab_moved!=2&&c->grab_moved!=4&&(frame>=frame_float(5)||stopped))){grab_release(c,player,relbase);c->a_held=1;}
   else if(c->grab_moved==2&&(frame>=frame_float(5)||stopped)){
    tap_target(c,0);c->grab_moved=3;
   }
   return 1;
  }
  if(c->grab_pause>0&&!c->grab_step){--c->grab_pause;grab_animate(c,player,relbase,39,0);return 1;}
  if(!c->grab_step&&c->grab_frames<GRAB_CLIP_END){
   grab_contact_align(c,player,relbase);
   /* Native initFtrGrab always starts KAGU_HOLD1, regardless of side.
    * executeFtrGrab waits until frame 5 before the released-button action;
    * a completed clip promotes the grab to HOLD. startHold alone filters
    * activation, so a disallowed side still displays the touch pose. */
   if(c->grab_anim==39&&WORD(player,0x2220)==39&&mem(WORD(player,0x3c8))){
    if(FN(0x802b0a08,int(*)(void*))((u8*)player+0x3c4))c->grab_frames=GRAB_CLIP_END;
    else if(pressed||FN(0x802b0980,float(*)(void*))((u8*)player+0x3c4)<frame_float(5))return 1;
   }else if(pressed)++c->grab_frames;
   if(pressed&&c->grab_frames<GRAB_CLIP_END)return 1;
  }
  if(!pressed&&!c->grab_step){
   if(c->grab_frames<GRAB_CLIP_END&&!c->grab_moved&&tabletop_tap(c,player,pp,relbase))return 1;
   /* Native startHold filters activation, not the ability to grab/move. */
   if(c->grab_frames<GRAB_CLIP_END&&!c->grab_moved&&!furniture_tap_allowed(c,tile,angle_for(c,tile))){
    grab_release(c,player,relbase);return 1;
   }
   /* Native chairs/beds enter on a short tap (switch-changing), or on
    * sustained walking contact. Reuse the existing outdoor seat adapter
    * instead of routing a seat through the generic appliance switch. */
   if(c->grab_frames<GRAB_CLIP_END&&!c->grab_moved){
    int f=furniture_function(*tile),kind=f>=0x0d&&f<=0x12?1:f>=0x13&&f<=0x15?2:0;
    if(kind){
     if(grab_tap_pose(c,player,relbase)){c->grab_step=4;c->grab_elapsed=0;c->grab_moved=4;return 1;}
     grab_release(c,player,relbase);return 1;
    }
   }
   /* The storage adapter enters native chest states/menu. A generic actor
    * switch can acknowledge the touch without opening the player's menu. */
   if(c->grab_frames<GRAB_CLIP_END&&!c->grab_moved&&storage_kind(*tile)){
    int x=c->grab_x,z=c->grab_z;
    grab_release(c,player,relbase);
    c->menu_lock_x=pp[0];c->menu_lock_z=pp[2];c->menu_lock_yaw=*(u16*)((u8*)player+0x7e);
    storage_begin(c,player,relbase,tile,x,z);return 1;
   }
   if(c->grab_frames<GRAB_CLIP_END&&!c->grab_moved&&tap_target(c,1)){
    /* Native executeFtrGrab uses KAGU_HOLD1 and commits a short tap at frame 5.
     * Keep the player locked until this one-shot actually finishes. */
    if(grab_tap_pose(c,player,relbase)){c->grab_step=4;c->grab_elapsed=0;c->grab_moved=2;return 1;}
    tap_target(c,0);
    grab_release(c,player,relbase);return 1;
   }
   if(c->grab_frames<GRAB_CLIP_END&&!c->grab_moved&&furniture_function(*tile)==HNW_FUNC){
    FurnitureState*st=state_find(c->grab_x,c->grab_z,*tile,1);
    HNW_DIAG[0]=0x484e5735u;HNW_DIAG[1]++;HNW_DIAG[2]=*tile;
    if(st){Rotation*r=rotation_for(c,tile,0);st->angle^=8;if(r)r->angle=st->angle;HNW_DIAG[3]=st->angle;}else HNW_DIAG[4]++;
    /* Use the existing native furniture interaction pose and finish it before
     * releasing the player, as the television switch path already does. */
    if(st&&grab_tap_pose(c,player,relbase)){c->grab_step=4;c->grab_elapsed=0;return 1;}
    grab_release(c,player,relbase);return 1;
   }
   if(c->grab_frames<GRAB_CLIP_END&&!c->grab_moved&&special_tap(c,*tile,c->grab_x,c->grab_z,pp[1])){grab_release(c,player,relbase);return 1;}
   int music_tap=c->grab_frames<GRAB_CLIP_END&&!c->grab_moved&&is_music_player(*tile);
   int tv_tap=c->grab_frames<GRAB_CLIP_END&&!c->grab_moved&&is_tv(c,*tile);
   if(c->grab_frames<GRAB_CLIP_END&&!c->grab_moved&&(tv_tap||(rotation_for(c,tile,0)&& (rotation_for(c,tile,0)->angle&4)))){
    Rotation*r=rotation_for(c,tile,1);if(r){int i=(int)(r-c->rotations);r->angle^=4;FurnitureState *st=state_find(c->grab_x,c->grab_z,*tile,1);if(st)st->angle=r->angle;c->tv_coords[i][0]=c->grab_x;c->tv_coords[i][1]=c->grab_z;c->tv_y[i]=pp[1];furniture_sound(c,*tile,(r->angle&4)!=0);}
   }
   if(tv_tap&&grab_tap_pose(c,player,relbase)){c->grab_step=4;c->grab_elapsed=0;return 1;}
   /* Native function categories select animation playback policy; keep switch
    * state separate per placed item, even when the model is shared. */
   if(!tv_tap&&!music_tap&&c->grab_frames<GRAB_CLIP_END&&!c->grab_moved){
    int func=furniture_function(*tile);const u16*row=furniture_sound_row(*tile);
    if(func>=3&&func<=12){
     FurnitureState*st=state_find(c->grab_x,c->grab_z,*tile,1);
     if(st){st->angle^=8;Rotation*r=rotation_for(c,tile,0);if(r)r->angle=st->angle;if(row)furniture_sound(c,*tile,(st->angle&8)!=0);}
    }else if((func<0x0d||func>0x1a)&&row&&row[0]&&!(row[2]&0xfffc)&&!row[3]){
     Rotation*r=rotation_for(c,tile,1);if(r){int on=!(r->angle&8);if(row[1])r->angle^=8;else on=1;furniture_sound(c,*tile,on);}
    }
   }
   int mx=c->grab_x,mz=c->grab_z;
   grab_release(c,player,relbase);
   if(music_tap){c->menu_lock_x=pp[0];c->menu_lock_z=pp[2];c->menu_lock_yaw=*(u16*)((u8*)player+0x7e);
    music_open(c,tile,mx,mz,0);
   }
   return 1;
  }
  if(pressed&&c->grab_frames<100000)c->grab_frames++;
  if(!rotation_for(c,tile,1)){grab_release(c,player,relbase);c->a_held=1;return 1;}
  /* Transition directly to HOLD; partial-contact alignment runs during
   * the native one-shot above, never as a separate timed sequence. */
  if(c->grab_frames==GRAB_CLIP_END+1){
   c->grab_anim=-1;
   grab_animate(c,player,relbase,39,0);return 1;
  }

  WORD(player,0x88)=0;WORD(player,0x21bc)=0;
  *(u16*)((u8*)player+0x7e)=c->grab_yaw;
  /* Use the logical hold position for destination checks, not the rendered root. */
 px=((int)c->grab_hold_x)>>5;pz=((int)c->grab_hold_z)>>5;
 int dir=pressed?FN(relbase+0x2cf14,int(*)(void*))(player):4;
  /* The native town task does not replicate a custom grid move. Keep
   * occupied supports fixed while the session owns the foreground. */
  if(!c->grab_step&&dir<4&&((TableSession*)0x8080c480u)->role&&FN(native_export(68),int(*)(int,int))(c->grab_x,c->grab_z))dir=4;
  if(dir>=4)c->grab_blocked=0;
 if(c->grab_step==3){ /* Blocked preparation: no field or position changes. */
  if(++c->grab_elapsed==11)FN(0x8000f828,void(*)(int))(0x173f);
  if(c->grab_elapsed>=12){c->grab_step=0;grab_animate(c,player,relbase,39,0);if(!pressed)grab_release(c,player,relbase);}
  return 1;
 }
 if(c->grab_step==2){ /* Native push/pull start pose; no object motion before frame 11. */
   if(!pressed || dir!=c->grab_pending_dir){c->grab_step=0;grab_animate(c,player,relbase,39,0);return 1;}
   ++c->grab_elapsed;
   if(c->grab_elapsed>=11){
    int d=c->grab_pending_dir;
    if(grab_animate(c,player,relbase,d==0?43:41,1)){
     /* fanm_c::isStop compares the live frame with mFrameMax - 1.
      * Use the selected push/pull clip length when it is available. */
     float frames=*(float*)((u8*)player+0x3c4+0x28);
     if(frames>=frame_float(8)&&frames<=frame_float(240))c->grab_duration=(int)frames-1;
     c->grab_step=1;c->grab_elapsed=0;c->grab_root_progress=frame_float(0);motion_start(c,pp[1],d);
    }
    else {c->grab_step=0;grab_animate(c,player,relbase,39,0);}
   }
   return 1;
  }
  if(c->grab_step==1){
   ++c->grab_elapsed;
   /* Keep world origin fixed during translation. Outdoor model root already moves.
    * Native timingB writes field-space root at mMdlCallback + 4 (0x60c).
    * Never add root displacement to the actor a second time. */
   int translation=!(c->grab_direction&1);
   int anim_busy=0;
   if(WORD(player,0x2220)==(u32)c->grab_anim && mem(WORD(player,0x3c8)))
    anim_busy=!FN(0x802b0a08,int(*)(void*))((u8*)player+0x3c4);
   if(!translation){
    advance_turn(c);
    /* The forward branch only changes fanm playback mode. The reverse
     * branch enters indoor HOLD, so finish it through the outdoor adapter. */
    if(WORD(player,0x2220)==(u32)c->grab_anim&&mem(WORD(player,0x3c8))&&
       *((u8*)player+0x3f8)==1&&!anim_busy&&WORD(relbase,0xc90c)==0x9421fff0u&&
       WORD(relbase,0xc934)==0x881f03f8u&&WORD(relbase,0xca74)==0x981f03f8u){
     FN(relbase+0xc90c,void(*)(void*))(player);anim_busy=1;
    }
   }else{
    float *root=(float*)((u8*)player+0x60c);
    float last=c->grab_root_progress;
    float observed=root_progress(root[0],root[2],c->grab_start_x,c->grab_start_z,c->grab_end_x,c->grab_end_z,last);
    c->grab_root_progress=translation_progress(observed,last,c->grab_elapsed,c->grab_duration);
   }
   motion_update(c,pp[1]);
   if(c->grab_elapsed>=c->grab_duration){
    if(step_finished(c->grab_elapsed,c->grab_duration,anim_busy,0)){
     int d=c->grab_direction;
     if(d==0||d==2){
      int dx=c->grab_dx,dz=c->grab_dz;if(d==2){dx=-dx;dz=-dz;}
      int tx=c->grab_target_x,tz=c->grab_target_z;u16 *p=tile_at(field,tx,tz);
      int ok=p&&(*p==0xfff1||p==tile)&&move_grab(c,field,dx,dz,tx,tz);
      set_grab_pos(c,player,frame_float(ok?1:0));c->grab_commit=1;if(ok)c->grab_moved=1;
     }else if(commit_turn(c,field,d,px,pz)){c->grab_moved=1;}
     if(translation)motion_stop(c);c->grab_step=0;c->grab_pause=translation?12:0;
     /* Drop the translated one-shot pose without a long blend at commit. */
     if(!(d&1)&&FN(0x800b63ec,u32(*)(int))(39)){
      FN(relbase+0x24668,int(*)(void*,int,int,int,float,float,float,float))(player,39,0,0,frame_float(0),frame_float(0),frame_float(1),frame_float(16));c->grab_anim=39;
     }
     /* Native movement returns to HOLD before processing release. */
     grab_animate(c,player,relbase,39,0);
    }
   }
   return 1;
  }
  if(turn_allowed(&c->grab_turn_lock,&c->grab_neutral,dir,dir>=4,0)){
   int ok;
   if(dir==0||dir==2){int dx=c->grab_dx,dz=c->grab_dz;if(dir==2){dx=-dx;dz=-dz;}
    int tx=px+dx,tz=pz+dz;u16 *p=tile_at(field,tx,tz);
    u16 *other=resolve_anchor(c,field,tx,tz,0);
    ok=p&&(*p==0xfff1||p==tile)&&(!other||other==tile)&&can_move_grab(c,field,dx,dz,tx,tz);
    if(ok&&!other)ok=FN(0x8008cee4,int(*)(void*,int,int))(field,tx,tz);
    c->grab_target_x=tx;c->grab_target_z=tz;
    c->grab_start_x=c->grab_hold_x;c->grab_start_z=c->grab_hold_z;c->grab_end_x=c->grab_hold_x;c->grab_end_z=c->grab_hold_z;
    float step=frame_float(32);if(dx>0)c->grab_end_x+=step;if(dx<0)c->grab_end_x-=step;
    if(dz>0)c->grab_end_z+=step;if(dz<0)c->grab_end_z-=step;
   }else ok=can_rotate_grab(c,field,dir,px,pz);
   int anim=dir==0?42:dir==2?40:dir==1?45:44;
   if(ok&&grab_animate(c,player,relbase,anim,1)){
    c->grab_direction=dir;c->grab_pending_dir=dir;c->grab_step=(dir&1)?1:2;c->grab_elapsed=0;c->grab_duration=48;
    if(c->grab_step==1){
     begin_turn(c);advance_turn(c);motion_start(c,pp[1],dir);
    }
   }else if(!ok&&(dir&1)){
    FN(0x8000f828,void(*)(int))(0x173f);
   }else if(!ok){
    /* A blocked action plays its native preparation pose once, never moves a tile. */
    if(!c->grab_blocked){c->grab_blocked=1;if(grab_animate(c,player,relbase,anim,1)){c->grab_step=3;c->grab_elapsed=0;}}
   }else grab_animate(c,player,relbase,39,0);
  }else grab_animate(c,player,relbase,39,0);
  return 1;
 }
 if(c->music_menu_active||c->music_close_guard)return 0;
 if(!a_pressed())c->a_held=0;
 int confirm=furniture_start_confirm(c,player,relbase);
 if(!confirm||c->a_held)return walk_rest(c,player,relbase,field);
 void *tools=(void*)WORD(player,0xc34);if(!tools||FN(0x800ba888,int(*)(void*))(tools)!=0)return 0;
 int a[2];u16*tile=grab_target(c,player,confirm>=2,field,a);if(!tile||furniture_walk_on(*tile))return 0;
 if(confirm==2&&c->pointer_previous_tile!=tile)return 0;
 c->rest_contact_frames=0;c->grab_pointer=confirm>=2;
 /* The native TYPE_PLAYER hit sets POINTER only in room scenes. Restore
  * that flag for an accepted outdoor grab; initFtrGrab sets POINTER_FTR. */
 if(c->grab_pointer)WORD(player,0x2274)|=0x4002u;
 /* Tap handlers do not require a rotation record. Hold allocates later. */
 c->grab_player=player;c->grab_tile=tile;c->grab_id=*tile;c->grab_x=a[0];c->grab_z=a[1];c->grab_frames=1;c->grab_step=0;c->grab_moved=0;c->grab_anim=-1;c->grab_turn_lock=0;c->grab_neutral=0;c->a_held=1;
 c->grab_yaw=*(u16*)((u8*)player+0x7e);int q=((c->grab_yaw+0x2000u)>>14)&3;
 c->grab_yaw=(u16)(q<<14);c->grab_dx=q==1?1:q==3?-1:0;c->grab_dz=q==0?1:q==2?-1:0;
 c->grab_start_x=c->grab_hold_x=pp[0];c->grab_start_z=c->grab_hold_z=pp[2];
 /* Keep the contact position for a centered grab. Only a partial side
  * contact uses the adjacent tile center; large furniture uses the touched
  * tile rather than the middle of its entire footprint. */
 c->grab_align_x=pp[0];c->grab_align_z=pp[2];
 if(!face_centerline(pp[0],pp[2],px,pz,c->grab_dx,c->grab_dz)){
  if(c->grab_dx)c->grab_align_z=frame_float(pz*32+16);
  else c->grab_align_x=frame_float(px*32+16);
 }
 c->grab_sync=1;c->grab_pause=0;c->grab_commit=0;c->grab_blocked=0;
 grab_hud(1);
 if(WORD(player,0x222c)==1)FN(relbase+0x23de4,void(*)(void*,int))(player,0);
 /* Native initFtrGrab plays the touch pose before startHold checks side. */
 if(grab_tap_pose(c,player,relbase))grab_contact_align(c,player,relbase);
 WORD(player,0x88)=0;WORD(player,0x21bc)=0;
 return 1;
}
/* Locate the screen material from the actual MDL0 dictionary. Name and
 * material bounds are checked against the loaded archive. No game data is bundled. */
