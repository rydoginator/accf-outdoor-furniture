static u8 *tv_material(u32 model,u32 res);
/* FG_DRAW module 112. Its draw call returns
 * to text+0x1b6c; the factory wrapper loads sManager at 0x2b54/0x2b6c.
 * Use the native active list, including hidden/camera-culled entries. */
static int id_index(const u16 *ids,int n,u16 id){for(int i=0;i<n;i++)if(ids[i]==id)return i;return -1;}
static u32 fg_manager_from_lr(u32 lr){
 if(!mem(lr)||lr<0x80004000u+0x1b6c)return 0;
 u32 base=lr-0x1b6c;
 if(!mem(base+0x2b70)||WORD(base,0x26c8)!=0x9421ff80u||WORD(base,0x296c)!=0x9421ffe0u||WORD(base,0x2b70)!=0x4bfff845u)return 0;
 u32 hi=WORD(base,0x2b54),lo=WORD(base,0x2b6c);
 if((hi&0xffff0000u)!=0x3c600000u||(lo&0xffff0000u)!=0x38630000u)return 0;
 u32 m=(hi<<16)+(s32)(short)lo;
 return mem(m)&&mem(m+0x63b)&&!(m&3)?m:0;
}
/* Native List_GetNext, imported by FG_DRAW at text+0x2994 and +0x29a8.
 * Refuse eviction on inconsistent list, invalid pointer, or unknown field. */
static int active_ids(Cache*c,void*field,u16*ids,int *n,void*required){
 *n=0;if(!c||!c->fg_manager||!field)return 0;
 u32 list=c->fg_manager+0x10;
 if(!mem(list)||!mem(list+11)||*(u16*)(list+10)!=0)return 0;
 unsigned count=*(u16*)(list+8);if(count>FG_ACTIVE_MAX)return 0;
 u32 scores[FG_ACTIVE_MAX];
 void *e=0;int found=!required;
 for(unsigned k=0;k<count;k++){
  e=FN(0x8022a3f0,void*(*)(void*,void*))((void*)list,e);
  if(!mem((u32)e)||!mem((u32)e+0x87)||((u32)e&3))return 0;
  if(e==required)found=1;
  u16 id=*(u16*)((u8*)e+0x4a);
  if(id<0x9000||id>0xcfff||(id&3)!=3||footprint(id)<0)continue;
  if(!FN(native_export(32),int(*)(void*))(e))continue;
  id&=0xfffc;u32 score=FN(native_export(41),u32(*)(void*))(e);
  int at=id_index(ids,*n,id);
  if(at<0){if(*n>=FG_ACTIVE_MAX)return 0;at=(*n)++;ids[at]=id;scores[at]=score;}
  else if(score>=scores[at])continue;
  else scores[at]=score;
  while(at>0&&(scores[at]<scores[at-1]||(scores[at]==scores[at-1]&&ids[at]<ids[at-1]))){
   u32 old=scores[at-1];scores[at-1]=scores[at];scores[at]=old;
   u16 other=ids[at-1];ids[at-1]=ids[at];ids[at]=other;--at;
  }
 }
 if(FN(0x8022a3f0,void*(*)(void*,void*))((void*)list,e))return 0;
 return found;
}
/* The first 64 records remain a compatibility sample. The complete list,
 * count and peak are exposed separately, including unrestricted slots. */
#define SLOT_DIAG ((volatile u32*)0x807ffe80u)
_Static_assert(0x807ffe40u+12*4<=0x807ffe80u,"slot/rest diagnostics overlap");
_Static_assert(0x807ffe80u+6*4<=0x807fff00u,"slot diagnostics bounds");
_Static_assert(__builtin_offsetof(FurnitureSlot,next)==144,"slot diagnostic link offset");
_Static_assert(sizeof(FurnitureSlot)==160,"slot diagnostic node size");
static FurnitureSlot *slot_find(Cache*c,u16 id){
 if(c)for(FurnitureSlot*f=c->furniture;f;f=f->next)if(f->slot.id==id)return f;
 return 0;
}
static void slot_diag(Cache*c){
 MODEL_DIAG[0]=0x4f463235u;MODEL_DIAG[1]=(u32)c;MODEL_DIAG[3]=FURNITURE_SLOT_LIMIT;
 SLOT_DIAG[0]=0x46534c54u;SLOT_DIAG[1]=c?(u32)c->furniture:0;
 SLOT_DIAG[2]=c?c->furniture_count:0;SLOT_DIAG[3]=c?c->furniture_peak:0;
 SLOT_DIAG[4]=sizeof(FurnitureSlot);SLOT_DIAG[5]=FURNITURE_SLOT_LIMIT;
 FurnitureSlot*f=c?c->furniture:0;
 for(int i=0;i<DIAG_N;i++){
  MODEL_DIAG[16+i*5]=f?f->slot.id:0;MODEL_DIAG[17+i*5]=f?f->slot.status:0;
  MODEL_DIAG[18+i*5]=f?f->slot.model:0;MODEL_DIAG[19+i*5]=f?f->resource_bytes:0;
  MODEL_DIAG[20+i*5]=f?f->animation_flags:0;if(f)f=f->next;
 }
}
static int slot_can_allocate(Cache*c,u32 total,u32 largest){
 (void)c;
 /* Native loader's resource size is unknown until load completes. Preserve
  * its existing conservative preflight, plus node and allocator overhead. */
 return total>=MIN_HEAP_FREE+NEW_MODEL_BUDGET+sizeof(FurnitureSlot)+64 &&
        largest>=MIN_HEAP_FREE+NEW_MODEL_BUDGET+sizeof(FurnitureSlot)+64;
}
static FurnitureSlot *slot_allocate(Cache*c,u16 id,u32 heap){
 /* Loader objects stay at the allocation base because native I/O retains them. */
 u32 total=0,largest=0;
 if(!heap_stats(heap,&total,&largest)||!slot_can_allocate(c,total,largest))return 0;
 FurnitureSlot*f=FN(0x8043fea4,FurnitureSlot*(*)(u32,u32,int))(sizeof(FurnitureSlot),heap,32);
 if(!f)return 0;
 FN(0x800c3b40,void(*)(void*))(&f->slot);
 f->slot.id=id;f->slot.status=0;f->slot.model=0;
 f->chr.obj=0;f->chr.res=0;f->chr.frames=0;f->chr.attempted=0;
 f->loop_chr.obj=0;f->loop_chr.res=0;f->loop_chr.frames=0;f->loop_chr.attempted=0;
 f->resource_bytes=0;f->animation_flags=0;f->display=0;
 f->next=c->furniture;c->furniture=f;
 if(++c->furniture_count>c->furniture_peak)c->furniture_peak=c->furniture_count;
 slot_diag(c);return f;
}
static void chr_release(Cache*c,FurnitureSlot*f){
 ChrSlot*slots[2]={&f->loop_chr,&f->chr};
 for(int i=0;i<2;i++){
  ChrSlot*a=slots[i];
  if(a->obj){
   FN(0x80241d2c,void(*)(void*,int))((void*)a->obj,0);
   FN(0x803a447c,void(*)(void*,void*))(c->anim_allocator,(void*)a->obj);
  }
  a->obj=0;a->res=0;a->frames=0;a->attempted=0;
 }
}
static int slot_unload(Cache*c,FurnitureSlot**link){
 /* Dispose animation bindings and native loaders before freeing the cache node. */
 FurnitureSlot*f=*link;
 chr_release(c,f);
 if(f->display&&!FN(0x800c43b8,int(*)(void*))(&f->display->design))return 0;
 if(!FN(0x800c43b8,int(*)(void*))(&f->slot))return 0;
 if(f->display){if(f->display->archive)FN(0x8043fed0,void(*)(void*))((void*)f->display->archive);FN(0x8043fed0,void(*)(void*))(f->display);}
 *link=f->next;--c->furniture_count;
 FN(0x8043fed0,void(*)(void*))(f);
 return 1;
}
static int cache_evict(Cache*c,const u16*ids,int n){
 if(!c)return 0;
 int freed=0;
 FurnitureSlot**link=&c->furniture;
 while(*link){
  FurnitureSlot*f=*link;
  int pinned=(c->grab_tile && (c->grab_id&0xfffc)==f->slot.id) ||
      (c->rest_phase && (c->rest_id&0xfffc)==f->slot.id) ||
      (c->rest_phase==NATIVE_BED_ACTIVE && c->rest_roll_tile && (c->rest_roll_id&0xfffc)==f->slot.id) ||
      (c->music_menu_active && (c->music_menu_item&0xfffc)==f->slot.id);
  if(!pinned&&id_index(ids,n,f->slot.id)<0&&slot_unload(c,link)){MODEL_DIAG[13]++;freed++;}
  else link=&f->next;
 }
 if(freed)slot_diag(c);
 return freed;
}
/* Under actual allocation pressure, visible edge resources must also yield to
 * a more central request. Shared IDs use their best visible instance score. */
static int cache_evict_lower(Cache*c,const u16*ids,int n,u16 item){
 int rank=id_index(ids,n,item);if(!c||rank<0)return 0;
 for(int i=n-1;i>rank;--i){
  FurnitureSlot**link=&c->furniture;while(*link&&(*link)->slot.id!=ids[i])link=&(*link)->next;
  if(!*link)continue;
  u16 id=ids[i];
  if((c->grab_tile&&(c->grab_id&0xfffc)==id)||(c->rest_phase&&(c->rest_id&0xfffc)==id)||
     (c->rest_phase==NATIVE_BED_ACTIVE&&c->rest_roll_tile&&(c->rest_roll_id&0xfffc)==id)||
     (c->music_menu_active&&(c->music_menu_item&0xfffc)==id))continue;
  if(!FN(native_export(42),int(*)(u32,u32))(id,0))continue;
  if(slot_unload(c,link)){FN(native_export(42),int(*)(u32,u32))(id,1);slot_diag(c);return 1;}
 }
 return 0;
}
/* A failed model request previously retried a complete native active-list
 * traversal and eviction on every draw. Keep the native asynchronous loader
 * and memory thresholds, but schedule pressure recovery across town ticks. */
static unsigned retry_index(u16 item){return ((item>>2)^(item>>8))&63u;}
static int streaming_deferred(Cache*c,u16 item){
 unsigned k=retry_index(item);
 if(c->pressure_tick==c->anim_tick+1u)return 1;
 if(c->retry[k].item!=item)return 0;
 if(c->anim_tick-c->retry[k].tick<8u)return 1;
 c->retry[k].item=0;return 0;
}
static void streaming_failed(Cache*c,u16 item){
 unsigned k=retry_index(item);
 c->retry[k].tick=c->anim_tick;c->retry[k].item=item;
}
static FurnitureSlot *streaming_slot(Cache*c,u16 item,u32 heap,void*field,void*entry,int town_scene){
 if(town_scene&&streaming_deferred(c,item))return 0;
 /* The periodic maintenance already reclaims invisible resources. Avoid a
  * sorted foreground scan for each successful allocation in town. */
 FurnitureSlot*f=town_scene?slot_allocate(c,item,heap):0;
 if(f)return f;
 if(town_scene)c->pressure_tick=c->anim_tick+1u;
 u16 ids[FG_ACTIVE_MAX+1];int n=0;
 int ok=active_ids(c,field,ids,&n,entry);MODEL_DIAG[15]=ok;
 if(ok){cache_evict(c,ids,n);f=slot_allocate(c,item,heap);}
 else if(!town_scene)f=slot_allocate(c,item,heap);
 /* Reclaim lower-priority visible resources gradually under pressure.
  * Never bypass the native loader's busy or interaction pin checks. */
 unsigned budget=2;
 while(!f&&ok&&(!town_scene||budget)&&cache_evict_lower(c,ids,n,item)){
  if(town_scene)--budget;
  f=slot_allocate(c,item,heap);
 }
 if(!f){
  if(town_scene)streaming_failed(c,item);
  MODEL_DIAG[4]++;MODEL_DIAG[5]=item;diag_heap(heap);
 }
 return f;
}
/* Check actual placement memory before committing the inventory transaction.
 * The renderer also handles subsequent loader allocation failures. */
static int cache_can_place(Cache*c,void*field,u16 item,int px,int pz){
 /* Reserve heap for a new logical instance even when its model is already cached. */
 (void)px;(void)pz;
 if(!field||!mem((u32)field))return 0;
 u32 heap=field_heap(),total=0,largest=0;
 FurnitureSlot *existing=slot_find(c,item&0xfffc);
 /* Even shared/identical furniture must not bypass the low-memory check. */
 u32 required=128u; /* aligned logical instance plus allocator overhead */
 if(!existing)required+=NEW_MODEL_BUDGET+sizeof(FurnitureSlot)+64;
 if(!c)required+=sizeof(Cache)+32;
 if(!heap_stats(heap,&total,&largest)||!furniture_memory_safe(total,largest,required))return 0;
 if(existing||!c)return 1;
 return slot_allocate(c,item&0xfffc,heap)!=0;
}
static int is_tv(Cache *c,u16 id){
 u16 plain=id&0xfffc;
 u8 *bitm=FN(0x800c27e0,u8*(*)(void*,u16*))(FN(0x800c24cc,void*(*)(void))(),&plain);
 if(bitm&&(bitm[0x171]==0x21||bitm[0x171]==0x22))return 1;
 id &= 0xfffc;
 FurnitureSlot*f=slot_find(c,id);if(f&&f->slot.model&&tv_material(f->slot.model,WORD(&f->slot,0x10)))return 1;
 return 0;
}
