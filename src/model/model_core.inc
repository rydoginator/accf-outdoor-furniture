#include "region_rel.h"
#include "regional_calls.h"
#include "native_behaviors.h"
#include "memory_policy.h"
#include "sidecar_layout.h"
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
/* Two banks of eight GX candidates allow a handover at the frustum edge. */
#define LIGHT_SLOTS 8
typedef struct {
 u16 base;
 signed char x,y,z;
 u8 radius,r,g,b,track;
} LightProperties;
typedef struct {
 const LightProperties *prop;
 u32 seen;
 float y,score,weight,sphere[4];
 u16 id;
 u8 x,z,top,angle,active,default_on,frame,dirty,level,size,loop;
} OutdoorLight;
typedef struct {u32 flags,body[16];} WorldLightObj;
typedef struct {
 WorldLightObj obj;
 float pos[3];
 u32 color,radius;
} LightSnapshot;
typedef struct {const LightProperties *prop; float weight; u16 base;} LightProfile;
typedef struct { u32 handle,id; int slot,retry; float mix; } MusicVoice;
typedef struct {u32 obj,res;u16 frames;u16 attempted;} ChrSlot;
typedef struct {Slot design;u32 archive,bound;} DisplayResources;
/* Never move a live loader: asynchronous native I/O can retain its address. */
typedef struct FurnitureSlot { Slot slot; ChrSlot chr,loop_chr; struct FurnitureSlot *next; u32 resource_bytes,animation_flags;DisplayResources*display;
 u32 draw_count,draw_nodes;void *draw_opa,*draw_xlu,*draw_tree;u8 *draw_screen;
 u32 poll_stamp,last_used,archive_ready,resource_heap; } FurnitureSlot;
_Static_assert(__builtin_offsetof(FurnitureSlot,slot)==0,"loader at allocation base");
typedef struct {u32 obj[21];u16 id,x,z;u16 active;float phase;} HnwVoice;
#define HNW_MAX 8
#define NATIVE_BED_ACTIVE 100
#define NATIVE_CHAIR_ACTIVE 101
typedef struct { FurnitureSlot *furniture; u32 furniture_count,furniture_peak; Rotation rotations[ROT_COUNT]; u32 a_held;
 u32 tv_loader[5], tv_sound[2], tv_path[7];
 u32 tv_status,tv_file,tv_anim,tv_frames,tv_frame,tv_active,tv_started,tv_sound_tried;
 int tv_x,tv_z;float tv_pos[3]; u32 tv_id; u32 tv_program,tv_weather; int tv_coords[ROT_COUNT][2]; float tv_y[ROT_COUNT]; u32 tv_audio_heap[11], tv_audio_buffer, tv_audio_attempt;
 void *grab_player; u16 *grab_tile; u16 grab_id,grab_yaw;
 int grab_x,grab_z,grab_frames,grab_step,grab_moved,grab_anim,grab_direction;
 int grab_dx,grab_dz; u32 player_rel;
 int grab_elapsed,grab_duration,grab_turn_lock,grab_neutral;
 short turn_angle,turn_step;
 int turn_wait,turn_from;
 u32 turn_chase,turn_matrix;
 float turn_cos,turn_sin;
 float grab_start_x,grab_start_z,grab_end_x,grab_end_z;
 int grab_target_x,grab_target_z; int turn_pivot_x,turn_pivot_z,turn_anchor_x,turn_anchor_z; u32 motion_sound_id;
 int grab_pause,grab_pending_dir,grab_sync; float grab_hold_x,grab_hold_z,grab_align_x,grab_align_z;
 u32 motion_audio_heap[11],motion_audio_buffer; int motion_audio_attempt,motion_sound_started;
 u32 motion_sound[12]; int motion_sound_initialized;
 u32 transfer_sound[12]; int transfer_sound_initialized;float transfer_pos[3];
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
 OutdoorLight lights[LIGHT_SLOTS*2],*light_order[LIGHT_SLOTS*2];
 u32 light_field,light_tick,light_fade;
 float light_x,light_z;
 LightProfile light_profiles[32];
 LightSnapshot light_batch[LIGHT_SLOTS];
 u8 light_count,light_replay,light_taken,light_worst;
 u32 anim_frame[128],anim_seen[128],anim_owner[128];
 /* Indexed by persistent tabletop slot, independent of the ground state
  * array and the BRRES controller shared by every copy of a model. */
 struct {u32 tick;u16 item,frame;} top_anim[128];
 u32 hnw_request;
 HnwVoice hnw[HNW_MAX];
 u32 instrument[15];u16 inst_id,inst_x,inst_z,inst_live;
 u32 box_sound[21];u16 box_id,box_x,box_z,box_live;
 u16 *rest_roll_tile;u16 rest_roll_id;int rest_roll_x,rest_roll_z;
 float rest_roll_dest_x,rest_roll_dest_z;
 u32 rest_sound_pending;
 /* The REL owns the native TV code. The object itself is private to the
  * outdoor cache; never construct or activate a complete indoor manager. */
 u32 tv_native[0xe8/4];
 u32 tv_manager_base,tv_shared_loader,tv_archive_heap;
 u32 tv_native_mode,tv_native_constructed,tv_archive_owned;
 u32 tv_native_audio_program,tv_native_wait,tv_native_reason;
 /* Native dObjc::dpdBox_c, and the read-only hold record used by
  * checkPointerTarget. Neither is installed in the indoor furniture list. */
 u32 pointer_box[0x370/4],pointer_hold[0x3c/4];
 u16 *pointer_tile,*pointer_current_tile,*pointer_previous_tile;
 u32 pointer_hooks,pointer_constructed,pointer_closing,pointer_decoding;
 u32 pointer_decoded,pointer_current,pointer_previous,grab_pointer;
 u32 chair_wait_hook;
#ifdef OF_POINTER_DEBUG
 /* A separate pointer-only self target. Never resize the physical player
  * cylinder or the normal furniture DPD box to tune self-click interaction. */
 u32 debug_self_box[0x370/4];
 int debug_pad,debug_self_active,debug_ray,debug_confirm,debug_x,debug_z;
 u32 debug_repeat,debug_last_draw;
 u32 debug_hud_node[4],debug_hud_vt[3];
#endif
 /* Back off failed streaming requests without blocking loaded furniture.
  * Only the town tick advances anim_tick; title demo keeps its old path. */
 u32 pressure_tick;
 struct {u32 tick;u16 item;} retry[64];
 FurnitureSlot *slot_index[64];
 u32 load_stamp,load_polls,priority_stamp;
 u32 model_heap,model_heap_size,model_heap_retry;
 int priority_count;u16 priority_ids[FG_ACTIVE_MAX+1];
 /* GPU-visible matrix storage survives the draw call until a completion fence. */
 u8 *gpu_matrices;u32 gpu_used,gpu_retry;
#ifdef OF_POINTER_DEBUG
 u32 draw_ticks,draw_calls,draw_fallback,draw_native,prev_draw_ticks,prev_draw_calls,prev_fallback,prev_native,draw_proxy,prev_proxy;
 u32 gpu_waits,gpu_wait_ticks,prev_gpu_waits,prev_gpu_wait_ticks;
#endif
} Cache;
static u32 native_export(int);
static int rotation_is_stored(u16 id,int x,int z,int rotation){
 u32 item=FN(native_export(50),u32(*)(u32,u32,u32))(id,x,z);
 return item&&(item&3)==(u32)rotation;
}
static int mem(u32 p) { return (p>=0x80004000u && p<0x81800000u) || (p>=0x90000000u && p<0x94000000u); }
typedef struct { u16 id,x,z,angle,song,index; } FurnitureState;
#define STATE_COUNT 128
/* Nonzero only while the city field owns the live foreground. */
#define CITY_BANK WORD(0x8080c104u,0)
static FurnitureState *live_states(void) __attribute__((noinline));
static FurnitureState *live_states(void){
 u32 bank=CITY_BANK;
 return (FurnitureState*)(bank?bank+32:0x807ff120u);
}
#define STATES (live_states())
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


static __attribute__((noinline)) u32 furniture_scene(void){
 u32 scene=FN(0x80162548,u32(*)(void))()&255u;
 return scene==0x2d && CITY_BANK ? 0 : scene;
}
static int town(void) {return furniture_scene()==0;}
static __attribute__((noinline)) void *outdoor_field(void){return FN(0x80190c44,void*(*)(int))(CITY_BANK?0:1);}
/* Only timingA's root-node predicate is adapted. Its original animation flag
 * still decides when to suppress root X/Z, exactly as for native indoor beds and chairs. */
int bed_scene_context(Cache **cp,u32 attr,u32 callback){
 Cache*c=*cp;
 if(attr==0x10&&c&&(c->rest_phase==NATIVE_BED_ACTIVE||c->rest_phase==NATIVE_CHAIR_ACTIVE)&&
    c->rest_player&&(u32)c->rest_player+0x608==callback&&town())return 1;
 return FN(0x801625d0,int(*)(u32))(attr);
}
