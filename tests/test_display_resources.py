"""Run the actual shared display binding helper against native API mocks."""
from _paths import ROOT, SOURCE, QC
from pathlib import Path
import os,subprocess,tempfile
root=SOURCE;s=(root/'model.c').read_text()
helper=s[s.index('static u32 display_model('):s.index('int draw_furniture(')]
pre=r'''#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include "memory_policy.h"
typedef uintptr_t u32;typedef unsigned short u16;
typedef struct {char loader[0x70];} Slot;
typedef struct {Slot design;u32 archive,bound;} DisplayResources;
typedef struct {DisplayResources*display;} FurnitureSlot;
#define WORD(p,n) (*(u32*)((char*)(p)+(n)))
static u32 total_free=8*1024*1024,largest_free=8*1024*1024,archive=0x200000,texture=0x300000;
static int alloc_fail,pattern_ready=1,index_in_kind,bindings,copies,initializers,owner,tailor;
static unsigned char owners[4*0x10000];static u32 last_pattern;
static int heap_stats(u32 h,u32*t,u32*l){*t=total_free;*l=largest_free;return 1;}
static int mem(u32 p){return p!=0;}
static void*alloc(u32 n,u32 heap,int align){assert(align==32);return alloc_fail?0:malloc(n);}
static void init(void*p){initializers++;WORD(p,0x10)=0;}
static u32 seeker(void){return 1;}
static int find(u32 a,u16*b){assert(a==1&&*b==0x9c80);return index_in_kind;}
static u32 town(void){return 0x100000;}
static u32 checked(u32 a,int idx){assert(a==0x100020);owner=idx;return (u32)(owners+idx*0x10000);}
static u32 tailor_pattern(int kind,u32 idx){assert(kind==4&&idx<8);tailor++;return (u32)(owners+idx*0x880);}
static int pattern(void*p,void*design,u32 heap,int w,int h){assert(w==32&&h==128);last_pattern=(u32)design;if(pattern_ready)WORD(p,0x10)=texture;return pattern_ready;}
static u32 copy(u32 heap){copies++;return archive;}
static void release(u32*p){assert(*p);}
static int bind(u32*a,u32*b){assert(*a&&*b);bindings++;return 1;}
static u32 native_export(int index){assert(index==40);return 0x900000a0;}
static void*function(u32 a){switch(a){case 0x8043fea4:return(void*)alloc;case 0x800c3b40:return(void*)init;case 0x800c303c:return(void*)find;case 0x800c2b34:return(void*)seeker;case 0x8010e1e4:return(void*)town;case 0x8013b218:return(void*)checked;case 0x80082f30:return(void*)tailor_pattern;case 0x800c3d30:return(void*)pattern;case 0x900000a0:return(void*)copy;case 0x80234cc4:return(void*)release;case 0x80234a90:return(void*)bind;default:assert(0);return 0;}}
#define FN(a,t) ((t)function(a))
'''
post=r'''int main(void){
 for(int kind=3;kind<=78;kind++){
  if(!(kind==4||(kind>=19&&kind<=21)||kind==23||kind==24)){
   FurnitureSlot f={0};assert(display_model(&f,0x9c80,kind,123,1)==123&&!f.display);
  }
 }
 FurnitureSlot f={0};total_free=1;assert(!display_model(&f,0x9c80,4,123,1)&&!f.display);total_free=8*1024*1024;
 largest_free=1;assert(!display_model(&f,0x9c80,4,123,1)&&!f.display);largest_free=8*1024*1024;
 alloc_fail=1;assert(!display_model(&f,0x9c80,4,123,1)&&!f.display);alloc_fail=0;
 archive=0;assert(!display_model(&f,0x9c80,4,123,1)&&f.display);archive=0x200000;
 assert(display_model(&f,0x9c80,4,123,1)==archive);int before=bindings;
 assert(display_model(&f,0x9c80,4,123,1)==archive&&bindings==before);free(f.display);
 for(int kind=19;kind<=24;kind++){
  if(kind==22)continue;
  for(index_in_kind=0;index_in_kind<(kind==24?8:32);index_in_kind++){
   FurnitureSlot f={0};u32 res=(kind==19||kind==24)?0:123;
   pattern_ready=0;assert(!display_model(&f,0x9c80,kind,res,1)&&f.display&&!f.display->bound);
   pattern_ready=1;u32 m=display_model(&f,0x9c80,kind,res,1);assert(m==(res?res:archive));
   assert(last_pattern==(u32)(kind==24?owners+(index_in_kind&7)*0x880:owners+owner*0x10000+0x1140+(index_in_kind&7)*0x880));
   int old=bindings;assert(display_model(&f,0x9c80,kind,res,1)==m&&bindings==old);free(f.display);
  }
 }
 assert(tailor&&initializers&&copies&&bindings);
 puts("PASS: actual mannequin/design binding, all four player owners and design slots, tailor patterns, no-resource clothing, native resource sharing/retry, total/contiguous memory rejection, allocation failure, ordinary-model passthrough (native APIs mocked)");}
'''
with tempfile.TemporaryDirectory() as temp:
 p=Path(temp)/'display.c';p.write_text(pre+helper+post);exe=Path(temp)/'display'
 subprocess.run([os.environ.get('CC','cc'),'-std=c11','-I',str(root),str(p),'-o',str(exe)],check=True);subprocess.run([str(exe)],check=True)
