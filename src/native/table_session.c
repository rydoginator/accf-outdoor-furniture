/* dNet::NET_PACKET_NONE dispatches to a single blr on vanilla builds.
 * Broadcast small independent pages. Repeating the full set handles late
 * joins and loss without a reliable queue or a second persistent bank. */
#define TABLE_CODE __attribute__((section(".extra"),noinline))
typedef struct {
 unsigned magic,serial;
 TableItem slots[8];
} TablePage;
#define TABLE_MAGIC 0x54424c32u
#define NET_BASE OF_NATIVE(0x800dcf58u)
static TABLE_CODE unsigned table_net_rotation(unsigned item,unsigned x,unsigned z){
 if(!table_occupied(x,z))return 0;
 for(unsigned i=0;i<128;i++){
  TableItem*t=TABLE_NET->layer.slots+i;
  if(t->item&&t->parent==item&&t->x==x&&t->z==z)
   return (item&~3u)|TABLE_NET->rotation[i];
 }
 return 0;
}
static int table_record_valid(const TableItem*t){
 if(!t->item)return 1;
 if(!tagged(t->parent)||t->angle>15||t->dx>1||t->dz>1||
    rotation_index(t->x+t->dx,t->z+t->dz)<0||rotation_index(t->x,t->z)<0)return 0;
 unsigned short*ground=table_ground(t->x,t->z);
 if(!ground||*ground!=t->parent)return 0;
 unsigned char*b=rotation_bitm(t->parent);
 if(!b||(b[0x186]&3)!=1)return 0;
 unsigned size=b[0x179]>>4;
 if((t->dx&&size!=2&&(size!=1||(t->angle&1)))||
    (t->dz&&size!=2&&(size!=1||!(t->angle&1))))return 0;
 if(!tagged(t->item)){
  unsigned short item=t->item;
  return t->angle<4&&!t->flags&&t->song==EMPTY_ITEM&&item<0xff00&&
    BCALL(0x800a658c,int(*)(void*))(&item)>0;
 }
 b=rotation_bitm(t->item);
 if(!b||(b[0x186]&3)!=2||(b[0x179]>>4))return 0;
 if(t->song==EMPTY_ITEM)return !(t->flags&~5u);
 if((b[0x171]!=0x1f&&b[0x171]!=0x20)||!(t->flags>>1)||(t->flags>>1)>75)return 0;
 unsigned short song=t->song;
 return BCALL(0x800a658c,int(*)(void*))(&song)==14&&
   BCALL(0x800c303c,int(*)(void*,void*))(BCALL(0x800c2b34,void*(*)(void))(),&song)+1==(t->flags>>1);
}
TABLE_CODE void table_receive(unsigned sender,const void*data,unsigned length,unsigned dest,unsigned scene){
 if(sender||!data||length!=sizeof(TablePage)||dest!=4||scene||CITY_ACTIVE||
    TABLE_NET->role!=2||bridge_scene()!=0)return;
 TablePage page;COPY(&page,data,sizeof(page)); /* block headers are six bytes */
 unsigned group=page.serial&15;
 if(page.magic!=TABLE_MAGIC||!page.serial||(int)(page.serial-TABLE_NET->sequence[group])<=0)return;
 TABLE_NET->sequence[group]=page.serial;
 for(unsigned i=0;i<8;i++){
  unsigned slot=group*8+i;
  TableItem*in=page.slots+i,*old=TABLE_NET->layer.slots+slot;
  if(!table_record_valid(in))continue;
  if(!in->item){if(old->item){old->item=0;TOP_DIRTY=1;}continue;}
  TABLE_NET->rotation[slot]=in->angle&3;in->angle>>=2;
  if(old->item!=in->item||old->x!=in->x||old->z!=in->z||old->parent!=in->parent||
     old->dx!=in->dx||old->dz!=in->dz)TOP_DIRTY=1;
  else if((old->flags^in->flags)&1){
   NativeInstance*p=bridge_find(1,in->x+in->dx,in->z+in->dz,1);
   if(p&&p->item==in->item&&p->lifecycle==NATIVE_ACTIVE&&p->actor&&!bridge_is_stereo(p))
    bridge_request_switch(p->actor,in->flags&1,0xff,0,0,0);
  }
  COPY(old,in,sizeof(*old));
 }
}
static TABLE_CODE void table_net_tick(void){
 /* All seven revisions share these offsets relative to getMyNo. Verify
  * native entry points before using the stock block builder and dispatch. */
 unsigned net=NET_BASE;
 if(BWORD(net-0x7c,0)!=0x4bfff33c||BWORD(net,0x570)!=0x9421fff0||
    BWORD(net,0x5c0)!=0x9421fff0||BWORD(net,0x630)!=0x9421fff0||
    BWORD(net,0x1a60)!=0x9421fff0)return;
 unsigned role=0;
 if(BCALL(net-0x7c,int(*)(void))()){
  unsigned me=BCALL(net,unsigned(*)(void))();
  if(me<4)role=me?2:1;
 }
 if(role!=TABLE_NET->role){
  ZERO(TABLE_NET,sizeof(*TABLE_NET));TABLE_NET->role=role;TOP_DIRTY=1;
 }
 if(!role||CITY_ACTIVE||bridge_scene()!=0)return;
 BRIDGE->patch_commit=1;
 if(!bridge_patch(net+0x1a5c,72,0x4e800020))return;
 if(role!=1||!town_tops()||(BRIDGE->ticks&3)||BCALL(net-0x78,int(*)(void))())return;
 TablePage page;page.magic=TABLE_MAGIC;page.serial=16+TABLE_NET->serial++;
 COPY(page.slots,town_tops()->slots+(page.serial&15)*8,sizeof(page.slots));
 for(unsigned i=0;i<8;i++){
  TableItem*t=page.slots+i;
  /* Wire angle stores parent in bits 0..1 and child in 2..3. */
  if(t->item)t->angle=((t->angle&3)<<2)|(native_bridge_rotation_get(t->parent,t->x,t->z)&3);
  else ZERO(t,sizeof(*t));
 }
 BCALL(net+0x570,void(*)(void))();
 BCALL(net+0x5c0,void(*)(const void*,unsigned))(&page,sizeof(page));
 BCALL(net+0x630,void(*)(int,int))(0,4);
}
