"""Exercise actual outdoor bed-roll geometry and walkable exit checks."""
from _paths import ROOT, SOURCE, QC
from pathlib import Path
import os,subprocess,tempfile
s=(SOURCE / 'model.c').read_text()
math=s[s.index('static int rest_head_tile'):s.index('static int rest_native_ready')]
checks=s[s.index('static int rest_floor_clear'):s.index('static int rest_tick')]
wait=s[s.index('void native_bed_wait('):s.index('/* Native checkWalkTransition')]
pre=r'''#include <assert.h>
#include <stdint.h>
#include <stdio.h>
typedef unsigned short u16;typedef uintptr_t u32;typedef unsigned char u8;
typedef struct {float rest_floor_y,rest_seat_x,rest_seat_z,rest_roll_dest_x,rest_roll_dest_z;u16 rest_yaw,rest_roll_id;u16*rest_roll_tile;int rest_roll_x,rest_roll_z,rest_phase,rest_frames,rest_neutral,rest_kind,rest_x,rest_z;void*rest_player;u16*rest_tile;u16 rest_id;} Cache;
typedef struct {int x,z,angle,w,h;u16 id;} Placed;
static Placed beds[2];static int nbed,solid,occupied,open_next=-1,last_anim;static float ground_y;
static unsigned player[0x2300/4];static u16 floor_item=0xfff1;
#define WORD(p,n) (*(unsigned*)((char*)(p)+(n)))
static float frame_float(unsigned n){return (float)n;}
static u16*tile_at(void*f,int x,int z){return f&&x>=0&&z>=0&&x<64&&z<64?&floor_item:0;}
static u16*resolve_anchor(Cache*c,void*f,int x,int z,int*out){
 for(int i=0;i<nbed;i++){Placed*b=&beds[i];if(x>=b->x&&x<b->x+b->w&&z>=b->z&&z<b->z+b->h){if(out){out[0]=b->x;out[1]=b->z;}return &b->id;}}return 0;}
static int furniture_walk_on(u16 id){return id==0xb9d7;}
static int furniture_function(u16 id){return id==0xb9d7?0x10:0x13;}
static int angle_for(Cache*c,u16*t){for(int i=0;i<nbed;i++)if(t==&beds[i].id)return beds[i].angle;return 0;}
static int footprint(u16 id){return id==0xc047?2:1;}
static void dimensions(int size,int angle,int*w,int*h){*w=size==2||!(angle&1)?2:1;*h=size==2||(angle&1)?2:1;}
static int rest_space_free(const float*p){return !occupied;}
static int input_dir,last_state,fallback;
#define NATIVE_BED_ACTIVE 100
static u32 native_player_text(void){return 0x10000000;}
static int outdoor=1;
static int town(void){return outdoor;}
static int input(void*p){return input_dir;}
static void native_state(void*p,int state){last_state=state;WORD(p,0x222c)=state;}
static void native_wait(void*p){fallback++;}
static void*field_lookup(int which){return (void*)1;}
static int attr(void*f,float*r,float*h,int*a,int x,int z){*r=solid?16:0;return solid;}
static float ground(const float*p,int layer){return ground_y;}
static int opening(const float*p){return open_next;}
static void sound(int id){assert(id==0x1866||id==0x186a);}
static void*function(unsigned a){if(a==0x1002cf14)return(void*)input;if(a==0x10023de4)return(void*)native_state;if(a==0x1000dc64)return(void*)native_wait;if(a==0x80190c44)return(void*)field_lookup;if(a==0x8008d3a0)return (void*)attr;if(a==0x80074974)return (void*)ground;if(a==0x80075d3c)return (void*)opening;assert(a==0x8000f828);return (void*)sound;}
#define FN(address,type) ((type)function(address))
'''
post=r'''int main(void){
 Cache c={0};void*field=&c;int out[2];float root[3];
 for(int angle=0;angle<4;angle++)for(int big=0;big<2;big++){
  Placed*b=&beds[0];b->x=10;b->z=20;b->angle=angle;b->id=big?0xc047:0xb91f;dimensions(footprint(b->id),angle,&b->w,&b->h);nbed=1;
  c.rest_yaw=((angle+1)&3)<<14;
  int yaw=c.rest_yaw>>14,sx=10+(yaw==1?b->w-1:0),sz=20+(yaw==0?b->h-1:0);
  bed_rest_origin(10,20,b->w,b->h,yaw,sx,sz,&c.rest_seat_x,&c.rest_seat_z);
  int q=yaw&1?0:1; // positive short-axis direction
  if(big){assert(bed_roll_target(&c,field,q,out,root)==&b->id);c.rest_seat_x=root[0];c.rest_seat_z=root[2];}
  assert(!bed_roll_target(&c,field,q,out,root));
  beds[1]=*b;beds[1].x+=q==1?b->w:0;beds[1].z+=q==0?b->h:0;nbed=2;
  assert(bed_roll_target(&c,field,q,out,root)==&beds[1].id);
  beds[1].angle=(angle+2)&3;assert(!bed_roll_target(&c,field,q,out,root));beds[1].angle=angle;
  int dir=((q-yaw+4)&3)==1?1:3;
  c.rest_phase=100;c.rest_kind=2;c.rest_player=player;c.rest_roll_tile=0;Cache*cp=&c;
  float*pos=(float*)((char*)player+0x64);pos[0]=c.rest_seat_x;pos[1]=0;pos[2]=c.rest_seat_z;
  *(u16*)((char*)player+0x7e)=c.rest_yaw;input_dir=dir;
  occupied=0;native_bed_wait(&cp,player);assert(last_state==0x30&&c.rest_roll_tile==&beds[1].id);
  c.rest_roll_tile=0;occupied=1;native_bed_wait(&cp,player);assert(last_state==0x31);occupied=0;

 }
 nbed=0;c.rest_floor_y=0;ground_y=0;
 for(int i=0;i<5;i++){floor_item=(u16[]){0xfff1,0x9000,0x1000,0x2000,0x3000}[i];assert(rest_floor_clear(&c,field,4,4));}
 solid=1;assert(!rest_floor_clear(&c,field,4,4));solid=0;
 ground_y=32;assert(!rest_floor_clear(&c,field,4,4));ground_y=0;
 open_next=2;assert(!rest_floor_clear(&c,field,4,4));open_next=-1;
 occupied=1;assert(!rest_floor_clear(&c,field,4,4));occupied=0;
 assert(!rest_floor_clear(&c,field,-1,4));
 Cache*cp=&c;c.rest_player=player;c.rest_phase=100;
 outdoor=0;native_bed_wait(&cp,player);assert(fallback==1);outdoor=1;
 native_bed_wait(&cp,player+1);assert(fallback==2);
 c.rest_phase=0;native_bed_wait(&cp,player);assert(fallback==3);
 cp=0;native_bed_wait(&cp,player);assert(fallback==4);
 puts("PASS: single/double bed roll geometry, all rotations, adjacent beds, orientation and occupancy rejection through actual native state IDs; exits use native collision/terrain/occupancy instead of empty-item placement checks");
}'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(pre+math+checks+wait+post);exe=Path(d)/'test'
 subprocess.run([os.environ.get('CC','cc'),'-std=c11',str(p),'-o',str(exe)],check=True);subprocess.run([str(exe)],check=True)
