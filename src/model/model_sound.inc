/* Called by native idle/walk dispatch before the usual input processing.
 * A/C hold uses native button state, and the native facing-relative stick
 * classifier decides push/pull/rotate. No indoor actor handles are fabricated. */
/* Source-derived furniture categories; no indoor actor or hold-list calls. */
static int furniture_function(u16 id){
 u16 item=id&0xfffc;u8*b=FN(0x800c27e0,u8*(*)(void*,u16*))(FN(0x800c24cc,void*(*)(void))(),&item);
 if(FN(0x800a658c,int(*)(void*))(&item)==12)return HNW_FUNC;
 if(!b)return 0;
 if(!outdoor_display_kind(b[0x166]))return 0;
 return b[0x171];
}
#include "furniture_handlers.h"
static int storage_kind(u16 id){int f=furniture_function(id);return f>=0x16&&f<=0x1a;}
static const u16* furniture_sound_row(u16 id){
 u16 item=id&0xfffc;u8*b=FN(0x800c27e0,u8*(*)(void*,u16*))(FN(0x800c24cc,void*(*)(void))(),&item);
 if(!b||b[0x166]!=3||b[0x173]>=152)return 0;
 return (const u16*)0x8047f100u+b[0x173]*4;
}
static u32 furniture_sound_id(u16 id,int on){const u16*row=furniture_sound_row(id);return row?row[on?0:1]:0;}
/* Seats retain the established player adapter, so no native actor prepares
 * their sound files. Use BITM and the selective RSAR loader, not movement
 * group 145 (which does not contain the froggy chair's sit/stand sounds). */
static int seat_audio_prepare(u16 id){
 u16 item=id&0xfffc;u8*b=FN(0x800c27e0,u8*(*)(void*,u16*))(FN(0x800c24cc,void*(*)(void))(),&item);
 if(!b||b[0x166]!=3||b[0x171]<0x0d||b[0x171]>0x12||b[0x173]>=152)return 0;
 return FN(native_export(36),int(*)(u32))((b[0x171]<<24)|(b[0x173]<<16)|(b[0x172]));
}
static int furniture_sound(Cache*c,u16 id,int on){
 u32 se=furniture_sound_id(id,on);if(!se)return 1;
 if(!FN(0x801cfca4,int(*)(u32,u32))(0x805641e0,se)){
  int func=furniture_function(id);
  if(func>=0x0d&&func<=0x12){if(!seat_audio_prepare(id))return 0;}
  else {if(motion_busy(c))return 0;
   c->motion_audio_attempt=0;if(!motion_audio_prepare(c,se))return 0;}
 }
 FN(0x8000f828,void(*)(int))(se);
 return 1;
}
static void seat_audio_cue(Cache*c,u16 id){
 if(c->rest_sound_pending&&furniture_sound(c,id,c->rest_sound_pending==1))c->rest_sound_pending=0;
}
static u8 *furniture_bitm(u16 id){u16 item=id&0xfffc;return FN(0x800c27e0,u8*(*)(void*,u16*))(FN(0x800c24cc,void*(*)(void))(),&item);}
static void special_audio_stop(Cache*c,int type){
 if(type==FBE_INSTRUMENT&&c->inst_live){FN(0x800111d0,void(*)(void*))(c->instrument);FN(0x80011130,void(*)(void*,int))(c->instrument,0);c->inst_live=0;}
 if(type==FBE_MUSIC_BOX&&c->box_live){FN(0x80011204,void(*)(void*,int))(c->box_sound,0);c->box_live=0;}
}
static int special_tap(Cache*c,u16 id,int x,int z,float y){
 int type=furniture_behavior(furniture_function(id),furniture_sound_row(id)==(const u16*)0x8047f460u);
 if(type==FBE_INSTRUMENT){
  u8*b=furniture_bitm(id);if(!b||b[0x172]>=20)return 1;
  special_audio_stop(c,type);FN(0x80011100,void(*)(void*))(c->instrument);
  FN(0x80011188,void(*)(void*,int))(c->instrument,b[0x172]);
  float pos[3]={frame_float(x*32+16),y,frame_float(z*32+16)};
  FN(0x8001118c,void(*)(void*,float*))(c->instrument,pos);
  FN(0x800111cc,void(*)(void*))(c->instrument);
  c->inst_id=id;c->inst_x=x;c->inst_z=z;c->inst_live=1;return 1;
 }
 if(type==FBE_MUSIC_BOX){
  FurnitureState*st=state_find(x,z,id,1);if(!st)return 1;st->angle^=8;
  if(c->box_live&&c->box_x==x&&c->box_z==z&&c->box_id==id){
   if(st->angle&8)FN(0x800112b4,void(*)(void*))(c->box_sound);else FN(0x800112b8,void(*)(void*))(c->box_sound);
  }else if(st->angle&8){
   special_audio_stop(c,type);FN(0x800111d4,void(*)(void*))(c->box_sound);
   FN(0x8001125c,void(*)(void*,int,int))(c->box_sound,108,0);
   float pos[3]={frame_float(x*32+16),y,frame_float(z*32+16)};
   FN(0x80011264,void(*)(void*,float*,float))(c->box_sound,pos,frame_float(0));
   FN(0x800112b4,void(*)(void*))(c->box_sound);
   c->box_id=id;c->box_x=x;c->box_z=z;c->box_live=1;
  }
  return 1;
 }
 return 0;
}
static void special_audio_tick(Cache*c,void*field,float*pp){
 if(c->inst_live){u16*t=tile_at(field,c->inst_x,c->inst_z);
  if(!pp||!t||*t!=c->inst_id||!*((u8*)c->instrument+0x38))special_audio_stop(c,FBE_INSTRUMENT);
  else {float pos[3]={frame_float(c->inst_x*32+16),pp[1],frame_float(c->inst_z*32+16)};FN(0x8001118c,void(*)(void*,float*))(c->instrument,pos);}
 }
 if(c->box_live){u16*t=tile_at(field,c->box_x,c->box_z);FurnitureState*st=t&&*t==c->box_id?state_find(c->box_x,c->box_z,*t,0):0;
  float x=frame_float(c->box_x*32+16),z=frame_float(c->box_z*32+16);
  if(!pp||!st||(x-pp[0])*(x-pp[0])+(z-pp[2])*(z-pp[2])>frame_float(224*224))special_audio_stop(c,FBE_MUSIC_BOX);
  else {float pos[3]={x,pp[1],z};FN(0x80011264,void(*)(void*,float*,float))(c->box_sound,pos,frame_float(c->anim_frame[st-STATES]));}
 }
}
