from _paths import ROOT, SOURCE, QC
from pathlib import Path
import subprocess,tempfile
s=(SOURCE / 'model.c').read_text()
helper=s[s.index('static void turn_plan('):s.index('static int can_rotate_grab(')]
code='''#include <assert.h>
#include <stdio.h>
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
 puts("PASS: rectangular held-tile pivot and square anchor across directions");
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'t.c';p.write_text(code);subprocess.run([__import__('os').environ.get('CC','cc'),str(p),'-o',d+'/t'],check=True);subprocess.run([d+'/t'],check=True)
