"""Play animation frames through the renderer with already bound CHR0 controllers."""
import os
from pathlib import Path
import subprocess
import tempfile
from _paths import SOURCE

render = (SOURCE / 'model/model_render.inc').read_text()
code = r"""
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "sidecar_layout.h"
typedef unsigned u32;
typedef unsigned short u16;
typedef struct {u16 id,x,z,angle,song,index;} FurnitureState;
static FurnitureState STATES[128];
static TableLayer layer;
#define table_layer() (&layer)
#define state_find(x,z,id,create) STATES
#define furniture_function(id) (id)
#define HNW_FUNC 256
#define HNW_MAX 1
#define furniture_loop_chr(...) NULL
typedef struct {u32 active,id,x,z;float phase;} HnwVoice;
typedef struct {u32 anim_tick,anim_owner[128],anim_seen[128],anim_frame[128];
 struct {u32 tick;u16 item,frame;} top_anim[128];
 int music_menu_active,music_menu_x,music_menu_z;HnwVoice hnw[1];} Cache;
typedef struct {u16 id;} Slot;
typedef struct {uintptr_t obj;u32 frames;} ChrSlot;
typedef struct {Slot slot;ChrSlot chr,loop_chr;} FurnitureSlot;
static float shown;
static void set_frame(void*obj,float frame){assert(obj==&shown);shown=frame;}
#define FN(a,t) set_frame
static float frame_float(unsigned i){return i;}
"""
# Use already bound controllers, bypassing only the SDK's archive allocation.
code += render[render.index("static unsigned top_tv_frame"):render.index(" u32 res=WORD(s,0x10);if(!a->attempted)")]
code += render[render.index(" if(!a->obj||!a->frames)return 0;",render.index("static void* furniture_chr")):
               render.index("/* Match native mannequin")]
code += r"""
int main(void){
 Cache c={0};FurnitureSlot model={{0x22},{(uintptr_t)&shown,8}};
 TableItem *a=layer.slots,*b=a+1;a->item=b->item=0x9003;a->song=b->song=EMPTY_ITEM;
 #define draw(t) furniture_chr(&c,&model.slot,0,0,0,30,30,t)
 draw(a);assert(shown==0);b->flags=4;draw(b);assert(shown==7);
 a->flags=4;b->flags=0;
 for(int i=1;i<8;i++){
  c.anim_tick++;a->x++;draw(a);assert(shown==i);draw(a);assert(shown==i);
  draw(b);assert(shown==7-i);
 }
 for(int i=0x1f;i<=0x20;i++){
  model.slot.id=i;a->song=0x1234;a->flags=2;b->song=EMPTY_ITEM;
  c.anim_tick=10;draw(a);assert(shown==2);draw(b);assert(shown==0);
  c.anim_tick++;draw(a);assert(shown==3);
  a->song=EMPTY_ITEM;draw(a);assert(shown==0);
 }
 puts("PASS independent tabletop TV opening/closing and stereo playback with shared cached models");
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "animation.c"
    path.write_text(code)
    exe = path.with_suffix(".exe" if os.name == "nt" else "")
    subprocess.run([os.environ.get("CC","clang"), "-std=c11", "-I", str(SOURCE/"include"),
                    str(path), "-o", str(exe)],check=True)
    subprocess.run([exe],check=True)
