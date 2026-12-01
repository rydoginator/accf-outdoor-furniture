"""Check actor reservations independently from durable placements and model IDs."""
from _paths import ROOT, SOURCE, QC
import os
from pathlib import Path
import subprocess
import tempfile
PROGRAM=r'''
#include <assert.h>
#include <stdio.h>
#include "native_instances.h"
int main(void) {
 NativeRegistry registry={0};
 NativeInstance logical[130]={0};
 for(unsigned i=0;i<130;++i) {
  NativeInstance *p=&logical[i];
  p->identity=i+1;p->field=1;p->item=0xb9d7;
  p->x=16+(i%65);p->z=16+(i/65)*16;p->width=p->depth=1;
  p->next=registry.instances;registry.instances=p;
 }
 for(unsigned i=0;i<130;++i) {
  assert(native_find(&registry,1,logical[i].x,logical[i].z,0)==&logical[i]);
  assert(native_reserve(&registry,&logical[i])==(i<64));
 }
 assert(registry.reserved==64&&registry.peak==64);
 for(unsigned repeat=0;repeat<10;++repeat) assert(native_reserve(&registry,&logical[0]));
 assert(registry.reserved==64);
 unsigned generation=logical[0].generation;
 assert(native_publish(&registry,&logical[0],generation,0x81234560,123));
 assert(native_publish(&registry,&logical[0],generation,0x81234560,123));
 assert(!native_publish(&registry,&logical[1],logical[1].generation,0x81234560,123));
 logical[0].lifecycle=NATIVE_DELETING;
 assert(!native_reserve(&registry,&logical[64]));
 assert(native_retired(&registry,&logical[0],generation));
 assert(!native_retired(&registry,&logical[0],generation));
 assert(native_reserve(&registry,&logical[64]));
 assert(registry.reserved==64);
 assert(!native_publish(&registry,&logical[64],generation,0x81234560,124));
 assert(!native_retired(&registry,&logical[64],generation));
 assert(registry.reserved==64);
 for(unsigned i=1;i<=64;++i) assert(native_retired(&registry,&logical[i],logical[i].generation));
 assert(registry.reserved==0);
 logical[0].width=2;logical[0].depth=2;
 assert(native_at(&registry,1,logical[0].x+1,logical[0].z+1,0)==&logical[0]);
 assert(!native_at(&registry,2,logical[0].x,logical[0].z,0));
 assert(!native_at(&registry,1,logical[0].x,logical[0].z,1));
 NativeInstance near={0},far={0};near.x=31;near.z=31;far.x=20;far.z=20;
 assert(native_priority(&near,4,0,100)<native_priority(&far,100000,0,100));
 far.lifecycle=NATIVE_ACTIVE;
 assert(native_priority(&near,4,0,100)<native_priority(&far,100000,0,100));
 assert(native_priority(&far,100000,1,100)<native_priority(&near,0,0,100));
 near.last_seen=80;assert(native_recently_visible(&near,100));assert(!native_recently_visible(&near,111));
 near.pinned=1;assert(native_recently_visible(&near,1000));assert(native_priority(&near,0,0,100)==0);
 far.requested_until=120;assert(native_priority(&far,0,0,100)==0);assert(native_priority(&far,0,0,121)>0);
 puts("PASS: 130 logical instances, 64 reservations, repeated admission, duplicate actor rejection, deleting capacity, rollback, stale generations, full-world and layered footprint lookup");
}'''
with tempfile.TemporaryDirectory() as directory:
    source=Path(directory)/'registry.c';source.write_text(PROGRAM)
    output=Path(directory)/'registry'
    subprocess.run([os.environ.get('CC','cc'),'-std=c11','-O2','-I',str(SOURCE),str(source),'-o',str(output)],check=True)
    subprocess.run([str(output)],check=True)

