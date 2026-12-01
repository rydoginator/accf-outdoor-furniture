"""Test the actual compiled-in behavior classifier; not audio playback."""
from _paths import ROOT, SOURCE, QC
from pathlib import Path
import tempfile, subprocess
root=SOURCE
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text('''#include <assert.h>
#include "furniture_handlers.h"
#include "native_behaviors.h"
int main(void){assert(furniture_behavior(0x2d,0)==FBE_INSTRUMENT);assert(furniture_behavior(9,1)==FBE_MUSIC_BOX);assert(furniture_behavior(9,0)==FBE_DEFAULT);assert(furniture_behavior(0x1f,1)==FBE_DEFAULT);assert(furniture_behavior(0x20,0)==FBE_DEFAULT);
assert(native_render_admitted(0x100,12));for(unsigned k=0;k<122;k++)assert(outdoor_display_kind(k)==((k>=3&&k<=8)||(k>=11&&k<=13)||(k>=17&&k<=21)||k==23||k==24||k==31||k==52||k==56||k==57||k==76||k==78));for(unsigned f=0x27;f<=0x2c;f++)assert(native_behavior_admitted(f));assert(native_behavior_admitted(0x19));assert(native_behavior_admitted(0x1a));assert(native_behavior_admitted(0x3c));assert(native_behavior_admitted(0x16));assert(!native_behavior_admitted(0x13));return 0;}''')
 out=Path(d)/'test';subprocess.run([__import__('os').environ.get('CC','cc'),'-I',str(root),str(p),'-o',str(out)],check=True);subprocess.run([str(out)],check=True)
print('PASS: furniture-type dispatch; instrument and music box separate from stereo')
