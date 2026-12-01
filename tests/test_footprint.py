"""Run the placement grid helpers in a host harness with a mock field."""
from _paths import ROOT, SOURCE, QC
from pathlib import Path
import tempfile, subprocess
s=(SOURCE / 'model.c').read_text()
helpers=s[s.index('static Rotation *rotation_for'):s.index('static u8 *tv_material')]
pre=r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef unsigned char u8;typedef uint16_t u16; typedef uint32_t u32;
typedef struct { u16 *tile; u16 id, angle; } Rotation;
#define ROT_COUNT 128
typedef struct { Rotation rotations[ROT_COUNT]; u32 a_held; u16 *grab_tile; int grab_step,grab_direction,music_menu_active,music_close_guard; u16 *rest_tile; int rest_phase; } Cache;
static u16 grid[8][8];
static unsigned player[128];static int player_present;
static void*get_player(int no){assert(no==4);return player_present?player:0;}
#define FN(a,t) ((t)get_player)
static int footprint(u16 id) { if(id==0xb9d7)return 0;if(id==0xb91f)return 1;if(id==0xc047)return 2;return -1; }
static int town(void){return 1;}
static int pass_through=0;
static int native_transfer_cell_free(int x,int z){return 1;}
static unsigned stored_rotation(u16*tile,unsigned fallback){return fallback;}
static u16 initial_placement_item(u16 id,void*p){return id&0xfffc;}
static int plan_placement_rotation(u16 item,int x,int z){return 1;}
static int furniture_walk_on(u16 id){(void)id;return pass_through;}
static int native_interactable(int x,int z){(void)x;(void)z;return 1;}
static int cache_can_place(Cache*c,void*f,u16 id,int x,int z){(void)c;(void)f;(void)id;(void)x;(void)z;return 1;}
static void state_clear(int x,int z){(void)x;(void)z;}
static u16 *tile_at(void *field,int x,int z){return field&&x>=0&&x<8&&z>=0&&z<8?&grid[z][x]:0;}
'''
post=r'''
int main(void){
 Cache c={0},*cp=&c;void *f=grid;int w,h,out[2];
 for(int z=0;z<8;z++)for(int x=0;x<8;x++)grid[z][x]=0xfff1;
 for(int a=0;a<4;a++){
  dimensions(0,a,&w,&h);assert(w==1&&h==1);
  dimensions(1,a,&w,&h);assert(w==(a&1?1:2)&&h==(a&1?2:1));
  dimensions(2,a,&w,&h);assert(w==2&&h==2);
 }
 assert(validate_placement(&cp,f,2,2,0xb91f));
 grid[2][2]=0xb91f;
 assert(resolve_furniture(&cp,f,2,2)==&grid[2][2]);
 assert(resolve_furniture(&cp,f,3,2)==&grid[2][2]);
 assert(!resolve_furniture(&cp,f,2,3));
 assert(!validate_placement(&cp,f,3,2,0xb9d7));
 assert(!validate_placement(&cp,f,7,7,0xb91f));
 assert(pickup_anchor(&cp,f,3,2,out)&&out[0]==2&&out[1]==2);
 c.music_menu_active=1;assert(pickup_anchor(&cp,f,3,2,out)==-1);c.music_menu_active=0;
 c.music_close_guard=6;assert(pickup_anchor(&cp,f,3,2,out)==-1);c.music_close_guard=0;assert(pickup_anchor(&cp,f,3,2,out)==1);
 c.grab_tile=&grid[2][2];c.grab_step=1;c.grab_direction=0;
 assert(!resolve_furniture(&cp,f,2,2));assert(!resolve_furniture(&cp,f,3,2));
 assert(pickup_anchor(&cp,f,3,2,out)); /* pickup/grid unchanged during translation */
 c.grab_direction=1;assert(resolve_furniture(&cp,f,3,2)==&grid[2][2]);
 c.grab_step=0;assert(resolve_furniture(&cp,f,3,2)==&grid[2][2]);
 Rotation *r=rotation_for(&c,&grid[2][2],1);assert(r&&r->angle==0);
 dimensions(1,1,&w,&h);assert(w==1&&h==2);
 grid[3][2]=0xb9d4; /* vanilla leaf obstructs rotation */
 assert(!footprint_clear(&c,f,2,2,w,h,&grid[2][2],-1,-1));
 grid[3][2]=0xfff1;
 assert(!footprint_clear(&c,f,2,2,w,h,&grid[2][2],2,3));
 assert(footprint_clear(&c,f,2,2,w,h,&grid[2][2],-1,-1));
 r->angle=1;
 assert(!resolve_furniture(&cp,f,3,2));
 assert(resolve_furniture(&cp,f,2,3)==&grid[2][2]);
 assert(pickup_anchor(&cp,f,2,3,out)&&out[0]==2&&out[1]==2);
 assert(validate_placement(&cp,f,3,2,0xb9d7));
 player_present=1;float*pos=(float*)((u8*)player+0x64);pos[0]=3*32+16;pos[2]=2*32+16;
 assert(!validate_placement(&cp,f,3,2,0xb9d7));player_present=0;
 grid[2][3]=0xb9d7; /* other marked furniture blocks rotating back */
 dimensions(1,2,&w,&h);assert(!footprint_clear(&c,f,2,2,w,h,&grid[2][2],-1,-1));
 grid[2][3]=0xfff1;
 assert(footprint_clear(&c,f,2,2,w,h,&grid[2][2],-1,-1));
 grid[2][2]=0xfff1; /* pickup releases coverage */
 assert(!resolve_furniture(&cp,f,2,3));
 assert(validate_placement(&cp,f,2,2,0xb91f));
 assert(!r->tile); /* old rotation no longer persists at reused anchor */
 grid[4][4]=0xc047;
 assert(resolve_furniture(&cp,f,5,5)==&grid[4][4]);
 pass_through=1;assert(!resolve_furniture(&cp,f,5,5));
 assert(pickup_anchor(&cp,f,5,5,out));pass_through=0;
 assert(pickup_anchor(&cp,f,5,5,out)&&out[0]==4&&out[1]==4);
 grid[4][5]=0xb9d4; /* stock item remains selectable, not an anchor alias */
 assert(!resolve_furniture(&cp,f,5,4));
 assert(!validate_placement(&cp,f,3,4,0xc047));
 puts("PASS: 1x1/2x1/1x2/2x2, rotation occupancy, obstructed rotation, player tile, pickup alias, stale record, vanilla item priority, boundaries.");
 return 0;
}
'''
with tempfile.TemporaryDirectory() as d:
    p=Path(d)/'test.c';p.write_text(pre+helpers+post);out=Path(d)/'test'
    subprocess.run([__import__('os').environ.get('CC','cc'),'-std=c11','-Wall','-Wextra','-O2',str(p),'-o',str(out)],check=True)
    subprocess.run([str(out)],check=True)
