"""Exercise the PPC receiver against a mock visitor field and actor registry."""
import os
from pathlib import Path
import subprocess
import tempfile
from _paths import SOURCE

net = (SOURCE / 'native/table_session.c').read_text()
music = (SOURCE / 'model/model_music.inc').read_text()
code = r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "sidecar_layout.h"
#define TABLE_CODE
#define COPY memcpy
#define CITY_ACTIVE 0
#define bridge_scene() 0
#define NATIVE_ACTIVE 1
#define BCALL(a,t) ((t)mock)
static int mock(void*p){return 1;}
static unsigned TOP_DIRTY, switched;
static TableSession visitor;
#define TABLE_NET (&visitor)
static unsigned short grid=0x9003;
static unsigned short*table_ground(unsigned x,unsigned z){return &grid;}
static int tagged(unsigned id){return id>=0x9000&&id<=0xcfff&&(id&3)==3;}
static int rotation_index(unsigned x,unsigned z){return x>=16&&z>=16&&x<96&&z<96?1:-1;}
static unsigned char*rotation_bitm(unsigned item){
 static unsigned char b[400];
 b[0x186]=item==grid?1:2;b[0x179]=item==grid?0x10:0;return b;
}
typedef struct {unsigned item,lifecycle,actor;} NativeInstance;
static NativeInstance actor={0x9103,1,1};
#define bridge_find(f,x,z,l) (&actor)
#define bridge_is_stereo(p) 0
#define bridge_request_switch(actor,state,p,a,b,c) (switched+=state)
#define table_occupied(x,z) 1
typedef SideState FurnitureState;
#define STATE_COUNT 128
static SideState STATES[128];
"""
code += net[net.index('typedef struct'):net.index('static TABLE_CODE void table_net_tick')]
code += music[music.index('static FurnitureState*song_source'):music.index('static void music_tick')]
code += r"""
int main(void){
 TablePage page={TABLE_MAGIC,16,{{0x9103,0x9003,20,25,0,1,9,4,EMPTY_ITEM}}};
 TableItem*t=visitor.layer.slots;
 visitor.role=2;
 unsigned char wire[sizeof(page)+2];memcpy(wire+2,&page,sizeof(page));
 table_receive(1,wire+2,sizeof(page),4,0);
 table_receive(0,wire+2,sizeof(page)-1,4,0);
 table_receive(0,wire+2,sizeof(page),4,1);
 assert(!t->item);
 table_receive(0,wire+2,sizeof(page),4,0);
 assert(t->item==0x9103&&t->angle==2&&t->flags==4&&TOP_DIRTY);
 assert(table_net_rotation(grid,20,25)==0x9001);
 page.serial=32;page.slots[0].flags=5;
 table_receive(0,&page,sizeof(page),4,0);
 assert(t->flags==5&&switched==1);
 table_receive(0,wire+2,sizeof(page),4,0);
 assert(t->flags==5);
 page.serial=48;page.slots[0].dx=1;
 table_receive(0,&page,sizeof(page),4,0);
 assert(!t->dx);
 page.serial=64;page.slots[0].dx=0;grid=0x9007;
 table_receive(0,&page,sizeof(page),4,0);
 assert(t->parent!=grid);
 SideState tmp;
 assert(!song_source(&visitor.layer,128,&tmp));
 t->song=0x1234;t->flags=(75<<1)|1;
 assert(song_source(&visitor.layer,128,&tmp)==&tmp);
 assert(tmp.index==75&&tmp.x==20&&tmp.z==26&&tmp.song==t->song);
 assert(song_source(&visitor.layer,0,&tmp)==STATES);
 page.serial=80;page.slots[0].item=0;
 table_receive(0,&page,sizeof(page),4,0);
 assert(!t->item&&!song_source(&visitor.layer,128,&tmp));
 puts("PASS visitor join, unaligned records, sender, replay, surface, switch, stereo slot and removal");
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / 'session.c'
    path.write_text(code)
    exe = path.with_suffix('.exe' if os.name == 'nt' else '')
    subprocess.run([os.environ.get('CC','clang'), '-std=c11', '-I', str(SOURCE/'include'),
                    str(path), '-o', str(exe)],check=True)
    subprocess.run([exe],check=True)
