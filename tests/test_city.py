"""Exercise the city save and transaction paths with an in-memory NAND file."""
import os
from pathlib import Path
import subprocess
import tempfile
from _paths import SOURCE

src = (SOURCE / "save/city.c").read_text()
side = (SOURCE / "save/sidecar.c").read_text()
code = r"""
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "sidecar_layout.h"
#define OK 1
#define ERROR 6
#define MISSING 4
#define COPY memcpy
#define ZERO(p,n) memset(p,0,n)
#define RAW() ((unsigned char*)0)
static Bank *CITY_ACTIVE,*CITY_LIVE;
static unsigned CITY_SELECTED,bytes,fail_write;
static Book disk,work;
static unsigned crc(const void*data,unsigned n){
 const unsigned char*p=data;unsigned c=~0u;
 while(n--){c^=*p++;for(int j=0;j<8;j++)c=(c>>1)^((0u-(c&1))&0xedb88320u);}
 return ~c;
}
static int NREAD(const char*path,unsigned offset,void*dest,unsigned n){
 if(!bytes)return MISSING;
 if(offset+n>bytes)return ERROR;
 memcpy(dest,((char*)&disk)+offset,n);return OK;
}
static int store_book(const char*path,Book*b){
 if(fail_write)return ERROR;
 b->header_crc=crc(b,28);disk=*b;bytes=sizeof(disk);return OK;
}
static void *allocate(unsigned heap,unsigned size,int align){return calloc(1,size);}
static void release(unsigned heap,void*p){free(p);}
#define CALL(a,t) ((t)((a)==0x804401a8?(void*)allocate:(void*)release))
static void name(unsigned path[5]){memset(path,0,20);}
static int city_install(void){return 1;}
"""
code += side[side.index('static int tagged('):side.index('static int furniture_kind')]
code += side[side.index('static int read_book('):side.index('/* Probe the old')]
code += side[side.index('static void init_book('):side.index('/* Called by both')]
code += src[src.index('#define CITY_LAYOUT'):].replace('*(unsigned*)0x8074e888','1')
code += r"""
int main(void){
 city_load(&work,123,444);
 assert(CITY_LIVE&&!CITY_SELECTED&&!city_needs_save(123));city_reset();
 init_book(&disk);bytes=32+sizeof(disk.bank);
 disk.bank[0].land=123;disk.bank[0].town_crc=444;
 disk.bank[0].reserved[1]=CITY_LAYOUT;disk.bank[0].items[651]=0x9002;
 disk.bank[0].states[0]=(SideState){0x9003,11,8,2,EMPTY_ITEM,0};
 disk.body_crc=crc(disk.bank,sizeof(disk.bank));disk.header_crc=crc(&disk,28);
 city_load(&work,123,444);
 assert(CITY_SELECTED==1&&CITY_LIVE->items[651]==0x9002&&!city_tops()->slots[0].item);
 TableItem tv={0x9103,0x9003,11,8,0,0,3,4,EMPTY_ITEM};
 TableItem stereo={0x9203,0x9003,11,8,1,0,1,12,0x94c8};
 city_tops()->slots[0]=tv;city_tops()->slots[1]=stereo;
 Book original=disk;fail_write=1;
 assert(city_stage(&work,123,555)==ERROR&&!memcmp(&disk,&original,sizeof(disk)));
 fail_write=0;assert(city_stage(&work,123,555)==OK);
 assert(disk.version==3&&disk.active==0&&!memcmp(&disk.bank[0],&original.bank[0],sizeof(Bank)));
 assert(!disk.tops[0].slots[0].item&&disk.tops[1].slots[0].flags==4);
 city_reset();city_load(&work,123,444);assert(!city_tops()->slots[0].item);
 city_reset();city_load(&work,123,555);assert(CITY_SELECTED==2);
 assert(!memcmp(city_tops()->slots,&tv,sizeof(tv)));
 assert(!memcmp(city_tops()->slots+1,&stereo,sizeof(stereo)));
 assert(city_publish(&work,123,555)==OK&&disk.active==1);
 city_tops()->slots[0].item=0;
 assert(city_stage(&work,123,666)==OK&&city_publish(&work,123,666)==OK);
 city_reset();city_load(&work,123,666);
 assert(!city_tops()->slots[0].item&&city_tops()->slots[1].song==0x94c8);
 city_reset();disk.tops[0].slots[1].angle^=1;city_load(&work,123,666);assert(!CITY_LIVE);
 puts("PASS city v2 migration, staged recovery, both layers, removal, TV, stereo, CRC failure");
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "city.c"
    path.write_text(code)
    exe = path.with_suffix(".exe" if os.name == "nt" else "")
    subprocess.run([os.environ.get("CC","clang"), "-std=c11", "-I", str(SOURCE/"include"),
                    str(path), "-o", str(exe)],check=True)
    subprocess.run([exe],check=True)
