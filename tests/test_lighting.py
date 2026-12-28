"""Run the PPC lighting helpers on the host with native world/GX calls intercepted."""
import os
import re
import subprocess
import tempfile
from pathlib import Path
from _paths import SOURCE

core = (SOURCE / 'model/model_core.inc').read_text()
impl = (SOURCE / 'model/model_lighting.inc').read_text()
render = (SOURCE / 'model/model_render.inc').read_text()
props = (SOURCE / 'hooks/light_properties.inc').read_text()
rows = re.findall(r'\.short (\d+)[^\n]*\n \.byte ([^\n]+)', props)
tracks = []
for label, data in re.findall(r'^(\w+_frames):\n \.byte ([\d,]+)', props, re.M):
    samples = list(map(int, data.split(',')))
    assert len(samples) == (1+3*(1+samples[0]//8) if label == 'star_frames' else samples[0]+2)
    i, = [i for i, (_, row) in enumerate(rows) if label in row]
    offset = 5*(len(rows)-i-1)+len(tracks)//2
    assert 0 < offset < 256
    key, row = rows[i]
    rows[i] = key, row.replace(f'({label}-.-1)/2', str(offset))
    tracks.extend(samples)
    if len(tracks)%2:
        tracks.append(0)
ids = [int(key) for key, _ in rows[:-1]]
assert sorted(set(ids)) == ids and rows[-1][0] == '0'
motion = render[render.index('int table_motion('):render.index('#ifdef OF_POINTER_DEBUG',render.index('int table_motion('))]
motion = motion.replace('*(Cache**)0x8081000cu', '&cache')
impl = impl.replace('(const LightProperties*)(0x80810000u+WORD(0x80810000u,100))','profiles')
# Keep the production sample logic, mapping Wii addresses into mock memory.
bridge = (SOURCE / 'native/native_bridge.c').read_text()
bridge = bridge[bridge.index('unsigned native_bridge_light('):bridge.index('/* ready=2 queries')]
bridge = bridge.replace('*(float*)channel', '*(float*)(ram+channel)')
interaction = (SOURCE / 'model/model_interaction.inc').read_text()
tap = interaction[interaction.index('static int furniture_tap_allowed'):interaction.index('/* Native executeFtrGrab')]
code = r"""
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "sidecar_layout.h"
typedef unsigned u32;
typedef unsigned short u16;
typedef unsigned char u8;
""" + core[core.index('#define LIGHT_SLOTS'):core.index('typedef struct { u32 handle,id;')] + """
static const struct { LightProperties entries[""" + str(len(rows)) + """]; u8 tracks[""" + str(len(tracks)) + """]; } bank={{
""" + ''.join('{'+key+','+row+'},\n' for key,row in rows) + r"""
},{""" + ','.join(map(str,tracks)) + r"""}};
#define profiles bank.entries
typedef struct {
 u32 anim_tick;
""" + core[core.index(' OutdoorLight lights['):core.index(' u32 anim_frame[')] + r"""
 u16 *grab_tile;
 int grab_yaw,grab_step,grab_direction,turn_from,grab_x,grab_z,grab_dx,grab_dz,turn_angle,turn_pivot_x,turn_pivot_z;
 float turn_cos,turn_sin;
} Cache;
static Cache cache;
typedef struct {u16 angle;} FurnitureState;
static FurnitureState record;
static u16 tile[256],bitm[210];
static TableItem child;
static u32 clockwords[3],live;
static u32 pose[610];
static int found,culled;
static int cloudy,closed,camera,indoors,sw,rotation,imports,placed;
static float last[8][3],k2[8],player[32];
static unsigned color[8];
static void *root;
static void *field(void){return (void*)1;}
static u8 *furniture_bitm(u16 id){return (u8*)bitm;}
static int town(void){return !indoors;}
static u16 *tile_at(void*f,int x,int z){assert(f==field());return tile+x;}
static TableItem *top_at(int x,int z){return child.item&&child.x+child.dx==x?&child:0;}
static FurnitureState *state_find(int x,int z,u16 id,int create){assert(!create);return sw?&record:0;}
static int angle_for(Cache*c,u16*t){return rotation;}
static int footprint(u16 id){return id==0x9503?1:0;}
static void dimensions(int sz,int a,int*w,int*h){*w=1+(sz&&!(a&1));*h=1+(sz&&(a&1));}
static float grab_visual_progress(Cache*c){return 0.5f;}
static float frame_float(u32 n){return n;}
static void curve(float*dst,const float*src){memcpy(dst,src,12);}
static unsigned actor(int x,int z,int layer,int id,int fire){assert(layer<=1&&id==0x9003);return live;}
static u32 *now(void){return clockwords;}
static void *setting(void){return root;}
static int getCamera(void){return camera;}
static int getCloud(void){return cloudy;}
static int getClosed(void){return closed;}
static void *getPlayer(int n){return player;}
""" + impl[impl.index("typedef struct {"):impl.index("typedef void (*ImportLights)")] + r"""
static u32 view(void){return 1;}
static int visible(u32 cam,const float *p){assert(cam==0x255&&p[3]>0);return !culled;}
static int point(int slot,u32*rgb,float*p,float a,float b,float d,int set){
 assert(slot>=4&&slot<8&&a==1&&b==0&&d>0&&set==0);
 WorldLighting *world=root;
 u32 *output=world->objects[(int)world->index[0][slot]].body;
 output[0]=*rgb;memcpy(output+1,p,12);memcpy(output+4,&d,4);placed++;return 1;
}
#define WORD(p,off) (*(u32*)((p)+(off)))
#define LIGHT_POINT point
#define LIGHT_SETTING setting
#define LIGHT_CLOUDY getCloud
#define LIGHT_CLOSED getClosed
#define LIGHT_CAMERA getCamera
#define outdoor_field field
#define native_export(n) actor
#define FN(a,t) ((t)(a))
""" + motion + impl[impl.index("typedef void (*ImportLights)"):].replace("0x80162bf8,", "view,").replace("0x802b7658,", "visible,").replace("0x800829d4,", "curve,").replace("0x8016d2e8,", "now,").replace("0x800fbc7c,", "getPlayer,") + r"""
static WorldLightObj objs[16],before[16];
static signed char idx[2][12],old[2][12];
static WorldLighting set={16,2,objs,0,idx};
#include "native_instances.h"
static u32 memory[4096];
#define ram ((u8*)memory)
#define BWORD(a,n) (*(u32*)(ram+(a)+(n)))
#define BBYTE(a,n) ram[(a)+(n)]
static struct {u32 actor_text,light_frame;} bridge={1,1};
#define BRIDGE (&bridge)
static NativeInstance owners[2];
static NativeInstance *bridge_find(unsigned field,unsigned x,unsigned z,unsigned layer){
 return &owners[layer];
}
static unsigned bridge_live(unsigned id){return id;}
static float sample_frame(unsigned owner){return BBYTE(owner,0x10);}
#define BCALL(a,t) sample_frame
static u32 display_module(int id,int size){return 0;}
""" + bridge + tap + r"""
static void check_native(void){
 const unsigned id=0x9003;
 u16 item=id;
 for(unsigned layer=0;layer<2;layer++){
  unsigned a=(layer+1)*4096;
  owners[layer]=(NativeInstance){.item=id,.actor_id=a,.actor=a,.lifecycle=NATIVE_ACTIVE};
  BWORD(a,0x3a0)=a+0xa00;
  BBYTE(a+0xa00,0x171)=1;
  BBYTE(a,0x409)=!layer;
  BWORD(a,0x394)=1;
  *(float*)(ram+a+0x380)=layer?0.5f:0.0f;
  BBYTE(a,0x10)=layer?24:8;
 }
 /* Startup darkness despite ON, and half brightness after OFF. */
 assert(native_bridge_light(0,0,0,id,0)==2);
 assert((native_bridge_light(0,0,1,id,0)>>8)==127);
 for(int layer=0;layer<2;layer++){
  unsigned a=owners[layer].actor;
  BBYTE(a+0xa00,0x171)=2;BBYTE(a,0x409)=0;
  assert(native_bridge_light(0,0,layer,id,1)==(3|(255<<8)|((layer?24:8)<<2)));
  BBYTE(a+0xa00,0x171)=10;
  BWORD(a,0x94c)=1;*(float*)(ram+a+0x938)=0.25f;
  assert((native_bridge_light(0,0,layer,id,1)>>8)==63);
  owners[layer].lifecycle=NATIVE_DELETING;
  assert(!native_bridge_light(0,0,layer,id,1));
 }
 ((u8*)bitm)[0x171]=2;bitm[4]=3034;assert(!furniture_tap_allowed(&cache,&item,0));
 bitm[4]=3035;assert(!furniture_tap_allowed(&cache,&item,0));
 bitm[4]=3079;assert(!furniture_tap_allowed(&cache,&item,0));
 bitm[4]=2888;assert(furniture_tap_allowed(&cache,&item,0));
 ((u8*)bitm)[0x171]=10;bitm[4]=3141;assert(furniture_tap_allowed(&cache,&item,0));
}
static void original(void*state,WorldLighting*s){
 assert(s==&set&&state==0);imports++;
 assert(!memcmp(idx[1],old[1],12));
 found=0;
 for(int i=0;i<8;i++){
  if(old[0][i]!=-1){assert(old[0][i]==idx[0][i]);continue;}
  if(idx[0][i]>=0){int k=idx[0][i];assert(k>=5&&k<16&&k!=14);assert(objs[k].flags==36);found++;
   color[i]=objs[k].body[0];memcpy(last[i],objs[k].body+1,12);memcpy(k2+i,objs[k].body+4,4);
  }
 }
 assert(placed<=found);
}
static void draw(int count){
 cache.light_replay=0;placed=0;int n=imports;
 memcpy(before,objs,sizeof objs);memcpy(old,idx,sizeof idx);
 furniture_light_import(0,&set,&cache,original);
 if(found!=count)fprintf(stderr,"pass %d, expected %d got %d\n",imports,count,found);
 assert(imports==n+1&&found==count);
 assert(!memcmp(idx,old,sizeof idx)&&!memcmp(objs,before,sizeof objs));
 cache.anim_tick++;
}
static void show(int x,int base,int top){
 float pos[3]={32*x+16,top?64:12,48};
 bitm[4]=base;((u8*)bitm)[0x171]=base==3034?2:1;
 if(!top)tile[x]=0x9003;
 light_seen(&cache,0x9003,x,1,rotation,pos,top?&child:0,field(),(u8*)bitm,(u8*)pose);
}
int main(void){
 check_native();
 memset(idx,-1,sizeof idx);for(int i=0;i<4;i++)idx[0][i]=i;idx[1][0]=4;
 ((u8*)pose)[0x409]=1;
 root=&set;objs[14].flags=4;objs[15].body[6]=123;
 clockwords[2]=12;show(2,2507,0);draw(0);assert(!record.angle);
 clockwords[2]=18;draw(0);cache.anim_tick--;show(2,2507,0);draw(1);assert(last[4][1]==39);
 cache.anim_tick--;draw(1);assert(cache.light_fade==1); /* second pass */
 live=2;show(2,2507,0);draw(0);live=2|(255<<8);show(2,2507,0);draw(1);
 tile[2]=0;draw(0);live=0;
 clockwords[2]=6;for(int i=0;i<3;i++){show(2,2507,0);draw(1);}show(2,2507,0);draw(0);cloudy=1;draw(0);cache.anim_tick--;show(2,2507,0);draw(1);
 closed=1;show(2,2507,0);draw(0);closed=0;draw(0);cache.anim_tick--;
 sw=1;record.angle=0;show(2,2507,0);draw(0);record.angle=8;show(2,2507,0);draw(1);
 camera=1;draw(0);camera=0;indoors=1;draw(0);indoors=0;
 memset(&cache,0,sizeof cache);
 child=(TableItem){.item=0x9003,.parent=0x9503,.x=2,.z=1,.dx=1,.flags=1};
 tile[2]=child.parent;show(3,3143,1);draw(1);assert(last[4][0]==117&&last[4][1]==80&&last[4][2]==53);
 cache.grab_tile=tile+2;cache.grab_step=1;cache.grab_x=2;cache.grab_z=1;cache.grab_dx=1;
 show(3,3143,1);draw(1);assert(last[4][0]==133);
 cache.grab_direction=1;cache.turn_sin=1;cache.turn_pivot_x=2;cache.turn_pivot_z=1;
 show(3,3143,1);draw(1);assert(last[4][0]==85&&last[4][2]==11);
 child.flags=0;show(3,3143,1);draw(0);child.flags=1;show(3,3143,1);draw(1);
 child.item=0;draw(0);
 memset(&cache,0,sizeof cache);show(1,3034,0);show(2,3034,0);draw(2);
 unsigned oldColor=color[4];int varied=0,independent=0;
 for(int i=0;i<96;i++){
  show(1,3034,0);show(2,3034,0);draw(2);
  varied|=oldColor!=color[4];independent|=color[4]!=color[5]&&k2[4]!=k2[5];
  assert((color[4]>>24)>((color[4]>>16)&255)&&k2[4]>0.0002f&&k2[4]<0.00032f);
 }
 assert(varied&&independent);
 live=2|(255<<8);show(1,3034,0);draw(2);
 unsigned flameColor=color[4];cache.anim_tick--;live=3|(255<<8)|(8<<2);draw(2);
 assert(flameColor!=color[4]);live=0;

 draw(0);
 /* Per-instance dSTR brightness drives output even during a switch fade.
  * After FG_DRAW the second import must use the same opaque snapshot. */
 memset(&cache,0,sizeof cache);live=2|(255<<8);show(2,2589,0);draw(1);
 unsigned full=color[4];assert(placed==1);
 live=2;placed=0;furniture_light_import(0,&set,&cache,original);
 assert(!placed&&found==1&&color[4]==full&&!cache.light_replay);
 show(2,2589,0);draw(0);
 live=2|(127<<8);show(2,2589,0);draw(1);assert(color[4]<full);
 show(2,2589,0);draw(1);assert(!placed);
 live=2|(255<<8);show(2,2589,0);draw(1);assert(color[4]==full);
 culled=1;draw(0);culled=0;draw(1); /* off-screen influence */
 ((u8*)pose)[0x409]=0;live=2;show(2,2589,0);draw(0);
 for(int i=0;i<50;i++)show(i,2589,0);
 assert(!cache.light_count);
 /* Non-switchable fire has no OFF model, including during actor streaming. */
 sw=1;record.angle=0;live=0;show(2,3034,0);draw(1);
 ((u8*)pose)[0x409]=1;sw=0;
 memset(&cache,0,sizeof cache);
 for(int frame=0;frame<=32;frame++){
  live=3|(255<<8)|(frame<<2);show(2,3156,0);draw(1);
  assert(placed==(frame%8==0));
  assert(((color[4]>>16)&255)==(frame/8==1?146:frame/8==3?156:116));
 }
 memset(&cache,0,sizeof cache);
 for(int f=0;f<80;f++){
  for(int i=1;i<=50;i++)show(i,3144,0);
  draw(4);assert(!f||!placed);
 }
 /* An expired full bank must not prevent a new area from registering. */
 cache.anim_tick+=61;draw(0);assert(!cache.light_count);
 show(80,3144,0);draw(1);assert(last[4][0]==2576);
 live=0;
 memset(&cache,0,sizeof cache);
 for(int i=1;i<=120;i++)show(i,2888+i%3,0);
 draw(4);assert(color[4]!=color[5]&&color[5]!=color[6]);
 for(int i=4;i<8;i++)idx[0][i]=i+1;
 show(1,3034,0);draw(0);
 puts("PASS light import, restoration, schedule, weather, switches, city camera isolation, table motion, flames, saturation");
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)/'light.c'
    path.write_text(code)
    exe = path.with_suffix('.exe' if os.name=='nt' else '')
    subprocess.run([os.environ.get('CC','clang'),'-std=c11','-O2','-Wno-pointer-to-int-cast',
                    '-Wno-int-to-pointer-cast','-I',str(SOURCE/'include'),str(path),'-o',str(exe)],check=True)
    subprocess.run([exe],check=True)
