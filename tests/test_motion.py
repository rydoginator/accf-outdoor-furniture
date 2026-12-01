"""Exercise the furniture motion helpers in a host harness without the game runtime."""
from _paths import ROOT, SOURCE, QC
from pathlib import Path
import tempfile, subprocess
s=(SOURCE / 'model.c').read_text()
helpers=s[s.index('static int cardinal_face'):s.index('static u16 *grab_target')]+s[s.index('static int turn_allowed'):s.index('/* Read synthesized')]+s[s.index('static float motion_progress'):s.index('static float grab_visual_progress')]+s[s.index('static float motion_lerp'):s.index('static void set_grab_pos')]+s[s.index('static int step_finished'):s.index('/* Call the same animation setter')]
pre='''#include <assert.h>
#include <stdio.h>
#include <math.h>
typedef unsigned int u32; typedef unsigned short u16;
static float frame_float(u32 n){return (float)n;}
typedef struct {int grab_anim;} Cache;
static unsigned current_animation;static int calls,available=1;
#define WORD(p,n) current_animation
static unsigned resource(int id){return available;}
static int animate(void*p,int id,int once,int mode,float a,float b,float c,float d){
 assert(id==39&&once==1);calls++;current_animation=id;return 1;
}
static void *function(unsigned address){return address==0x800b63ec?(void*)resource:(void*)animate;}
#define FN(address,type) ((type)function(address))
'''
helpers+=s[s.index('static int grab_animate'):s.index('static void grab_release')]
post='''int main(void){
 Cache cache={39};current_animation=39;
 assert(grab_animate(&cache,0,0,39,0)&&calls==0);
 assert(grab_animate(&cache,0,0,39,1)&&calls==1);
 available=0;assert(!grab_animate(&cache,0,0,39,1)&&calls==1);
 int dx,dz;
 assert(cardinal_face(0,2,1,2,2,2,1,&dx,&dz)&&dx==0&&dz==1);
 assert(cardinal_face(0,3,1,2,2,2,1,&dx,&dz));
 assert(!cardinal_face(0x2000,1,1,2,2,2,1,&dx,&dz));
 assert(!cardinal_face(0,1,1,2,2,2,1,&dx,&dz));
 assert(!cardinal_face(0,2,0,2,2,2,1,&dx,&dz));
 assert(cardinal_face(0x4000,1,2,2,2,2,1,&dx,&dz)&&dx==1&&dz==0);
 assert(cardinal_face(0x8000,2,3,2,2,2,1,&dx,&dz)&&dz==-1);
 assert(cardinal_face(0xc000,4,2,2,2,2,1,&dx,&dz)&&dx==-1);
 assert(!cardinal_face(0,2,2,2,2,2,1,&dx,&dz));
 assert(face_centerline(80,48,2,1,0,1));
 assert(face_centerline(88,48,2,1,0,1));
 assert(!face_centerline(89,48,2,1,0,1));
 assert(face_centerline(48,87,1,2,1,0));
 assert(!face_centerline(48,89,1,2,1,0));
 assert(!cardinal_face(0x1000,2,1,2,2,2,1,&dx,&dz));
 int latch=0,neutral=0;
 assert(turn_allowed(&latch,&neutral,1,0,0));
 for(int i=0;i<100;i++){assert(!turn_allowed(&latch,&neutral,4,1,1));assert(!turn_allowed(&latch,&neutral,1,0,0));}
 assert(!turn_allowed(&latch,&neutral,3,0,0));assert(turn_allowed(&latch,&neutral,0,0,0));assert(!turn_allowed(&latch,&neutral,1,0,0));
 for(int i=0;i<2;i++)assert(!turn_allowed(&latch,&neutral,4,1,0));assert(!turn_allowed(&latch,&neutral,1,0,0));
 for(int i=0;i<3;i++)assert(!turn_allowed(&latch,&neutral,4,1,0));assert(turn_allowed(&latch,&neutral,3,0,0));assert(!turn_allowed(&latch,&neutral,3,0,0));
 for(int d=-1;d<=1;d+=2){float from=1000,to=from+d*32;assert(motion_lerp(from,to,0)==from);assert(motion_lerp(from,to,0.5f)==from+d*16);assert(motion_lerp(from,to,1)==to);}
 assert(!step_finished(17,36,0,0));assert(!step_finished(36,36,0,1));assert(!step_finished(40,36,1,0));assert(step_finished(45,36,0,0));assert(step_finished(240,36,1,1));
 assert(motion_progress(-1,24)==0);assert(motion_progress(30,24)==1);assert(motion_progress(12,24)==0.5f);
 for(int d=1;d<=3;d+=2){float old=0;for(int i=0;i<=24;i++){float co,si;quarter_turn(motion_progress(i,24),d,&co,&si);assert(fabsf(co*co+si*si-1)<0.00001f);assert(fabsf(si)>=old);old=fabsf(si);if(i==0)assert(co==1&&si==0);if(i==24)assert(co==0&&si==(d==1?-1:1));}}
 assert(root_progress(116,80,100,80,132,80,0)==0.5f);
 assert(root_progress(84,80,100,80,68,80,0)==0.5f);
 assert(root_progress(108,80,100,80,132,80,0.5f)==0.5f);
 assert(root_progress(100,96,100,80,100,112,0)==0.5f);
 assert(root_progress(500,80,100,80,132,80,0.25f)==0.25f);
 puts("PASS: held-direction latch, neutral rearm, minimum movement duration, animation/audio busy gating, timeout, interpolation and exact rotation endpoints.");return 0;}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(pre+helpers+post);out=Path(d)/'test';subprocess.run([__import__('os').environ.get('CC','cc'),'-std=c11','-Wall','-Wextra','-O2',str(p),'-lm','-o',str(out)],check=True);subprocess.run([str(out)],check=True)
