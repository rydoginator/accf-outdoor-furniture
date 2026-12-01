"""Exercise the real chair audio adapter with unavailable indoor sound files."""
from _paths import ROOT, SOURCE, QC
from pathlib import Path
import os,subprocess,tempfile
s=(SOURCE / 'model.c').read_text()
helpers=s[s.index('static const u16* furniture_sound_row('):s.index('static u8 *furniture_bitm(')]
pre=r'''
#include <assert.h>
#include <stdint.h>
#include <string.h>
typedef unsigned char u8;typedef unsigned short u16;typedef uintptr_t u32;
typedef struct {int motion_audio_attempt;u32 rest_sound_pending;} Cache;
static u8 bitm[0x190];static int loaded=0,ready=0,prepares=0,movement_loads=0,plays=0;static u32 last_sound=0;
static u16 sound_rows[152*4];
static u32 native_export(unsigned n){assert(n==36);return 0x99990000;}
static void*bank(void){return bitm;}
static void*metadata(void*p,u16*id){assert(p==bitm&&(*id&3)==0);return bitm;}
static int sound_ready(u32 mgr,u32 id){assert(mgr==0x805641e0);return loaded;}
static int prepare(u32 key){assert(key==0x10040000);prepares++;return ready;}
static void play(int se){plays++;last_sound=se;}
static int furniture_function(u16 id){return bitm[0x171];}
static int motion_busy(Cache*c){return 0;}
static int motion_audio_prepare(Cache*c,u32 se){movement_loads++;return 0;}
static void*function(u32 address){switch(address){case 0x800c24cc:return(void*)bank;case 0x800c27e0:return(void*)metadata;case 0x801cfca4:return(void*)sound_ready;case 0x99990000:return(void*)prepare;case 0x8000f828:return(void*)play;default:assert(0);return 0;}}
#define FN(a,t) ((t)function(a))
'''
# Only the fixed DOL table address is relocated for the host harness.
helpers=helpers.replace('(const u16*)0x8047f100u','sound_rows')
post=r'''
int main(void){Cache c={0};bitm[0x166]=3;bitm[0x171]=0x10;bitm[0x173]=4;
sound_rows[4*4]=0x1b84;sound_rows[4*4+1]=0x1b85;
assert(!seat_audio_prepare(0xbde3)&&prepares==1);
c.rest_sound_pending=1;seat_audio_cue(&c,0xbde3);
assert(c.rest_sound_pending==1&&!plays&&!movement_loads);
ready=1;seat_audio_cue(&c,0xbde3);
assert(!c.rest_sound_pending&&plays==1&&last_sound==0x1b84);
for(int i=0;i<60;i++)seat_audio_cue(&c,0xbde3);
assert(plays==1);c.rest_sound_pending=2;seat_audio_cue(&c,0xbde3);
assert(!c.rest_sound_pending&&plays==2&&last_sound==0x1b85&&!movement_loads);
loaded=1;ready=0;c.rest_sound_pending=1;int n=prepares;seat_audio_cue(&c,0xbde3);
assert(plays==3&&!c.rest_sound_pending&&prepares==n); /* already-loaded native files */
loaded=0;bitm[0x173]=152;assert(!seat_audio_prepare(0xbde3));
bitm[0x173]=4;bitm[0x171]=0x13;assert(!seat_audio_prepare(0xbde3)); /* native beds unchanged */
return 0;}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(pre+helpers+post);exe=Path(d)/'test'
 subprocess.run([os.environ.get('CC','cc'),'-std=c11',str(p),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
print('PASS: froggy chair sit/stand cues select BITM sound profile, load without an actor, retry unavailable files exactly once, preserve loaded sound path and never load the movement group')
