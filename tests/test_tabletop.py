"""Compile the actual tabletop helpers against a small mock field."""
from _paths import SOURCE
import os, subprocess, tempfile
from pathlib import Path

src = (SOURCE / 'native/tabletop.c').read_text()
motion = (SOURCE / 'model/model_motion.inc').read_text()
render = (SOURCE / 'model/model_render.inc').read_text()
code = r"""
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "sidecar_layout.h"
#include "native_instances.h"
_Static_assert(offsetof(Book,tops)==28768,"v2 prefix");
_Static_assert(sizeof(TableItem)==12,"slot");
#define CITY_SCENE 0x2d
static int CITY_ACTIVE;
static unsigned char TOP_INDEX[CELLS/8];
static unsigned TOP_DIRTY=1;
#define ZERO(p,n) memset(p,0,n)
#define BCALL(addr,type) ((type)stub)
#define BBYTE(p,n) (((unsigned char*)(p))[n])
#define BHALF(p,n) ((BBYTE(p,n)<<8)|BBYTE(p,(n)+1))
static void stub(unsigned a,unsigned b){assert(0);}
static int forwarded,placed,removed,observed;
#define bridge_scene() 0
static unsigned native_bridge_transfer_task(unsigned x,unsigned z,unsigned layer,unsigned phase){
 assert(x==30&&z==30&&!layer&&phase==(observed?0x1fff1:0));observed++;return 0xfff1;
}
enum {TRANSFER_PLACE=1,TRANSFER_REMOVE=2};
static int bridge_transfer_add(unsigned id,unsigned x,unsigned z,unsigned kind,const TableItem*t){
 assert(t&&t->item==id&&x==t->x+t->dx&&z==t->z+t->dz);
 if(kind==TRANSFER_PLACE)placed++;else removed++;
 return 1;
}
#define bridge_original(...) (++forwarded)
static TableLayer layer,city;
static TableLayer *town_tops(void){return &layer;}
static TableLayer *city_tops(void){return &city;}
static TableSession session;
#define TABLE_NET (&session)
typedef struct Plan {struct Plan*next;unsigned x,z,item;} PlacementPlan;
struct Bridge {NativeRegistry registry; PlacementPlan *placement_plans;} bridge;
#define BRIDGE (&bridge)
static unsigned char bitm[400];
static unsigned short grid[96][96];
static unsigned rotation,plan=0x9103;
static unsigned bridge_take_plan(unsigned id,unsigned x,unsigned z){
 unsigned result=plan;plan=0;return result;
}
static unsigned short *table_ground(unsigned x,unsigned z){return &grid[z][x];}
static int rotation_index(unsigned,unsigned);
static int tagged(unsigned id){return id>=0x9000&&id<=0xcfff&&(id&3)==3;}
static unsigned char *rotation_bitm(unsigned item){return bitm;}
static unsigned native_bridge_rotation_get(unsigned id,unsigned x,unsigned z){return rotation;}
static NativeInstance *bridge_find(unsigned f,unsigned x,unsigned z,unsigned l){
 return native_find(&bridge.registry,f,x,z,l);
}
typedef unsigned u32;
static float frame_float(unsigned n){return n;}
typedef struct {int grab_tile,grab_x,grab_z,grab_step,grab_direction,turn_pivot_x,turn_pivot_z,grab_dx,grab_dz,grab_elapsed,grab_duration;float grab_root_progress;short turn_angle,turn_step;int turn_wait;u32 turn_chase,turn_matrix;float turn_cos,turn_sin;} Cache;
static int starts,turns;
static void event(int x,int z,int left,int start){
 assert(x==30&&z==30);
 if(start)starts++;else turns++;
}
#define FN(addr,type) ((type)event)
static Cache cache;
"""
rotations=(SOURCE/'native/furniture_rotations.c').read_text()
code += rotations[rotations.index('static int rotation_index'):rotations.index('/* The foreground marker')]
code += src[src.index('TableLayer *table_layer'): src.index('static unsigned short *table_ground')]
code += src[src.index('static unsigned table_parent'):src.index('unsigned short *table_read')]
code += src[src.index('void table_apply'):src.index('static int table_offline')].replace('unsigned task','uintptr_t task')
code += "#undef BHALF\n#define BHALF(p,n) mock_yaw\n#define bridge_live(id) 0\nstatic unsigned short mock_yaw;\n"
code += src[src.index('static void table_move'):src.index('/* daFTR_c::executeRotate')]
code += motion[motion.index('static float motion_progress'):motion.index('/* daFTR_c::initRotate')]
code += motion[motion.index('static void advance_turn'):motion.index('static int motion_busy')]
code += render[render.index('int table_motion'):render.index('#ifdef OF_POINTER_DEBUG',render.index('int table_motion'))].replace('*(Cache**)0x8081000cu','&cache')
code += r"""
int main(void){
 for(int stale=0;stale<3;stale++){
  float last=0;
  for(int i=1;i<=48;i++){
   float t=translation_progress(stale==2?(i>24):stale,last,i,48);
   assert(t>=last&&t-last<0.05f);last=t;
  }
  assert(last==1);
 }
 unsigned char task[16]={0};
 grid[30][30]=0x9003;
 bitm[0x179]=0x20;
 assert(!table_parent(30,30));
 bitm[0x186]=1;
 assert(table_parent(31,31)==0x90031e1eU && !table_parent(32,30));
 task[4]=task[5]=30;task[8]=0x91;task[9]=3;
 table_apply((uintptr_t)task);assert(forwarded==1&&observed==2&&!table_occupied(30,30));
 task[2]=64;
 for(int i=0;i<4;i++){
   task[4]=30+i%2;task[5]=30+i/2;task[8]=0x91+i;
   table_apply((uintptr_t)task);
   assert(table_at(task[4],task[5])->item==((0x91+i)<<8|3));
 }
 assert(table_occupied(30,30));
 TableItem *first=table_at(30,30); first->flags=1;assert(first->angle==3&&!plan);
 NativeInstance actor={.field=1,.layer=1,.x=30,.z=30,.identity=123};
 bridge.registry.instances=&actor;
 table_move(30,30,31,30,0x9000,3);
 assert(table_at(32,30)==first&&first->angle==2&&actor.rotation==2&&first->flags==1);
 assert(actor.x==32&&actor.z==30&&actor.identity==123);
 assert(!table_occupied(30,30)&&table_occupied(31,30));
 table_move(31,30,30,30,0x9003,0);
 assert(table_at(30,30)==first&&first->angle==3);
 Book book={0};book.tops[1]=layer;memset(&layer,0,sizeof(layer));
 assert(!table_at(30,30));layer=book.tops[1];TOP_DIRTY=1;assert(table_at(30,30)->flags==1&&table_at(30,30)->angle==3);
 /* Rotate a mixed surface with no resident actors through a full circle. */
 bridge.registry.instances=0;
 TableItem *loose=table_at(31,30);loose->item=0x1234;
 for(unsigned i=0;i<4;i++){
  table_move(30,30,30,30,0x9000+i,(i+1)&3);
  assert(first->angle==i&&loose->angle==0&&first->flags==1);
  assert(table_at(30+first->dx,30+first->dz)==first);
 }
 assert(first==table_at(30,30)&&loose==table_at(31,30));
 task[8]=255;task[9]=241;table_apply((uintptr_t)task);
 assert(placed==4&&removed==1);
 assert(!table_at(31,31)&&table_occupied(30,30)&&grid[30][30]==0x9003);
 memset(&layer,0,sizeof(layer));bitm[0x179]=16;
 assert(table_parent(31,30)&&!table_parent(30,31));rotation=1;
 assert(!table_parent(31,30)&&table_parent(30,31));
 task[4]=30;task[5]=31;task[8]=0x12;task[9]=0x34;
 table_apply((uintptr_t)task);table_move(30,30,30,30,0x9001,0);
 assert(placed==4&&removed==1);
 assert(table_at(30,30)->item==0x1234&&table_at(30,30)->angle==0);
 /* The plaza has a zero-based grid and its own upper bank. */
 CITY_ACTIVE=1;TOP_DIRTY=1;rotation=0;bitm[0x179]=0x20;grid[8][11]=0x9003;
 assert(!table_at(30,30)&&rotation_index(11,8)==651);
 task[12]=CITY_SCENE;task[4]=11;task[5]=8;task[8]=0x95;task[9]=3;plan=0x9502;
 table_apply((uintptr_t)task);assert(placed==5&&table_occupied(11,8));
 task[4]=12;task[8]=0x12;task[9]=0x34;table_apply((uintptr_t)task);
 table_move(11,8,12,8,0x9000,3);
 assert(table_at(13,8)->item==0x9503&&table_at(13,8)->angle==1);
 assert(table_at(13,9)->item==0x1234&&!table_at(13,9)->angle);
 CITY_ACTIVE=0;TOP_DIRTY=1;assert(table_at(30,30)->item==0x1234&&!table_at(13,8));
 CITY_ACTIVE=1;TOP_DIRTY=1;assert(table_occupied(12,8));
 task[4]=13;task[8]=255;task[9]=241;table_apply((uintptr_t)task);
 assert(removed==2&&!table_at(13,8)&&table_occupied(12,8));
 task[5]=9;table_apply((uintptr_t)task);assert(!table_occupied(12,8)&&removed==2);
 CITY_ACTIVE=0;TOP_DIRTY=1;
 cache=(Cache){.grab_tile=1,.grab_step=1,.grab_x=30,.grab_z=30,
 .grab_dx=1,.grab_root_progress=0.25f,.grab_duration=8};
 float pos[3]={0,7,0},co,si;table_motion(30,30,2,1,pos,&co,&si);
 assert(pos[0]==24&&pos[1]==7&&pos[2]==0);
 cache.grab_direction=1;cache.turn_pivot_x=31;cache.turn_pivot_z=30;
 cache.turn_wait=6;cache.turn_step=0x4000/26;cache.turn_cos=1;
 for(int i=0;i<=48;i++){
  advance_turn(&cache);
  cache.grab_elapsed=i;pos[0]=pos[2]=0;
  int yaw=table_motion(30,30,2,1,pos,&co,&si);
  int expected=i<6?0:i>=32?0x4000:(i-5)*630;
  if(i==10)assert(0x4000-yaw==0x4c4e);
  assert(yaw==-expected&&co*co+si*si>0.9999f&&co*co+si*si<1.0001f);
  assert(pos[0]+16*co==32&&pos[2]-16*si==0);
 }
 assert(starts==1&&turns==27);
 cache.grab_direction=3;cache.turn_wait=6;cache.turn_angle=0;
 for(int i=0;i<=10;i++)advance_turn(&cache);
 assert(0x4000+cache.turn_angle==0x4c4e);
 for(int i=0;i<128;i++)layer.slots[i].item=1;
 assert(!table_free());
 puts("PASS town/city tabletop placement, four children, pickup, save layout, actor identity, live motion and capacity");
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)/'table.c'
    path.write_text(code)
    exe = path.with_suffix('.exe' if os.name=='nt' else '')
    subprocess.run([os.environ.get('CC','clang'),'-std=c11','-I',str(SOURCE/'include'),str(path),'-o',str(exe)],check=True)
    subprocess.run([exe],check=True)
