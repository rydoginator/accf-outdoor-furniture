"""Host-only test of crossfade curve, not native playback."""
from _paths import ROOT, SOURCE, QC
from pathlib import Path
import subprocess,tempfile
s=(SOURCE / 'model.c').read_text()
helper=s[s.index('static float music_weight'):s.index('#define BGM_HANDLE')]
program='''#include <assert.h>
#include <stdio.h>
static float frame_float(unsigned n){return (float)n;}
'''+helper+'''int main(void){
assert(music_weight(0)==1);assert(music_weight(4096)==1);
assert(music_weight(36864)==0);assert(music_weight(40000)==0);
float last=1;
for(int d=0;d<=256;d++){float v=music_weight(d*d);assert(v>=0&&v<=1&&v<=last);last=v;}
puts("PASS: crossfade endpoints, monotonic distance gain and bounds");return 0;}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(program);out=Path(d)/'test';subprocess.run([__import__('os').environ.get('CC','cc'),'-O2',str(p),'-o',str(out)],check=True);subprocess.run([str(out)],check=True)
