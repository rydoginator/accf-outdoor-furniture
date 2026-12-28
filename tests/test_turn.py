from _paths import ROOT, SOURCE, QC
from pathlib import Path
import subprocess,tempfile
motion=SOURCE/'model/model_motion.inc'
s=(motion if motion.exists() else SOURCE/'model.c').read_text()
helper=s[s.index('static void turn_plan('):s.index('static int move_grab(')]
code='''#include <assert.h>
#include <stdio.h>
typedef unsigned short u16;
typedef struct {u16*tile;u16 id,angle;} Rotation;
typedef struct {int x,z;unsigned angle;} FurnitureState;
#define ROT_COUNT 1
typedef struct {
 int grab_step,grab_x,grab_z,grab_dx,grab_dz,turn_from,turn_pivot_x,turn_pivot_z,turn_anchor_x,turn_anchor_z;
 u16*grab_tile;Rotation rotations[1];int tv_coords[1][2];
} Cache;
static u16 grid[32][32];
static FurnitureState state;
static int committed;
static void move(int x,int z,int nx,int nz,int angle){committed=angle;}
static int put(void*f,u16*item,int x,int z,int layer){grid[z][x]=*item;return 1;}
static int valid(void*f,int x,int z){return 1;}
static void (*target(unsigned a))(void){
 if(a==0x8008cee4)return (void(*)(void))valid;
 if(a==0x8008c970)return (void(*)(void))put;
 assert(a==21);return (void(*)(void))move;
}
#define FN(a,t) ((t)target(a))
#define native_export(i) (i)
#define tile_at(f,x,z) (&grid[z][x])
#define footprint(id) 1
#define rotation_for(c,t,k) ((c)->rotations)
#define state_find(x,z,id,k) (&state)
#define state_clear(x,z) ((void)0)
#define footprint_clear(...) 1
static void dimensions(int s,int r,int*w,int*h){*w=2-(r&1);*h=1+(r&1);}
'''+helper+'''
int main(void){
 for(int w=1;w<=2;w++)for(int h=1;h<=2;h++){
  for(int hx=0;hx<w;hx++)for(int hz=0;hz<h;hz++)for(int d=1;d<=3;d+=2){
   int x=10,z=20, nx,nz,px,pz;
   turn_plan(x,z,w,h,x+hx,z+hz-1,0,1,d,&nx,&nz,&px,&pz);
   if(w==h){assert(nx==x&&nz==z);continue;}
   assert(px==x+hx&&pz==z+hz);
   assert(px>=nx&&px<nx+h&&pz>=nz&&pz<nz+w);
   int ox=w==2?(hx==0?1:-1):0,oz=h==2?(hz==0?1:-1):0;
   int rx=d==1?-oz:oz,rz=d==1?ox:-ox;
   assert(px+rx>=nx&&px+rx<nx+h&&pz+rz>=nz&&pz+rz<nz+w);
  }
 }
 int x,z,hx,hz;
 turn_plan(10,20,2,1,10,19,0,1,1,&x,&z,&hx,&hz);assert(x==10&&z==20);
 turn_plan(10,20,2,1,11,19,0,1,1,&x,&z,&hx,&hz);assert(x==11&&z==19);
 turn_plan(10,20,2,1,11,19,0,1,3,&x,&z,&hx,&hz);assert(x==11&&z==20);
 for(int angle=0;angle<4;angle++)for(int d=1;d<=3;d+=2){
  for(int i=0;i<32;i++)for(int j=0;j<32;j++)grid[i][j]=0xfff1;
  grid[10][10]=0x9403;Cache c={.grab_x=10,.grab_z=10,.grab_dz=1,.grab_tile=&grid[10][10]};
  c.rotations->angle=angle;state.angle=angle|4;
  assert(can_rotate_grab(&c,grid,d,10,9)&&c.turn_from==angle);
  c.grab_step=1;c.rotations->angle=(angle+2)&3; /* stale cache refresh */
  assert(commit_turn(&c,grid,d,10,9));
  assert(committed==((angle+(d==1?3:1))&3)&&state.angle==(committed|4));
  assert(*c.grab_tile==0x9403&&c.rotations->angle==state.angle);
 }
 puts("PASS rectangular pivot, square anchor, all starting angles and both turn directions");
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'t.c';p.write_text(code);subprocess.run([__import__('os').environ.get('CC','clang'),str(p),'-o',d+'/t'],check=True);subprocess.run([d+'/t'],check=True)
