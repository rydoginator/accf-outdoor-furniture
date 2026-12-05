#include "region_rel.h"
#include "regional_calls.h"
#include "native_behaviors.h"
#include "memory_policy.h"
/* RUUE01: freestanding PPC code; only native game calls, no external runtime. */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed int s32;
typedef struct { u8 loader[0x70]; u16 id; u16 status; u32 model; } Slot;
_Static_assert(sizeof(Slot)==120,"cache layout");
#define FN(addr, sig) ((sig)(OF_NATIVE(addr)))
#define WORD(p, off) (*(volatile u32 *)((u8 *)(p)+(off)))
/* Native foreground manager has at most 640 active entries. This is a
 * traversal scratch bound, NOT a furniture slot limit. */
#define FG_ACTIVE_MAX 640
#define FURNITURE_SLOT_LIMIT 0u /* diagnostic: no count limit */
#define HNW_FUNC 0x100
#define HNW_DIAG ((volatile u32*)0x807ffea0u)
#define BED_DIAG ((volatile u32*)0x807ffec0u)
#define DIAG_N 64
#define ROT_COUNT 128
#define MIN_HEAP_FREE (512u*1024u)
#define NEW_MODEL_BUDGET (128u*1024u)
#define MODEL_DIAG ((volatile u32*)0x807ff900u)
/* 16 header words + 64 five-word records, within reserved region. */
_Static_assert(0x807ff900u+(16+DIAG_N*5)*4<=0x807fff00u,"diagnostics bounds");
#define REST_DIAG ((volatile u32*)0x807ffe40u)
_Static_assert(0x807ff900u+(16+DIAG_N*5)*4<=0x807ffe40u,"rest diagnostics overlap");
_Static_assert(0x807ffe40u+12*4<=0x807fff00u,"rest diagnostics bounds");
#define M 64
typedef struct { u16 *tile; u16 id, angle; } Rotation;
#define MUSIC_VOICES 1
typedef struct { u32 handle,id; int slot,retry; float mix; } MusicVoice;
typedef struct {u32 obj,res;u16 frames;u16 attempted;} ChrSlot;
typedef struct {Slot design;u32 archive,bound;} DisplayResources;
/* Never move a live loader: asynchronous native I/O can retain its address. */
typedef struct FurnitureSlot { Slot slot; ChrSlot chr,loop_chr; struct FurnitureSlot *next; u32 resource_bytes,animation_flags;DisplayResources*display; } FurnitureSlot;
_Static_assert(__builtin_offsetof(FurnitureSlot,slot)==0,"loader at allocation base");
typedef struct {u32 obj[21];u16 id,x,z;u16 active;float phase;} HnwVoice;
#define HNW_MAX 8
#define NATIVE_BED_ACTIVE 100
typedef struct { FurnitureSlot *furniture; u32 furniture_count,furniture_peak; Rotation rotations[ROT_COUNT]; u32 a_held;
 u32 tv_loader[5], tv_sound[2], tv_path[7];
 u32 tv_status,tv_file,tv_anim,tv_frames,tv_frame,tv_active,tv_started,tv_sound_tried;
 int tv_x,tv_z;float tv_pos[3]; u32 tv_id; u32 tv_program,tv_weather; int tv_coords[ROT_COUNT][2]; float tv_y[ROT_COUNT]; u32 tv_audio_heap[11], tv_audio_buffer, tv_audio_attempt;
 void *grab_player; u16 *grab_tile; u16 grab_id,grab_yaw;
 int grab_x,grab_z,grab_frames,grab_step,grab_moved,grab_anim,grab_direction;
 int grab_dx,grab_dz; u32 player_rel;
 int grab_elapsed,grab_duration,grab_turn_lock,grab_neutral;
 float grab_start_x,grab_start_z,grab_end_x,grab_end_z;
 int grab_target_x,grab_target_z; int turn_pivot_x,turn_pivot_z,turn_anchor_x,turn_anchor_z; u32 motion_sound_id;
 int grab_pause,grab_pending_dir,grab_sync; float grab_hold_x,grab_hold_z,grab_align_x,grab_align_z;
 u32 motion_audio_heap[11],motion_audio_buffer; int motion_audio_attempt,motion_sound_started;
 u32 motion_sound[12]; int motion_sound_initialized;
 int grab_commit,grab_blocked;
 int rest_contact_frames,rest_contact_x,rest_contact_z,rest_contact_q;
 float grab_root_progress;
 void *rest_player; u16 *rest_tile; u16 rest_id,rest_yaw,rest_entry_yaw,rest_exit_yaw;
 int rest_phase,rest_kind,rest_neutral,rest_frames,rest_anim_in,rest_anim_out,rest_x,rest_z;
 float rest_from_x,rest_from_z,rest_seat_x,rest_seat_z;
 float rest_approach_x,rest_approach_z,rest_start_x,rest_start_z,rest_floor_y;
 int rest_side,rest_exit_x,rest_exit_z;
 float menu_lock_x,menu_lock_z; u16 menu_lock_yaw;

 u16 *music_menu_tile; u16 music_menu_item;
 int music_menu_x,music_menu_z,music_menu_active,music_close_guard;
 MusicVoice voices[MUSIC_VOICES];
 u32 music_extra_base;
 u32 music_bgm_handle,music_bgm_id; float music_bgm_level;

 u32 fg_manager,fg_ticks,native_ftr_links;
 u32 anim_tick,anim_allocator[4];
 u32 anim_frame[128],anim_seen[128],anim_owner[128];
 u32 hnw_request;
 HnwVoice hnw[HNW_MAX];
 u32 instrument[15];u16 inst_id,inst_x,inst_z,inst_live;
 u32 box_sound[21];u16 box_id,box_x,box_z,box_live;
 u16 *rest_roll_tile;u16 rest_roll_id;int rest_roll_x,rest_roll_z;
 float rest_roll_dest_x,rest_roll_dest_z;
 u32 rest_sound_pending;
} Cache;
static u32 native_export(int);
static int rotation_is_stored(u16 id,int x,int z,int rotation){
 u32 item=FN(native_export(50),u32(*)(u32,u32,u32))(id,x,z);
 return item&&(item&3)==(u32)rotation;
}
static int mem(u32 p) { return (p>=0x80004000u && p<0x81800000u) || (p>=0x90000000u && p<0x94000000u); }
typedef struct { u16 id,x,z,angle,song,index; } FurnitureState;
#define STATE_COUNT 128
#define STATES ((FurnitureState*)0x807ff120u)
_Static_assert(sizeof(FurnitureState)*STATE_COUNT<=0xe00,"state range");
/* Native actors publish their default ON bit too. These records are safe to
 * recreate from BITM, unlike a stopped default-ON actor, a rotation or a song.
 * Keep the existing sidecar layout and reserve every meaningful setting. */
static int state_is_default(const FurnitureState*r){
 unsigned angle=r->angle;
 if((angle&3)&&rotation_is_stored(r->id,r->x,r->z,angle&3))angle&=~3u;
 if((angle&~8u)||r->song!=0xfff1||r->index)return 0;
 u16 item=r->id&0xfffc;
 u8*b=FN(0x800c27e0,u8*(*)(void*,u16*))(FN(0x800c24cc,void*(*)(void))(),&item);
 if(!b)return 0;
 if(native_behavior_admitted(b[0x171]))return !!(angle&8)==!(b[0x188]&1);
 return angle==0;
}
static FurnitureState *state_find(int x,int z,u16 id,int create){
 FurnitureState *free=0;
 for(int i=0;i<STATE_COUNT;i++){
  FurnitureState *r=STATES+i;
  if(r->id&&r->x==x&&r->z==z){
   if(r->id==id)return r;
   if(!create)return 0;r->id=0;
  }
  if(!r->id&&!free)free=r;
 }
 if(create&&!free)for(int i=0;i<STATE_COUNT;i++)if(state_is_default(STATES+i)){free=STATES+i;break;}
 if(!create||!free||!id)return 0;
 free->x=x;free->z=z;free->angle=0;free->song=0xfff1;free->index=0;free->id=id;return free;
}
static void state_clear(int x,int z){for(int i=0;i<STATE_COUNT;i++)if(STATES[i].id&&STATES[i].x==x&&STATES[i].z==z)STATES[i].id=0;}


static int town(void) {return (FN(0x80162548,u32(*)(void))() & 255u)==0;}
/* Only timingA's root-node predicate is adapted. Its original animation flag
 * still decides when to suppress root X/Z, exactly as for native indoor beds. */
int bed_scene_context(Cache **cp,u32 attr,u32 callback){
 Cache*c=*cp;
 if(attr==0x10&&c&&c->rest_kind==2&&c->rest_phase&&
    c->rest_player&&(u32)c->rest_player+0x608==callback&&town())return 1;
 return FN(0x801625d0,int(*)(u32))(attr);
}
/* REL IDs, section sizes and fields used by the original menu modules.
 * Run after the first native answer, including fish/insect Show off/Release:
 * these never call the town's Drop branch. Keep every vanilla answer. */
static u32 display_module(u32 id,u32 text_size){
 for(u32 m=WORD(0x800030c8,0),n=0;mem(m)&&n<256;m=WORD(m,4),++n){
  if(WORD(m,0)==id){u32 st=WORD(m,0x10);if(mem(st)&&WORD(st,12)==text_size && of_rel_layout(id,WORD(st,8)&~3u,text_size))return WORD(st,8)&~3u;}
 }
 return 0;
}
static void display_flush(u32 address){__asm__ volatile("dcbst 0,%0; sync; icbi 0,%0; sync; isync"::"r"(address):"memory");}
static int design_place_hook(u32 base){
 u32 entry=base+0x2544,target=0x80810000u+WORD(0x80810000u,64);
 u32 replacement=0x48000000u|((target-entry)&0x03fffffcu);
 if(WORD(entry,0)==replacement)return 1;
 if(WORD(entry,0)!=0x9421ffe0u)return 0;
 u32 stub=0x80810000u+WORD(0x80810000u,68);
 WORD(stub,4)=0x48000000u|((entry+4-stub-4)&0x03fffffcu);display_flush(stub+4);
 WORD(entry,0)=replacement;display_flush(entry);return 1;
}
void native_place_menu(void*select,u32 answer,u32 caller){
 if(!town())return;
 u32 base=display_module(150,0x563c);unsigned count=WORD(select,0x930);
 int design=0;
 if(base&&caller>=base+0x3f10&&caller<base+0x42e8){
  if(count!=1||(answer!=2&&answer!=8&&answer!=13&&answer!=32))return;
  u16*item=(u16*)((u8*)select+0x13e0);
  if(*item<0x9000||*item>0xcfff||(*item&3)||!outdoor_display_kind(FN(0x800a658c,int(*)(void*))(item)))return;
 }else{
  base=display_module(134,0x3bac);
  if(!base||caller<base+0x28fc||caller>=base+0x2a3c||answer!=7||count!=2||!design_place_hook(base))return;
  design=1;
 }
 u8*slot=(u8*)select+0x2f0+count*0x140;
 /* Stack-built UTF-16 text avoids absolute data references in the payload. */
 volatile u32 text[8];text[0]=0x0050006c;text[1]=0x00610063;text[2]=0x00650020;text[3]=0x006f006e;
 text[4]=0x00200067;text[5]=0x0072006f;text[6]=0x0075006e;text[7]=0x00640000;
#ifdef OF_KOREAN_WORD
 if(!FN(0x801590f0,int(*)(void*,const u16*,int,u16,int))(slot+0x48,(const u16*)text,0,0,0))return;
#else
 if(!FN(0x801590f0,int(*)(void*,const u16*,int))(slot+0x48,(const u16*)text,0))return;
#endif
 *(u16*)(slot+8)=design?5:0x23;slot[10]=0;WORD(slot,0x138)=0;slot[0x13c]=0;
 if(design)WORD(select,0x960)|=1u<<count;
 WORD(select,0x930)=count+1;
}
void native_design_place(void*menu,int kind){
 u32 base=display_module(134,0x3bac);if(!base)return;
 if(!town()){FN(0x80810000u+WORD(0x80810000u,68),void(*)(void*,int))(menu,kind);return;}
 if(!FN(0x80168fa4,int(*)(void))()){FN(base+0x362c,void(*)(void*,u16,int))(menu,0x130,0);return;}
 u32 fg=display_module(111,0xc08c);int player=FN(0x801017b8,int(*)(void))();
 int slot=(int)WORD(menu,0x17dc)-8;
 if(!fg||kind<0||kind>3||player<0||player>=4||slot<0||slot>=8)goto failed;
 int order=FN(base+0x1bd4,int(*)(void*,int))(menu,slot);if(order<0||order>=8)goto failed;
 /* Original putOrgItem's index formula and native bank conversion; no new
  * persistent ID or texture data is added to fg_furniture.dat. */
 int index=(kind==0?0x235:kind==1?0x215:kind==2?0x255:0x275)+player*8+order;
 u16 item=FN(0x800c2998,u16(*)(void*,u16))(FN(0x800c24cc,void*(*)(void))(),(u16)index)|3;
 int request=FN(fg+0xa788,int(*)(int,int,u16))(FN(0x800dcf58,int(*)(void))(),0x10,item);
 if(request==-1)goto failed;
 WORD(menu,0x1ee0)=request;*(u8*)((u8*)menu+0x68)=19;
 FN(base+0x3594,void(*)(void*))(menu);return;
failed:
 FN(base+0x362c,void(*)(void*,u16,int))(menu,0x8c,1);
}

/* Native furniture RELs are required before createFtr can resolve BITM actor
 * profiles. Request these through the game's asynchronous linker while in town. */
/* Native actor integration exports live in the separate sidecar code block. */
static u32 native_export(int index){return 0x80800240u+WORD(0x80800240u,24+index*4);}
static int native_interactable(int x,int z){return FN(native_export(26),int(*)(int,int))(x,z);}
static int native_transfer_cell_free(int x,int z){return FN(native_export(46),int(*)(int,int))(x,z);}
static int native_draw(u16 id,int x,int z,int angle,float *pos,int width,int depth){
 return FN(native_export(16),int(*)(u32,u32,u32,u32,void*,u32))(id,x,z,angle,pos,((u32)width<<16)|depth);
}
static int native_ftr_link(Cache*c){
 if(!c||((FN(0x80162548,u32(*)(void))()&255u)!=0&&(FN(0x80162548,u32(*)(void))()&255u)!=0x38))return 0;
 if(c->native_ftr_links&0x40)return 1;
 int ok=1;
 for(int i=0;i<3;i++){
  u16 profile=i==0?0x21:(i==1?0x22:0x47);
  u32 pending=1u<<i,owned=1u<<(i+8);
  if(FN(0x80086dd0,int(*)(u16))(profile)){if(c->native_ftr_links&pending)c->native_ftr_links=(c->native_ftr_links&~pending)|owned;continue;}
  int r=FN(0x80086e20,int(*)(u16))(profile);
  if(r==1)c->native_ftr_links=(c->native_ftr_links&~pending)|owned;
  else if(r==0){c->native_ftr_links|=pending;ok=0;}
  else {c->native_ftr_links&=~pending;ok=0;}
 }
 for(int i=0;i<3;i++){u16 profile=i==0?0x21:(i==1?0x22:0x47);if(!FN(0x80086dd0,int(*)(u16))(profile))ok=0;}
 if(ok)c->native_ftr_links|=0x40;
 return ok;
}
static void native_ftr_unlink(Cache*c){
 if(!c||!c->native_ftr_links)return;
 for(int i=0;i<3;i++){
  int bit=2-i;u16 profile=i==0?0x47:(i==1?0x22:0x21);
  if((c->native_ftr_links&(1u<<(bit+8)))&&FN(0x80086dd0,int(*)(u16))(profile))FN(0x80086e00,int(*)(u16))(profile);
 }
 c->native_ftr_links=0;
}

static u16 *tile_at(void *field,int x,int z) { if(!field || x<0 || z<0 || x>=256 || z>=256)return 0; return FN(0x8008c850,u16*(*)(void*,int,int,int))(field,x,z,0); }
static int footprint(u16 id) {
 if(id<0x9000 || id>0xcfff || (id&3)!=3)return -1;
 u16 item=id&0xfffc;
 void *bank=FN(0x800c24cc,void*(*)(void))();
 u8 *b=FN(0x800c27e0,u8*(*)(void*,u16*))(bank,&item);
 if(FN(0x800a658c,int(*)(void*))(&item)==12)return 0; /* KIND_HANIWA: one tile */
 if(!b)return -1;
 if(!outdoor_display_kind(b[0x166]))return -1;
 int sz=b[0x179]>>4; return sz<=2?sz:-1;
}
static int furniture_walk_on(u16 id){
 u16 item=id&0xfffc;
 u8*b=FN(0x800c27e0,u8*(*)(void*,u16*))(FN(0x800c24cc,void*(*)(void))(),&item);
 return b && (b[0x188]&2); /* BITM::m_ftrPassThru, daFTR_c::canWalkOn */
}
/* Furniture model data uses X for the long axis at rotation zero.
 * A rectangular item has a 2x1 footprint at 0/180 degrees and 1x2 at
 * 90/270 degrees. The NW grid tile remains the persistent anchor. */
/* The draw hook obtains this same native field heap from SDA r13. */
static u32 field_heap(void){u32 h;__asm__ volatile("lwz %0,-9836(13)":"=r"(h));return h;}
static int heap_stats(u32 h,u32 *total,u32 *largest){
 if(!mem(h)||WORD(h,0)!=0x80561470u||!mem(WORD(h,0x10)))return 0;
 *total=FN(0x80440230,u32(*)(u32))(h);
 *largest=FN(0x80440238,u32(*)(u32,int))(h,32);
 return 1;
}
static void diag_heap(u32 h){u32 free=0,largest=0;MODEL_DIAG[0]=0x4f463235u;MODEL_DIAG[2]=h;MODEL_DIAG[3]=FURNITURE_SLOT_LIMIT;heap_stats(h,&free,&largest);MODEL_DIAG[8]=free;MODEL_DIAG[9]=largest;}
static int cache_can_place(Cache*c,void*field,u16 item,int px,int pz);
static unsigned stored_rotation(u16*tile,unsigned fallback){return FN(native_export(49),u32(*)(u32,u32))((u32)tile,fallback);}
static u16 initial_placement_item(u16 id,void*player){
 if(!player)return id&0xfffc;
 u16 opposite=*(u16*)((u8*)player+0x7e)+0x8000;
 u32 manager=display_module(115,0x5694);
 unsigned rotation=manager?FN(manager+0x2444,u32(*)(const u16*))(&opposite):((opposite+0x2000u)>>14)&3;
 return (id&0xfffc)|(rotation&3);
}
static int plan_placement_rotation(u16 native_id,int x,int z){return FN(native_export(48),int(*)(u32,u32,u32))(native_id,x,z);}
static Rotation *rotation_for(Cache *cache,u16 *tile,int create) {
 if(!cache||!tile)return 0;
 Rotation *free=0,*idle=0;
 for(int i=0;i<ROT_COUNT;i++){
  Rotation *r=cache->rotations+i;
  if(r->tile==tile){
   if(r->id!=*tile){if(!create)return 0;r->id=*tile;r->angle=0;}
   r->angle=(r->angle&~3u)|stored_rotation(tile,r->angle&3);
   return r;
  }
  if(!r->tile&&!free)free=r;
  if(r->tile&&!r->angle&&r->tile!=cache->grab_tile&&r->tile!=cache->rest_tile&&!idle)idle=r;
 }
 if(!free)free=idle;
 if(create&&free){free->tile=tile;free->id=*tile;free->angle=stored_rotation(tile,0);return free;}return 0;
}
static int angle_for(Cache *cache,u16 *tile) {
 Rotation *r=rotation_for(cache,tile,0);return r?(r->angle&3):stored_rotation(tile,0);
}
static void dimensions(int sz,int angle,int *w,int *h){
 *w=1+(sz==2||(sz==1&&!(angle&1)));
 *h=1+(sz==2||(sz==1&&(angle&1)));
}
/* A stock item on a secondary tile wins for selection, so we never
 * steal a dropped item's pickup when resolving a furniture anchor. */
static u16 *resolve_anchor(Cache *cache,void *field,int x,int z,int *out) {
 u16 *p=tile_at(field,x,z); if(!p)return 0;
 if(footprint(*p)>=0){if(out){out[0]=x;out[1]=z;}return p;}
 if(*p!=0xfff1)return 0;
 for(int dz=0;dz<=1;dz++)for(int dx=0;dx<=1;dx++){
  if(!dx&&!dz)continue;
  u16 *q=tile_at(field,x-dx,z-dz); if(!q)continue;
  int sz=footprint(*q);if(sz<0)continue;
  int w,h;dimensions(sz,angle_for(cache,q),&w,&h);
  if(dx<w && dz<h){if(out){out[0]=x-dx;out[1]=z-dz;}return q;}
 }
 return 0;
}
u16 *resolve_furniture(Cache **cp,void *field,int x,int z){
 Cache*c=*cp;u16 *p=resolve_anchor(c,field,x,z,0);
 if(p&&furniture_walk_on(*p))return 0;
 if(p&&!native_interactable(x,z))return 0;
 /* Grid remains at the old anchor until commit. Do not let its stale
  * collision push the player through the interpolated furniture. */
 if(c&&p&&((p==c->grab_tile&&c->grab_step==1&&!(c->grab_direction&1))||(p==c->rest_tile&&c->rest_phase)))return 0;
 return p;
}
int pickup_anchor(Cache **cp,void *field,int x,int z,int *out){if(!town())return 0; Cache*c=*cp;if(c&&(c->music_menu_active||c->music_close_guard||c->rest_phase))return -1;if(!native_interactable(x,z))return -1;return resolve_anchor(c,field,x,z,out)!=0;}
/* Shared check for new placement and rotation. Never cover another item,
 * another piece of furniture, an unavailable tile, or the player's tile. */
static int footprint_clear(Cache *cache,void *field,int x,int z,int w,int h,u16 *self,int px,int pz){
 for(int dz=0;dz<h;dz++)for(int dx=0;dx<w;dx++){
  if(!native_transfer_cell_free(x+dx,z+dz))return 0;
  if(x+dx==px && z+dz==pz)return 0;
  u16 *p=tile_at(field,x+dx,z+dz);if(!p)return 0;
  if(p==self)continue;
  if(*p!=0xfff1)return 0;
  u16 *other=resolve_anchor(cache,field,x+dx,z+dz,0);
  if(other && other!=self)return 0;
 }
 return 1;
}
int validate_placement(Cache **cache,void *field,int x,int z,u32 id){
 if(!town())return 1;
 int sz=footprint((u16)id),w,h;
 void*player=FN(0x800fbc7c,void*(*)(int))(4);
 int px=-1,pz=-1;
 if(player){float*pos=(float*)((u8*)player+0x64);px=((int)pos[0])>>5;pz=((int)pos[2])>>5;}
 /* Native findPutSpot tries the player's own tile before its facing order.
  * A solid placed model must never expand over that player tile. */
 u16 initial=sz>=0?initial_placement_item((u16)id,player):(u16)(id&0xfffc),native_id=initial;int clear=0;
 for(unsigned attempt=0;attempt<(sz>=0?4u:1u);attempt++){
  unsigned add=attempt==0?0:attempt==1?2:attempt==2?1:3;
  native_id=(initial&0xfffc)|(((initial&3)+add)&3);
  dimensions(sz,native_id&3,&w,&h);
  if(footprint_clear(*cache,field,x,z,w,h,0,px,pz)){clear=1;break;}
 }
 if(!clear)return 0;
 if(sz>=0 && !cache_can_place(*cache,field,(u16)(id&0xfffc),x,z))return 0;
 if(sz>=0&&!plan_placement_rotation(native_id,x,z))return 0;
 /* An empty anchor can still have a stale rotation record. Forget it on
  * a new placement candidate, without allocating a new record. */
 Cache *c=*cache;u16 *tile=tile_at(field,x,z);
 if(c && tile)for(int i=0;i<ROT_COUNT;i++)if(c->rotations[i].tile==tile)c->rotations[i].tile=0;
 if(tile&&*tile==0xfff1)state_clear(x,z);
 return 1;
}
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
/* The original player input decoder calls isConfirmHeld (A or C). */
static int a_pressed(void){return FN(0x800fa754,int(*)(void))();}
/* Integer to float without absolute compiler constant pools. */
static float frame_float(u32 n){volatile union {u32 i;float f;} v;v.i=0;if(n){u32 sh=31-__builtin_clz(n);v.i=((127+sh)<<23)|((n<<(23-sh))&0x7fffff);}return v.f;}
static int install_pickup_hooks(u32 base){
 u32 entry=base+0x256b4,call=base+0x3580;
 u32 target=0x80810000u+WORD(0x80810000u,72),bubble=0x80810000u+WORD(0x80810000u,80);
 u32 patch=0x48000000u|((target-entry)&0x03fffffcu);
 u32 bubble_patch=0x48000001u|((bubble-call)&0x03fffffcu);
 u32 original=0x48000001u|((0x801b0a5cu-call)&0x03fffffcu);
 if((WORD(entry,0)!=0x9421ffd0u&&WORD(entry,0)!=patch)||
    (WORD(call,0)!=original&&WORD(call,0)!=bubble_patch)||
    WORD(base,0x3440)!=0x7c7d1b78u||WORD(base,0x3578)!=0xb061000cu||WORD(base,0x357c)!=0x3861000cu)return 0;
 u32 stub=0x80810000u+WORD(0x80810000u,76);
 WORD(stub,4)=0x48000000u|((entry+4-stub-4)&0x03fffffcu);display_flush(stub+4);
 if(WORD(entry,0)!=patch){WORD(entry,0)=patch;display_flush(entry);}
 if(WORD(call,0)!=bubble_patch){WORD(call,0)=bubble_patch;display_flush(call);}
 return 1;
}
/* Resolve the player REL via OS's linked module list; section 1 is text.
 * Patch only the two known BLs into the idle/walk input dispatcher.
 * A fresh scene can reload the module at a different address. */
static void install_grab_hook(Cache *c){
 u32 m=WORD(0x800030c8,0);
 for(int i=0;i<128 && mem(m);i++,m=WORD(m,4)){
  if(WORD(m,0)!=80)continue;
  u32 st=WORD(m,0x10);if(!mem(st)||WORD(m,0xc)<2)return;
  u32 base=WORD(st,8)&~3u;if(!mem(base)||WORD(st,12)!=0x2de00||!of_rel_layout(80,base,0x2de00))return;
  u32 call=base+0x204;
  u32 original=0x48000001u|((0x801625d0u-call)&0x03fffffcu);
  u32 target=0x80810000u+WORD(0x80810000u,52);
  u32 replacement=0x48000001u|((target-call)&0x03fffffcu);
  if(WORD(base,0xc0)!=0x7c7c1b78u || (WORD(call,0)!=original&&WORD(call,0)!=replacement))return;
  if(WORD(call,0)!=replacement){WORD(call,0)=replacement;__asm__ volatile("dcbst 0,%0; sync; icbi 0,%0; sync; isync"::"r"(call):"memory");}
  if(WORD(base,0x24a84)!=0x9421fff0||WORD(base,0x24628)!=0x3ce00000 && (WORD(base,0x24628)&0xffff0000u)!=0x3ce00000)return;
  if(WORD(base,0x33c0)!=0x2c030000||WORD(base,0x33c4)!=0x4182000c||WORD(base,0x398c)!=0x2c030000||WORD(base,0x3990)!=0x408201dc)return;
  u32 a=base+0x33bc,b=base+0x3988,move=base+0xd98,bg=base+0xdc8;
 if(WORD(base,0xd9c)!=0x801e2270||WORD(base,0xda0)!=0x540000c7||WORD(base,0x24000)!=0x9421fff0)return;
 u32 vm=0x48000001u|((0x80081b10u-move)&0x03fffffcu);
 u32 vb=0x48000001u|((0x80081b10u-bg)&0x03fffffcu);
 if(WORD(base,0xdcc)!=0x819e02a0||WORD(base,0xdd0)!=0x387e02a0||WORD(base,0x10bc)!=0x9421ffe0)return;
 if(WORD(bg,0)!=0x480002f5&&WORD(bg,0)!=vb)return;
 if(WORD(move,0)!=0x48023269&&WORD(move,0)!=vm)return;
 if(WORD(bg,0)!=vb){WORD(bg,0)=vb;__asm__ volatile("dcbst 0,%0; sync; icbi 0,%0; sync; isync"::"r"(bg):"memory");}
 if(WORD(move,0)!=vm){WORD(move,0)=vm;__asm__ volatile("dcbst 0,%0; sync; icbi 0,%0; sync; isync"::"r"(move):"memory");}
  u32 v1=0x48000001u|((0x80081b10u-a)&0x03fffffcu),v2=0x48000001u|((0x80081b10u-b)&0x03fffffcu);
  if((WORD(a,0)!=0x480216c9&&WORD(a,0)!=v1)||(WORD(b,0)!=0x480210fd&&WORD(b,0)!=v2))return;
  if(WORD(a,0)!=v1||WORD(b,0)!=v2){
   WORD(a,0)=v1;WORD(b,0)=v2;
   __asm__ volatile("dcbst 0,%0; dcbst 0,%1; sync; icbi 0,%0; icbi 0,%1; sync; isync"::"r"(a),"r"(b):"memory");
  }
  u32 ro=WORD(st,32)&~3u;
  u32 wait=ro+0x138+0x2e*36+12;
  u32 waiter=0x80810000u+WORD(0x80810000u,56);
  if(!mem(ro)||WORD(st,36)!=0x27e0||WORD(wait,0)!=0||WORD(wait,4)!=0xffffffffu||
     (WORD(wait,8)!=base+0xdc64&&WORD(wait,8)!=waiter))return;
  WORD(wait,8)=waiter;
  if(!install_pickup_hooks(base))return;
  c->player_rel=base;return;
 }
}
/* Grab only the tile immediately across a cardinal face. No diagonal
 * ray extension: a remote corner is not a valid handle. */
static int cardinal_face(u16 yaw,int px,int pz,int ax,int az,int w,int h,int *dx,int *dz){
 int q=((yaw+0x2000u)>>14)&3; int delta=(short)(yaw-(q<<14));
 if(delta < -0x0800 || delta > 0x0800)return 0;
 *dx=q==1?1:q==3?-1:0;*dz=q==0?1:q==2?-1:0;
 int x=px+*dx,z=pz+*dz;
 return !(px>=ax&&px<ax+w&&pz>=az&&pz<az+h) && x>=ax&&x<ax+w&&z>=az&&z<az+h;
}
/* A tile alone does not describe a handle: reject lateral corner approaches. */
static int face_centerline(float x,float z,int px,int pz,int dx,int dz){
 float lateral=dx?z-frame_float((u32)(pz*32+16)):x-frame_float((u32)(px*32+16));
 float limit=frame_float(8);return lateral>=-limit&&lateral<=limit;
}
static u16 *grab_target(Cache *cache,void *player,u32 relbase,void *field,int *anchor){
 (void)relbase;float *pp=(float*)((u8*)player+0x64);
 int px=((int)pp[0])>>5,pz=((int)pp[2])>>5;
 u16 yaw=*(u16*)((u8*)player+0x7e);int q=((yaw+0x2000u)>>14)&3;
 int dx=q==1?1:q==3?-1:0,dz=q==0?1:q==2?-1:0;
 u16 *tile=resolve_anchor(cache,field,px+dx,pz+dz,anchor);if(!tile||!native_interactable(anchor[0],anchor[1]))return 0;
 if(FN(native_export(51),int(*)(u32,u32))(anchor[0],anchor[1]))return 0;
 int w,h;dimensions(footprint(*tile),angle_for(cache,tile),&w,&h);
 if(!cardinal_face(yaw,px,pz,anchor[0],anchor[1],w,h,&dx,&dz))return 0;
 /* Accept the full cardinal face, including off-center approaches. */
 u16 desired=*(u16*)((u8*)player+0x2052);
 if(WORD(player,0x222c)==1&&!cardinal_face(desired,px,pz,anchor[0],anchor[1],w,h,&dx,&dz))return 0;
 return tile;
}
/* Use the original indoor findPutUnit direction order, 48-unit floor reach
 * and canPass geometry, replacing only its masked indoor unit-map lookup. */
static u16 *pickup_target(Cache*c,void*p,void*field,int*out){
 u32 manager=display_module(115,0x5694);if(!manager)return 0;
 float*pos=(float*)((u8*)p+0x64);u16 yaw=*(u16*)((u8*)p+0x7e);
 int px=((int)pos[0])>>5,pz=((int)pos[2])>>5;
 for(int direction=0;direction<4;direction++){
  int x,z;
  if(!FN(manager+0x2398,int(*)(int*,int*,const float*,const u16*,int))(&x,&z,pos,&yaw,direction))continue;
  u16*raw=tile_at(field,x,z);
  if(direction==0&&raw&&*raw!=0xfff1&&footprint(*raw)<0)return 0;
  int anchor[2];u16*t=resolve_anchor(c,field,x,z,anchor);if(!t)continue;
  float dx=frame_float(x*32+16)-pos[0],dz=frame_float(z*32+16)-pos[2];
  if(dx*dx+dz*dz>frame_float(48*48))continue;
  if(!FN(manager+0x197c,int(*)(int,int,int,int))(px,pz,x,z))continue;
  if(!FN(native_export(47),int(*)(int,int))(anchor[0],anchor[1]))continue;
  out[0]=anchor[0];out[1]=anchor[1];return t;
 }
 return 0;
}
void native_bubble(Cache**cp,const u16*item,void*p){
 u16 hidden=0xfff1;
 if(town()&&p){void*field=FN(0x80190c44,void*(*)(int))(1);
  if(resolve_anchor(*cp,field,(int)WORD(p,0x2190),(int)WORD(p,0x2194),0))item=&hidden;
 }
 FN(0x801b0a5c,void(*)(const u16*))(item);
}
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
static float grab_visual_progress(Cache*c){return (c->grab_direction&1)?motion_progress(c->grab_elapsed,c->grab_duration):c->grab_root_progress;}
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
 if(c->motion_audio_attempt)return 0;
 u32 state=WORD(mgr,0x37c);if(state!=0&&state!=3)return 0;
 c->motion_audio_attempt=1;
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
 return c&&town()&&c->player_rel==base&&WORD(p,0x2240)==FN(0x800dcf58,u32(*)(void))()&&WORD(p,0x222c)<=1&&(c->music_menu_active||(c->rest_phase&&c->rest_player==p));
}
static void lock_pin(Cache*c,void*p){
 if(c->music_menu_active){if(WORD(p,0x222c)>=0x32&&WORD(p,0x222c)<=0x34)return;pin_player(p,c->menu_lock_x,c->menu_lock_z,c->menu_lock_yaw);}
 else if(c->rest_phase&&c->rest_player==p&&c->rest_phase!=NATIVE_BED_ACTIVE){
  float x=c->rest_seat_x,z=c->rest_seat_z;u16 yaw=c->rest_yaw;
  if(c->rest_phase==1){x=c->rest_from_x;z=c->rest_from_z;yaw=c->rest_entry_yaw;}
  else if(c->rest_phase==5){x=c->rest_from_x;z=c->rest_from_z;yaw=c->rest_exit_yaw;}
  /* Native bed and chair roots are relative to floor-level actor coordinates. */
  ((float*)((u8*)p+0x64))[1]=c->rest_floor_y;
  ((float*)((u8*)p+0x70))[1]=c->rest_floor_y;
  pin_player(p,x,z,yaw);
  if(c->rest_kind==2&&c->rest_phase==5){float*d=(float*)((u8*)p+0x205c);d[0]=x;d[1]=c->rest_floor_y;d[2]=z;}
 }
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
 FN(base+0x24668,int(*)(void*,int,int,int,float,float,float,float))(p,id,once,0,frame_float(10),frame_float(0),frame_float(1),frame_float(16));
 c->grab_anim=id;return WORD(p,0x2220)==(u32)id;
}
static void grab_release(Cache*c,void*p,u32 base){
 if(c->grab_anim>=39&&c->grab_anim<=45&&WORD(p,0x2220)==(u32)c->grab_anim){
  FN(base+0x24628,int(*)(void*,int,int))(p,0,0);
 }
 if(c->grab_sync){grab_pin(c,p);c->grab_commit=1;}
 motion_stop(c);c->grab_tile=0;if(!c->grab_sync)c->grab_player=0;c->grab_frames=0;c->grab_step=0;c->grab_pause=0;c->grab_anim=-1;c->grab_turn_lock=0;c->grab_neutral=0;c->a_held=0;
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
 int next=(r->angle+(d==1?3:1))&3,w,h,ow,oh;
 dimensions(footprint(*tile),next,&w,&h);dimensions(footprint(*tile),r->angle&3,&ow,&oh);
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
 FN(native_export(21),void(*)(int,int,int,int,int))(x,z,nx,nz,(r->angle+(d==1?3:1))&3);
 r->angle=(r->angle&12)|((r->angle+(d==1?3:1))&3);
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
static int is_music_player(u16 id){
 u16 item=id&0xfffc;u8*b=FN(0x800c27e0,u8*(*)(void*,u16*))(FN(0x800c24cc,void*(*)(void))(),&item);
 return b&&b[0x166]==3&&(b[0x171]==0x1f||b[0x171]==0x20);
}
/* Smoothstep in squared world distance: full near 2 tiles, zero beyond 6.
 * This avoids a dependency on libm and is monotonic. */
static float music_weight(float dist2){
 float inner=frame_float(4096),outer=frame_float(36864),one=frame_float(1);
 if(dist2<=inner)return one;if(dist2>=outer)return frame_float(0);
 float t=(outer-dist2)/(outer-inner);return t*t*(frame_float(3)-frame_float(2)*t);
}
#define BGM_HANDLE WORD(0x80564964,0x44)
/* Keep the sound heap inside its existing boot reservation. One extra group
 * heap is allocated lazily from the native scene heap only with enough space.
 * The native heap vtable slots are the same ones used by operator new:
 * alloc at +0x14 and getAllocatableSize at +0x28. Preflight leaves headroom. */
#define MUSIC_HEAP_BASE 0x807c0080u
#define MUSIC_HEAP_STRIDE 0x40000u
/* Read-only runtime counters in the overlay's reserved MEM1 region. */
#define AUDIO_DIAG ((volatile u32*)0x807ff800u)
#define FURNITURE_MENU_HUD WORD(0x807ff8f0u,0)
/* One fixed heap, one voice; no second allocation or group eviction. */
static int music_audio_prepare(Cache*c,u32 id){
 (void)c;u32 mgr=0x805641e0,base=MUSIC_HEAP_BASE;void*heap=(void*)base;
 if(id<6598||id>6672)return 0;
 if(FN(0x801cfca4,int(*)(u32,u32))(mgr,id))return 1;
 u32 state=WORD(mgr,0x37c);if(state!=0&&state!=3)return 0;
 if(!WORD(base,0x60)){
  FN(0x8026d310,void(*)(void*))(heap);
  if(!FN(0x8026d3c8,int(*)(void*,u32,u32))(heap,base+0x80,0x3f000)){
   FN(0x8026d358,void(*)(void*,int))(heap,0);return 0;
  }
  WORD(base,0x60)=1;
 }else FN(0x8026d4b4,void(*)(void*))(heap);
 WORD(base,0x64)=id;
 FN(0x801e2cc8,void(*)(u32,u32,u32,void*))(mgr+0x35c,id-6568,mgr+0x1b8,heap);
 return FN(0x801cfca4,int(*)(u32,u32))(mgr,id);
}
static void music_extra_release(Cache*c){(void)c;}
/* Native catalog lookup is zero-based; stored state reserves zero for stop. */
static unsigned song_state_index(int native_index){return native_index>=0&&native_index<75?(unsigned)(native_index+1):0;}
static unsigned song_sound_id(unsigned state_index){return state_index>=1&&state_index<=75?0x19c5u+state_index:0;}
static void music_volume(u32 handle,float gain){
 if(mem(handle))FN(0x8025fe1c,void(*)(void*,int,float))((void*)handle,0,gain);
}
static void music_restore_bgm(Cache*c){
 if(c->music_bgm_handle&&BGM_HANDLE==c->music_bgm_handle&&mem(BGM_HANDLE)&&WORD(BGM_HANDLE,0x98)==c->music_bgm_id)
  music_volume(BGM_HANDLE,c->music_bgm_level);
 c->music_bgm_handle=0;
}
static void voice_stop(MusicVoice*v){
 if(mem(v->handle)){
  if(v->handle!=BGM_HANDLE)FN(0x8025ed4c,void(*)(void*,int))((void*)v->handle,0);
  FN(0x80267afc,void(*)(void*))(&v->handle);
 }
 v->handle=0;v->id=0;v->slot=-1;v->retry=0;v->mix=frame_float(0);
}
static void music_stop(Cache*c){
 music_restore_bgm(c);for(int i=0;i<MUSIC_VOICES;i++)voice_stop(c->voices+i);
}
/* Hooked only while our outdoor music menu is active; native indoor calls
 * fall through to their original functions and room state. */
int music_select(Cache**cp,const u16*item){
 Cache*c=*cp;if(!c||!town()||c->music_menu_active!=1)return 0;
 void*field=FN(0x80190c44,void*(*)(int))(1);
 u16*t=tile_at(field,c->music_menu_x,c->music_menu_z);
 if(t!=c->music_menu_tile||!t||*t!=c->music_menu_item)return 0;
 FurnitureState *r=state_find(c->music_menu_x,c->music_menu_z,*t,1);if(!r)return 1;
 if(!item){r->index=0;return 1;}
 if(!mem((u32)item))return 1;
 u16 song=*item;
 if(FN(0x800a658c,int(*)(void*))(&song)!=14)return 1;
 int index=FN(0x800c303c,int(*)(void*,u16*))(FN(0x800c2b34,void*(*)(void))(),&song);
 unsigned stored=song_state_index(index);if(!stored)return 1;
 r->song=song;r->index=(u16)stored;
 for(int j=0;j<STATE_COUNT;j++){
  FurnitureState*other=STATES+j;if(other==r||!other->id||!other->index)continue;
  int dx=(int)other->x-r->x,dz=(int)other->z-r->z;
  if(dx*dx+dz*dz>36)continue;
  u16*ot=tile_at(field,other->x,other->z);if(!ot||*ot!=other->id)continue;
  other->song=song;other->index=(u16)stored;
 }
 if(c->voices[0].id&&c->voices[0].id!=song_sound_id(stored))voice_stop(c->voices);
 return 1;
}
/* The native menu initializes its title and selected list row from this query.
 * MWCC passes a hidden pointer to the returned two-byte Item. */
int music_current(Cache**cp,u16*out){
 Cache*c=*cp;if(!c||!town()||c->music_menu_active!=1||!out)return 0;
 void*field=FN(0x80190c44,void*(*)(int))(1);
 u16*t=tile_at(field,c->music_menu_x,c->music_menu_z);
 if(!t||t!=c->music_menu_tile||*t!=c->music_menu_item)return 0;
 FurnitureState*r=state_find(c->music_menu_x,c->music_menu_z,*t,0);
 *out=(r&&r->index)?r->song:0xfff1;return 1;
}
static int furniture_sound(Cache*c,u16 id,int on);
static int furniture_function(u16 id);
static int storage_kind(u16 id);
static void music_open(Cache*c,u16*tile,int x,int z,int storage){
 if(!FN(0x8019a5e4,int(*)(void))())return;
 c->music_menu_tile=tile;c->music_menu_item=*tile;c->music_menu_x=x;c->music_menu_z=z;
 /* Native catalog/pocket-picker handoffs require the UI tag's hidden
  * state and NO_BGM guard, rather than opening catalog directly. */
 if(!storage){c->music_menu_active=5;c->music_close_guard=6;FURNITURE_MENU_HUD=1;return;}
 if(FN(0x8019a608,int(*)(u8,int))(0x5e,0)){c->music_menu_active=2;c->music_close_guard=6;FURNITURE_MENU_HUD=1;}
}
/* Keep the existing storage transaction/menu adapter. The actual chest player
 * states own opening, waiting and reverse closing, including completion. */
static int storage_begin(Cache*c,void*p,u32 base,u16*tile,int x,int z){
 int type=furniture_function(*tile)-0x16;if(type<0||type>4)return 0;
 /* Native getChestType returns -1 for closet/cooler: model and menu only. */
 if(type>2){
  c->music_menu_tile=tile;c->music_menu_item=*tile;c->music_menu_x=x;c->music_menu_z=z;
  FN(native_export(38),int(*)(int,int,int))(x,z,1);music_open(c,tile,x,z,1);return 1;
 }
 c->music_menu_tile=tile;c->music_menu_item=*tile;c->music_menu_x=x;c->music_menu_z=z;
 c->music_menu_active=3;c->grab_elapsed=0;FURNITURE_MENU_HUD=1;
 WORD(p,0x2254)=type;
 float*target=(float*)((u8*)p+0x2068);target[0]=c->menu_lock_x;target[1]=((float*)((u8*)p+0x64))[1];target[2]=c->menu_lock_z;
 *(u16*)((u8*)p+0x22c4)=c->menu_lock_yaw;
 if(!FN(native_export(38),int(*)(int,int,int))(x,z,1))furniture_sound(c,*tile,1);
 if(FN(0x800b63ec,u32(*)(int))(0x74+type*2))FN(base+0x23de4,void(*)(void*,int))(p,0x32);
 else music_open(c,tile,x,z,1);
 return 1;
}
static void storage_tick(Cache*c,void*p,u32 base){
 if(c->music_menu_active!=3&&c->music_menu_active!=4)return;
 int type=furniture_function(c->music_menu_item)-0x16;if(type<0||type>4)return;
 if(type>2){
  if(c->music_menu_active==4){FN(native_export(38),int(*)(int,int,int))(c->music_menu_x,c->music_menu_z,3);
   c->music_menu_active=0;c->music_close_guard=6;FURNITURE_MENU_HUD=0;c->a_held=1;}
  return;
 }
 unsigned state=WORD(p,0x222c);
 if(c->music_menu_active==3){
  if(state==0x33)music_open(c,c->music_menu_tile,c->music_menu_x,c->music_menu_z,1);
 }else {
  if(!c->grab_elapsed){
   if(!FN(native_export(38),int(*)(int,int,int))(c->music_menu_x,c->music_menu_z,3))furniture_sound(c,c->music_menu_item,0);
   c->grab_elapsed=1;
   FN(base+0x23de4,void(*)(void*,int))(p,0x34);
  }else if(state==0){
   /* executeChestClose owns the reverse endpoint and native idle transition. */
   c->music_menu_active=0;c->music_close_guard=6;FURNITURE_MENU_HUD=0;c->a_held=1;
  }
 }
}
static int menu_player_tick(Cache*c,void*p,u32 base){
 if(!c->music_menu_active)return 0;
 storage_tick(c,p,base);
 if(WORD(p,0x222c)>=0x32&&WORD(p,0x222c)<=0x34)return 1;
 /* storage_tick can finish the close and clear menu ownership. Keep this
  * final update anchored to the menu; never fall through to stale bed data. */
 pin_player(p,c->menu_lock_x,c->menu_lock_z,c->menu_lock_yaw);
 return 1;
}
static int song_valid(void*field,FurnitureState*r){
 if(!r->id||!r->index||r->index>75)return 0;
 u16*t=tile_at(field,r->x,r->z);if(!t)return 0;
 if(*t!=r->id){r->id=0;return 0;}return 1;
}
static float song_gain(FurnitureState*r,float*pp,float*dx){
 int w,h;dimensions(footprint(r->id),r->angle&3,&w,&h);
 *dx=frame_float(r->x*32+w*16)-pp[0];float dz=frame_float(r->z*32+h*16)-pp[2];
 return music_weight((*dx)*(*dx)+dz*dz);
}
static void music_tick(Cache*c,void*field,float*pp){
 if(c->music_menu_active==5){
  u32 tag=WORD(0x8074e978u,0); /* dAcUitag::l_this */
  if(!mem(tag)||!FN(0x8019a5e4,int(*)(void))())return;
  /* Native openMenuB accepts STATE_HIDDEN only. Close the idle tab through
   * its own APIs before requesting the catalog, even with the pointer shown. */
  FN(0x801802ac,void(*)(void))();
  FN(0x801803c4,void(*)(void*))((void*)tag);
  if(FN(0x801801f8,int(*)(int))(2))c->music_menu_active=1;
  return;
 }
 if(c->music_menu_active==1||c->music_menu_active==2){c->music_close_guard=6;if(FN(c->music_menu_active==1?0x8019a76c:0x8019a5e4,int(*)(void))()){
  if(c->music_menu_active==2){c->music_menu_active=4;c->grab_elapsed=0;}
  else {c->music_menu_active=0;FURNITURE_MENU_HUD=0;}
 }}
 else if(c->music_close_guard&&!FN(0x800fa754,int(*)(void))()&&!FN(0x800fa76c,int(*)(void))())--c->music_close_guard;
 if(!field||!pp)return;
 AUDIO_DIAG[0]=0x4f463137u;
 float zero=frame_float(0),one=frame_float(1),peak=zero;
 /* Keep current song while it has any audible source. Transfer the
  * same handle to another emitter with the same song; no restart at handoff.
  * Different selections remain independent and wait until current song is
  * out of range, stopped, removed or explicitly changed. */
 MusicVoice *active=c->voices;int best=-1,same=-1;float bestgain=zero,samegain=zero;
 for(int j=0;j<STATE_COUNT;j++){
  FurnitureState*r=STATES+j;if(!song_valid(field,r))continue;
  float dx,g=song_gain(r,pp,&dx);
  if(g>bestgain){bestgain=g;best=j;}
  if(active->id==song_sound_id(r->index)&&g>samegain){samegain=g;same=j;}
 }
 if(active->slot>=0){
  FurnitureState*r=STATES+active->slot;
  /* Selection changes are handled in music_select, not inferred from slot reuse. */
  if(same>=0){if(active->slot!=same)AUDIO_DIAG[29]++;active->slot=same;}
  else if(best>=0)voice_stop(active);
  else if(!active->handle||active->mix<one/frame_float(100)||!song_valid(field,r))voice_stop(active);
 }
 if(active->slot<0&&best>=0){active->slot=best;active->id=song_sound_id(STATES[best].index);}
 for(int i=0;i<MUSIC_VOICES;i++){
  MusicVoice*v=c->voices+i;if(v->slot<0)continue;
  float dx,target=song_gain(STATES+v->slot,pp,&dx);
  if(v->retry>0)--v->retry;
  if(!mem(v->handle)&&target>zero&&!v->retry&&mem(BGM_HANDLE)){
   u32 bg=BGM_HANDLE;v->retry=60;v->handle=0;
   int prepared=music_audio_prepare(c,v->id);AUDIO_DIAG[20+i*4]++;AUDIO_DIAG[21+i*4]=prepared;AUDIO_DIAG[22+i*4]=0;
   if(prepared&&BGM_HANDLE==bg){
    AUDIO_DIAG[22+i*4]=FN(0x801cf820,int(*)(u32,void*,u32))(0x805641e0,&v->handle,v->id);AUDIO_DIAG[23+i*4]=v->handle;
    int duplicate=v->handle==bg;
    for(int j=0;j<MUSIC_VOICES;j++)if(j!=i&&v->handle&&v->handle==c->voices[j].handle)duplicate=1;
    if(duplicate){FN(0x80267afc,void(*)(void*))(&v->handle);v->handle=0;}
    if(mem(v->handle)&&BGM_HANDLE!=bg){voice_stop(v);continue;}
    if(mem(v->handle))music_volume(v->handle,zero);
   }
  }
  if(!mem(v->handle)){v->mix=zero;continue;}
  if(v->handle==BGM_HANDLE){FN(0x80267afc,void(*)(void*))(&v->handle);v->handle=0;v->mix=zero;continue;}
  v->mix+=(target-v->mix)/frame_float(20);
  music_volume(v->handle,v->mix);if(v->mix>peak)peak=v->mix;
  float pan=dx/frame_float(192);if(pan>one)pan=one;if(pan< -one)pan=-one;
  FN(0x8025fec8,void(*)(void*,float))((void*)v->handle,pan);
 }
 AUDIO_DIAG[5]=c->music_extra_base;AUDIO_DIAG[6]=BGM_HANDLE;
 for(int i=0;i<MUSIC_VOICES;i++){MusicVoice*v=c->voices+i;AUDIO_DIAG[8+i*5]=(u32)v->slot;AUDIO_DIAG[9+i*5]=v->id;AUDIO_DIAG[10+i*5]=v->handle;AUDIO_DIAG[11+i*5]=v->retry;union{float f;u32 u;}m;m.f=v->mix;AUDIO_DIAG[12+i*5]=m.u;}
 if(!mem(BGM_HANDLE)||peak<=zero){music_restore_bgm(c);return;}
 if(c->music_bgm_handle!=BGM_HANDLE||c->music_bgm_id!=WORD(BGM_HANDLE,0x98)){
  c->music_bgm_handle=BGM_HANDLE;c->music_bgm_id=WORD(BGM_HANDLE,0x98);
  c->music_bgm_level=*(float*)(BGM_HANDLE+0xa0);
  if(c->music_bgm_level<zero||c->music_bgm_level>one)c->music_bgm_level=one;
 }
 music_volume(BGM_HANDLE,c->music_bgm_level*(one-peak));
}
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
static int rest_animate(Cache*c,void*p,u32 base,int id,int once){
 if(!FN(0x800b63ec,u32(*)(int))(id))return 0;
 FN(base+0x24668,int(*)(void*,int,int,int,float,float,float,float))(p,id,once,0,frame_float(0),frame_float(0),frame_float(1),frame_float(16));
 return WORD(p,0x2220)==(u32)id;
}
static void rest_cancel(Cache*c,void*p,u32 base){
 c->rest_sound_pending=0;
 c->rest_phase=0;c->rest_tile=0;c->rest_player=0;c->grab_sync=0;c->grab_player=0;c->a_held=1;
 WORD(p,0x21c8)=0x3f800000u;WORD(p,0x21cc)=0x3f800000u;
 FN(base+0x24648,int(*)(void*,int,int))(p,0,0);
}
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
static int rest_native_ready(u32 base){
 return WORD(base,0xd688)==0x9421ffe0u && WORD(base,0xd68c)==0x7c0802a6u && WORD(base,0xf208)==0xc063205cu && WORD(base,0xdbb4)==0x80032248u && WORD(base,0xdc20)==0x9421fff0u && WORD(base,0xdc28)==0x38800037u;
}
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
 if(!rest_native_ready(base))return 0;
 if(kind==2&&!rest_head_tile(x,z,w,h,yaw>>14,&sx,&sz))return 0;
 if(!FN(0x800b63ec,u32(*)(int))(kind==1?0x31:0x37)||!FN(0x800b63ec,u32(*)(int))(out))return 0;
 if(!FN(0x800b63ec,u32(*)(int))(in))return 0;
 if(kind==2){
  float rx,rz;bed_rest_origin(x,z,w,h,yaw>>14,sx,sz,&rx,&rz);
  c->rest_player=p;c->rest_tile=tile;c->rest_id=*tile;c->rest_x=x;c->rest_z=z;
  c->rest_kind=2;c->rest_phase=NATIVE_BED_ACTIVE;c->rest_roll_tile=0;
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
  return WORD(p,0x222c)==0x2b;
 }
 if(WORD(p,0x222c)==1)FN(base+0x23de4,void(*)(void*,int))(p,0);
 FN(base+0x24668,int(*)(void*,int,int,int,float,float,float,float))(p,in,1,0,frame_float(0),frame_float(0),frame_float(1),frame_float(16));
 if(WORD(p,0x2220)!=(u32)in)return 0;
 c->rest_player=p;c->rest_tile=tile;c->rest_id=*tile;c->rest_x=x;c->rest_z=z;c->rest_kind=kind;c->rest_phase=1;c->rest_frames=0;c->rest_neutral=0;
 c->rest_sound_pending=0;seat_audio_prepare(*tile);
 c->rest_yaw=yaw;c->rest_entry_yaw=entry;c->rest_anim_in=in;c->rest_anim_out=out;
 c->rest_from_x=pos[0];c->rest_from_z=pos[2];c->rest_start_x=pos[0];c->rest_start_z=pos[2];c->rest_floor_y=pos[1];
 c->rest_seat_x=frame_float(sx*32+16);c->rest_seat_z=frame_float(sz*32+16);
 /* Vanilla initLieDown/initSitDown back away one unit from the target.
  * Their position helpers advance by 32 along mTargetAngle. */
 c->rest_approach_x=c->rest_seat_x; c->rest_approach_z=c->rest_seat_z;
 float approach=frame_float(33);
 if(dx>0)c->rest_approach_x-=approach;else if(dx<0)c->rest_approach_x+=approach;
 if(dz>0)c->rest_approach_z-=approach;else if(dz<0)c->rest_approach_z+=approach;
 c->rest_side=(in==0x2e?0:(((q+1)&3)==(yaw>>14)?2:1));
 REST_DIAG[0]=0x52533235u;REST_DIAG[1]=kind;REST_DIAG[2]=in;REST_DIAG[3]=c->rest_side;
 /* Preserve the established chair approach and final seating orientation. */
 c->grab_sync=0;c->grab_player=0;c->grab_commit=0;
 FN(0x8000f828,void(*)(int))(0x1798);
 return 1;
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
static int rest_floor_clear(Cache*c,void*field,int x,int z){
 if(!tile_at(field,x,z))return 0;
 u16*other=resolve_anchor(c,field,x,z,0);if(other&&!furniture_walk_on(*other))return 0;
 float point[3]={frame_float(x*32+16),c->rest_floor_y,frame_float(z*32+16)};
 float radius=frame_float(0),height=frame_float(0);int attr=0;
 if(FN(0x8008d3a0,int(*)(void*,float*,float*,int*,int,int))(field,&radius,&height,&attr,x,z)&&radius>frame_float(0))return 0;
 if(FN(0x80074974,float(*)(const float*,int))(point,0)!=c->rest_floor_y)return 0;
 return FN(0x80075d3c,int(*)(const float*))(point)==-1 && rest_space_free(point);
}
/* Same 32-unit lateral root displacement and +16 pillow probe as native
 * calcSeatPos/checkSeat. A neighboring bed must share its facing and side row. */
static u16*bed_roll_target(Cache*c,void*field,int q,int*out,float*root){
 root[0]=c->rest_seat_x;root[1]=c->rest_floor_y;root[2]=c->rest_seat_z;
 bed_head_offset(q,frame_float(32),&root[0],&root[2]);
 float hx=root[0],hz=root[2];bed_head_offset(c->rest_yaw>>14,frame_float(16),&hx,&hz);
 int x=((int)hx)>>5,z=((int)hz)>>5;
 u16*t=resolve_anchor(c,field,x,z,out);if(!t)return 0;
 int func=furniture_function(*t);if(func<0x13||func>0x15)return 0;
 int angle=angle_for(c,t),w,h;dimensions(footprint(*t),angle,&w,&h);
 if(((angle+1)&3)!=(c->rest_yaw>>14)||!rest_head_tile(out[0],out[1],w,h,c->rest_yaw>>14,&x,&z))return 0;
 float rx,rz;bed_rest_origin(out[0],out[1],w,h,c->rest_yaw>>14,x,z,&rx,&rz);
 if(rx!=root[0]||rz!=root[2])return 0;
 return t;
}
static int rest_tick(Cache*c,void*p,u32 base,void*field){
 if(!c->rest_phase||c->rest_player!=p||c->rest_phase==NATIVE_BED_ACTIVE)return 0;
 u16*t=tile_at(field,c->rest_x,c->rest_z);
 if(!t||t!=c->rest_tile||*t!=c->rest_id){pin_player(p,c->rest_from_x,c->rest_from_z,c->rest_entry_yaw);rest_cancel(c,p,base);return 1;}
 /* Preload during entry and retain files while seated/standing, independently
  * of actor admission. Retry a delayed cue once instead of silently losing it. */
 if(c->rest_kind==1)seat_audio_prepare(*t);
 ++c->rest_frames;
 int stopped=mem(WORD(p,0x3c8))&&FN(0x802b0a08,int(*)(void*))((u8*)p+0x3c4);
 if(c->rest_phase==1){
  if((stopped&&c->rest_frames>2)||c->rest_frames>=180){
   if(!FN(base+0x24648,int(*)(void*,int,int))(p,0x31,0)){pin_player(p,c->rest_start_x,c->rest_start_z,c->rest_entry_yaw);rest_cancel(c,p,base);return 1;}
   c->rest_phase=2;c->rest_neutral=0;c->rest_frames=0;c->rest_sound_pending=1;
  }
 }else if(c->rest_phase==2){
  if(WORD(p,0x2220)!=0x31)rest_animate(c,p,base,0x31,0);
  if(stick_neutral())c->rest_neutral=1;
  if(c->rest_neutral&&!stick_neutral()){
   int dir=FN(base+0x2cf14,int(*)(void*))(p),func=furniture_function(*t);
   if(dir<0||dir>3||dir==2||(func<=0x0f&&dir!=0))return 1;
   int q=((c->rest_yaw>>14)+(dir==1?1:dir==3?3:0))&3;
   int x=((int)c->rest_seat_x)>>5,z=((int)c->rest_seat_z)>>5;
   x+=q==1?1:q==3?-1:0;z+=q==0?1:q==2?-1:0;
   if(!rest_floor_clear(c,field,x,z)){FN(0x8000f828,void(*)(int))(0x173f);c->rest_neutral=0;}
   else if(FN(0x800b63ec,u32(*)(int))(dir==1?0x34:dir==3?0x33:0x32)&&
           FN(base+0x24648,int(*)(void*,int,int))(p,dir==1?0x34:dir==3?0x33:0x32,1)){
    c->rest_from_x=c->rest_seat_x+(q==1?frame_float(32):q==3?-frame_float(32):frame_float(0));
    c->rest_from_z=c->rest_seat_z+(q==0?frame_float(32):q==2?-frame_float(32):frame_float(0));
    c->rest_exit_yaw=(u16)(q<<14);WORD(p,0x2248)=dir;
    c->rest_exit_x=x;c->rest_exit_z=z;c->rest_phase=dir!=0?4:3;c->rest_frames=0;c->rest_sound_pending=2;
   }
  }
 }else if(c->rest_phase==4){
  if((stopped&&c->rest_frames>2)||c->rest_frames>=180){
   c->rest_yaw=c->rest_exit_yaw;
   if(FN(base+0x24648,int(*)(void*,int,int))(p,0x32,1)){c->rest_phase=3;c->rest_frames=0;}
   else {c->rest_yaw=(u16)((angle_for(c,t)&3)<<14);c->rest_phase=2;c->rest_neutral=0;c->rest_frames=0;}
  }
 }else if(c->rest_phase==5){
  if(c->rest_frames>=12){lock_pin(c,p);rest_cancel(c,p,base);return 1;}
 }else if((stopped&&c->rest_frames>2)||c->rest_frames>=180){
  float*dest=(float*)((u8*)p+0x205c);dest[0]=c->rest_from_x;dest[1]=c->rest_floor_y;dest[2]=c->rest_from_z;
  FN(base+0xf204,void(*)(void*))(p);REST_DIAG[8]++;
  FN(base+0x24648,int(*)(void*,int,int))(p,0,0);c->rest_phase=5;c->rest_frames=0;
 }
 seat_audio_cue(c,*t);
 lock_pin(c,p);return 1;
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
 void*field=FN(0x80190c44,void*(*)(int))(1);int anchor[2];
 if(!pickup_target(c,p,field,anchor))return FN(original,int(*)(void*))(p);
 u32 fg=display_module(111,0xc08c);if(!fg)return FN(original,int(*)(void*))(p);
 int request=FN(fg+0x9d80,int(*)(int,int,int))((int)WORD(p,0x2240),anchor[0],anchor[1]);
 WORD(p,0x2190)=anchor[0];WORD(p,0x2194)=anchor[1];WORD(p,0x229c)=request;
 if(request==-1)return 0;
 FN(base+0x23de4,void(*)(void*,int))(p,0x51);
 return 1;
}
/* Only the BED_WAIT execute member is adapted. All animation and movement
 * transitions use the original player init/execute/end state table entries. */
void native_bed_wait(Cache**cp,void*p){
 Cache*c=*cp;u32 base=native_player_text();if(!base)return;
 if(!c||!town()||c->rest_phase!=NATIVE_BED_ACTIVE||c->rest_player!=p){
  FN(base+0xdc64,void(*)(void*))(p);return;
 }
 float*pos=(float*)((u8*)p+0x64);
 if(c->rest_roll_tile){
  c->rest_tile=c->rest_roll_tile;c->rest_id=c->rest_roll_id;
  c->rest_x=c->rest_roll_x;c->rest_z=c->rest_roll_z;c->rest_roll_tile=0;
 }
 c->rest_seat_x=pos[0];c->rest_floor_y=pos[1];c->rest_seat_z=pos[2];c->rest_yaw=*(u16*)((u8*)p+0x7e);
 int dir=FN(base+0x2cf14,int(*)(void*))(p);if(dir!=1&&dir!=3)return;
 int q=((c->rest_yaw>>14)+(dir==1?1:3))&3;
 void*field=FN(0x80190c44,void*(*)(int))(1);int out[2];float root[3];
 u16*t=bed_roll_target(c,field,q,out,root);WORD(p,0x2248)=dir;
 if(t&&rest_space_free(root)&&FN(0x80074974,float(*)(const float*,int))(root,0)==c->rest_floor_y&&FN(0x80075d3c,int(*)(const float*))(root)==-1){
  c->rest_roll_tile=t;c->rest_roll_id=*t;c->rest_roll_x=out[0];c->rest_roll_z=out[1];
  FN(base+0x23de4,void(*)(void*,int))(p,0x30);return;
 }
 int x=((int)pos[0])>>5,z=((int)pos[2])>>5;
 x+=q==1?1:q==3?-1:0;z+=q==0?1:q==2?-1:0;
 FN(base+0x23de4,void(*)(void*,int))(p,!t&&rest_floor_clear(c,field,x,z)?0x2d:0x31);
}
/* Native checkWalkTransition calls the same action dispatcher after move input.
 * Outdoor contact adapter: require held forward movement close to a seat face.
 * Do not invoke indoor requestHold/requestPull on field-item-only furniture. */
static int walk_rest(Cache*c,void*p,u32 base,void*field){
 if(WORD(p,0x222c)!=1||stick_neutral()||a_pressed()||c->music_close_guard||!FN(0x8019a5e4,int(*)(void))()||(WORD(p,0x2274)&2)){c->rest_contact_frames=0;return 0;}
 if(FN(base+0x2cf14,int(*)(void*))(p)!=0){c->rest_contact_frames=0;return 0;}
 int a[2];u16*t=grab_target(c,p,base,field,a);if(!t){c->rest_contact_frames=0;return 0;}
 int f=furniture_function(*t),kind=f>=0x0d&&f<=0x12?1:f>=0x13&&f<=0x15?2:0;
 if(!kind){c->rest_contact_frames=0;return 0;}
 float*pos=(float*)((u8*)p+0x64);int px=((int)pos[0])>>5,pz=((int)pos[2])>>5;
 int q=((*(u16*)((u8*)p+0x7e)+0x2000u)>>14)&3;
 float dist=q==0?frame_float((pz+1)*32)-pos[2]:q==1?frame_float((px+1)*32)-pos[0]:q==2?pos[2]-frame_float(pz*32):pos[0]-frame_float(px*32);
 if(dist>frame_float(20)){c->rest_contact_frames=0;return 0;}
 if(c->rest_contact_x!=a[0]||c->rest_contact_z!=a[1]||c->rest_contact_q!=q){c->rest_contact_frames=0;c->rest_contact_x=a[0];c->rest_contact_z=a[1];c->rest_contact_q=q;}
 if(++c->rest_contact_frames<10)return 0;
 c->rest_contact_frames=0;return rest_begin(c,p,base,t,a[0],a[1],kind,q);
}
int rotate_furniture(Cache **cp,void *player,u32 relbase){
 Cache*c=*cp;if(!c||!town()||relbase!=c->player_rel)return 0;
 if(WORD(player,0x2240)!=FN(0x800dcf58,u32(*)(void))())return 0;
 if(c->rest_phase==NATIVE_BED_ACTIVE&&c->rest_player==player){
  if(WORD(player,0x222c)!=0)return 1;
  c->rest_phase=0;c->rest_player=0;c->rest_tile=0;c->rest_roll_tile=0;c->a_held=1;c->music_close_guard=6;
 }
 if(WORD(player,0x222c)>1){if(c->rest_player==player){c->rest_phase=0;c->rest_player=0;c->rest_tile=0;}if(c->grab_player==player){motion_stop(c);c->grab_tile=0;c->grab_player=0;c->grab_sync=0;c->grab_step=0;c->a_held=0;}return 0;}
 int pressed=(*(u8*)((u8*)player+0x22ff)!=0) && a_pressed();
 void *field=FN(0x80190c44,void*(*)(int))(1);
 float *pp=(float*)((u8*)player+0x64);int px=((int)pp[0])>>5,pz=((int)pp[2])>>5;
 if(menu_player_tick(c,player,relbase))return 1;
 if(rest_tick(c,player,relbase,field))return 1;
 if(c->grab_tile && c->grab_player==player){
  u16 *tile=tile_at(field,c->grab_x,c->grab_z);
  if(tile!=c->grab_tile||!tile||*tile!=c->grab_id){grab_release(c,player,relbase);return 0;}
  if(c->grab_step==4){
   ++c->grab_elapsed;
   int stopped=mem(WORD(player,0x3c8))&&FN(0x802b0a08,int(*)(void*))((u8*)player+0x3c4);
   float frame=mem(WORD(player,0x3c8))?FN(0x802b0980,float(*)(void*))((u8*)player+0x3c4):frame_float(0);
   /* executeFtrGrab leaves on the update following startHold at frame 5;
    * it does not wait through the rest of the 16-frame grab clip. */
   if(c->grab_moved==3 || c->grab_elapsed>=180 ||
      (c->grab_moved!=2&&(frame>=frame_float(5)||stopped))){grab_release(c,player,relbase);c->a_held=1;}
   else if(c->grab_moved==2&&(frame>=frame_float(5)||stopped)){
    FN(native_export(18),int(*)(int,int,int))(c->grab_x,c->grab_z,0);c->grab_moved=3;
   }
   return 1;
  }
  if(c->grab_pause>0&&!c->grab_step){--c->grab_pause;grab_animate(c,player,relbase,39,0);return 1;}
  if(!pressed&&!c->grab_step){
   if(c->grab_frames<12&&!c->grab_moved&&FN(native_export(18),int(*)(int,int,int))(c->grab_x,c->grab_z,1)){
    /* Native executeFtrGrab uses KAGU_HOLD1 and commits a short tap at frame 5.
     * Keep the player locked until this one-shot actually finishes. */
    if(grab_animate(c,player,relbase,0x27,1)){c->grab_step=4;c->grab_elapsed=0;c->grab_moved=2;return 1;}
    FN(native_export(18),int(*)(int,int,int))(c->grab_x,c->grab_z,0);
    grab_release(c,player,relbase);return 1;
   }
   if(c->grab_frames<12&&!c->grab_moved&&furniture_function(*tile)==HNW_FUNC){
    FurnitureState*st=state_find(c->grab_x,c->grab_z,*tile,1);
    HNW_DIAG[0]=0x484e5735u;HNW_DIAG[1]++;HNW_DIAG[2]=*tile;
    if(st){Rotation*r=rotation_for(c,tile,0);st->angle^=8;if(r)r->angle=st->angle;HNW_DIAG[3]=st->angle;}else HNW_DIAG[4]++;
    /* Use the existing native furniture interaction pose and finish it before
     * releasing the player, as the television switch path already does. */
    if(st&&grab_animate(c,player,relbase,39,1)){c->grab_step=4;c->grab_elapsed=0;return 1;}
    grab_release(c,player,relbase);return 1;
   }
   if(c->grab_frames<12&&!c->grab_moved&&special_tap(c,*tile,c->grab_x,c->grab_z,pp[1])){grab_release(c,player,relbase);return 1;}
   int music_tap=c->grab_frames<12&&!c->grab_moved&&is_music_player(*tile);
   int tv_tap=c->grab_frames<12&&!c->grab_moved&&is_tv(c,*tile);
   int storage_tap=c->grab_frames<12&&!c->grab_moved&&storage_kind(*tile);
   if(c->grab_frames<12&&!c->grab_moved&&(is_tv(c,*tile)||(rotation_for(c,tile,0)&& (rotation_for(c,tile,0)->angle&4)))){
    Rotation*r=rotation_for(c,tile,1);if(r){int i=(int)(r-c->rotations);r->angle^=4;FurnitureState *st=state_find(c->grab_x,c->grab_z,*tile,1);if(st)st->angle=r->angle;c->tv_coords[i][0]=c->grab_x;c->tv_coords[i][1]=c->grab_z;c->tv_y[i]=pp[1];furniture_sound(c,*tile,(r->angle&4)!=0);}
   }
   if(tv_tap&&grab_animate(c,player,relbase,39,1)){c->grab_step=4;c->grab_elapsed=0;return 1;}
   /* Native function categories select animation playback policy; keep switch
    * state separate per placed item, even when the model is shared. */
   if(!tv_tap&&!music_tap&&!storage_tap&&c->grab_frames<12&&!c->grab_moved){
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
   if(music_tap||storage_tap){c->menu_lock_x=pp[0];c->menu_lock_z=pp[2];c->menu_lock_yaw=*(u16*)((u8*)player+0x7e);
    if(storage_tap)storage_begin(c,player,relbase,tile,mx,mz);else music_open(c,tile,mx,mz,0);
   }
   return 1;
  }
  if(pressed&&c->grab_frames<100000)c->grab_frames++;
  if(c->grab_frames<12)return 1;
  if(!rotation_for(c,tile,1)){grab_release(c,player,relbase);c->a_held=1;return 1;}
  if(c->grab_frames<22){float t=motion_progress(c->grab_frames-12,10);
   c->grab_hold_x=motion_lerp(c->grab_start_x,c->grab_align_x,t);c->grab_hold_z=motion_lerp(c->grab_start_z,c->grab_align_z,t);c->grab_sync=1;
   grab_animate(c,player,relbase,39,0);return 1;
  }
  if(c->grab_frames==22){c->grab_hold_x=c->grab_align_x;c->grab_hold_z=c->grab_align_z;c->grab_sync=1;}

  WORD(player,0x88)=0;WORD(player,0x21bc)=0;
  *(u16*)((u8*)player+0x7e)=c->grab_yaw;
  /* Use the logical hold position for destination checks, not the rendered root. */
 px=((int)c->grab_hold_x)>>5;pz=((int)c->grab_hold_z)>>5;
 int dir=pressed?FN(relbase+0x2cf14,int(*)(void*))(player):4;
  if(dir>=4&&stick_neutral())c->grab_blocked=0;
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
    if(grab_animate(c,player,relbase,d==0?43:41,1)){c->grab_step=1;c->grab_elapsed=0;c->grab_root_progress=frame_float(0);motion_start(c,pp[1],d);}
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
   if(translation){
    float *root=(float*)((u8*)player+0x60c);
    c->grab_root_progress=root_progress(root[0],root[2],c->grab_start_x,c->grab_start_z,c->grab_end_x,c->grab_end_z,c->grab_root_progress);
   }
   motion_update(c,pp[1]);
   if(translation||c->grab_elapsed>=c->grab_duration){
    if(translation?(!anim_busy||c->grab_elapsed>=240):step_finished(c->grab_elapsed,c->grab_duration,anim_busy,motion_busy(c))){
     int d=c->grab_direction;
     if(d==0||d==2){
      int dx=c->grab_dx,dz=c->grab_dz;if(d==2){dx=-dx;dz=-dz;}
      int tx=c->grab_target_x,tz=c->grab_target_z;u16 *p=tile_at(field,tx,tz);
      int ok=p&&(*p==0xfff1||p==tile)&&move_grab(c,field,dx,dz,tx,tz);
      set_grab_pos(c,player,frame_float(ok?1:0));c->grab_commit=1;if(ok)c->grab_moved=1;
     }else if(commit_turn(c,field,d,px,pz)){c->grab_moved=1;}
     motion_stop(c);c->grab_step=0;c->grab_pause=12;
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
  if(turn_allowed(&c->grab_turn_lock,&c->grab_neutral,dir,dir>=4&&stick_neutral(),0)){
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
    c->grab_direction=dir;c->grab_pending_dir=dir;c->grab_step=(dir&1)?1:2;c->grab_elapsed=0;c->grab_duration=(dir&1)?30:48;
    if(c->grab_step==1)motion_start(c,pp[1],dir);
   }else if(!ok){
    /* A blocked action plays its native preparation pose once, never moves a tile. */
    if(!c->grab_blocked){c->grab_blocked=1;if(grab_animate(c,player,relbase,anim,1)){c->grab_step=3;c->grab_elapsed=0;}}
   }else grab_animate(c,player,relbase,39,0);
  }else grab_animate(c,player,relbase,39,0);
  return 1;
 }
 if(c->music_menu_active||c->music_close_guard)return 0;
 if(!pressed){c->a_held=0;return walk_rest(c,player,relbase,field);}
 if(c->a_held||(WORD(player,0x2274)&2))return 0;
 // Only acquire on the original confirm edge. Do not steal a held button
 // that began in a menu, an NPC conversation or another action.
 if(!(*(u8*)((u8*)player+0x2302)||*(u8*)((u8*)player+0x2303)||FN(0x800fa748,int(*)(void))()))return 0;
 void *tools=(void*)WORD(player,0xc34);if(!tools||FN(0x800ba888,int(*)(void*))(tools)!=0)return 0;
 int a[2];u16*tile=grab_target(c,player,relbase,field,a);if(!tile||furniture_walk_on(*tile))return 0;
 /* Tap handlers do not require a rotation record. Hold allocates later. */
 c->grab_player=player;c->grab_tile=tile;c->grab_id=*tile;c->grab_x=a[0];c->grab_z=a[1];c->grab_frames=1;c->grab_step=0;c->grab_moved=0;c->grab_anim=-1;c->grab_turn_lock=0;c->grab_neutral=0;c->a_held=1;
 c->grab_yaw=*(u16*)((u8*)player+0x7e);int q=((c->grab_yaw+0x2000u)>>14)&3;
 c->grab_yaw=(u16)(q<<14);c->grab_dx=q==1?1:q==3?-1:0;c->grab_dz=q==0?1:q==2?-1:0;
 c->grab_start_x=c->grab_hold_x=pp[0];c->grab_start_z=c->grab_hold_z=pp[2];
 /* Align with the center of the adjacent tile, not the center of a large dresser. */
 c->grab_align_x=c->grab_dx?pp[0]:frame_float(px*32+16);c->grab_align_z=c->grab_dz?pp[2]:frame_float(pz*32+16);
 c->grab_sync=1;c->grab_pause=0;c->grab_commit=0;c->grab_blocked=0;
 if(WORD(player,0x222c)==1)FN(relbase+0x23de4,void(*)(void*,int))(player,0);
 WORD(player,0x88)=0;WORD(player,0x21bc)=0;
 return 1;
}
/* Locate the screen material from the actual MDL0 dictionary. Name and
 * material bounds are checked against the loaded archive. No game data is bundled. */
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
static unsigned tv_schedule(unsigned day,unsigned minute){
 switch(day){
 case 0:
  if(minute>=1380)return 2;
  if(minute>=1365)return 255;
  if(minute>=1260)return 9;
  if(minute>=1140)return 10;
  if(minute>=1125)return 255;
  if(minute>=1080)return 2;
  if(minute>=1020)return 8;
  if(minute>=960)return 6;
  if(minute>=900)return 5;
  if(minute>=780)return 10;
  if(minute>=720)return 7;
  if(minute>=705)return 255;
  if(minute>=660)return 2;
  if(minute>=600)return 8;
  if(minute>=540)return 5;
  if(minute>=480)return 6;
  if(minute>=420)return 7;
  if(minute>=405)return 255;
  if(minute>=360)return 2;
  if(minute>=300)return 1;
  if(minute>=60)return 0;
  return 1;
 case 1:
  if(minute>=1380)return 8;
  if(minute>=1365)return 255;
  if(minute>=1320)return 2;
  if(minute>=1260)return 3;
  if(minute>=1200)return 5;
  if(minute>=1140)return 8;
  if(minute>=1125)return 255;
  if(minute>=1080)return 2;
  if(minute>=1020)return 8;
  if(minute>=960)return 7;
  if(minute>=900)return 6;
  if(minute>=810)return 8;
  if(minute>=780)return 3;
  if(minute>=720)return 8;
  if(minute>=705)return 255;
  if(minute>=660)return 2;
  if(minute>=600)return 7;
  if(minute>=510)return 6;
  if(minute>=480)return 3;
  if(minute>=465)return 255;
  if(minute>=420)return 2;
  if(minute>=405)return 255;
  if(minute>=360)return 2;
  if(minute>=300)return 1;
  if(minute>=60)return 0;
  return 1;
 case 2:
  if(minute>=1380)return 6;
  if(minute>=1365)return 255;
  if(minute>=1320)return 2;
  if(minute>=1260)return 3;
  if(minute>=1140)return 10;
  if(minute>=1125)return 255;
  if(minute>=1080)return 2;
  if(minute>=1020)return 8;
  if(minute>=960)return 7;
  if(minute>=900)return 6;
  if(minute>=780)return 3;
  if(minute>=720)return 8;
  if(minute>=705)return 255;
  if(minute>=660)return 2;
  if(minute>=600)return 7;
  if(minute>=510)return 6;
  if(minute>=480)return 3;
  if(minute>=465)return 255;
  if(minute>=420)return 2;
  if(minute>=405)return 255;
  if(minute>=360)return 2;
  if(minute>=300)return 1;
  if(minute>=240)return 0;
  if(minute>=180)return 1;
  if(minute>=60)return 9;
  return 8;
 case 3:
  if(minute>=1380)return 5;
  if(minute>=1365)return 255;
  if(minute>=1320)return 2;
  if(minute>=1260)return 3;
  if(minute>=1200)return 4;
  if(minute>=1140)return 7;
  if(minute>=1125)return 255;
  if(minute>=1080)return 2;
  if(minute>=1020)return 8;
  if(minute>=960)return 7;
  if(minute>=900)return 6;
  if(minute>=810)return 8;
  if(minute>=780)return 3;
  if(minute>=720)return 8;
  if(minute>=705)return 255;
  if(minute>=660)return 2;
  if(minute>=600)return 7;
  if(minute>=510)return 6;
  if(minute>=480)return 3;
  if(minute>=465)return 255;
  if(minute>=420)return 2;
  if(minute>=405)return 255;
  if(minute>=360)return 2;
  if(minute>=300)return 1;
  if(minute>=240)return 0;
  if(minute>=180)return 1;
  if(minute>=60)return 4;
  return 6;
 case 4:
  if(minute>=1380)return 8;
  if(minute>=1365)return 255;
  if(minute>=1320)return 2;
  if(minute>=1260)return 3;
  if(minute>=1200)return 6;
  if(minute>=1140)return 8;
  if(minute>=1125)return 255;
  if(minute>=1080)return 2;
  if(minute>=1020)return 8;
  if(minute>=960)return 7;
  if(minute>=900)return 6;
  if(minute>=810)return 8;
  if(minute>=780)return 3;
  if(minute>=720)return 8;
  if(minute>=705)return 255;
  if(minute>=660)return 2;
  if(minute>=600)return 7;
  if(minute>=510)return 6;
  if(minute>=480)return 3;
  if(minute>=465)return 255;
  if(minute>=420)return 2;
  if(minute>=405)return 255;
  if(minute>=360)return 2;
  if(minute>=300)return 1;
  if(minute>=240)return 0;
  if(minute>=180)return 1;
  if(minute>=60)return 10;
  return 8;
 case 5:
  if(minute>=1380)return 5;
  if(minute>=1365)return 255;
  if(minute>=1320)return 2;
  if(minute>=1260)return 3;
  if(minute>=1140)return 10;
  if(minute>=1125)return 255;
  if(minute>=1080)return 2;
  if(minute>=1020)return 8;
  if(minute>=960)return 7;
  if(minute>=900)return 6;
  if(minute>=780)return 3;
  if(minute>=720)return 8;
  if(minute>=705)return 255;
  if(minute>=660)return 2;
  if(minute>=600)return 7;
  if(minute>=510)return 6;
  if(minute>=480)return 3;
  if(minute>=465)return 255;
  if(minute>=420)return 2;
  if(minute>=405)return 255;
  if(minute>=360)return 2;
  if(minute>=300)return 1;
  if(minute>=240)return 0;
  if(minute>=180)return 1;
  if(minute>=60)return 6;
  return 8;
 case 6:
  if(minute>=1380)return 2;
  if(minute>=1365)return 255;
  if(minute>=1260)return 9;
  if(minute>=1200)return 8;
  if(minute>=1140)return 5;
  if(minute>=1125)return 255;
  if(minute>=1080)return 2;
  if(minute>=1020)return 8;
  if(minute>=900)return 10;
  if(minute>=840)return 6;
  if(minute>=720)return 8;
  if(minute>=705)return 255;
  if(minute>=660)return 2;
  if(minute>=600)return 7;
  if(minute>=540)return 6;
  if(minute>=480)return 8;
  if(minute>=465)return 255;
  if(minute>=420)return 2;
  if(minute>=405)return 255;
  if(minute>=360)return 2;
  if(minute>=300)return 1;
  if(minute>=240)return 0;
  if(minute>=180)return 1;
  if(minute>=60)return 9;
  return 4;
 default:return 0;
 }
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
static unsigned select_program(unsigned *weather){
 u32 *cal=FN(0x8016d2e8,u32*(*)(void))();
 if(!cal||cal[2]>23||cal[1]>59||cal[6]>6)return 0;
 unsigned program=tv_schedule(cal[6],cal[2]*60+cal[1]);*weather=0;
 if(program==255){u32 tomorrow[10];for(int i=0;i<10;i++)tomorrow[i]=cal[i];
  FN(0x8016d7b8,void(*)(void*,int,int,int,int))(tomorrow,1,0,0,0);
  *weather=FN(0x801c9e14,u32(*)(void*))(tomorrow);if(*weather>10)*weather=0;
 }
 return program;
}
static void set_program_path(Cache*c,unsigned p,unsigned weather){
 volatile u32 *path=c->tv_path;path[0]=0x2f467472;path[1]=0x2f74765f;path[2]=0x70726f67;path[3]=0x72616d00;
 if(p==255){path[3]|=0x5f;path[4]=weather_suffix(weather);path[5]=0x72726573;path[6]=0;}
 else if(p==1){path[3]|=0x31;path[4]=0x5f55532e;path[5]=0x62727265;path[6]=0x73000000;}
 else {if(p==10){path[3]|=0x31;path[4]=0x302e6272;path[5]=0x72657300;}else{path[3]|=0x30+p;path[4]=0x2e627272;path[5]=0x65730000;}path[6]=0;}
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
void tv_tick(Cache **cp){
 Cache *c=*cp;if(!c||!town())return;
 FN(native_export(25),int(*)(int,int,int))(0,0,2);
 if(c->grab_tile)FN(native_export(25),int(*)(int,int,int))(c->grab_x,c->grab_z,1);
 if(c->rest_phase)FN(native_export(25),int(*)(int,int,int))(c->rest_x,c->rest_z,1);
 if(c->rest_phase==NATIVE_BED_ACTIVE&&c->rest_roll_tile)FN(native_export(25),int(*)(int,int,int))(c->rest_roll_x,c->rest_roll_z,1);
 if(c->music_menu_active)FN(native_export(25),int(*)(int,int,int))(c->music_menu_x,c->music_menu_z,1);
 FN(native_export(17),void(*)(void))();
 FN(native_export(28),void(*)(u32))(c->fg_manager);
 install_grab_hook(c);
 void *field=FN(0x80190c44,void*(*)(int))(1);
 void *player=FN(0x800fbc7c,void*(*)(int))(4);float *pp=player?(float*)((u8*)player+0x64):0;
 /* Reclaim invisible resources even when no new model is requested.
  * Native list is from the last foreground update; no draw buffers are kept
  * across our model draws (GXDrawDone). Busy loads and interactions pin cache. */
 if(++c->fg_ticks>=15){
  c->fg_ticks=0;
  if(field)for(int i=0;i<STATE_COUNT;i++)if(STATES[i].id){u16*t=tile_at(field,STATES[i].x,STATES[i].z);if(t&&*t!=STATES[i].id)STATES[i].id=0;}
  u16 ids[FG_ACTIVE_MAX+1];int n=0;
  int ok=active_ids(c,field,ids,&n,0);MODEL_DIAG[15]=ok;
  if(ok){cache_evict(c,ids,n);MODEL_DIAG[10]=n;slot_diag(c);diag_heap(field_heap());}
 }
 ++c->anim_tick;hnw_tick(c,field,pp);special_audio_tick(c,field,pp);
 music_tick(c,field,pp);
 if(player&&c->player_rel)storage_tick(c,player,c->player_rel);
 int best=-1;float bestdist;
 for(int i=0;i<ROT_COUNT;i++){
  Rotation*r=c->rotations+i;if(!r->tile||!(r->angle&4))continue;
  int x=c->tv_coords[i][0],z=c->tv_coords[i][1];u16 *t=tile_at(field,x,z);
  if(!t||t!=r->tile||*t!=r->id){r->angle&=3;continue;}
  float fx=frame_float(x*32+16),fz=frame_float(z*32+16);float dist=fx;
  if(pp){float dx=fx-pp[0],dz=fz-pp[2];dist=dx*dx+dz*dz;}
  if(best<0||dist<bestdist){best=i;bestdist=dist;}
 }
 c->tv_active=best>=0;
 if(best<0){if(c->tv_sound[0]||c->tv_audio_buffer)tv_stop(c);return;}
 c->tv_pos[0]=frame_float(c->tv_coords[best][0]*32+16);c->tv_pos[1]=c->tv_y[best];c->tv_pos[2]=frame_float(c->tv_coords[best][1]*32+16);
 u32 heap=WORD(0x8074e440,0);if(!mem(heap))return;
 unsigned weather=0,program=select_program(&weather);
 if(c->tv_program!=program||c->tv_weather!=weather){
  if(c->tv_sound[0]||c->tv_audio_buffer)tv_stop(c);
  if(c->tv_status){
   if(!FN(0x8008605c,int(*)(void*))(c->tv_loader))return;
   FN(0x80086000,void(*)(void*))(c->tv_loader);
   if(!FN(0x80085fac,int(*)(void*))(c->tv_loader))return;
  }
  c->tv_status=0;c->tv_file=0;c->tv_anim=0;c->tv_frame=0;c->tv_program=program;c->tv_weather=weather;
  set_program_path(c,program,weather);
 }
 if(c->tv_status==0||c->tv_status==1){
  c->tv_status=1;
  u32 file=FN(0x80085ef4,u32(*)(void*,const void*,u8,u32))(c->tv_loader,c->tv_path,0,heap);
  if(!file)return;
  u32 size=c->tv_loader[0];c->tv_status=3;
  if(!mem(file)||size<0x40||size>0x200000||WORD(file,0)!=0x62726573||WORD(file,8)>size||WORD(file,8)<0x40)return;
  c->tv_file=file;
  FN(0x80234ec4,void(*)(u32*))(&file);
  FN(0x80234cc4,void(*)(u32*))(&file);
  u32 copy=file;FN(0x80234a90,void(*)(u32*,u32*))(&file,&copy);
  u32 anim=FN(0x80234368,u32(*)(u32*,u32))(&file,0);
  if(!span(file,anim,0x38)||WORD(anim,0)!=0x50415430)return;
  u32 dict=WORD(anim,0x10);if(dict>WORD(anim,4)||!span(file,anim+dict,40)||!WORD(anim+dict,4))return;
  c->tv_frames=*(u16*)(anim+0x30);if(!c->tv_frames)return;
  c->tv_anim=anim;c->tv_status=2;c->tv_frame=0;
 }
 if(c->tv_status!=2)return;
 /* Native picture counter advances regardless of audio readiness. */
 if(!c->tv_sound_tried){c->tv_sound_tried=1;FN(0x800115bc,int(*)(void*,u32,int))(c->tv_sound,heap,program);}
 if(c->tv_sound[0]){
  tv_audio_prepare(c,heap,program);
  if(!c->tv_started&&FN(0x80011ba4,int(*)(void*))(c->tv_sound)){
   FN(0x80011bb8,void(*)(void*))(c->tv_sound);c->tv_started=1;
   /* A newly started adapter needs the initial cue, but do not reset
    * it on subsequent picture cycles. */
   c->tv_frame=1;
  }
  if(c->tv_started){FN(0x80011cd0,void(*)(void*,int))(c->tv_sound,0);
   FN(0x80011c50,void(*)(void*,u32,const float*))(c->tv_sound,c->tv_frame,c->tv_pos);}
 }
 /* Indoor manager wraps its PAT0 counter independently of audio state.
  * Do not call the reset method again simply because the picture wraps. */
 if(++c->tv_frame>=c->tv_frames)c->tv_frame=0;
}
/* Bind an actual PAT0 frame's CI4 image and palette to the screen.
 * Validate all returned data pointers before passing them to GX. */
static int tv_frame_texture(Cache*c,u8*screen){
 if(c->tv_status!=2)return 0;
 u32 result[17];for(int i=0;i<17;i++)result[i]=0;
 u32 anim=c->tv_anim,file=c->tv_file;
 FN(0x80239f8c,void(*)(u32*,u32*,u32,float))(&anim,result,0,frame_float(c->tv_frame));
 u32 tex=result[1],pal=result[9];
 if(!span(file,tex,0x24)||!span(file,pal,0x20)||WORD(tex,0)!=0x54455830||WORD(pal,0)!=0x504c5430)return 0;
 u32 w=*(u16*)(tex+0x1c),h=*(u16*)(tex+0x1e),fmt=WORD(tex,0x20),pf=WORD(pal,0x18),pn=*(u16*)(pal+0x1c);
 if(!w||!h||w>512||h>512||(w&7)||(h&7)||fmt!=8||pf>2||pn<16)return 0;
 u32 to=WORD(tex,0x10),po=WORD(pal,0x10);
 if(to>WORD(tex,4)||po>WORD(pal,4)||!span(file,tex+to,w*h/2)||!span(file,pal+po,32)||((tex+to)&31)||((pal+po)&31))return 0;
 FN(0x80396d50,void(*)(void*,void*,u16,u16,u32,u32,u32,u8,u32))(screen+0x44,(void*)(tex+to),w,h,8,1,1,0,0);
 FN(0x80397224,void(*)(void*,void*,u32,u16))(screen+0x148,(void*)(pal+po),pf,16);
 WORD(screen,0x40)|=1;WORD(screen,0x144)|=1;return 1;
}
int cleanup_cache(Cache **cache) {
 Cache *c=*cache;if(!c)return 1;
 int all=1;
 for(int i=0;i<HNW_MAX;i++)hnw_release(c->hnw+i);
 special_audio_stop(c,FBE_INSTRUMENT);special_audio_stop(c,FBE_MUSIC_BOX);
 music_stop(c);music_extra_release(c);FURNITURE_MENU_HUD=0;c->music_menu_active=0;c->music_close_guard=0;c->rest_phase=0;c->rest_player=0;c->rest_tile=0;c->rest_sound_pending=0;
 if(c->motion_sound_initialized){motion_stop(c);FN(0x80010f4c,void(*)(void*,int))(c->motion_sound,0);c->motion_sound_initialized=0;}
 c->motion_audio_attempt=0;
 if(c->tv_sound[0]||c->tv_audio_buffer)tv_stop(c);
 if(c->tv_status){
  if(FN(0x8008605c,int(*)(void*))(c->tv_loader)){FN(0x80086000,void(*)(void*))(c->tv_loader);c->tv_file=0;c->tv_anim=0;if(FN(0x80085fac,int(*)(void*))(c->tv_loader))c->tv_status=0;else all=0;}else all=0;
 }
 FurnitureSlot**link=&c->furniture;
 while(*link){if(!slot_unload(c,link)){all=0;link=&(*link)->next;}}
 slot_diag(c);
 if(all && !FN(native_export(20),int(*)(void))())return 0;
 if(all) { native_ftr_unlink(c);slot_diag(0); FN(0x8043fed0,void(*)(void*))(c); *cache=0; }
 return all;
}
/* CHR0 controller: use original SDK construction, Bind, SetFrame, CalcWorld.
 * No indoor actor or scene-owned model objects are fabricated. */
static void* furniture_loop_chr(Cache*c,FurnitureSlot*f,u32 heap,u32 model,u32 res){
 ChrSlot*a=&f->loop_chr;
 if(!a->attempted){
  a->attempted=1;
  if(!FN(0x80233e80,u32(*)(u32*))(&res))return 0;
  /* Native FTR_FLIP_LOOP uses animation 0 for the opening transition and
   * animation 1 for the sustained on state. Missing CHR0 falls back to the
   * opening animation's last frame; other animation formats need adapters. */
  u32 chr=FN(0x80233d50,u32(*)(u32*,int))(&res,1);
  if(!span(res,chr,0x2c)||WORD(chr,0)!=0x43485230u||WORD(chr,8)!=4)return 0;
  u16 frames=*(u16*)(chr+0x20),nodes=*(u16*)(chr+0x22);
  if(!frames||!nodes||nodes>512)return 0;
  u32 bytes=0,total=0,largest=0;
  FN(0x80241254,void*(*)(void*,u32*,u32*,u32*,int))(0,&bytes,&chr,&model,0);
  if(!bytes||bytes>16384||!heap_stats(heap,&total,&largest)||total<MIN_HEAP_FREE+bytes+32||largest<MIN_HEAP_FREE+bytes+32){a->attempted=0;return 0;}
  void*obj=FN(0x80241254,void*(*)(void*,u32*,u32*,u32*,int))(c->anim_allocator,&bytes,&chr,&model,0);
  if(!obj){a->attempted=0;return 0;}
  if(!FN(0x802416a8,int(*)(void*,u32*))(obj,&model)){
   FN(0x80241d2c,void(*)(void*,int))(obj,0);
   FN(0x803a447c,void(*)(void*,void*))(c->anim_allocator,obj);
   return 0;
  }
  a->obj=(u32)obj;a->res=chr;a->frames=frames;
 }
 return a->obj?(void*)a->obj:0;
}
static void* furniture_chr(Cache*c,Slot*s,u32 heap,u32 model,u16*tile,int x,int z){
 int func=furniture_function(s->id);ChrSlot*a=&((FurnitureSlot*)s)->chr;
 int mode=0; /* 1 loop; 2 switch loop; 3 reversible one-shot; 4 gyroid; 5 storage */
 if(func==2||func==0x0e||func==0x11||func==0x14||func==0x1d||func==0x32)mode=1;
 else if(func==5||func==6||func==0x0a)mode=2;
 else if(func==7||func==9||func==0x22)mode=3;
 else if(func==HNW_FUNC)mode=4;
 else if(func>=0x16&&func<=0x18)mode=5;
 if(!mode)return 0;
 FurnitureState*st=tile?state_find(x,z,*tile,0):0;
 if(mode==4&&(!st||!(st->angle&8)))return 0;
 u32 res=WORD(s,0x10);if(!a->attempted){
  a->attempted=1;
  if(!FN(0x80233e80,u32(*)(u32*))(&res))return 0;
  u32 chr=FN(0x80233d50,u32(*)(u32*,int))(&res,0);
  if(!span(res,chr,0x2c)||WORD(chr,0)!=0x43485230u||WORD(chr,8)!=4)return 0;
  u16 frames=*(u16*)(chr+0x20),nodes=*(u16*)(chr+0x22);if(!frames||!nodes||nodes>512)return 0;
  u32 bytes=0,total=0,largest=0;
  FN(0x80241254,void*(*)(void*,u32*,u32*,u32*,int))(0,&bytes,&chr,&model,0);
  if(!bytes||bytes>16384||!heap_stats(heap,&total,&largest)||total<MIN_HEAP_FREE+bytes+32||largest<MIN_HEAP_FREE+bytes+32){a->attempted=0;return 0;}
  void*obj=FN(0x80241254,void*(*)(void*,u32*,u32*,u32*,int))(c->anim_allocator,&bytes,&chr,&model,0);
  if(!obj){a->attempted=0;return 0;}
  if(!FN(0x802416a8,int(*)(void*,u32*))(obj,&model)){FN(0x80241d2c,void(*)(void*,int))(obj,0);FN(0x803a447c,void(*)(void*,void*))(c->anim_allocator,obj);return 0;}
  a->obj=(u32)obj;a->res=chr;a->frames=frames;
  if(mode==4)BED_DIAG[8]++;
 }
 if(!a->obj||!a->frames)return 0;
 int on=st&&(st->angle&(func==0x22?4:8));
 if(mode==5)on=c->music_menu_active==2&&c->music_menu_x==x&&c->music_menu_z==z;
 u32 frame=0;
 if(mode==1)frame=c->anim_tick%a->frames;
 else if(mode==4&&on){
  frame=c->anim_tick%a->frames;
  for(int k=0;k<HNW_MAX;k++){HnwVoice*v=c->hnw+k;if(v->active&&v->id==*tile&&v->x==x&&v->z==z&&v->phase>frame_float(0)&&v->phase<=frame_float(1)){frame=(int)(frame_float(a->frames)*v->phase);break;}}
 }else if(mode==2&&on)frame=c->anim_tick%a->frames;
 else if(mode==3||mode==5){
  if(!st&&mode==5&&tile&&on)st=state_find(x,z,*tile,1);
  if(st){int k=(int)(st-STATES);u32 owner=((u32)st->id<<16)|((u32)st->x<<8)|st->z;
   if(c->anim_owner[k]!=owner){c->anim_owner[k]=owner;c->anim_seen[k]=c->anim_tick;c->anim_frame[k]=0;}
   u32 last=c->anim_seen[k];frame=c->anim_frame[k];
   u32 delta=c->anim_tick-last;if(delta>1)delta=1;
   if(on){if(frame+delta<a->frames)frame+=delta;else frame=a->frames-1;}
   else frame=frame>delta?frame-delta:0;
   c->anim_seen[k]=c->anim_tick;c->anim_frame[k]=frame;
  }
 }
 if(frame>=a->frames)frame=a->frames-1;
 if(func==9&&on&&frame==a->frames-1){
  ChrSlot*loop=&((FurnitureSlot*)s)->loop_chr;
  void*obj=furniture_loop_chr(c,(FurnitureSlot*)s,heap,model,res);
  if(obj&&loop->frames){
   FN(0x80241444,void(*)(void*,float))(obj,frame_float(c->anim_tick%loop->frames));
   return obj;
  }
 }
 FN(0x80241444,void(*)(void*,float))((void*)a->obj,frame_float(frame));
 return (void*)a->obj;
}
/* Match native mannequin/MYOBJ resource binding without an extra actor slot.
 * Design textures reference the vanilla player's design slot. */
static u32 display_model(FurnitureSlot*f,u16 item,int kind,u32 res,u32 heap){
 int design=(kind>=19&&kind<=21)||kind==23||kind==24;
 if(kind!=4&&kind!=24&&!design)return res;
 if(!f->display){
  u32 total=0,largest=0;if(!heap_stats(heap,&total,&largest)||!furniture_memory_safe(total,largest,sizeof(DisplayResources)+32))return 0;
  f->display=FN(0x8043fea4,DisplayResources*(*)(u32,u32,int))(sizeof(DisplayResources),heap,32);
  if(!f->display)return 0;
  f->display->archive=f->display->bound=0;FN(0x800c3b40,void(*)(void*))(&f->display->design);
 }
 DisplayResources*d=f->display;u32 texture=res;
 if(design){
  int idx=FN(0x800c303c,int(*)(void*,u16*))(FN(0x800c2b34,void*(*)(void))(),&item);
  if(idx<0||idx>=(kind==24?8:32))return 0;
  u32 pattern=0;
  if(kind==24)pattern=FN(0x80082f30,u32(*)(int,u32))(4,idx&7);
  else{
   u32 town_data=FN(0x8010e1e4,u32(*)(void))();if(!mem(town_data))return 0;
   u32 owner=FN(0x8013b218,u32(*)(u32,int))(town_data+0x20,(idx>>3)&3);if(!mem(owner))return 0;
   pattern=owner+0x1140+(idx&7)*0x880;
  }
  if(!mem(pattern)||!FN(0x800c3d30,int(*)(void*,void*,u32,int,int))(&d->design,(void*)pattern,heap,32,128))return 0;
  texture=WORD(&d->design,0x10);if(!mem(texture))return 0;
 }
 u32 model=res;
 if(kind==4||kind==19||(kind==24&&!res)){
  if(!d->archive)d->archive=FN(native_export(40),u32(*)(u32))(heap);
  model=d->archive;if(!mem(model))return 0;
 }
 if(!d->bound){
  FN(0x80234cc4,void(*)(u32*))(&model);
  FN(0x80234a90,int(*)(u32*,u32*))(&model,&texture);
  FN(0x80234a90,int(*)(u32*,u32*))(&model,&model);d->bound=1;
 }
 return model;
}
int draw_furniture(Cache **cache,u32 id,const float *base,u32 heap,void *entry,u32 caller_lr) {
 u16 item=(u16)(id&0xfffc);
 u32 scene=FN(0x80162548,u32(*)(void))()&255u;
 if((scene!=0&&scene!=0x38)||!heap) return 0;
 float transfer[2];int transfer_kind=FN(native_export(45),int(*)(void*,float*,u32))(entry,transfer,0);
 if(transfer_kind&4)return 1;
 /* Native drop/pickup icons have explicit positions. They are transient
  * visuals, never independent persistent furniture or actor candidates. */
 if((*(u8*)((u8*)entry+0x44)&1)&&!(transfer_kind&2))return 0;
 int transfer_ghost=(transfer_kind&2)!=0;
 int kind=FN(0x800a658c,int(*)(void*))(&item);if(!outdoor_display_kind(kind))return 0;
 Cache *c=*cache;
 /* The legacy classifier uses HNW_FUNC=0x100 for gyroids. Native dispatch
  * uses BITM function 0x25, so category 12 must also publish model readiness. */
 int native_kind=native_render_admitted(furniture_function((u16)id),kind);
 if(!c){u32 free=0,largest=0;if(!heap_stats(heap,&free,&largest)||largest<MIN_HEAP_FREE+sizeof(Cache)+32)return 1;
 c=FN(0x8043fea4,Cache*(*)(u32,u32,int))(sizeof(Cache),heap,32);if(!c)return 1;c->furniture=0;c->furniture_count=0;c->furniture_peak=0;for(int i=0;i<ROT_COUNT;i++)c->rotations[i].tile=0;c->a_held=0;c->grab_player=0;c->grab_tile=0;c->grab_anim=-1;c->grab_step=0;c->grab_pause=0;c->grab_sync=0;c->grab_frames=0;c->player_rel=0;c->grab_turn_lock=0;c->grab_neutral=0;c->motion_sound_initialized=0;c->motion_audio_buffer=0;c->motion_audio_attempt=0;c->motion_sound_id=0;c->motion_sound_started=0;
 c->grab_commit=0;c->rest_contact_frames=0;c->rest_contact_x=-1;c->rest_contact_z=-1;c->rest_contact_q=-1;c->rest_phase=0;c->rest_player=0;c->rest_tile=0;c->rest_roll_tile=0;c->grab_root_progress=frame_float(0);c->music_extra_base=0;c->music_menu_tile=0;c->music_menu_active=0;c->music_close_guard=0;c->music_bgm_handle=0;
 for(int i=0;i<MUSIC_VOICES;i++){MusicVoice*v=c->voices+i;v->handle=0;v->id=0;v->slot=-1;v->retry=0;v->mix=frame_float(0);}
 c->tv_id=0;c->tv_program=0xffffffffu;c->tv_weather=0;c->tv_status=0;c->tv_file=0;c->tv_anim=0;c->tv_frames=0;c->tv_frame=0;c->tv_active=0;c->tv_started=0;c->tv_sound_tried=0;c->tv_sound[0]=0;c->tv_sound[1]=0;c->tv_audio_buffer=0;c->tv_audio_attempt=0;
 FN(0x80085e8c,void(*)(void*))(c->tv_loader);

 c->fg_manager=0;c->fg_ticks=0;c->native_ftr_links=0;c->anim_tick=0;c->hnw_request=0;
 FN(0x803a448c,void(*)(void*,u32,int))(c->anim_allocator,WORD(heap,0x10),32);

 for(int i=0;i<STATE_COUNT;i++){c->anim_seen[i]=0;c->anim_frame[i]=0;c->anim_owner[i]=0;}
 for(int i=0;i<HNW_MAX;i++)c->hnw[i].active=0;
 c->inst_live=c->box_live=0;c->rest_sound_pending=0;
 *cache=c;slot_diag(c);diag_heap(heap);}
 if(scene==0){
  native_ftr_link(c);
  if(c->a_held && !c->grab_tile && !a_pressed())c->a_held=0;
  if(!c->player_rel)install_grab_hook(c);
 }
 if(!c->fg_manager){
  c->fg_manager=fg_manager_from_lr(caller_lr);
  if(c->fg_manager){u16 ids[FG_ACTIVE_MAX+1];int n=0;void*field=FN(0x80190c44,void*(*)(int))(1);
   if(!active_ids(c,field,ids,&n,entry))c->fg_manager=0;
  }
 }
 FN(native_export(28),void(*)(u32))(c->fg_manager);
 float *native_pos=(float*)((u8*)entry+0x14);
 int native_x=((int)native_pos[0])>>5,native_z=((int)native_pos[2])>>5;
 void *native_field=FN(0x80190c44,void*(*)(int))(1);
 u16 *native_tile=tile_at(native_field,native_x,native_z);
 int native_angle=native_tile?angle_for(c,native_tile):0;
 int native_w,native_h;dimensions(footprint((u16)id),native_angle,&native_w,&native_h);
 /* Keep polling the shared model loader until it completes, even while
  * the native actor RELs or a reservation are unavailable. */
 int linked=native_ftr_link(c);
 if(linked&&!transfer_ghost)native_draw((u16)id,native_x,native_z,native_angle,native_pos,native_w,native_h);
 if(!transfer_ghost&&native_kind && FN(native_export(31),int(*)(int,int,int))(native_x,native_z,2)) {
  FN(native_export(45),int(*)(void*,float*,u32))(entry,transfer,1);
  /* The native model keeps its own animation controllers; feed the same
   * interpolated outdoor transform used by the established movement adapter. */
  float pose[3]={native_pos[0],native_pos[1],native_pos[2]};
  float half=frame_float(16),zero=frame_float(0),co=frame_float(1),si=zero;
  float cx=native_w==2?half:zero,cz=native_h==2?half:zero;
  int yaw=native_angle<<14;
  if(native_tile&&native_tile==c->grab_tile&&c->grab_step==1&&*native_tile==c->grab_id){
   int d=c->grab_direction;float t=grab_visual_progress(c);
   if(d==1||d==3){
    quarter_turn(t,d,&co,&si);
    yaw+=(int)(frame_float(16384)*t)*(d==1?-1:1);
    if(native_w!=native_h){
     int ox=(c->turn_pivot_x-c->grab_x)*32,oz=(c->turn_pivot_z-c->grab_z)*32;
     float hx=frame_float(ox<0?-ox:ox),hz=frame_float(oz<0?-oz:oz);if(ox<0)hx=-hx;if(oz<0)hz=-hz;
     float dx=cx-hx,dz=cz-hz;cx=hx+dx*co+dz*si;cz=hz+dz*co-dx*si;
    }
   }else{
    float dist=frame_float(32)*t;if(d==2)dist=-dist;
    if(c->grab_dx>0)cx+=dist;if(c->grab_dx<0)cx-=dist;
    if(c->grab_dz>0)cz+=dist;if(c->grab_dz<0)cz-=dist;
   }
  }
  pose[0]+=cx;pose[2]+=cz;
  /* Native setMtx translates a 2x1 model by +16 in its local X axis. */
  if(footprint((u16)id)==1){
   float rx=co,rz=-si;
   if(native_angle==1){rx=-si;rz=-co;}else if(native_angle==2){rx=-co;rz=si;}else if(native_angle==3){rx=si;rz=co;}
   pose[0]-=half*rx;pose[2]-=half*rz;
  }
  FN(native_export(29),void(*)(int,int,void*,int))(native_x,native_z,pose,yaw);
  return 1;
 }
 FurnitureSlot*f=slot_find(c,item);
 if(!f) {
  /* Validate active entries before releasing any native loaders. */
  u16 ids[FG_ACTIVE_MAX+1];int n=0;void*field=FN(0x80190c44,void*(*)(int))(1);
  int ok=active_ids(c,field,ids,&n,entry);MODEL_DIAG[15]=ok;
  if(ok)cache_evict(c,ids,n);
  f=slot_allocate(c,item,heap);
  while(!f&&ok&&cache_evict_lower(c,ids,n,item))f=slot_allocate(c,item,heap);
  if(!f){MODEL_DIAG[4]++;MODEL_DIAG[5]=item;diag_heap(heap);return 1;}
 }
 Slot*s=&f->slot;
 if(s->status==2) return 1;
 if(!s->model) {
  if(!FN(0x800c4054,int(*)(void*,u16*,u32))(s,&item,heap)) return 1;
  u32 res=WORD(s,0x10);
  u8*bitm=furniture_bitm(item);
  int no_res=bitm&&!(bitm[0x187]&0x20)&&(kind==19||kind==24);
  if(!no_res&&(!mem(res)||WORD(res,0)!=0x62726573u))return 1;
  /* Display actors can construct a mannequin/stand from texture-only item
   * archives. Resource readiness must not depend on finding an item MDL0. */
  if(native_kind&&kind!=3)FN(native_export(31),int(*)(int,int,int))(native_x,native_z,1);
  res=display_model(f,item,kind,res,heap);if(!res)return 1;
  u32 m=FN(0x80233650,u32(*)(u32*,u32))(&res,kind==57?1:0);
  if(!m&&kind==57)m=FN(0x80233650,u32(*)(u32*,u32))(&res,0);
  if(!m || WORD(m,0)!=0x4d444c30u) {s->status=2;return 1;}
  s->model=m;
  u32 len=WORD(res,8),flags=0;
  if(len>=16&&len<=0x200000u){
   /* Inventory aligned, plausible BRRES subfile headers; diagnostic only.
    * CHR0/SRT0/PAT0/VIS0/CLR0/SHP0 are bits 0..5. */
   for(u32 off=16;off<=len-8;off+=4){u32 sig=WORD(res,off),bytes=WORD(res,off+4);
    if(bytes<16||bytes>len-off)continue;
    if(sig==0x43485230u)flags|=1;else if(sig==0x53525430u)flags|=2;
    else if(sig==0x50415430u)flags|=4;else if(sig==0x56495330u)flags|=8;
    else if(sig==0x434c5230u)flags|=16;else if(sig==0x53485030u)flags|=32;
   }
  }
  f->resource_bytes=len;f->animation_flags=flags;slot_diag(c);diag_heap(heap);
 }
 if(native_kind)FN(native_export(31),int(*)(int,int,int))(native_x,native_z,1);
 u32 model=s->model;
 /* Native SDK uses model info at +0x4c. The matrix ID table is relative to it. */
 u32 size=WORD(model,4), n=WORD(model,0x68), off=WORD(model,0x70);
 if(size<0x80 || !n || n>M || off>size-0x50) {s->status=2;return 1;}
 u32 count=WORD(model,0x4c+off);
 if(!count || count>M || count<n || off+4+count*4>size-0x4c) {s->status=2;return 1;}
 /* Construct strings in stack memory, with no linked absolute data addresses. */
 volatile u32 names[4]; names[0]=0x44726177; names[1]=0x4f706100; names[2]=0x44726177; names[3]=0x586c7500;
 volatile u32 tree[3]; tree[0]=0x4e6f6465;tree[1]=0x54726565;tree[2]=0;
 void *opa=FN(0x80235188,void*(*)(u32*,const void*))(&model,(const void*)&names[0]);
 void *xlu=FN(0x80235188,void*(*)(u32*,const void*))(&model,(const void*)&names[2]);
 void *node=FN(0x80235188,void*(*)(u32*,const void*))(&model,(const void*)tree);
 if((!opa&&!xlu)||!node) {s->status=2;return 1;}
 /* Align every matrix array for SDK cache operations. No heap allocations for transforms. */
 u8 scratch[48*M*3+36*M+4*M+160];
 u32 p=((u32)scratch+31)&~31u;
 void *world=(void*)p; p+=48*M;
 void *view=(void*)p; p+=48*M;
 void *tex=(void*)p; p+=48*M;
 void *norm=(void*)p; p+=36*M;
 u32 *attr=(u32*)p;
 /* CalcWorld needs a root matrix; base is the field renderer's camera-space transform. */
 for(u32 i=0;i<count;i++) { attr[i]=0; FN(0x8039058c,void(*)(void*))((u8*)world+i*48); }
 float root[12];int sz=footprint((u16)id);
 transfer_kind=FN(native_export(45),int(*)(void*,float*,u32))(entry,transfer,1);
 float *ep=(float*)((u8*)entry+0x14);
 void *field=FN(0x80190c44,void*(*)(int))(1);
 u16 *tile=tile_at(field,((int)ep[0])>>5,((int)ep[2])>>5);
 if(scene==0&&tile&&*tile==(u16)id){
  int x=((int)ep[0])>>5,z=((int)ep[2])>>5;
  FurnitureState *st=state_find(x,z,*tile,0);
  /* A newly encountered gyroid starts switched on, including after a scene
   * load. Keep an existing instance's off state intact. */
  if(!st&&furniture_function(*tile)==HNW_FUNC){st=state_find(x,z,*tile,1);if(st)st->angle|=8;}
  if(st&&(st->angle&7)){Rotation *r=rotation_for(c,tile,1);if(r){r->angle=st->angle;int i=(int)(r-c->rotations);c->tv_coords[i][0]=x;c->tv_coords[i][1]=z;c->tv_y[i]=ep[1];}}
 }
 int angle=(tile && *tile==(u16)id)?angle_for(c,tile):0;
 if(transfer_ghost)angle=((u32*)transfer)[1]&3;
 int w,h;dimensions(sz,angle,&w,&h);
 float half=frame_float(16),one=frame_float(1),zero=frame_float(0);
 float cx=w==2?half:zero,cz=h==2?half:zero,co=one,si=zero;
 if(tile&&tile==c->grab_tile&&c->grab_step==1&&*tile==c->grab_id){
  int d=c->grab_direction;float t=grab_visual_progress(c);
  if(d==1||d==3){
   int nw,nh;dimensions(sz,(angle+(d==1?3:1))&3,&nw,&nh);
   quarter_turn(t,d,&co,&si);
   if(w!=h){
    float hx=frame_float((u32)(c->turn_pivot_x-c->grab_x)*32),hz=frame_float((u32)(c->turn_pivot_z-c->grab_z)*32);
    float dx=cx-hx,dz=cz-hz;cx=hx+dx*co+dz*si;cz=hz+dz*co-dx*si;
   }else{cx+=((nw==2?half:zero)-cx)*t;cz+=((nh==2?half:zero)-cz)*t;}
  }else{
   float dist=frame_float(32)*t;if(d==2)dist=-dist;
   if(c->grab_dx>0)cx+=dist;if(c->grab_dx<0)cx-=dist;
   if(c->grab_dz>0)cz+=dist;if(c->grab_dz<0)cz-=dist;
  }
 }
 for(int i=0;i<12;i+=4){float x=base[i],z=base[i+2],rx,rz;root[i+1]=base[i+1];root[i+3]=base[i+3]+cx*x+cz*z;
  if(angle==1){rx=-z;rz=x;}else if(angle==2){rx=-x;rz=-z;}else if(angle==3){rx=z;rz=-x;}else{rx=x;rz=z;}
  root[i]=rx*co-rz*si;root[i+2]=rz*co+rx*si;
 }
 if(transfer_kind)for(int row=0;row<12;row+=4)for(int col=0;col<3;col++)root[row+col]*=transfer[0];
 void*chr=native_kind?0:furniture_chr(c,s,heap,model,tile&&*tile==(u16)id?tile:0,((int)ep[0])>>5,((int)ep[2])>>5);
 FN(0x80249e4c,void(*)(void*,u32*,void*,const void*,u32*,void*,void*,u32))(world,attr,node,root,&model,chr,0,0);
 FN(0x8024a410,void(*)(void*,u32*,u32*,void*))(world,attr,&model,0);
 u32 ident[12]; FN(0x8039058c,void(*)(void*))(ident);
 FN(0x80248f7c,void(*)(void*,void*,void*,u32*,u32,const void*,u32*,void*))(view,norm,world,attr,n,(const void*)ident,&model,tex);
 /* The indexed GX matrix loads may still be in the FIFO after DrawResMdl returns.
  * Flush our CPU-written arrays, invalidate the shared vertex/material state,
  * and wait before allowing this stack frame to be reused by another object. */
 FN(0x8037c35c,void(*)(void*,u32))(view,48*M*2+36*M);
 FN(0x802466e8,void(*)(u32))(0xffffffffu);
 FN(0x8039476c,void(*)(void))();
 /* Override only the television screen's texture object for this draw. */
 u8 *screen=0;u32 saved[9],tlut[4];u8 pixels_raw[64];
 {
  screen=tv_material(model,WORD(s,0x10));
  if(screen){
   Rotation *r=(tile&&*tile==(u16)id)?rotation_for(c,tile,0):0;
   for(int i=0;i<9;i++)saved[i]=WORD(screen,0x40+i*4);
   for(int i=0;i<4;i++)tlut[i]=WORD(screen,0x144+i*4);
   if(!(r&&(r->angle&4)&&tv_frame_texture(c,screen))){
    u32 *pixels=(u32*)(((u32)pixels_raw+31)&~31u);
    for(int i=0;i<8;i++)pixels[i]=0;
    FN(0x8037c35c,void(*)(void*,u32))(pixels,32);
    WORD(screen,0x144)=tlut[0]&~1u;
    FN(0x80396b44,void(*)(void*,void*,u16,u16,u32,u32,u32,u8))(screen+0x44,pixels,4,4,4,1,1,0);
    WORD(screen,0x40)=saved[0]|1u;
   }
   FN(0x803973b4,void(*)(void))();
  }
 }
 FN(0x8024b4a8,void(*)(u32*,void*,void*,void*,void*,void*,void*,u32))(&model,view,norm,tex,opa,xlu,0,0);
 FN(0x80394dfc,void(*)(void))();
 if(screen){for(int i=0;i<9;i++)WORD(screen,0x40+i*4)=saved[i];for(int i=0;i<4;i++)WORD(screen,0x144+i*4)=tlut[i];}
 FN(0x802466e8,void(*)(u32))(0xffffffffu);
 if(scene==0x38)WORD(0x807ffe98u,0)++;
 return 1;
}
