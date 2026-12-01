"""Exercise the actual placement preflight including cached-item low-memory rejection."""
from _paths import ROOT, SOURCE, QC
from pathlib import Path
import os,tempfile,subprocess
source=(SOURCE / 'model.c').read_text();a=source.index('static int cache_can_place(Cache*c,void*field,u16 item,int px,int pz){');b=source.index('static int is_tv(',a)
program=r'''#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "memory_policy.h"
typedef uint32_t u32;typedef uint16_t u16;
#define NEW_MODEL_BUDGET (128u*1024u)
typedef struct {u32 x[20];} Cache;
typedef struct {u32 x[40];} FurnitureSlot;
static u32 total=2*1024*1024,largest=1024*1024;static int cached=0,allocs=0,fail=0;
static int mem(u32 p){return p!=0;}
static u32 field_heap(void){return 1;}
static int heap_stats(u32 h,u32*t,u32*l){*t=total;*l=largest;return h!=0;}
static FurnitureSlot slot;
static FurnitureSlot*slot_find(Cache*c,u16 id){(void)c;(void)id;return cached?&slot:0;}
static FurnitureSlot*slot_allocate(Cache*c,u16 id,u32 h){(void)c;(void)id;(void)h;allocs++;return fail?0:&slot;}
'''+source[a:b]+r'''
int main(void){Cache c={0};void*f=(void*)1;
 assert(cache_can_place(&c,f,0xb72b,20,20));assert(allocs==1);
 cached=1;total=FURNITURE_HEAP_HEADROOM+127;assert(!cache_can_place(&c,f,0xb72b,20,20));assert(allocs==1);
 total=FURNITURE_HEAP_HEADROOM+128;largest=128;assert(cache_can_place(&c,f,0xb72b,20,20));assert(allocs==1);
 largest=127;assert(!cache_can_place(&c,f,0xb72b,20,20));
 total=2*1024*1024;largest=1024*1024;cached=0;fail=1;assert(!cache_can_place(&c,f,0xb72b,20,20));
 fail=0;largest=NEW_MODEL_BUDGET;assert(!cache_can_place(&c,f,0xb72b,20,20));
 largest=1024*1024;assert(cache_can_place(0,f,0xb72b,20,20));assert(!cache_can_place(&c,0,0xb72b,20,20));
 assert(!furniture_memory_safe(0xffffffff,0xffffffff,0xffffffff));
 puts("PASS: actual placement preflight, first placement, repeated cached items, total and contiguous memory, allocation failure and overflow-safe budget checks");}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(program);exe=Path(d)/'test'
 subprocess.run([os.environ.get('CC','cc'),'-std=c11','-Wno-pointer-to-int-cast','-I',str(SOURCE),str(p),'-o',str(exe)],check=True);subprocess.run([str(exe)],check=True)
