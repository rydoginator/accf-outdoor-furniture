"""Exercise actual dynamic furniture slot helpers with mock native heap/loader."""
from _paths import ROOT, SOURCE, QC
from pathlib import Path
import tempfile, subprocess
s=(SOURCE / 'model.c').read_text()
index=s[s.index('static int id_index'):s.index('static u32 fg_manager_from_lr')]
helpers=s[s.index('static FurnitureSlot *slot_find'):s.index('static int cache_can_place(Cache*c,void*field,u16 item,int px,int pz){')]
pre=r'''
#include "memory_policy.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef uintptr_t u32;typedef uint16_t u16;
#define FURNITURE_SLOT_LIMIT 0u
#define DIAG_N 64
#define NATIVE_BED_ACTIVE 100
#define MIN_HEAP_FREE (512u*1024u)
#define NEW_MODEL_BUDGET (128u*1024u)
#define MODEL_DIAG diag
#define SLOT_DIAG slotdiag
static u32 diag[336],slotdiag[6];
typedef struct {unsigned char loader[0x70];u16 id,status;u32 model;} Slot;
typedef struct {Slot design;u32 archive,bound;} DisplayResources;
typedef struct {u32 obj,res;u16 frames,attempted;} ChrSlot;
typedef struct FurnitureSlot {Slot slot;ChrSlot chr,loop_chr;struct FurnitureSlot*next;u32 resource_bytes,animation_flags;DisplayResources*display;} FurnitureSlot;
typedef struct {FurnitureSlot*furniture;u32 furniture_count,furniture_peak;void*grab_tile;u16*rest_roll_tile;u16 grab_id,rest_id,rest_roll_id,music_menu_item;int rest_phase,music_menu_active;u32 anim_allocator[4];} Cache;
static u32 free_bytes=8*1024*1024,largest_bytes=8*1024*1024;
static int alloc_fail=0,unload_ok=1,live=0,constructs=0,destructs=0;
static int pressure=0,retire_requests=0;static u16 actor_pin=0;
static u32 native_export(int index){assert(index==42);return 0x900000a8;}
static int release_model(u32 id,u32 commit){if(id==actor_pin)return 0;if(commit)retire_requests++;return 1;}
static int heap_stats(u32 heap,u32*t,u32*l){if(!heap)return 0;*t=free_bytes;*l=largest_bytes;return 1;}
static FurnitureSlot* alloc_node(u32 n,u32 heap,int align){assert(heap&&align==32&&n==sizeof(FurnitureSlot));if(alloc_fail)return 0;live++;return malloc(n);}
static void init_loader(void*p){memset(p,0,sizeof(Slot));constructs++;}
static int unload(void*p){assert(((Slot*)p)->id);return unload_ok;}
static void free_node(void*p){assert(p);if(pressure){free_bytes+=((FurnitureSlot*)p)->resource_bytes;largest_bytes=free_bytes;}live--;free(p);}
static void destroy_chr(void*p,int n){assert(p&&!n);destructs++;}
static void free_chr(void*a,void*p){assert(a&&p);free(p);}
static uintptr_t native(u32 a){switch(a){case 0x900000a8:return (uintptr_t)release_model;case 0x8043fea4:return (uintptr_t)alloc_node;case 0x800c3b40:return (uintptr_t)init_loader;case 0x800c43b8:return (uintptr_t)unload;case 0x8043fed0:return (uintptr_t)free_node;case 0x80241d2c:return (uintptr_t)destroy_chr;case 0x803a447c:return (uintptr_t)free_chr;default:abort();}}
#define FN(addr,sig) ((sig)native(addr))
'''
post=r'''
int main(void){
 Cache c={0};u16 ids[640];FurnitureSlot*ptr[640];
 int cap=FURNITURE_SLOT_LIMIT?FURNITURE_SLOT_LIMIT:640;
 for(int i=0;i<cap;i++){ids[i]=0x9000+4*i;ptr[i]=slot_allocate(&c,ids[i],1);assert(ptr[i]);ptr[i]->slot.model=0x1000+i;}
 assert(c.furniture_count==cap&&c.furniture_peak==cap&&live==cap);
 for(int i=0;i<cap;i++){assert(slot_find(&c,ids[i])==ptr[i]);assert(ptr[i]->slot.model==0x1000+i);}
 assert(slotdiag[2]==cap&&slotdiag[3]==cap&&slotdiag[5]==FURNITURE_SLOT_LIMIT);
 if(FURNITURE_SLOT_LIMIT)assert(!slot_allocate(&c,0xb000,1));
 else {FurnitureSlot*extra=slot_allocate(&c,0xb000,1);assert(extra&&c.furniture_count==641);assert(cache_evict(&c,ids,cap)==1);assert(c.furniture_count==640);}
 assert(!cache_evict(&c,ids,cap));
 c.rest_phase=1;c.rest_id=ids[0]|3;assert(!cache_evict(&c,ids+1,cap-1));c.rest_phase=0;
 c.rest_phase=NATIVE_BED_ACTIVE;c.rest_roll_tile=(u16*)&c;c.rest_id=ids[1]|3;c.rest_roll_id=ids[0]|3;assert(!cache_evict(&c,ids+1,cap-1));c.rest_phase=0;
 c.grab_tile=&c;c.grab_id=ids[0]|3;assert(!cache_evict(&c,ids+1,cap-1));c.grab_tile=0;
 c.music_menu_active=1;c.music_menu_item=ids[0]|3;assert(!cache_evict(&c,ids+1,cap-1));c.music_menu_active=0;
 unload_ok=0;assert(!cache_evict(&c,ids+1,cap-1));assert(slot_find(&c,ids[0])==ptr[0]);
 unload_ok=1;ptr[0]->chr.obj=(u32)malloc(8);ptr[0]->loop_chr.obj=(u32)malloc(8);
 assert(cache_evict(&c,ids+1,cap-1)==1);assert(destructs==2&&!slot_find(&c,ids[0]));
 alloc_fail=1;assert(!slot_allocate(&c,0xb004,1));alloc_fail=0;
 free_bytes=MIN_HEAP_FREE;assert(!slot_allocate(&c,0xb004,1));free_bytes=8*1024*1024;
 largest_bytes=MIN_HEAP_FREE;assert(!slot_allocate(&c,0xb004,1));largest_bytes=8*1024*1024;
 assert(slot_allocate(&c,0xb004,1));assert(c.furniture_count==cap);
 for(int i=1;i<cap;i++)assert(slot_find(&c,ids[i])==ptr[i]);
 c.rest_phase=1;c.rest_id=ids[1]|3;assert(cache_evict(&c,0,0)==cap-1);assert(c.furniture_count==1);c.rest_phase=0;
 assert(cache_evict(&c,0,0)==1);assert(!c.furniture&&!c.furniture_count&&!live);assert(constructs>=cap+1);
 u16 order[3]={0xb000,0xb004,0xb008};
 FurnitureSlot*middle=slot_allocate(&c,order[1],1),*edge=slot_allocate(&c,order[2],1);
 assert(middle&&edge);middle->resource_bytes=edge->resource_bytes=256*1024;
 pressure=1;free_bytes=largest_bytes=MIN_HEAP_FREE;
 assert(!slot_allocate(&c,order[0],1));c.grab_tile=&c;c.grab_id=order[1]|3;actor_pin=order[2];
 assert(!cache_evict_lower(&c,order,3,order[0]));actor_pin=0;
 assert(cache_evict_lower(&c,order,3,order[0])&&retire_requests==1);
 assert(!slot_find(&c,order[2])&&slot_find(&c,order[1])==middle);
 assert(slot_allocate(&c,order[0],1));
 assert(!cache_evict_lower(&c,order,3,order[2])); /* no edge-to-center reload churn */
 c.grab_tile=0;pressure=0;assert(cache_evict(&c,0,0)==2&&!live);
 puts("PASS: low-memory center model request reclaims visible edge resources, retires their actors, protects interaction pins/shared IDs and cannot evict a more central resource");
 printf("PASS: %s, %d stable allocations, duplicate lookup, native busy unload, interaction pinning, allocation failure, total/contiguous heap guards, controller cleanup and full reclamation.\n",FURNITURE_SLOT_LIMIT?"standard":"unrestricted",cap);
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(pre+index+helpers+post);exe=Path(d)/'test'
 for flags in ([],):
  subprocess.run([__import__('os').environ.get('CC','cc'),'-std=c11','-O2','-I',str(SOURCE),*flags,str(p),'-o',str(exe)],check=True)
  subprocess.run([str(exe)],check=True)
