static void hnw_release(HnwVoice*v){
 if(v->active){FN(0x800110f0,void(*)(void*))(v->obj);FN(0x8001104c,void(*)(void*,int))(v->obj,0);v->active=0;}
}
static void hnw_tick(Cache*c,void*field,float*pp){
 for(int i=0;i<HNW_MAX;i++){
  HnwVoice*v=c->hnw+i;if(!v->active)continue;
  u16*t=tile_at(field,v->x,v->z);FurnitureState*st=t&&*t==v->id?state_find(v->x,v->z,v->id,0):0;
  float dx=pp?frame_float(v->x*32+16)-pp[0]:frame_float(999),dz=pp?frame_float(v->z*32+16)-pp[2]:frame_float(999);
  if(!st||!(st->angle&8)||dx*dx+dz*dz>frame_float(224*224)){hnw_release(v);continue;}
  float pos[3]={frame_float(v->x*32+16),pp[1],frame_float(v->z*32+16)};
  v->phase=FN(0x800110ac,float(*)(void*,float*))(v->obj,pos);
 }
 if(!pp)return;
 for(int j=0;j<STATE_COUNT;j++){
  FurnitureState*st=STATES+j;if(!st->id||!(st->angle&8)||furniture_function(st->id)!=HNW_FUNC||FN(native_export(27),int(*)(int,int))(st->x,st->z))continue;
  u16*t=tile_at(field,st->x,st->z);if(!t||*t!=st->id)continue;
  float dx=frame_float(st->x*32+16)-pp[0],dz=frame_float(st->z*32+16)-pp[2];if(dx*dx+dz*dz>frame_float(192*192))continue;
  HnwVoice*v=0;int found=0;for(int i=0;i<HNW_MAX;i++){HnwVoice*a=c->hnw+i;if(a->active&&a->x==st->x&&a->z==st->z){found=1;break;}if(!a->active&&!v)v=a;}
  if(found||!v)continue;
  u16 item=st->id&0xfffc;int kind=FN(0x800c303c,int(*)(void*,u16*))(FN(0x800c2b34,void*(*)(void))(),&item);
  if(kind<0||kind>126)continue;
  /* All 127 sequences reference group 0x9f in the RSAR INFO file table.
   * The native stage heap holds group allocations.
   * Only request if loader idle and there is room for the 0x166340
   * byte group data plus at least 512 KiB for bookkeeping/headroom. */
  if(!FN(0x801cfca4,int(*)(u32,u32))(0x805641e0,0x1ab9+kind)){
   u32 mgr=0x805641e0,stageheap=mgr+0x2cc;
   if(WORD(mgr,0x37c)==0&&mem(WORD(stageheap,0))){
    u32 free=FN(0x80262cd0,u32(*)(void*))((void*)stageheap);HNW_DIAG[5]=free;
    if(c->anim_tick>=c->hnw_request&&free>=0x166340u+MIN_HEAP_FREE){
     c->hnw_request=c->anim_tick+120;HNW_DIAG[6]++;
     FN(0x801cff74,int(*)(u32,u32))(mgr,0x9f);
    }
   }
   continue;
  }
  FN(0x8001101c,void(*)(void*))(v->obj);
  FN(0x800110a4,void(*)(void*,u32,int))(v->obj,kind,-1);
  FN(0x800110ec,void(*)(void*))(v->obj);
  v->id=st->id;v->x=st->x;v->z=st->z;v->phase=frame_float(0);v->active=1;HNW_DIAG[7]++;
 }
}
