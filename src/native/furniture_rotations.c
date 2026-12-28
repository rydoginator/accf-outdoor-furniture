#define ACTIVE_ITEMS (CITY_ACTIVE?(unsigned)CITY_ACTIVE->items:BRIDGE->native_items)
/* Canonical native item IDs, dynamically allocated for the town's existing
 * 25 x 16 x 16 save cells. This is independent of the 64 actor reservations. */
typedef struct PlacementPlan {
 struct PlacementPlan*next;unsigned heap,item,x,z,tick;
} PlacementPlan;
/* Save-worker lookups always address the persistent town grid. */
static unsigned town_rotation(unsigned id,unsigned index){
 if(!BRIDGE->native_items)return 0;
 unsigned item=((unsigned short*)BRIDGE->native_items)[index];
 return (item&0xfffc)==(id&0xfffc)?item:0;
}
static int rotation_index(unsigned x,unsigned z){
 if(CITY_ACTIVE)return x<80&&z<80?(int)(z*80+x):-1;
 /* Map world tiles to the save's 25-acre grid, not the indoor wrapped map. */
 if(x<16||x>=96||z<16||z>=96)return -1;
 return ((z-16)>>4)*1280+((x-16)>>4)*256+((z-16)&15)*16+((x-16)&15);
}
/* The foreground marker is separate from the native rotation ID. */
static unsigned char *rotation_bitm(unsigned item){
 if(item<0x9000||item>0xcfff)return 0;
 unsigned short plain=item&0xfffc;
 void*bank=BCALL(0x800c24cc,void*(*)(void))();if(!bank)return 0;
 unsigned char*b=BCALL(0x800c27e0,void*(*)(void*,unsigned short*))(bank,&plain);
 return b&&outdoor_display_kind(b[0x166])?b:0;
}
/* Native d_str_managerNP has two independent foreground clear paths:
 * STR_COL/STR_ENT and STR_DEL (no planting). Only the latter reaches the
 * setter directly before incrementing the tile loop. Do not change the
 * collision/entrance path or ordinary item deletion. */
unsigned native_bridge_protect_structure(unsigned field,const unsigned short*value,unsigned x,unsigned z,unsigned layer,unsigned caller){
 int index=rotation_index(x,z);
 if(layer||index<0||!field||field!=BCALL(0x80190c44,unsigned(*)(unsigned))(0)||!value||*value!=0xfff1)return 0;
 /* Verify the actual linked REL, not a cached text address. */
 unsigned base=0;
 for(unsigned p=BWORD(0x800030c8,0),i=0;p>=0x80004000&&p<0x81800000&&i<256;p=BWORD(p,4),++i){
  if(BWORD(p,0)!=123)continue;
  unsigned sections=BWORD(p,0x10),text=BWORD(sections,8)&~3u,size=BWORD(sections,12);
  if(size>=32&&caller>=text+24&&caller-text<=size-8){base=text;break;}
 }
 if(!base)return 0;
 /* Both native clear branches share a getAttr call in the preceding loop.
  * Resolve it using the original bit tests (STR_COL, STR_ENT), so regional
  * register allocation/branch displacements do not matter. */
 unsigned attrfn=0;
 for(unsigned a=caller-16;a>=base&&caller-a<=0x200;a-=4){
  unsigned op=BWORD(a,0);
  if((op&0xfc000003u)!=0x48000001u||BWORD(a,4)!=0x546007ffu||
     (BWORD(a,8)&0xffff0003u)!=0x40820000u||BWORD(a,12)!=0x5460077bu)continue;
  attrfn=a+((int)((op&0x03fffffcu)<<6)>>6);break;
 }
 unsigned attrs=BWORD(field,0x24);
 if(!attrs||attrfn<0x80004000u||attrfn>=0x80766000u||
    (BCALL(attrfn,unsigned(*)(unsigned,int,int))(attrs,x,z)&7)!=2)return 0;
 /* Only STR_DEL/STR_INS ground qualifies. Native collision and entrances
  * retain their usual cleanup path, as do ordinary dropped items. */
 unsigned short*tile=BCALL(0x8008c850,unsigned short*(*)(unsigned,unsigned,unsigned,unsigned))(field,x,z,0);
 if(!tile)return 0;
 unsigned item=*tile;
 if((item&3)==3&&rotation_bitm(item))return 1;
 /* Recover a previously erased marker, never overwrite another item. */
 if(item!=0xfff1||!ACTIVE_ITEMS)return 0;
 item=((unsigned short*)ACTIVE_ITEMS)[index];
 if(!rotation_bitm(item))return 0;
 unsigned short tag=(item&0xfffc)|3;
 return BCALL(0x8008c970,int(*)(unsigned,const unsigned short*,int,int,int))(field,&tag,x,z,0);
}
/* A missing foreground marker is not a free tile. Reserve the entire saved
 * footprint until the building cleanup can restore it. Live markers are
 * handled by the usual footprint checks (including moves of the same item). */
static unsigned bridge_rotation_cell_free(unsigned x,unsigned z){
 if(!ACTIVE_ITEMS||rotation_index(x,z)<0)return 1;
 unsigned field=0;
 for(unsigned dz=0;dz<2;dz++)for(unsigned dx=0;dx<2;dx++){
  int index=rotation_index(x-dx,z-dz);if(index<0)continue;
  unsigned item=((unsigned short*)ACTIVE_ITEMS)[index];if(!item)continue;
  if(!field)field=BCALL(0x80190c44,unsigned(*)(unsigned))(CITY_ACTIVE?0:1);
  if(!field)return 0;
  unsigned short*tile=BCALL(0x8008c850,unsigned short*(*)(unsigned,unsigned,unsigned,unsigned))(field,x-dx,z-dz,0);
  if(tile&&*tile==((item&0xfffc)|3))continue;
  unsigned char*b=rotation_bitm(item);if(!b)continue;
  unsigned size=b[0x179]>>4;
  if(dx<1+(size==2||(size==1&&!(item&1)))&&dz<1+(size==2||(size==1&&(item&1))))return 0;
 }
 return 1;
}
static int bridge_rotation_allocate(void){
 if(BRIDGE->native_items)return 1;
 unsigned heap=BWORD(0x8074e888,0);if(!heap)return 0;
 unsigned bytes=CELLS*2+sizeof(TableLayer),total=BCALL(0x80440230,unsigned(*)(unsigned))(heap);
 unsigned largest=BCALL(0x80440238,unsigned(*)(unsigned,int))(heap,32);
 if(!furniture_memory_safe(total,largest,bytes+64))return 0;
 unsigned buffer=BCALL(0x804401a8,unsigned(*)(unsigned,unsigned,int))(heap,bytes,32);if(!buffer)return 0;
 BCALL(0x8000443c,void*(*)(void*,int,unsigned))((void*)buffer,0,bytes);
 BWORD(0x8080c124u,0)=1;BRIDGE->native_items=buffer;BRIDGE->native_item_heap=heap;return 1;
}
unsigned native_bridge_rotation_get(unsigned item,unsigned x,unsigned z){
 if(!CITY_ACTIVE&&TABLE_NET->role==2)return table_net_rotation(item,x,z);
 int index=rotation_index(x,z);if(index<0||!ACTIVE_ITEMS)return 0;
 unsigned stored=((unsigned short*)ACTIVE_ITEMS)[index];
 return stored&&(stored&0xfffc)==(item&0xfffc)?stored:0;
}
unsigned native_bridge_rotation_tile(unsigned tile,unsigned fallback){
 if(!tile||(!ACTIVE_ITEMS&&TABLE_NET->role!=2))return fallback;
 unsigned field=BCALL(0x80190c44,unsigned(*)(unsigned))(CITY_ACTIVE?0:1);if(!field)return fallback;
 unsigned blocks=BWORD(field,4),width=BWORD(field,8),height=BWORD(field,12);
 if(!blocks||!width||!height||width>32||height>32)return fallback;
 if(!((blocks>=0x80004000&&blocks<0x81800000)||(blocks>=0x90000000&&blocks<0x94000000)))return fallback;
 /* dFdBase_c::mBlocks points to dFdBlock_c records; each mItems array stores
  * 256 item IDs. Reconstruct the acre index while keeping town coordinates. */
 for(unsigned bz=0;bz<height;bz++)for(unsigned bx=0;bx<width;bx++){
  unsigned items=BWORD(blocks+(bx+bz*width)*0x24,4);
  if(items&&tile>=items&&tile-items<512&&!((tile-items)&1)){
   unsigned cell=(tile-items)/2;
   int index=rotation_index(bx*16+cell%16,bz*16+cell/16);
   if(index<0)return fallback;
   if(!CITY_ACTIVE&&TABLE_NET->role==2)return table_net_rotation(BHALF(tile,0),bx*16+cell%16,bz*16+cell/16)&3;
   unsigned item=((unsigned short*)ACTIVE_ITEMS)[index];
   return item&&(item&0xfffc)==(BHALF(tile,0)&0xfffc)?item&3:fallback;
  }
 }
 return fallback;
}
unsigned native_bridge_rotation_plan(unsigned item,unsigned x,unsigned z){
 /* Stage a new rotation until the vanilla placement task actually commits. */
 if(rotation_index(x,z)<0||!bridge_rotation_allocate())return 0;
 transfer_sound_install();
 PlacementPlan*p=(PlacementPlan*)BRIDGE->placement_plans;
 for(;p;p=p->next)if(p->x==x&&p->z==z){p->item=item;p->tick=BRIDGE->ticks;return 1;}
 unsigned heap=BRIDGE->native_item_heap,total=BCALL(0x80440230,unsigned(*)(unsigned))(heap);
 unsigned largest=BCALL(0x80440238,unsigned(*)(unsigned,int))(heap,32);
 if(!furniture_memory_safe(total,largest,sizeof(*p)+64))return 0;
 p=BCALL(0x804401a8,void*(*)(unsigned,unsigned,int))(heap,sizeof(*p),32);if(!p)return 0;
 p->heap=heap;p->item=item;p->x=x;p->z=z;p->tick=BRIDGE->ticks;
 p->next=(PlacementPlan*)BRIDGE->placement_plans;BRIDGE->placement_plans=(unsigned)p;return 1;
}
static unsigned bridge_take_plan(unsigned item,unsigned x,unsigned z){
 PlacementPlan**link=(PlacementPlan**)&BRIDGE->placement_plans;
 while(*link){PlacementPlan*p=*link;
  if(p->x==x&&p->z==z&&(p->item&0xfffc)==(item&0xfffc)){
   unsigned result=p->item;
   *link=p->next;BCALL(0x80440220,void(*)(unsigned,void*))(p->heap,p);return result;
  }link=&p->next;
 }
 return 0;
}
static void bridge_rotation_commit(unsigned item,unsigned x,unsigned z){
 unsigned planned=bridge_take_plan(item,x,z);
 int index=rotation_index(x,z);
 if(planned&&index>=0&&ACTIVE_ITEMS)((unsigned short*)ACTIVE_ITEMS)[index]=planned;
}
static void bridge_rotation_remove(unsigned item,unsigned x,unsigned z){
 int index=rotation_index(x,z);
 if(index>=0&&native_bridge_rotation_get(item,x,z))((unsigned short*)ACTIVE_ITEMS)[index]=0;
}
static int moved_entry(unsigned item,unsigned x,unsigned z){
 LastMove*m=LAST_MOVE;
 return m->item==item&&m->x==x&&m->z==z&&BRIDGE->ticks-m->tick<=1&&
        !native_bridge_rotation_get(item,x,z)&&native_bridge_rotation_get(item,m->nx,m->nz);
}
static void bridge_rotation_move(unsigned x,unsigned z,unsigned nx,unsigned nz,unsigned rotation){
 /* Move the canonical ID with its anchor when native push/pull commits. */
 int from=rotation_index(x,z),to=rotation_index(nx,nz);if(from<0||to<0||!ACTIVE_ITEMS)return;
 unsigned short*items=(unsigned short*)ACTIVE_ITEMS;unsigned item=items[from];
 if(item){
  if(from!=to){
   LastMove*m=LAST_MOVE;m->tick=BRIDGE->ticks;m->item=item|3;
   m->x=x;m->z=z;m->nx=nx;m->nz=nz;
  }
  table_move(x,z,nx,nz,item,rotation);items[from]=0;items[to]=(item&0xfffc)|(rotation&3);
 }
}
static void bridge_rotation_tick(void){
 PlacementPlan**link=(PlacementPlan**)&BRIDGE->placement_plans;
 while(*link){PlacementPlan*p=*link;
  if(bridge_scene()!=0||BRIDGE->ticks-p->tick>300){*link=p->next;BCALL(0x80440220,void(*)(unsigned,void*))(p->heap,p);}
  else link=&p->next;
 }
}
static void bridge_rotation_clear(void){
 while(BRIDGE->placement_plans){PlacementPlan*p=(PlacementPlan*)BRIDGE->placement_plans;
  BRIDGE->placement_plans=(unsigned)p->next;BCALL(0x80440220,void(*)(unsigned,void*))(p->heap,p);}
 if(BRIDGE->native_items)BCALL(0x80440220,void(*)(unsigned,unsigned))(BRIDGE->native_item_heap,BRIDGE->native_items);
 BRIDGE->native_items=BRIDGE->native_item_heap=BRIDGE->native_item_land=0;
}
static TableLayer *town_tops(void){
 return BRIDGE->native_items?(TableLayer*)(BRIDGE->native_items+CELLS*2):0;
}
static int bridge_rotation_restore(const Bank*bank,const TableLayer*tops){
 if(!bridge_rotation_allocate())return 0;
 unsigned short*items=(unsigned short*)BRIDGE->native_items;
 for(unsigned i=0;i<CELLS;i++)items[i]=bank_native_item(bank,i);
 COPY(town_tops(),tops,sizeof(*tops));
 for(unsigned i=0;i<128;i++){
  TableItem*t=town_tops()->slots+i;t->angle=tagged(t->item)?t->angle&3:0;
 }
 BWORD(0x8080c124u,0)=1;
 BRIDGE->native_item_land=bank->land;return 1;
}
