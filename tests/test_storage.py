"""Exercise the actual storage adapter; native state execution is checked in PPC tests."""
from _paths import ROOT, SOURCE, QC
from pathlib import Path
import os,subprocess,tempfile
s=(SOURCE / 'model.c').read_text()
code=s[s.index('static void lock_pin'):s.index('void grab_calc_move')]+s[s.index('static int storage_begin'):s.index('static int song_valid')]
pre=r'''#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <math.h>
typedef unsigned short u16;typedef uintptr_t u32;typedef unsigned char u8;
typedef struct {u16*music_menu_tile;u16 music_menu_item,menu_lock_yaw;int music_menu_x,music_menu_z,music_menu_active,grab_elapsed,music_close_guard,a_held;float menu_lock_x,menu_lock_z;
 int rest_phase,rest_kind;void*rest_player;float rest_from_x,rest_from_z,rest_seat_x,rest_seat_z,rest_floor_y;u16 rest_exit_yaw,rest_entry_yaw,rest_yaw;} Cache;
static unsigned hud,player[0x2300/4];static int type,menu_opens,opens,closes,entries[0x35],sounds;
#define FURNITURE_MENU_HUD hud
#define NATIVE_BED_ACTIVE 100
#define WORD(p,n) (*(unsigned*)((char*)(p)+(n)))
static void pin_player(void*p,float x,float z,u16 yaw){float*pos=(float*)((char*)p+0x64);assert(isfinite(x)&&isfinite(z));pos[0]=x;pos[2]=z;float*t=(float*)((char*)p+0x2068);t[0]=x;t[2]=z;}
static int furniture_function(u16 id){return 0x16+type;}
static int resource(int id){assert(id==0x74+type*2);return 1;}
static int switch_state(int x,int z,int sw){assert(x==10&&z==20);if(sw==1)opens++;else {assert(sw==3);closes++;}return 1;}
static void set_state(void*p,int state){assert(state==0x32||state==0x34);entries[state]++;WORD(p,0x222c)=state;}
static void furniture_sound(Cache*c,u16 id,int on){sounds++;}
static void music_open(Cache*c,u16*t,int x,int z,int storage){assert(storage&&x==10&&z==20&&t==c->music_menu_tile);menu_opens++;c->music_menu_active=2;}
static unsigned native_export(int index){assert(index==38);return 0x90000098;}
static void*function(unsigned a){switch(a){case 0x800b63ec:return(void*)resource;case 0x90000098:return(void*)switch_state;case 0x10023de4:return(void*)set_state;default:assert(0);return 0;}}
#define FN(address,type) ((type)function(address))
'''
post=r'''int main(void){u16 tile=0xb9d7;
 for(type=0;type<3;type++){
  Cache c={0};c.menu_lock_x=300;c.menu_lock_z=600;c.menu_lock_yaw=0x4000;
  union {unsigned bits;float value;} poison;poison.bits=0xfff1fff1;
  c.rest_seat_x=c.rest_seat_z=poison.value;c.rest_floor_y=poison.value;
  float*pos=(float*)((char*)player+0x64);pos[0]=300;pos[1]=84;pos[2]=600;
  if(type==1){c.rest_seat_x=1234;c.rest_seat_z=987;}
  WORD(player,0x222c)=0;
  assert(storage_begin(&c,player,0x10000000,&tile,10,20));
  assert(WORD(player,0x222c)==0x32&&c.music_menu_active==3&&hud==1&&entries[0x32]==type+1);
  for(int i=0;i<300;i++)menu_player_tick(&c,player,0x10000000);
  assert(menu_opens==type&&c.music_menu_active==3);
  float*target=(float*)((char*)player+0x2068);target[0]=301;target[2]=601;
  lock_pin(&c,player);menu_player_tick(&c,player,0x10000000);
  assert(target[0]==301&&target[2]==601);
  WORD(player,0x222c)=0x33; /* original executeChestOpen has finished */
  menu_player_tick(&c,player,0x10000000);assert(c.music_menu_active==2&&menu_opens==type+1);
  c.music_menu_active=4;c.grab_elapsed=0;storage_tick(&c,player,0x10000000);
  assert(WORD(player,0x222c)==0x34&&entries[0x34]==type+1&&closes==type+1);
  for(int i=0;i<300;i++)menu_player_tick(&c,player,0x10000000);
  assert(c.music_menu_active==4&&hud==1&&entries[0x34]==type+1);
  WORD(player,0x222c)=0; /* original executeChestClose owns completion */
  menu_player_tick(&c,player,0x10000000);
  assert(!c.music_menu_active&&!hud&&c.music_close_guard==6&&c.a_held);
  assert(pos[0]==300&&pos[1]==84&&pos[2]==600);lock_pin(&c,player);
  assert(pos[0]==300&&pos[2]==600&&!menu_player_tick(&c,player,0x10000000));
 }
 for(type=3;type<5;type++){
  Cache c={0};c.menu_lock_x=300;c.menu_lock_z=600;
  assert(storage_begin(&c,player,0x10000000,&tile,10,20)&&c.music_menu_active==2);
  c.music_menu_active=4;assert(menu_player_tick(&c,player,0x10000000));
  assert(!c.music_menu_active&&entries[0x32]==3&&entries[0x34]==3);
 }
 assert(opens==5&&closes==5&&!sounds);
 Cache c={0};c.rest_phase=NATIVE_BED_ACTIVE;c.rest_kind=2;c.rest_player=player;
 c.rest_seat_x=987;c.rest_seat_z=1234;c.rest_floor_y=999;
 float*pos=(float*)((char*)player+0x64),*target=(float*)((char*)player+0x2068);
 pos[0]=11;pos[1]=22;pos[2]=33;target[0]=44;target[1]=55;target[2]=66;
 lock_pin(&c,player);assert(pos[0]==11&&pos[1]==22&&pos[2]==33&&target[0]==44&&target[1]==55&&target[2]==66);
 puts("PASS: native storage states 32/33/34, deferred menu, no forced idle/timer, exactly-once switches, poisoned/stale rest coordinates isolated, native chest/bed targets never pinned; closet/cooler poses preserved");}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(pre+code+post);exe=Path(d)/'test'
 subprocess.run([os.environ.get('CC','cc'),'-std=c11',str(p),'-o',str(exe)],check=True);subprocess.run([str(exe)],check=True)
