static u8 *tv_material(u32 model,u32 res){
 if(!mem(model)||!mem(res)||WORD(res,0)!=0x62726573u||WORD(model,8)!=11)return 0;
 u32 size=WORD(model,4),total=WORD(res,8),off=WORD(model,0x30);
 if(size<0x400||total<0x100||total>0x200000||model<res||model-res>total||size>total-(model-res)||off>size-8)return 0;
 u8 *d=(u8*)model+off;u32 ds=WORD(d,0),n=WORD(d,4);
 if(n>64||ds<8+16*(n+1)||ds>size-off)return 0;
 for(u32 i=1;i<=n;i++){
  u32 mo=WORD(d,8+16*i+12);
  if(mo>size-off||size-off-mo<0x1a4)continue;
  u8 *m=d+mo;u32 ms=WORD(m,0),name=WORD(m,8);
  if(ms<0x1a4||ms>size-off-mo||name>total-5||(u32)m-res>total-5-name)continue;
  u8 *nm=m+name;
  if(nm[0]=='t'&&nm[1]=='v'&&nm[2]=='_'&&nm[3]=='m'&&nm[4]==0)return m;
 }
 return 0;
}
/* daFTR_c::lamp_c::update sets GX_KCOLOR3 to white with alpha equal
 * to the lamp's switch value. The outdoor draw bypasses that actor's
 * lamp update. Apply its settled ON/OFF material state for this draw only.
 * ResMatData::toResMatDLData is +0x3c (verified in the native REL).
 * ResMatTevColor's K3 is two five-byte BP commands at DL+0x7e.
 * Use the native command encoding, avoiding an extra regional import. */
static u8 *tv_lamp_begin(u8 *screen,int on,u8 *saved){
 u32 size=WORD(screen,0);if(size<0x418)return 0;
 u32 off=WORD(screen,0x3c);if(off<0x418||off>size||size-off<0x180)return 0;
 u8 *tev=screen+off+0x20,*k=tev+0x5e;
 for(int i=0;i<10;i++)saved[i]=k[i];
 /* GX_KCOLOR3, RGBA(255,255,255,on?255:0). BP command 0x61;
  * E6/E7 are K3's low/high registers, bit 23 selects KONST. */
 volatile u8 *v=k;
 v[0]=0x61;v[1]=0xe6;v[2]=on?0x8f:0x80;v[3]=on?0xf0:0;v[4]=0xff;
 v[5]=0x61;v[6]=0xe7;v[7]=0x8f;v[8]=0xf0;v[9]=0xff;
 FN(0x8037c35c,void(*)(void*,u32))(tev,0x80);
 return k;
}
static void tv_lamp_end(u8 *k,const u8 *saved){
 if(!k)return;
 for(int i=0;i<10;i++)k[i]=saved[i];
 FN(0x8037c35c,void(*)(void*,u32))(k-0x5e,0x80);
}
/* Resolve the already linked manager through the existing regional REL guard.
 * All seven decomp symbol maps place getProgram at .text+0x3c1c. */
static u32 tv_manager(Cache*c){
 if(!c->tv_manager_base&&native_ftr_link(c,FN(0x80162548,u32(*)(void))()&255u)){
  u32 base=display_module(115,0x5694);
  if(base&&WORD(base,0x3c1c)==0x9421ffc0u)c->tv_manager_base=base;
 }
 return c->tv_manager_base;
}
static int tv_program_native(Cache*c){
 u32 base=tv_manager(c);if(!base)return -1;
 int p=FN(base+0x3c1c,int(*)(void))();
 return (p>=0&&p<=10)||p==255?p:-1;
}
static u32 weather_suffix(unsigned w){switch(w){
case 0:return 0x66662e62;
case 1:return 0x63632e62;
case 2:return 0x72722e62;
case 3:return 0x66632e62;
case 4:return 0x63662e62;
case 5:return 0x66722e62;
case 6:return 0x63722e62;
case 7:return 0x72632e62;
case 8:return 0x73732e62;
case 9:return 0x63732e62;
case 10:return 0x73632e62;
default:return 0x66662e62;}}
static int select_program(int program,unsigned *weather){
 *weather=0;
 if(program<0)return -1;
 u32 *cal=FN(0x8016d2e8,u32*(*)(void))();
 if(!cal||cal[2]>23||cal[1]>59||cal[6]>6)return -1;
 if(program==255){u32 tomorrow[10];for(int i=0;i<10;i++)tomorrow[i]=cal[i];
  FN(0x8016d7b8,void(*)(void*,int,int,int,int))(tomorrow,1,0,0,0);
  *weather=FN(0x801c9e14,u32(*)(void*))(tomorrow);if(*weather>10)*weather=0;
 }
 return program;
}
static int set_program_path(Cache*c,unsigned p,unsigned weather){
 volatile u32 *path=c->tv_path;path[0]=0x2f467472;path[1]=0x2f74765f;path[2]=0x70726f67;path[3]=0x72616d00;
 if(p==255){path[3]|=0x5f;path[4]=weather_suffix(weather);path[5]=0x72726573;path[6]=0;}
 else if(p==1){
  /* Same town-region import used by native tvPlayer_c::execute. */
  u32 base=tv_manager(c),get_region=rel_native_import(base,0x3f58);
  if(!get_region||WORD(base,0x3f5c)!=0x2c030002u)return 0;
  int region=((int(*)(void))get_region)();
  path[3]|=0x31;path[4]=region==2?0x5f45552eu:0x5f55532eu;
  path[5]=0x62727265;path[6]=0x73000000;
 }
 else {if(p==10){path[3]|=0x31;path[4]=0x302e6272;path[5]=0x72657300;}else{path[3]|=0x30+p;path[4]=0x2e627272;path[5]=0x65730000;}path[6]=0;}
 return 1;
}
static int span(u32 file,u32 ptr,u32 len){if(!file||ptr<file)return 0;u32 size=WORD(file,8);return ptr-file<=size&&len<=size-(ptr-file);}
/* The town scene does not create the indoor TV group heap. Use a separate
 * native sound heap, never replace the scene's existing sound heaps. */
static void tv_audio_release(Cache*c){
 if(c->tv_audio_buffer){FN(0x8026d4b4,void(*)(void*))(c->tv_audio_heap);FN(0x8026d358,void(*)(void*,int))(c->tv_audio_heap,0);FN(0x8043fed0,void(*)(void*))( (void*)c->tv_audio_buffer);c->tv_audio_buffer=0;}
 c->tv_audio_attempt=0;
}
static void tv_audio_prepare(Cache*c,u32 heap,unsigned program){
 u32 mgr=0x805641e0, group=program==255?0xad:0xa2+program;
 if(WORD(mgr,0x314)||c->tv_audio_attempt||FN(0x801cfb88,int(*)(u32,u32))(mgr,group))return;
 u32 state=WORD(mgr,0x37c);if(state!=0&&state!=3)return;
 c->tv_audio_attempt=1;
 u32 buffer=FN(0x8043fea4,u32(*)(u32,u32,int))(0x18400,heap,32);if(!buffer)return;
 FN(0x8026d310,void(*)(void*))(c->tv_audio_heap);
 if(!FN(0x8026d3c8,int(*)(void*,u32,u32))(c->tv_audio_heap,buffer,0x18400)){
  FN(0x8026d358,void(*)(void*,int))(c->tv_audio_heap,0);FN(0x8043fed0,void(*)(void*))((void*)buffer);return;
 }
 c->tv_audio_buffer=buffer;
 FN(0x801e2cc8,int(*)(u32,u32,u32,void*))(mgr+0x35c,group,mgr+0x1b8,c->tv_audio_heap);
}
static void tv_stop(Cache *c){if(c->tv_sound[0]){FN(0x80011c08,void(*)(void*))(c->tv_sound);FN(0x80011b3c,void(*)(void*))(c->tv_sound);}c->tv_sound[0]=0;c->tv_sound[1]=0;c->tv_started=0;c->tv_sound_tried=0;tv_audio_release(c);}
