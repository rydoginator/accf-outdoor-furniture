"""Run the actual save reader and migration transaction with a mock NAND."""
from _paths import SOURCE
from pathlib import Path
import os
import subprocess
import tempfile

source = (SOURCE / "save/sidecar.c").read_text()
def function(start, end):
    a = source.index(start)
    return source[a:source.index(end, a)]

program = r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "sidecar_layout.h"
#define OK 1
#define MISSING 4
#define ERROR 6
#define ZERO(p,n) memset(p,0,n)
#define RAW() town
#define CALL(addr,type) remove_legacy
static unsigned char town[EXTRA] __attribute__((aligned(32)));
static Book disk,old_file,work;
static unsigned bytes,old_bytes,writes,fail_write,fail_readback;
static const char *path="fg_furn.dat";
static unsigned crc(const void *data,unsigned size){
    const unsigned char *p=data;
    unsigned c=~0u;
    while(size--){
        c^=*p++;
        for(int j=0;j<8;j++)c=(c>>1)^((0u-(c&1))&0xedb88320u);
    }
    return ~c;
}
static void legacy_name(unsigned *buf){strcpy((char*)buf,"fg_furniture.dat");}
static int probe_legacy(const char *name){return old_bytes?OK:MISSING;}
static void remove_legacy(const char *name){old_bytes=0;}
static int NREAD(const char *name,unsigned off,void *dest,unsigned n){
    int old=strcmp(name,path)!=0;
    unsigned len=old?old_bytes:bytes;
    if(!len)return MISSING;
    if(off+n>len||(!old&&writes&&fail_readback))return ERROR;
    assert(!(off%32)&&!(n%32));
    memcpy(dest,(unsigned char*)(old?&old_file:&disk)+off,n);
    return OK;
}
static int store_book(const char *name,Book*b){
    if(fail_write)return ERROR;
    assert(b->version==3);
    b->header_crc=crc(b,28);
    disk=*b;bytes=sizeof(disk);writes++;
    return OK;
}
"""
program += function('static int tagged(', 'static int furniture_kind')
program += function('static int read_book(', '/* Probe the old')
program += function('static void init_book(', '/* Called by both')
program += function('static int prepare_book(', 'static int extract(')
program += r"""
int main(void){
    assert(sizeof(Book)==31840 && sizeof(Bank)==14368);
    init_book(&disk);bytes=28768;disk.active=1;
    disk.bank[0].land=123;disk.bank[0].town_crc=456;
    disk.bank[0].items[0]=0xb57f;
    disk.bank[0].states[0]=(SideState){0xb57f,16,16,9,0x94c8,7};
    disk.bank[1].reserved[0]=FGFD_ROTATION_IDS;
    disk.bank[1].items[23]=0x9302;
    disk.body_crc=crc(disk.bank,sizeof(disk.bank));disk.header_crc=crc(&disk,28);
    Book original=disk;
    fail_write=1;
    assert(prepare_book(path,&work)==ERROR&&!memcmp(&original,&disk,sizeof(disk)));
    fail_write=0;bytes--;
    assert(prepare_book(path,&work)==ERROR&&!writes);
    bytes++;disk.bank[0].items[1]^=1;
    assert(prepare_book(path,&work)==ERROR&&!writes);
    disk=original;disk.header_crc++;
    assert(prepare_book(path,&work)==ERROR&&!writes);
    disk=original;assert(prepare_book(path,&work)==OK&&writes==1);
    assert(work.version==3&&work.active==1&&bytes==31840);
    assert(!memcmp(work.bank,original.bank,sizeof(work.bank)));
    assert(select_bank(&work,123,456)==0);
    assert(bank_native_item(&work.bank[0],0)==0xb57d);
    assert(bank_native_item(&work.bank[1],23)==0x9302);
    assert(!memcmp(work.tops,original.tops,sizeof(work.tops)));
    disk.tops[1].slots[0].item=0x9403;
    disk.body_crc=crc(disk.bank,sizeof(disk)-32);disk.header_crc=crc(&disk,28);
    assert(prepare_book(path,&work)==OK&&writes==1&&work.tops[1].slots[0].item==0x9403);
    disk.tops[1].slots[0].item++;
    assert(prepare_book(path,&work)==ERROR&&writes==1);
    bytes=writes=0;old_bytes=1568;init_book(&old_file);
    old_file.version=1;old_file.active=STATE_BYTES;old_file.header_crc=0;
    memcpy(old_file.bank,original.bank[0].states,STATE_BYTES);
    old_file.body_crc=crc(old_file.bank,STATE_BYTES);
    unsigned short *items=(unsigned short*)(town+ITEMS);
    items[0]=0xb57f;items[1]=0x9303;items[2]=0x9100;items[CELLS]=2;
    assert(prepare_book(path,&work)==ERROR&&old_bytes&&!writes);
    *(unsigned*)(town+CHECKSUM)=crc(town+CHECKSUM+4,EXTRA-CHECKSUM-4);
    old_file.body_crc++;
    assert(prepare_book(path,&work)==ERROR&&old_bytes&&!writes);
    old_file.body_crc--;fail_readback=1;
    assert(prepare_book(path,&work)==ERROR&&old_bytes);
    fail_readback=bytes=writes=0;
    assert(prepare_book(path,&work)==OK&&!old_bytes&&writes==1);
    assert(work.bank[0].items[0]==0xb57f&&!work.bank[0].items[1]&&!work.bank[0].items[2]);
    assert(bank_native_item(work.bank,0)==0xb57d&&work.bank[0].states[0].song==0x94c8);
    assert(work.bank[0].town_crc==*(unsigned*)(town+CHECKSUM));
    assert(read_book(path,&work)==OK);
    bytes=writes=0;
    assert(prepare_book(path,&work)==OK&&bytes==31840&&writes==1);
    puts("PASS v1/v2 migration, v3 reload, both banks, buried items, failed writes, truncation and CRC errors");
}
"""
with tempfile.TemporaryDirectory() as tmp:
    src = Path(tmp)/"migration.c"
    src.write_text(program)
    exe = src.with_suffix(".exe" if os.name=="nt" else "")
    subprocess.run([os.environ.get("CC","clang"),"-std=c11","-I",str(SOURCE/"include"),str(src),"-o",str(exe)],check=True)
    subprocess.run([exe],check=True)
