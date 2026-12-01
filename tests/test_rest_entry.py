from _paths import ROOT, SOURCE, QC
from pathlib import Path
import tempfile,subprocess
s=(SOURCE / 'model.c').read_text()
a=s.index('static int rest_entry_plan(');b=s.index('static int rest_native_ready(',a)
code='#include <assert.h>\ntypedef unsigned short u16;\nstatic float frame_float(unsigned n){return (float)n;}\n'+s[a:b]+'''
int main(void){
 for(int a=0;a<4;a++)for(int q=0;q<4;q++){
 int in,out;u16 yaw;int rel=(q-a+4)&3;
 assert(rest_entry_plan(0x0d,q,a,1,&in,&out,&yaw)==(rel==2));
 assert(rest_entry_plan(0x10,q,a,1,&in,&out,&yaw)==(rel!=0));
 if(rel!=0){assert(yaw==(a<<14));assert(in==(rel==1?0x2f:rel==3?0x30:0x2e));}
 assert(rest_entry_plan(0x13,q,a,2,&in,&out,&yaw)==((rel&1)==0));
 if(!(rel&1)){assert(yaw==(((a+1)&3)<<14));assert(in==(rel==2?0x35:0x36));}
 }
 for(int a=0;a<4;a++){
 int w=(a&1)?1:2,h=(a&1)?2:1,yaw=(a+1)&3;
 for(int x=10;x<10+w;x++)for(int z=20;z<20+h;z++){
 int xx=x,zz=z;
 int expected=(a==0?x==11:a==1?z==20:a==2?x==10:z==21);
 assert(rest_head_tile(10,20,w,h,yaw,&xx,&zz)==expected);
 }
 }
 for(int yaw=0;yaw<4;yaw++){float x=100,z=100;bed_head_offset(yaw,12,&x,&z);assert(x==100+(yaw==1?12:yaw==3?-12:0));assert(z==100+(yaw==0?12:yaw==2?-12:0));}
 /* Native indoor hammock: model matrix base (208,368), local +16 X.
  * Root (224,368), target (224,400), entry yaw 0x8000, side 2. */
 float rx,rz;bed_rest_origin(6,11,2,1,1,7,11,&rx,&rz);
 assert(rx==224 && rz==368);
 /* Same footprint outdoors. Both directions enter one native origin. */
 bed_rest_origin(60,73,2,1,1,61,73,&rx,&rz);assert(rx==1952 && rz==2352);
 for(int a=0;a<4;a++)for(int size=1;size<=2;size++){
  int w=size==2?2:(a&1?1:2),h=size==2?2:(a&1?2:1),yaw=(a+1)&3;
  for(int sx=10;sx<10+w;sx++)for(int sz=20;sz<20+h;sz++){
   bed_rest_origin(10,20,w,h,yaw,sx,sz,&rx,&rz);
   assert(rx==(yaw&1?10*32+w*16:sx*32+16));
   assert(rz==(yaw&1?sz*32+16:20*32+h*16));
  }
 }
 return 0;
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(code);exe=Path(d)/'test';subprocess.run([__import__('os').environ.get('CC','cc'),str(p),'-o',str(exe)],check=True);subprocess.run([str(exe)],check=True)
print('PASS: chair entry regression, bed origins from indoor snapshot, single/double beds and all four rotations')
