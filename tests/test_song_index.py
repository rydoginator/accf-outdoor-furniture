from _paths import ROOT, SOURCE, QC
from pathlib import Path
import subprocess,tempfile
s=(SOURCE / 'model.c').read_text()
helpers=s[s.index('static unsigned song_state_index'):s.index('static void music_volume')]
program='#include <assert.h>\n#include <stdio.h>\n'+helpers+'''int main(void){
assert(song_state_index(-1)==0);assert(song_state_index(75)==0);assert(song_sound_id(0)==0);
assert(song_state_index(0)==1);assert(song_sound_id(song_state_index(0))==6598);
assert(song_sound_id(song_state_index(1))==6599);
assert(song_sound_id(song_state_index(74))==6672);
for(int i=0;i<75;i++)assert(song_sound_id(song_state_index(i))==6598+i);
puts("PASS: all 75 zero-based catalog indices map to sequence IDs, stopped and invalid values excluded");}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(program);out=Path(d)/'test';subprocess.run([__import__('os').environ.get('CC','cc'),'-O2',str(p),'-o',str(out)],check=True);subprocess.run([str(out)],check=True)
