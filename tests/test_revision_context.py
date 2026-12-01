"""Exercise actual bed callback ownership and stereo submenu lifetime guards."""
from _paths import ROOT, SOURCE, QC
from pathlib import Path
import os,subprocess,tempfile
s=(SOURCE / 'model.c').read_text()
bed=s[s.index('int bed_scene_context('):s.index('/* REL IDs, section sizes')]
opening=s[s.index('static void music_open('):s.index('static int storage_begin(')]
tick=s[s.index('static void music_tick('):s.index(' if(!field||!pp)return;',s.index('static void music_tick('))]+'}\n'
pre=r'''#include <assert.h>
#include <stdint.h>
typedef unsigned char u8;typedef unsigned short u16;typedef uintptr_t u32;
typedef struct {int rest_kind,rest_phase;void*rest_player;u16*music_menu_tile;u16 music_menu_item;int music_menu_x,music_menu_z,music_menu_active,music_close_guard,grab_elapsed;} Cache;
static u32 uitag=0;
#define WORD(a,b) uitag
static int mem(u32 p){return p!=0;}
static void hide_after(void){}
static int scene=1,free_menu=1,menu_end=0,hidden=0,requests=0,hud=0,original=0;
#define FURNITURE_MENU_HUD hud
static int town(void){return scene;}
static int native_scene(u32 mask){original++;return 7;}
static int is_free(void){return free_menu;}
static int is_end(void){return menu_end;}
static void finish_tab(void*p){hidden=1;}
static int open_b(int index){assert(index==2);if(!hidden)return 0;requests++;return 1;}
static int open_storage(unsigned char menu,int bgm){assert(0);return 0;}
static int held(void){return 0;}
static void*function(u32 addr){switch(addr){case 0x801802ac:return(void*)hide_after;case 0x801803c4:return(void*)finish_tab;case 0x8019a608:return (void*)open_storage;case 0x801625d0:return (void*)native_scene;case 0x8019a5e4:return (void*)is_free;case 0x8019a76c:return (void*)is_end;case 0x801801f8:return (void*)open_b;case 0x800fa754:case 0x800fa76c:return (void*)held;default:assert(0);return 0;}}
#define FN(a,t) ((t)function(a))
'''
post=r'''int main(void){Cache c={0};Cache*cp=&c;
 c.rest_player=(void*)0x1000;c.rest_kind=2;c.rest_phase=2;
 assert(bed_scene_context(&cp,16,0x1608)==1&&!original);
 assert(bed_scene_context(&cp,16,0x2608)==7&&original==1);
 c.rest_phase=0;assert(bed_scene_context(&cp,16,0x1608)==7);
 c.rest_phase=2;c.rest_kind=1;assert(bed_scene_context(&cp,16,0x1608)==7);
 c.rest_kind=2;scene=0;assert(bed_scene_context(&cp,16,0x1608)==7);scene=1;
 assert(bed_scene_context(&cp,32,0x1608)==7);
 u16 item=0x9003;music_open(&c,&item,10,20,0);assert(c.music_menu_active==5&&hud);
 music_tick(&c,0,0);assert(c.music_menu_active==5&&!requests);
 uitag=0x3000;music_tick(&c,0,0);assert(c.music_menu_active==1&&requests==1);
 /* Native menu manager is briefly free during music -> picker -> music;
  * NO_BGM keeps isMenuEnd false. Retain ownership, HUD and player lock. */
 for(int i=0;i<12;i++){music_tick(&c,0,0);assert(c.music_menu_active==1&&hud);}
 menu_end=1;music_tick(&c,0,0);assert(!c.music_menu_active&&!hud);
 return 0;}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(pre+bed+opening+tick+post);exe=Path(d)/'test'
 subprocess.run([os.environ.get('CC','cc'),'-std=c11',str(p),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
print('PASS: bed-only callback predicate retains native fallback for chairs, other players and scenes; stereo UI request retries and preserves ownership across picker handoffs')
