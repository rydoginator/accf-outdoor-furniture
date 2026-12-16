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
  if(id<0x9000||id>0xcfff||(id&3)!=3||footprint(id)<0||(*(u8*)((u8*)e+0x44)&1))continue;
  u16 plain=id&0xfffc;
  if(!outdoor_display_kind(FN(0x800a658c,int(*)(void*))(&plain)))continue;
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
_Static_assert(sizeof(FurnitureSlot)==200,"slot diagnostic node size");
static FurnitureSlot *slot_find(Cache*c,u16 id){
 if(!c)return 0;
 unsigned k=((id>>2)^(id>>8))&63u;
 FurnitureSlot*f=c->slot_index[k];if(f&&f->slot.id==id)return f;
 for(f=c->furniture;f;f=f->next)if(f->slot.id==id){c->slot_index[k]=f;return f;}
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
/* The model heap is an ordinary native ExpHeap owned by this cache. Never
 * reserve arbitrary addresses or use the game heap's entire remaining space. */
static void model_heap_prepare(Cache*c){
 if(c->model_heap||c->pointer_closing)return;
 u32 stamp=c->anim_tick+1u;
 if(c->model_heap_retry && stamp-c->model_heap_retry<120u)return;
 c->model_heap_retry=stamp;
 u32 parent=WORD(0x8074e888u,0),total=0,largest=0;
 if(!heap_stats(parent,&total,&largest))return;
 u32 bytes=furniture_cache_budget(total,largest);
 if(!bytes)return;
 u32 cost=FN(0x802adea8,u32(*)(u32,u32))(bytes,32);
 if(cost<bytes||cost>largest||total<FURNITURE_ROOT_RESERVE||cost>total-FURNITURE_ROOT_RESERVE)return;
 volatile u32 name[2];name[0]=0x4f464d00;name[1]=0;
 u32 child=FN(0x802add18,u32(*)(u32,u32,const void*,u32,u32))(bytes,parent,(const void*)name,32,0);
 if(child){c->model_heap=child;c->model_heap_size=bytes;}
}
static int slot_can_allocate(Cache*c,u32 heap,u32 total,u32 largest){
 /* Native loader's resource size is unknown until load completes. Preserve
  * its existing conservative preflight, plus node and allocator overhead. */
 /* The reserve is aggregate heap headroom, not one contiguous block.
  * Only the actual prospective allocation must fit contiguously. */
 u32 required=NEW_MODEL_BUDGET+sizeof(FurnitureSlot)+64;
 return heap==c->model_heap?furniture_cache_space(total,largest,required):furniture_memory_safe(total,largest,required);
}
static FurnitureSlot *slot_allocate(Cache*c,u16 id,u32 heap){
 /* Loader objects stay at the allocation base because native I/O retains them. */
 u32 total=0,largest=0;
 if(!heap_stats(heap,&total,&largest)||!slot_can_allocate(c,heap,total,largest))return 0;
 FurnitureSlot*f=FN(0x8043fea4,FurnitureSlot*(*)(u32,u32,int))(sizeof(FurnitureSlot),heap,32);
 if(!f)return 0;
 FN(0x800c3b40,void(*)(void*))(&f->slot);
 f->slot.id=id;f->slot.status=0;f->slot.model=0;
 f->chr.obj=0;f->chr.res=0;f->chr.frames=0;f->chr.attempted=0;
 f->loop_chr.obj=0;f->loop_chr.res=0;f->loop_chr.frames=0;f->loop_chr.attempted=0;
 f->resource_bytes=0;f->animation_flags=0;f->display=0;f->draw_count=0;f->poll_stamp=0;f->last_used=c->anim_tick;f->archive_ready=0;f->resource_heap=heap;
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
#define GPU_MATRIX_BYTES (48u*1024u)
/* GXDrawDone is a completion fence, not just a FIFO flush. The native
 * indexed matrix loads may reference CPU buffers after DrawResMdl returns.
 * Do not recycle the buffer or release a model before the GPU is done. */
static void gpu_complete(Cache*c){
#ifdef OF_POINTER_DEBUG
 u32 before,after;__asm__ volatile("mftb %0":"=r"(before));
#endif
 FN(0x80394dfc,void(*)(void))();
 c->gpu_used=0;
#ifdef OF_POINTER_DEBUG
 __asm__ volatile("mftb %0":"=r"(after));
 ++c->gpu_waits;c->gpu_wait_ticks+=after-before;
#endif
}
static void gpu_drain(Cache*c){if(c->gpu_used)gpu_complete(c);}
static u8 *gpu_reserve(Cache*c,u32 heap,u32 bytes){
 if(bytes>GPU_MATRIX_BYTES||!bytes||c->pointer_closing)return 0;
 if(!c->gpu_matrices){
  u32 stamp=c->anim_tick+1u,total=0,largest=0;
  if(c->gpu_retry&&stamp-c->gpu_retry<120u)return 0;
  c->gpu_retry=stamp;
  if(!heap_stats(heap,&total,&largest)||!furniture_memory_safe(total,largest,GPU_MATRIX_BYTES+64))return 0;
  c->gpu_matrices=FN(0x8043fea4,u8*(*)(u32,u32,int))(GPU_MATRIX_BYTES,heap,32);
  if(!c->gpu_matrices)return 0;
 }
 if(bytes>GPU_MATRIX_BYTES-c->gpu_used)gpu_drain(c);
 u8 *out=c->gpu_matrices+c->gpu_used;c->gpu_used+=bytes;return out;
}
static int slot_unload(Cache*c,FurnitureSlot**link){
 gpu_drain(c);
 /* Dispose animation bindings and native loaders before freeing the cache node. */
 FurnitureSlot*f=*link;
 /* Native unload may reset the loader ID; capture the index beforehand. */
 unsigned k=((f->slot.id>>2)^(f->slot.id>>8))&63u;
 chr_release(c,f);
 if(f->display&&!FN(0x800c43b8,int(*)(void*))(&f->display->design))return 0;
 if(!FN(0x800c43b8,int(*)(void*))(&f->slot))return 0;
 if(f->display){if(f->display->archive)FN(0x8043fed0,void(*)(void*))((void*)f->display->archive);FN(0x8043fed0,void(*)(void*))(f->display);}
 *link=f->next;--c->furniture_count;
 if(c->slot_index[k]==f)c->slot_index[k]=0;
 FN(0x8043fed0,void(*)(void*))(f);
 return 1;
}
/* Retain warm resources when there is enough memory. Reclaim only models
 * absent from the current visible set, and stop as soon as the requested
 * allocation fits. Never sacrifice a visible model to load another one. */
static int cache_evict(Cache*c,const u16*ids,int n,u32 heap,int town_scene){
 if(!c)return 0;
 int freed=0;
 for(unsigned attempt=0;attempt<2u;++attempt){
  FurnitureSlot**best=0;u32 best_age=0;
  for(FurnitureSlot**link=&c->furniture;*link;link=&(*link)->next){
   FurnitureSlot*f=*link;u32 age=c->anim_tick-f->last_used;
   if(f->resource_heap!=heap)continue;
   int pinned=(c->grab_tile && (c->grab_id&0xfffc)==f->slot.id) ||
      (c->rest_phase && (c->rest_id&0xfffc)==f->slot.id) ||
      (c->rest_phase==NATIVE_BED_ACTIVE && c->rest_roll_tile && (c->rest_roll_id&0xfffc)==f->slot.id) ||
      (c->music_menu_active && (c->music_menu_item&0xfffc)==f->slot.id);
   if(pinned||(town_scene&&age<=60u)||id_index(ids,n,f->slot.id)>=0)continue;
   /* Never interrupt a recent in-flight load. Native unload must confirm
    * retirement before the loader address or archive is freed. */
   if(f->poll_stamp&&!f->archive_ready&&f->slot.status!=2&&age<=120u)continue;
   if(!FN(native_export(42),int(*)(u32,u32))(f->slot.id,0))continue;
   if(!best||age>best_age){best=link;best_age=age;}
  }
  if(!best)break;
  u16 id=(*best)->slot.id;
  if(!slot_unload(c,best))break;
  FN(native_export(42),int(*)(u32,u32))(id,1);
  MODEL_DIAG[13]++;freed++;
  u32 total=0,largest=0;
  if(heap_stats(heap,&total,&largest)&&slot_can_allocate(c,heap,total,largest))break;
 }
 if(freed)slot_diag(c);
 return freed;
}
/* A failed model request previously retried a complete native active-list
 * traversal and eviction on every draw. Keep the native asynchronous loader
 * and memory thresholds, but schedule pressure recovery across town ticks. */
static unsigned retry_index(u16 item){return ((item>>2)^(item>>8))&63u;}
static int streaming_deferred(Cache*c,u16 item){
 unsigned k=retry_index(item);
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
 /* A failed request cannot prevent another ID from using available
  * memory. Only the expensive reclamation scan is rate-limited. */
 if(town_scene)model_heap_prepare(c);
 FurnitureSlot*f=c->model_heap?slot_allocate(c,item,c->model_heap):0;
 if(!f)f=slot_allocate(c,item,heap);
 if(f)return f;
 if(!town_scene||c->pressure_tick!=c->anim_tick+1u){
  if(town_scene)c->pressure_tick=c->anim_tick+1u;
  u16 ids[FG_ACTIVE_MAX+1];int n=0;
  int ok=active_ids(c,field,ids,&n,entry);MODEL_DIAG[15]=ok;
  if(ok){
   if(c->model_heap&&cache_evict(c,ids,n,c->model_heap,town_scene))f=slot_allocate(c,item,c->model_heap);
   if(!f&&cache_evict(c,ids,n,heap,town_scene))f=slot_allocate(c,item,heap);
  }
 }
 if(!f){
  if(town_scene)streaming_failed(c,item);
  MODEL_DIAG[4]++;MODEL_DIAG[5]=item;diag_heap(heap);
 }
 return f;
}
/* Native asynchronous requests are started in camera/player priority order,
 * independently of foreground draw order. Existing requests are polled by
 * their draw path; a successful immediate completion is retained. No engine
 * heap or actor API is called from a foreign thread. */
static void stream_prioritized(Cache*c,u32 heap,void*field,void*entry){
 u32 stamp=c->anim_tick+1u;
 if(c->load_stamp==stamp)return;
 c->load_stamp=stamp;c->load_polls=0;
 if(!c->priority_stamp||stamp-c->priority_stamp>=8u){
  int n=0;
  if(active_ids(c,field,c->priority_ids,&n,entry)){
   c->priority_count=n;c->priority_stamp=stamp;
  }else{c->priority_count=0;c->priority_stamp=0;return;}
 }
 /* Poll all outstanding native loaders once, independently of new
  * admission and the native actor queue. A deferred gyroid cannot block a
  * chair or other ID. Completed archives remain warm, even offscreen. */
 for(FurnitureSlot*f=c->furniture;f;f=f->next){
  if(f->archive_ready||f->slot.model||f->slot.status==2||!f->poll_stamp||f->poll_stamp==stamp)continue;
  u16 item=f->slot.id;f->poll_stamp=stamp;
  f->archive_ready=FN(0x800c4054,int(*)(void*,u16*,u32))(&f->slot,&item,f->resource_heap)!=0;
 }
 for(int i=0;i<c->priority_count&&c->load_polls<4;i++){
  u16 item=c->priority_ids[i];FurnitureSlot*f=slot_find(c,item);
  if(f&&(f->archive_ready||f->slot.model||f->slot.status==2||f->poll_stamp))continue;
  if(streaming_deferred(c,item))continue;
  ++c->load_polls;
  if(!f)f=streaming_slot(c,item,heap,field,0,1);
  if(!f)continue;
  f->poll_stamp=stamp;
  f->archive_ready=FN(0x800c4054,int(*)(void*,u16*,u32))(&f->slot,&item,f->resource_heap)!=0;
 }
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
 if(c)model_heap_prepare(c);
 if(!existing&&(!c||!c->model_heap))required+=NEW_MODEL_BUDGET+sizeof(FurnitureSlot)+64;
 if(!c)required+=sizeof(Cache)+32;
 if(!heap_stats(heap,&total,&largest)||!furniture_memory_safe(total,largest,required))return 0;
 if(existing||!c)return 1;
 return (c->model_heap&&slot_allocate(c,item&0xfffc,c->model_heap))||slot_allocate(c,item&0xfffc,heap)!=0;
}
static int is_tv(Cache *c,u16 id){
 u16 plain=id&0xfffc;
 u8 *bitm=FN(0x800c27e0,u8*(*)(void*,u16*))(FN(0x800c24cc,void*(*)(void))(),&plain);
 if(bitm&&(bitm[0x171]==0x21||bitm[0x171]==0x22))return 1;
 id &= 0xfffc;
 FurnitureSlot*f=slot_find(c,id);if(f&&f->slot.model&&tv_material(f->slot.model,WORD(&f->slot,0x10)))return 1;
 return 0;
}
