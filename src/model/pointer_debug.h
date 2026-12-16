/* Diagnostic-only code, enabled by src/build.py.
 * Canonical GX/font/global operands are relocated in the private build
 * directory by regional_build.prepare_sources using region_profiles.json.
 * Uses the actual dpdTri_c vertices, already curved by dpdTri_c::set(). */
#define DBG(addr,type) ((type)(addr##u))
static int pointer_debug_adjust(Cache*c,u32 base){
 /* Reuse calcPadInput's verified currentCore load; KPADStatus::hold is
  * at CoreController + 0x14. Raw D-pad, NOT synthesized stick movement. */
 u32 held=0;
 if(native_pointer_valid(base)>=0){
  u32 hi=WORD(base,0x2c904),lo=WORD(base,0x2c90c);
  u32 slot=(hi<<16)+(s32)(short)lo;
  held=WORD(WORD(slot,0),0x14)&12u;
 }
 if(held==8||held==4){
  if(!c->debug_repeat){
   int pad=c->debug_pad+(held==8?1:-1);
   if(pad>=0&&pad<=40)c->debug_pad=pad;
  }
  if(++c->debug_repeat>=6)c->debug_repeat=0;
 }else c->debug_repeat=0;
 return c->debug_pad;
}
/* Record the current target for the pointer diagnostic caller. */
static void pointer_debug_report(Cache*c,u16*t,int x,int z){(void)t;c->debug_x=x;c->debug_z=z;}
/* The HUD and renderer both use the actual player-target triangles. */
static void pointer_debug_bounds(Cache*c,int*lo,int*hi){
 const float*first=(const float*)c->debug_self_box;
 float mn[3],mx[3];for(int j=0;j<3;j++)mn[j]=mx[j]=first[j];
 for(int i=0;i<10;i++){
  const float*v=(const float*)((u8*)c->debug_self_box+i*0x58);
  for(int k=0;k<9;k++){int j=k%3;if(v[k]<mn[j])mn[j]=v[k];if(v[k]>mx[j])mx[j]=v[k];}
 }
 float scale=frame_float(100);
 for(int j=0;j<3;j++){lo[j]=(int)(mn[j]*scale);hi[j]=(int)(mx[j]*scale);}
}
/* m2d::executeCallbacks invokes callbackNode_c::execute at vtable +8.
 * The callback is removed by the native loop after it returns. */
static void __attribute__((used,noinline)) pointer_debug_hud_callback(void*node){
 Cache*c=(Cache*)((u8*)node-__builtin_offsetof(Cache,debug_hud_node));
 if(c->pointer_closing||!town())return;
 /* g_mainFont is the font already used by the game's 2D layouts. */
 void*font=(void*)0x8058b6fcu;
 if(!mem(WORD(font,0))||!mem(WORD(font,0x14)))return;
 /* Only the pointer box needs a target; engine statistics remain visible
  * when the player is not pointing at furniture. */
 int lo[3]={0,0,0},hi[3]={0,0,0};
 if(c->debug_self_active)pointer_debug_bounds(c,lo,hi);
 u32 free=0,largest=0,used=0;
 u32 heap=field_heap();
 if(heap_stats(heap,&free,&largest)){
  u32 h=WORD(heap,0x10),start=WORD(h,0x18),end=WORD(h,0x1c);
  if(mem(start)&&mem(end-1)&&end>=start&&end-start>=free)used=end-start-free;
 }
 /* fManager_c::m_searchManage[8] owns every registered base. Count
  * ACTOR/ENEMY groups, separating ACTIVE from creating/deleting. */
 unsigned actors=0,active=0,processes=0;
 for(unsigned i=0;i<8;i++){
  for(u32 n=WORD(0x806a5d18u,i*8),j=0;mem(n)&&mem(n+8)&&j<4096;n=WORD(n,4),j++){
   u32 owner=WORD(n,8);if(!mem(owner)||!mem(owner+0xe))break;
   processes++;
   u8 group=*(u8*)(owner+0xe);
   if(group==2||group==3){actors++;active+=*(u8*)(owner+0xa)==1;}
  }
 }
 u32 cache_free=0,cache_largest=0;
 if(c->model_heap)heap_stats(c->model_heap,&cache_free,&cache_largest);
 unsigned voices=DBG(0x80376cf4,int(*)(void))();
 u32 bg=WORD(0x80564964u,0x44),song=c->voices[0].handle;
 unsigned gyroids=0;for(int i=0;i<HNW_MAX;i++)gyroids+=!!c->hnw[i].active;
 /* Inline PC-relative read-only string: no absolute linker relocations. */
 const char*fmt;
 __asm__ volatile("bl 2f\n1: .asciz \"DEBUG | field heap KiB\\nFree %%u Used %%u Largest %%u\\nActors %%u/%%u  Processes %%u\\nCache %%u Peak %%u Fail %%u\\nModel heap KiB %%u/%%u free\\nNative ftr %%u/64 Peak %%u\\nAX voices %%u BGM %%08X\\nFurniture song %%08X Gyroids %%u\\nTV %%u Instrument %%u Box %%u\\nSelf box %%u Pad %%d Ray %%d Confirm %%d\\nMin x100 %%d,%%d,%%d\\nMax x100 %%d,%%d,%%d\\nGrab %%d Rest %%d\\nDraw us %%u Calls %%u Native %%u Fallback %%u Proxy %%u\nGPU fences %%u Wait us %%u\"\n.balign 4\n2: mflr %0":"=r"(fmt)::"lr");
 char text[512];
 DBG(0x8045571c,int(*)(char*,u32,const char*,...))(text,sizeof(text),fmt,
     free>>10,used>>10,largest>>10,active,actors,processes,
     c->furniture_count,c->furniture_peak,MODEL_DIAG[4],cache_free>>10,c->model_heap_size>>10,WORD(0x8080c000u,12),WORD(0x8080c000u,16),voices,
     mem(bg)?WORD(bg,0x98):0,mem(song)?WORD(song,0x98):0,gyroids,
     c->tv_active,c->inst_live,c->box_live,c->debug_self_active,c->debug_pad,c->debug_ray,c->debug_confirm,
     lo[0],lo[1],lo[2],hi[0],hi[1],hi[2],c->grab_step,c->rest_phase,
     (c->prev_draw_ticks/243u)*4u,c->prev_draw_calls,c->prev_native,c->prev_fallback,c->prev_proxy,c->prev_gpu_waits,(c->prev_gpu_wait_ticks/243u)*4u);
 text[sizeof(text)-1]=0;
 float projection[7],identity[12];
 DBG(0x8039931c,void(*)(float*))(projection); /* GXGetProjectionv */
 /* GXSetProjectionv, orthographic virtual 640x480 canvas. */
 volatile u32 ortho[7];
 ortho[0]=0x3f800000u;
 ortho[1]=0x3b4ccccdu;
 ortho[2]=0xbf800000u;
 ortho[3]=0xbb888889u;
 ortho[4]=0x3f800000u;
 ortho[5]=0xbf800000u;
 ortho[6]=0xbf800000u;
 DBG(0x803992d0,void(*)(const float*))((const float*)ortho);
 FN(0x8039058c,void(*)(void*))(identity);
 DBG(0x8039935c,void(*)(const void*,u32))(identity,0);
 DBG(0x80399464,void(*)(u32))(0);
 /* Native TextWriterBase<w> constructor initializes CharWriter. Its glyph
  * print routine advances the cursor and uses the game's loaded font. */
 u32 writer[0x64/4];
 DBG(0x802302d0,void(*)(void*))(writer);
 WORD(writer,0x48)=(u32)font;
 WORD(writer,0x24)=WORD(writer,0x28)=0x3f000000u;
 DBG(0x8022ed98,void(*)(void*))(writer);
 DBG(0x80398a74,void(*)(u32,u32,u32))(0,7,0);
 /* Native constructor supplies white vertex colors. */
 float x=frame_float(12),y=x;
 ((float*)writer)[0x2c/4]=x;((float*)writer)[0x30/4]=y;WORD(writer,0x34)=0;
 for(const char*p=text;*p;p++){
  if(*p=='\n'){y+=frame_float(17);((float*)writer)[0x2c/4]=x;((float*)writer)[0x30/4]=y;}
  else DBG(0x8022f9d4,float(*)(void*,u16))(writer,(u8)*p);
 }
 DBG(0x8023032c,void(*)(void*,int))(writer,0);
 DBG(0x803992d0,void(*)(const float*))(projection);
 FN(0x802466e8,void(*)(u32))(0xffffffffu);
 DBG(0x802aebd4,void(*)(void))();
 FN(0x8039476c,void(*)(void))();
}
/* Only debug builds use these regionalized native symbols. Keep the
 * callback in Cache and cancel it before the cache is freed. */
static int pointer_debug_queued(Cache*c){
 u32 node=(u32)c->debug_hud_node;
 for(u32 n=WORD(0x8074e130u,0);mem(n);n=WORD(n,4))if(n==node)return 1;
 return 0;
}
static void pointer_debug_cancel(Cache*c){
 if(pointer_debug_queued(c))DBG(0x802ab720,int(*)(void*,void*))((void*)0x8074e130u,c->debug_hud_node);
}
static void pointer_debug_queue(Cache*c){
 if(pointer_debug_queued(c))return;
 /* Resolve our callback relative to the relocated payload, not the ELF
  * link address. Native callbackNode_c has links, priority, then vptr. */
 u32 callback;
 __asm__ volatile("bl 1f\n1: mflr %0\naddis %0,%0,(pointer_debug_hud_callback-1b)@ha\naddi %0,%0,(pointer_debug_hud_callback-1b)@l":"=r"(callback)::"lr");
 c->debug_hud_vt[0]=c->debug_hud_vt[1]=0;c->debug_hud_vt[2]=callback;
 c->debug_hud_node[0]=c->debug_hud_node[1]=0;
 c->debug_hud_node[2]=0xff000000u;
 c->debug_hud_node[3]=(u32)c->debug_hud_vt;
 DBG(0x8000a4f0,void(*)(void*))(c->debug_hud_node);
}
static void pointer_debug_draw(Cache*c){
 /* dCamera_c::execute stores inverse(view) at +0x16c. Invert it back.
  * The normal foreground pass has already installed its projection. */
 u32 camera=FN(0x80162bf8,u32(*)(void))();
 float view[12];
 if(!mem(camera)||!DBG(0x80390850,int(*)(const void*,void*))( (void*)(camera+0x16c),view))return;
 /* Native debug line/fader GX setup, but emit the real ten triangles.
  * Immediate FIFO vertices do not reference the stack after submission. */
 FN(0x802466e8,void(*)(u32))(0xffffffffu);
 DBG(0x802aebd4,void(*)(void))(); /* resetMaterial */
 DBG(0x8039935c,void(*)(const void*,u32))(view,0);
 DBG(0x80399464,void(*)(u32))(0);
 DBG(0x80394034,void(*)(void))();
 FN(0x8039476c,void(*)(void))();
 DBG(0x803937a4,void(*)(u32,u32))(9,1); /* position direct */
 DBG(0x803937a4,void(*)(u32,u32))(11,1); /* color direct */
 DBG(0x80394068,void(*)(u32,u32,u32,u32,u32))(0,9,1,4,0);
 DBG(0x80394068,void(*)(u32,u32,u32,u32,u32))(0,11,1,5,0); /* RGBA8 */
 DBG(0x80396898,void(*)(u32))(1);
 DBG(0x803968bc,void(*)(u32,u32,u32,u32,u32,u32,u32))(4,0,0,1,0,0,2);
 DBG(0x803949a4,void(*)(u32))(0);
 DBG(0x803984f8,void(*)(u32))(1);
 DBG(0x80397e9c,void(*)(u32,u32))(0,4);
 DBG(0x8039839c,void(*)(u32,u32,u32,u32))(0,255,255,4);
 DBG(0x8039825c,void(*)(u32,u32,u32,u32,u32))(0,0,1,2,3); /* identity RGBA swap */
 DBG(0x80398220,void(*)(u32,u32,u32))(0,0,0);
 DBG(0x803982d8,void(*)(u32,u32,u32,u32,u32))(7,0,1,7,0);
 DBG(0x803989cc,void(*)(u32,u32,u32,u32))(1,4,5,5);
 DBG(0x80398a74,void(*)(u32,u32,u32))(0,7,0); /* through furniture, no Z writes */
 DBG(0x80398aa8,void(*)(u32))(1);
 DBG(0x80395704,void(*)(u32))(0);
 DBG(0x80398a1c,void(*)(u32))(1);
 DBG(0x80398a48,void(*)(u32))(0);
 DBG(0x8039543c,void(*)(u32,u32,u16))(0x90,0,30);
 volatile float *fifo=(volatile float*)0xcc008000u;
 for(int i=0;i<10;i++){
  const float*v=(const float*)((u8*)c->debug_self_box+i*0x58);
  for(int k=0;k<9;k+=3){*fifo=v[k];*fifo=v[k+1];*fifo=v[k+2];*(volatile u32*)fifo=0xff000050u;}
 }
 DBG(0x80398a74,void(*)(u32,u32,u32))(1,3,1);
 DBG(0x80398a48,void(*)(u32))(1);
 DBG(0x803989cc,void(*)(u32,u32,u32,u32))(0,1,0,5);
 FN(0x802466e8,void(*)(u32))(0xffffffffu);
 FN(0x8039476c,void(*)(void))();
}
#undef DBG
