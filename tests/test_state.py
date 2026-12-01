"""Exercise actual state table helpers with host-backed RAM."""
from _paths import ROOT, SOURCE, QC
from pathlib import Path
import subprocess,tempfile
s=(SOURCE / 'model.c').read_text()
s=s[s.index('typedef struct { u16 id,x,z,angle,song,index; } FurnitureState;'):s.index('static int town(void) {')]
s=s.replace('#define STATES ((FurnitureState*)0x807ff120u)','static FurnitureState mock_states[STATE_COUNT];\n#define STATES mock_states')
program='''#include <assert.h>
#include <stdio.h>
typedef unsigned short u16;
typedef unsigned char u8;
#include "native_behaviors.h"
static u8 bitm[396];
static int persisted_rotation=0;
static int rotation_is_stored(u16 id,int x,int z,int rotation){return persisted_rotation;}
static void*bank(void){return bitm;}
static u8*metadata(void*bank,u16*id){
 if(*id==0xb008)return 0;
 bitm[0x171]=(*id==0xb000||*id==0xb004)?0x25:0x13;
 bitm[0x188]=*id==0xb004?1:0;return bitm;
}
static void*function(unsigned address){return address==0x800c24cc?(void*)bank:(void*)metadata;}
#define FN(address,type) ((type)function(address))
'''+s+'''int main(void){
 FurnitureState*a=state_find(3,4,0xb9d7,1),*b=state_find(4,4,0xb9d7,1);
 assert(a&&b&&a!=b);assert(a->song==0xfff1&&a->index==0);
 a->angle=4;a->song=0x1234;a->index=10;b->index=20;
 assert(state_find(3,4,0xb9d7,0)==a&&a->index==10&&b->index==20);
 state_clear(5,4);a->x=5;assert(!state_find(3,4,0xb9d7,0));assert(state_find(5,4,0xb9d7,0)==a);
 state_clear(5,4);assert(!state_find(5,4,0xb9d7,0));assert(b->index==20);
 FurnitureState*c=state_find(4,4,0xc047,1);assert(c&&c->angle==0&&c->index==0&&c->song==0xfff1);
 for(int i=0;i<127;i++)assert(state_find(i,6,0xb9d7,1));assert(state_find(1,7,0xb9d7,1));
 for(int i=0;i<STATE_COUNT;i++){mock_states[i].id=0xb9d7;mock_states[i].angle=8;}assert(!state_find(2,7,0xb9d7,1));
 /* A full native-default table must not silently discard a new stereo's song. */
 for(int i=0;i<STATE_COUNT;i++){mock_states[i]=(FurnitureState){0xb003,(u16)i,20,8,0xfff1,0};}
 mock_states[0]=(FurnitureState){0xc04b,10,10,0,0x9578,51};
 mock_states[1].angle=0; /* explicit OFF on a default-ON gyroid: meaningful */
 mock_states[2].angle=9; /* rotation plus default ON */
 FurnitureState*song=state_find(24,3,0xc047,1);assert(song==mock_states+3);
 song->song=0x9578;song->index=51;
 assert(mock_states[0].index==51&&mock_states[1].id==0xb003&&!mock_states[1].angle&&mock_states[2].angle==9);
 /* Stopped songs, foreign flags and missing metadata may not be reclaimed. */
 assert(!state_is_default(song));song->index=0;assert(!state_is_default(song));
 FurnitureState row={0xb003,1,1,8,0xfff1,0};assert(state_is_default(&row));row.angle=0;assert(!state_is_default(&row));
 row.id=0xb007;assert(state_is_default(&row));row.angle=8;assert(!state_is_default(&row));
 row.angle=16;assert(!state_is_default(&row));row.id=0xb00b;row.angle=0;assert(!state_is_default(&row));
 row=(FurnitureState){0xb003,1,1,9,0xfff1,0};assert(!state_is_default(&row));
 persisted_rotation=1;assert(state_is_default(&row));row.angle=1;assert(!state_is_default(&row));
 row.angle=9;row.song=0x9578;assert(!state_is_default(&row));
 puts("PASS: independent state identity, stop/move/replacement, full-table stereo admission by native-default reclamation; canonical item-ID rotations do not exhaust interaction records; changed switches, selected/stopped songs, unknown flags and missing metadata preserved");return 0;}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(program);out=Path(d)/'test';subprocess.run([__import__('os').environ.get('CC','cc'),'-std=c11','-O2','-I',str(SOURCE),str(p),'-o',str(out)],check=True);subprocess.run([str(out)],check=True)
