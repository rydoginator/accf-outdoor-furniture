/* Native NW4R file-address adapters. Load individual RSAR files instead of
 * whole indoor groups; keep the native SoundObjInst/SoundObjFurniture engines. */
#define SOUND_MANAGER 0x805641e0u
#define SOUND_PLAYER (SOUND_MANAGER+0x1b8)
#define SOUND_ARCHIVE (SOUND_MANAGER+0x2c)
typedef struct AudioFile {
 struct AudioFile *next;
 unsigned id,data,wave,last_seen,wanted,heap[11];
} AudioFile;
static AudioFile *audio_find(unsigned id) {
 for(AudioFile *p=(AudioFile *)BRIDGE->audio_files;p;p=p->next)if(p->id==id)return p;
 return 0;
}
static unsigned audio_lock(void) {
 unsigned thread=BCALL(0x8026e40c,unsigned (*)(void))();
 BCALL(0x803823c8,void (*)(unsigned))(thread+0x354);return thread;
}
static void audio_unlock(unsigned thread) {BCALL(0x803824a4,void (*)(unsigned))(thread+0x354);}
unsigned bridge_audio_address(unsigned player,unsigned id,unsigned c,unsigned d,unsigned e,unsigned f) {
 AudioFile *p=player==SOUND_PLAYER?audio_find(id):0;
 return p?p->data:bridge_original(33,player,id,c,d,e,f);
}
unsigned bridge_audio_wave_address(unsigned player,unsigned id,unsigned c,unsigned d,unsigned e,unsigned f) {
 AudioFile *p=player==SOUND_PLAYER?audio_find(id):0;
 return p?p->wave:bridge_original(34,player,id,c,d,e,f);
}
static void audio_dispose(AudioFile *p) {
 /* Clear takes the native sound-thread lock and invalidates/stops users of
  * these buffers through DisposeCallbackManager, exactly as native heaps do. */
 BCALL(0x8026d4b4,void (*)(void *))(p->heap);
 BCALL(0x8026d358,void (*)(void *,int))(p->heap,0);
 BCALL(0x80440220,void (*)(unsigned,void *))(BWORD(0x8074e888,0),p);
}
static void audio_clear(void) {
 /* Dispose cached RSAR files while holding the native sound lock. */
 if(!BRIDGE->audio_files)return;
 unsigned thread=audio_lock();
 while(BRIDGE->audio_files) {
  AudioFile *p=(AudioFile *)BRIDGE->audio_files;
  BRIDGE->audio_files=(unsigned)p->next;audio_dispose(p);
 }
 audio_unlock(thread);
}
unsigned bridge_audio_stage(unsigned a,unsigned stage,unsigned c,unsigned d,unsigned e,unsigned f) {
 if(stage!=BWORD(SOUND_MANAGER,0x778) || (stage!=0 && stage!=CITY_SCENE))audio_clear();
 return bridge_original(35,a,stage,c,d,e,f);
}
static int audio_file(unsigned id,int load) {
 /* Load selected archive members instead of allocating an entire sound group. */
 /* Resolve one RSAR file into a native SoundHeap; callers decide when to load. */
 AudioFile *p=audio_find(id);
 if(p){p->last_seen=BRIDGE->ticks;p->wanted=1;return 1;}
 unsigned info[4];
 if(!BCALL(0x802690f4,int (*)(unsigned,unsigned,void *))(SOUND_ARCHIVE,id,info))return 0;
 if(bridge_original(33,SOUND_PLAYER,id,0,0,0,0) &&
    (!info[1]||bridge_original(34,SOUND_PLAYER,id,0,0,0,0)))return 1;
 if(!load || BRIDGE->audio_load_tick==BRIDGE->ticks ||
    (BRIDGE->audio_retry_tick && (int)(BRIDGE->audio_retry_tick-BRIDGE->ticks)>0))return 0;
 unsigned position[2],group[6],item[5];
 if(!info[3]||info[2]||!BCALL(0x802690fc,int (*)(unsigned,unsigned,unsigned,void *))(SOUND_ARCHIVE,id,0,position) ||
    !BCALL(0x802690e4,int (*)(unsigned,unsigned,void *))(SOUND_ARCHIVE,position[0],group) ||
    !BCALL(0x802690ec,int (*)(unsigned,unsigned,unsigned,void *))(SOUND_ARCHIVE,position[0],position[1],item))return 0;
 if(group[1]||item[0]!=id||info[0]>item[2]||info[1]>item[4]||info[0]>0x2000000||info[1]>0x2000000)return 0;
 unsigned data_size=(info[0]+31)&~31u,wave_size=(info[1]+31)&~31u;
 unsigned prefix=(sizeof(AudioFile)+31)&~31u,total=prefix+256+data_size+wave_size;
 unsigned parent=BWORD(0x8074e888,0); /* dSys::sRootHeapMem2, an ExpHeap */
 if(!parent)return 0;
 unsigned free=BCALL(0x80440230,unsigned (*)(unsigned))(parent);
 unsigned largest=BCALL(0x80440238,unsigned (*)(unsigned,int))(parent,32);
 if(!furniture_memory_safe(free,largest,total))return 0;
 p=BCALL(0x804401a8,void *(*)(unsigned,unsigned,int))(parent,total,32);
 if(!p)return 0;
 BCALL(0x8000443c,void *(*)(void *,int,unsigned))(p,0,sizeof(*p));p->id=id;
 BCALL(0x8026d310,void (*)(void *))(p->heap);
 int ok=BCALL(0x8026d3c8,int (*)(void *,unsigned,unsigned))(p->heap,(unsigned)p+prefix,total-prefix);
 if(ok&&data_size)p->data=BCALL(0x8026d3d8,unsigned (*)(void *,unsigned))(p->heap,data_size);
 if(ok&&wave_size)p->wave=BCALL(0x8026d3d8,unsigned (*)(void *,unsigned))(p->heap,wave_size);
 ok=ok&&(!data_size||p->data)&&(!wave_size||p->wave);
 unsigned path[6];path[0]=0x2f536f75;path[1]=0x6e642f72;path[2]=0x765f666f;
 path[3]=0x72657374;path[4]=0x2e627273;path[5]=0x61720000;
 unsigned char scratch[160];void *file=(void *)(((unsigned)scratch+31)&~31u);
 BRIDGE->audio_load_tick=BRIDGE->ticks;
 if(ok) {
  int opened=BCALL(0x8039a3f8,int (*)(const void *,void *))(path,file);
  ok=opened!=0;
  if(ok&&data_size)ok=BCALL(0x8039a970,int (*)(void *,unsigned,unsigned,unsigned,int))(file,p->data,data_size,group[2]+item[1],2)==(int)data_size;
  if(ok&&wave_size)ok=BCALL(0x8039a970,int (*)(void *,unsigned,unsigned,unsigned,int))(file,p->wave,wave_size,group[4]+item[3],2)==(int)wave_size;
  if(opened)BCALL(0x8039a6a4,int (*)(void *))(file);
 }
 if(!ok) {audio_dispose(p);BRIDGE->audio_failure++;BRIDGE->audio_retry_tick=BRIDGE->ticks+120;return 0;}
 p->last_seen=BRIDGE->ticks;p->wanted=1;
 unsigned thread=audio_lock();p->next=(AudioFile *)BRIDGE->audio_files;BRIDGE->audio_files=(unsigned)p;audio_unlock(thread);
 return 1;
}
static int audio_sound(unsigned id,int load) {
 /* Sequences reference a bank, while every sound can reference a common file. */
 if(!id || (id&0x8000))return 1; /* zero or embedded-sequence label */
 unsigned common[8],seq[5],bank;
 if(!BCALL(0x802690ac,int (*)(unsigned,unsigned,void *))(SOUND_ARCHIVE,id,common))return 0;
 int ready=1;
 unsigned type=BCALL(0x802690a4,unsigned (*)(unsigned,unsigned))(SOUND_ARCHIVE,id);
 if(type==1) {
  if(!BCALL(0x802690b4,int (*)(unsigned,unsigned,void *))(SOUND_ARCHIVE,id,seq) ||
     !BCALL(0x802690dc,int (*)(unsigned,unsigned,void *))(SOUND_ARCHIVE,seq[1],&bank))return 0;
  ready&=audio_file(bank,load);
 }
 ready&=audio_file(common[0],load);return ready;
}
static unsigned bridge_audio_profile(unsigned func,const unsigned char *bitm,unsigned item) {
 /* Build a compact key from BITM behavior and the native furniture sound row. */
 if(func==0x1f||func==0x20)return func<<24; /* no indoor music/SFX bank */
 unsigned sfx=bitm[0x173],extra=bitm[0x172];
 if(func==0x25) {
  unsigned seeker=BCALL(0x800c2b34,unsigned (*)(void))();unsigned short plain=item&0xfffc;
  extra=BCALL(0x800c303c,unsigned (*)(unsigned,const unsigned short *))(seeker,&plain);
  if(extra>=127)return 0;
 }else if(func!=0x2d && !sfx && !(func>=0x16&&func<=0x18))return 0;
 return (func<<24)|(sfx<<16)|(extra&255);
}
static int audio_profile(unsigned key,int load) {
 if(!key)return 1;
 unsigned func=key>>24,sfx=(key>>16)&255,extra=key&255;
 if(func==0x1f||func==0x20)return 1;
 if(func==0x2d)return extra<20 && audio_sound(BWORD(0x8047ecc8,extra*4),load);
 if(func==0x25)return audio_sound(0x1ab9+extra,load);
 if(sfx>=152)return 0;
 unsigned data=0x8047f100+sfx*8;
 int ready=audio_sound(BHALF(data,0),load);
 ready&=audio_sound(BHALF(data,2),load);ready&=audio_sound(BHALF(data,6),load);
 unsigned row=(BHALF(data,4)>>8)&127;
 if(row<24)for(unsigned i=0;i<10;++i)ready&=audio_sound(BHALF(0x8047f5c0,row*40+i*4+2),load);
 return ready;
}
/* SoundManager keeps the actual scene ID even when the actor bridge
 * shares the outdoor path. Wait for that exact stage to finish loading. */
static int outdoor_audio_ready(void){
 return bridge_scene()==0 && BWORD(SOUND_MANAGER,0x778)==(CITY_ACTIVE?CITY_SCENE:0) &&
        BWORD(SOUND_MANAGER,0x780)==0xffffffff;
}
static int bridge_audio_prepare(unsigned key) {
 if(!key||(key>>24)==0x1f||(key>>24)==0x20)return 1;
 if(!outdoor_audio_ready())return 0;
 return audio_profile(key,1);
}
/* Transfer cues pass a raw RSAR sound ID, not a furniture profile key.
 * Use the same native archive/heap preparation and stage guard as furniture
 * audio; callers can defer playback while its required files are pending. */
static int bridge_transfer_audio_prepare(unsigned id) {
 if(!id)return 1;
 if(!outdoor_audio_ready())return 0;
 return audio_sound(id,1);
}
static void bridge_audio_trim(void) {
 /* Retain files requested by live or recently visible emitters, then dispose. */
 if(!BRIDGE->audio_files||BRIDGE->ticks%15)return;
 unsigned root=BWORD(0x8074e888,0);
 if(!root)return;
 unsigned total=BCALL(0x80440230,unsigned (*)(unsigned))(root);
 unsigned largest=BCALL(0x80440238,unsigned (*)(unsigned,int))(root,32);
 if(total>=FURNITURE_ROOT_RESERVE && largest>=256u*1024u)return;
 for(AudioFile *p=(AudioFile *)BRIDGE->audio_files;p;p=p->next)p->wanted=0;
 for(NativeInstance *p=BRIDGE->registry.instances;p;p=p->next)
  if(p->actor_id || (p->wanted&&native_recently_visible(p,BRIDGE->ticks)))audio_profile(p->audio_profile,0);
 unsigned thread=audio_lock();AudioFile **link=(AudioFile **)&BRIDGE->audio_files;
 while(*link) {
  AudioFile *p=*link;
  if(!p->wanted && BRIDGE->ticks-p->last_seen>120){*link=p->next;audio_dispose(p);}else link=&p->next;
 }
 audio_unlock(thread);
}

static void bridge_audio_release(void) {audio_clear();}

unsigned native_bridge_audio_ready(unsigned key) {return bridge_audio_prepare(key);}
