/* REL IDs, section sizes and fields used by the original menu modules.
 * Run after the first native answer, including fish/insect Show off/Release:
 * these never call the town's Drop branch. Keep every vanilla answer. */
static u32 display_module(u32 id,u32 text_size){
 for(u32 m=WORD(0x800030c8,0),n=0;mem(m)&&n<256;m=WORD(m,4),++n){
  if(WORD(m,0)==id){u32 st=WORD(m,0x10);if(mem(st)&&WORD(st,12)==text_size && of_rel_layout(id,WORD(st,8)&~3u,text_size))return WORD(st,8)&~3u;}
 }
 return 0;
}
static void display_flush(u32 address){__asm__ volatile("dcbst 0,%0; sync; icbi 0,%0; sync; isync"::"r"(address):"memory");}
static int design_place_hook(u32 base){
 u32 entry=base+0x2544,target=0x80810000u+WORD(0x80810000u,64);
 u32 replacement=0x48000000u|((target-entry)&0x03fffffcu);
 if(WORD(entry,0)==replacement)return 1;
 if(WORD(entry,0)!=0x9421ffe0u)return 0;
 u32 stub=0x80810000u+WORD(0x80810000u,68);
 WORD(stub,4)=0x48000000u|((entry+4-stub-4)&0x03fffffcu);display_flush(stub+4);
 WORD(entry,0)=replacement;display_flush(entry);return 1;
}
static u32 rel_native_import(u32 base,u32 off);
void native_place_menu(void*select,u32 answer,u32 caller){
 if(!town())return;
 u32 base=display_module(150,0x563c);unsigned count=WORD(select,0x930);
 int design=0;u32 add_quit=0;
 /* The plaza suppresses Drop. An ordinary piece may have only Quit. */
 if(CITY_BANK && base && caller>=base+24 && caller<base+0x563c &&
    answer==0 && count==1 && WORD(caller-20,0)==0x38800002u &&
    WORD(caller-16,0)==0x38a00000u && WORD(caller-8,0)==0x38e00000u){
  add_quit=rel_native_import(caller-4,0);
  if(!add_quit)return;
  count=0;
 }
 if(add_quit||(base&&caller>=base+0x3f10&&caller<base+0x42e8)){
  if(!add_quit&&(count!=1||(answer!=2&&answer!=8&&answer!=13&&answer!=32)))return;
  u16*item=(u16*)((u8*)select+0x13e0);
  if(*item<0x9000||*item>0xcfff||(*item&3)||!outdoor_display_kind(FN(0x800a658c,int(*)(void*))(item)))return;
 }else{
  base=display_module(134,0x3bac);
  if(!base||caller<base+0x28fc||caller>=base+0x2a3c||answer!=7||count!=2||!design_place_hook(base))return;
  design=1;
 }
 if(CITY_BANK&&!FN(native_export(60),int(*)(void))())return;
 u8*slot=(u8*)select+0x2f0+count*0x140;
 /* Stack-built UTF-16 text avoids absolute data references in the payload. */
 volatile u32 text[8];text[0]=0x0050006c;text[1]=0x00610063;text[2]=0x00650020;text[3]=0x006f006e;
 text[4]=0x00200067;text[5]=0x0072006f;text[6]=0x0075006e;text[7]=0x00640000;
#ifdef OF_KOREAN_WORD
 if(!FN(0x801590f0,int(*)(void*,const u16*,int,u16,int))(slot+0x48,(const u16*)text,0,0,0))return;
#else
 if(!FN(0x801590f0,int(*)(void*,const u16*,int))(slot+0x48,(const u16*)text,0))return;
#endif
 *(u16*)(slot+8)=design?5:0x23;slot[10]=0;WORD(slot,0x138)=0;slot[0x13c]=0;
 /* Reissue native Quit in slot 1. Each slot owns its own text box
  * and word buffer. Never move either pointer between slots. */
 if(add_quit){FN(add_quit,void(*)(void*,int,int,int,int))(select,2,0,0,0);return;}
 if(design)WORD(select,0x960)|=1u<<count;
 WORD(select,0x930)=count+1;
}
void native_design_place(void*menu,int kind){
 u32 base=display_module(134,0x3bac);if(!base)return;
 if(!town()){FN(0x80810000u+WORD(0x80810000u,68),void(*)(void*,int))(menu,kind);return;}
 if(!FN(0x80168fa4,int(*)(void))()){FN(base+0x362c,void(*)(void*,u16,int))(menu,0x130,0);return;}
 u32 fg=display_module(111,0xc08c);int player=FN(0x801017b8,int(*)(void))();
 int slot=(int)WORD(menu,0x17dc)-8;
 if(!fg||kind<0||kind>3||player<0||player>=4||slot<0||slot>=8)goto failed;
 int order=FN(base+0x1bd4,int(*)(void*,int))(menu,slot);if(order<0||order>=8)goto failed;
 /* Original putOrgItem's index formula and native bank conversion; no new
  * persistent ID or texture data is added to fg_furniture.dat. */
 int index=(kind==0?0x235:kind==1?0x215:kind==2?0x255:0x275)+player*8+order;
 u16 item=FN(0x800c2998,u16(*)(void*,u16))(FN(0x800c24cc,void*(*)(void))(),(u16)index)|3;
 int request=FN(fg+0xa788,int(*)(int,int,u16))(FN(0x800dcf58,int(*)(void))(),0x10,item);
 if(request==-1)goto failed;
 WORD(menu,0x1ee0)=request;*(u8*)((u8*)menu+0x68)=19;
 FN(base+0x3594,void(*)(void*))(menu);return;
failed:
 FN(base+0x362c,void(*)(void*,u16,int))(menu,0x8c,1);
}

/* Native furniture RELs are required before createFtr can resolve BITM actor
 * profiles. Request these through the game's asynchronous linker while in town. */
/* Native actor integration exports live in the separate sidecar code block. */
static u32 native_export(int index){return 0x80800240u+WORD(0x80800240u,24+index*4);}
static TableLayer *table_layer(void){return FN(native_export(71),TableLayer*(*)(void))();}
static TableItem *top_at(int x,int z){
 TableLayer*l=table_layer();
 if(l)for(int i=0;i<128;i++){
  TableItem*t=l->slots+i;
  if(t->item&&t->x+t->dx==x&&t->z+t->dz==z)return t;
 }
 return 0;
}
static int native_interactable(int x,int z){return FN(native_export(26),int(*)(int,int))(x,z);}
static int native_transfer_cell_free(int x,int z){return FN(native_export(46),int(*)(int,int))(x,z);}
static int native_draw(u16 id,int x,int z,int angle,float *pos,int width,int depth){
 return FN(native_export(16),int(*)(u32,u32,u32,u32,void*,u32))(id,x,z,angle,pos,((u32)width<<16)|depth);
}
static int native_ftr_link(Cache*c,u32 scene){
 if(!c||(scene!=0&&scene!=0x38))return 0;
 if(c->native_ftr_links&0x40)return 1;
 int ok=1;
 for(int i=0;i<3;i++){
  u16 profile=i==0?0x21:(i==1?0x22:0x47);
  u32 pending=1u<<i,owned=1u<<(i+8);
  if(FN(0x80086dd0,int(*)(u16))(profile)){if(c->native_ftr_links&pending)c->native_ftr_links=(c->native_ftr_links&~pending)|owned;continue;}
  int r=FN(0x80086e20,int(*)(u16))(profile);
  if(r==1)c->native_ftr_links=(c->native_ftr_links&~pending)|owned;
  else if(r==0){c->native_ftr_links|=pending;ok=0;}
  else {c->native_ftr_links&=~pending;ok=0;}
 }
 for(int i=0;i<3;i++){u16 profile=i==0?0x21:(i==1?0x22:0x47);if(!FN(0x80086dd0,int(*)(u16))(profile))ok=0;}
 if(ok)c->native_ftr_links|=0x40;
 return ok;
}
static void native_ftr_unlink(Cache*c){
 if(!c||!c->native_ftr_links)return;
 for(int i=0;i<3;i++){
  int bit=2-i;u16 profile=i==0?0x47:(i==1?0x22:0x21);
  if((c->native_ftr_links&(1u<<(bit+8)))&&FN(0x80086dd0,int(*)(u16))(profile))FN(0x80086e00,int(*)(u16))(profile);
 }
 c->native_ftr_links=0;
}

static u16 *tile_at(void *field,int x,int z) { if(!field || x<0 || z<0 || x>=256 || z>=256)return 0; return FN(0x8008c850,u16*(*)(void*,int,int,int))(field,x,z,0); }
static int footprint(u16 id) {
 if(id<0x9000 || id>0xcfff || (id&3)!=3)return -1;
 u16 item=id&0xfffc;
 void *bank=FN(0x800c24cc,void*(*)(void))();
 u8 *b=FN(0x800c27e0,u8*(*)(void*,u16*))(bank,&item);
 if(FN(0x800a658c,int(*)(void*))(&item)==12)return 0; /* KIND_HANIWA: one tile */
 if(!b)return -1;
 if(!outdoor_display_kind(b[0x166]))return -1;
 int sz=b[0x179]>>4; return sz<=2?sz:-1;
}
static int furniture_walk_on(u16 id){
 u16 item=id&0xfffc;
 u8*b=FN(0x800c27e0,u8*(*)(void*,u16*))(FN(0x800c24cc,void*(*)(void))(),&item);
 return b && (b[0x188]&2); /* BITM::m_ftrPassThru, daFTR_c::canWalkOn */
}
/* Furniture model data uses X for the long axis at rotation zero.
 * A rectangular item has a 2x1 footprint at 0/180 degrees and 1x2 at
 * 90/270 degrees. The NW grid tile remains the persistent anchor. */
/* The draw hook obtains this same native field heap from SDA r13. */
static u32 field_heap(void){u32 h;__asm__ volatile("lwz %0,-9836(13)":"=r"(h));return h;}
static int heap_stats(u32 h,u32 *total,u32 *largest){
 if(!mem(h)||WORD(h,0)!=0x80561470u||!mem(WORD(h,0x10)))return 0;
 *total=FN(0x80440230,u32(*)(u32))(h);
 *largest=FN(0x80440238,u32(*)(u32,int))(h,32);
 return 1;
}
static void diag_heap(u32 h){u32 free=0,largest=0;MODEL_DIAG[0]=0x4f463235u;MODEL_DIAG[2]=h;MODEL_DIAG[3]=FURNITURE_SLOT_LIMIT;heap_stats(h,&free,&largest);MODEL_DIAG[8]=free;MODEL_DIAG[9]=largest;}
static int cache_can_place(Cache*c,void*field,u16 item,int px,int pz);
static unsigned stored_rotation(u16*tile,unsigned fallback){return FN(native_export(49),u32(*)(u32,u32))((u32)tile,fallback);}
static u16 initial_placement_item(u16 id,void*player){
 if(!player)return id&0xfffc;
 u16 opposite=*(u16*)((u8*)player+0x7e)+0x8000;
 u32 manager=display_module(115,0x5694);
 unsigned rotation=manager?FN(manager+0x2444,u32(*)(const u16*))(&opposite):((opposite+0x2000u)>>14)&3;
 return (id&0xfffc)|(rotation&3);
}
static int plan_placement_rotation(u16 native_id,int x,int z){return FN(native_export(48),int(*)(u32,u32,u32))(native_id,x,z);}
static Rotation *rotation_for(Cache *cache,u16 *tile,int create) {
 if(!cache||!tile)return 0;
 Rotation *free=0,*idle=0;
 for(int i=0;i<ROT_COUNT;i++){
  Rotation *r=cache->rotations+i;
  if(r->tile==tile){
   if(r->id!=*tile){if(!create)return 0;r->id=*tile;r->angle=0;}
   r->angle=(r->angle&~3u)|stored_rotation(tile,r->angle&3);
   return r;
  }
  if(!r->tile&&!free)free=r;
  if(r->tile&&!r->angle&&r->tile!=cache->grab_tile&&r->tile!=cache->rest_tile&&!idle)idle=r;
 }
 if(!free)free=idle;
 if(create&&free){free->tile=tile;free->id=*tile;free->angle=stored_rotation(tile,0);return free;}return 0;
}
static int angle_for(Cache *cache,u16 *tile) {
 Rotation *r=rotation_for(cache,tile,0);return r?(r->angle&3):stored_rotation(tile,0);
}
static void dimensions(int sz,int angle,int *w,int *h){
 *w=1+(sz==2||(sz==1&&!(angle&1)));
 *h=1+(sz==2||(sz==1&&(angle&1)));
}
/* A stock item on a secondary tile wins for selection, so we never
 * steal a dropped item's pickup. Collision can also see through buried items. */
static u16 *resolve_secondary(Cache *cache,void *field,int x,int z,int *out){
 for(int dz=0;dz<=1;dz++)for(int dx=0;dx<=1;dx++){
  if(!dx&&!dz)continue;
  u16 *q=tile_at(field,x-dx,z-dz); if(!q)continue;
  int sz=footprint(*q);if(sz<0)continue;
  int w,h;dimensions(sz,angle_for(cache,q),&w,&h);
  if(dx<w && dz<h){if(out){out[0]=x-dx;out[1]=z-dz;}return q;}
 }
 return 0;
}
static u16 *resolve_anchor(Cache *cache,void *field,int x,int z,int *out){
 u16 *p=tile_at(field,x,z);if(!p)return 0;
 if(footprint(*p)>=0){if(out){out[0]=x;out[1]=z;}return p;}
 return *p==0xfff1?resolve_secondary(cache,field,x,z,out):0;
}

static float frame_float(u32 n);
/* Native getFieldPickableItem calls dFdBase_c::isBuried(const VEC3*) at
 * text+27fc0. Reuse its linked import; never modify the buried flag or item.
 * The surrounding instructions are checked before using the branch. */
static int collision_buried(Cache*c,void*field,int x,int z){
 u32 base=c?c->player_rel:0;
 if(!base||!field||x<0||z<0||x>=256||z>=256||
    WORD(base,0x27fb8)!=0x7fc3f378u||WORD(base,0x27fbc)!=0x7fa4eb78u||
    WORD(base,0x27fc4)!=0x2c030000u||WORD(base,0x27fc8)!=0x4082000cu)return 0;
 u32 fn=rel_native_import(base,0x27fc0);if(!fn)return 0;
 float pos[3]={frame_float(x*32+16),frame_float(0),frame_float(z*32+16)};
 return ((int(*)(void*,const float*))fn)(field,pos);
}
/* Shared physical footprint lookup. Buried items do not hide a secondary
 * furniture cell; normal foreground items keep their existing priority. */
static u16 *resolve_collision_anchor(Cache*c,void*field,int x,int z,int *out,int *buried){
 u16 *raw=tile_at(field,x,z);*buried=0;if(!raw)return 0;
 u16 *p=resolve_anchor(c,field,x,z,out);
 if(!p&&*raw>=0x9000&&*raw<=0xcfff){
  p=resolve_secondary(c,field,x,z,out);
  if(p){*buried=collision_buried(c,field,x,z);if(!*buried)p=0;}
 }
 return p;
}
u16 *resolve_furniture(Cache **cp,void *field,int x,int z){
 Cache*c=*cp;int a[2]={x,z},buried;
 u16 *p=resolve_collision_anchor(c,field,x,z,a,&buried);
 if(p&&furniture_walk_on(*p))return 0;
 if(p&&!native_interactable(buried?a[0]:x,buried?a[1]:z))return 0;
 /* Native endBedRollOver commits the root before BED_WAIT executes.
  * Switch the existing rest collision exemption at that state boundary,
  * rather than disabling collision for both beds throughout the roll. */
 u16 *rest=c?c->rest_tile:0;
 if(c&&c->rest_phase==NATIVE_BED_ACTIVE&&c->rest_roll_tile&&c->rest_player&&
    WORD(c->rest_player,0x222c)==0x2e)rest=c->rest_roll_tile;
 if(c&&p&&((p==c->grab_tile&&c->grab_step==1&&!(c->grab_direction&1))||(p==rest&&c->rest_phase)))return 0;
 return p;
}
int pickup_anchor(Cache **cp,void *field,int x,int z,int *out){if(!town())return 0; Cache*c=*cp;if(c&&(c->music_menu_active||c->music_close_guard||c->rest_phase))return -1;if(!native_interactable(x,z))return -1;if(!resolve_anchor(c,field,x,z,out))return 0;return FN(native_export(68),int(*)(int,int))(out[0],out[1])?-1:1;}
/* Shared check for new placement and rotation. Never cover another item,
 * another piece of furniture, an unavailable tile, or the player's tile. */
static int footprint_clear(Cache *cache,void *field,int x,int z,int w,int h,u16 *self,int px,int pz){
 for(int dz=0;dz<h;dz++)for(int dx=0;dx<w;dx++){
  if(CITY_BANK){
   if(!field||field!=outdoor_field()||
      !FN(native_export(61),int(*)(void*,int,int))(field,x+dx,z+dz))return 0;
   void *actor=FN(CITY_D_NPC_GET_ACTOR_ON_UNIT,void*(*)(int,int))(x+dx,z+dz);
   /* Pulling can move the piece into the tile the player vacates. */
   if(actor&&(!self||actor!=FN(0x800fbc7c,void*(*)(int))(4)))return 0;
  }
  if(!native_transfer_cell_free(x+dx,z+dz))return 0;
  if(x+dx==px && z+dz==pz)return 0;
  u16 *p=tile_at(field,x+dx,z+dz);if(!p)return 0;
  if(p==self)continue;
  if(*p!=0xfff1)return 0;
  u16 *other=resolve_anchor(cache,field,x+dx,z+dz,0);
  if(other && other!=self)return 0;
 }
 return 1;
}
int validate_placement(Cache **cache,void *field,int x,int z,u32 id){
 if(!town())return 1;
 int sz=footprint((u16)id),w,h;
 void*player=FN(0x800fbc7c,void*(*)(int))(4);
 int px=-1,pz=-1;
 if(player){float*pos=(float*)((u8*)player+0x64);px=((int)pos[0])>>5;pz=((int)pos[2])>>5;}
 /* Native findPutSpot tries the player's own tile before its facing order.
  * A solid placed model must never expand over that player tile. */
 u16 initial=sz>=0?initial_placement_item((u16)id,player):(u16)(id&0xfffc),native_id=initial;int clear=0;
 for(unsigned attempt=0;attempt<(sz>=0?4u:1u);attempt++){
  unsigned add=attempt==0?0:attempt==1?2:attempt==2?1:3;
  native_id=(initial&0xfffc)|(((initial&3)+add)&3);
  dimensions(sz,native_id&3,&w,&h);
  if(footprint_clear(*cache,field,x,z,w,h,0,px,pz)){clear=1;break;}
 }
 if(!clear)return 0;
 if(sz>=0 && !cache_can_place(*cache,field,(u16)(id&0xfffc),x,z))return 0;
 if(sz>=0&&!plan_placement_rotation(native_id,x,z))return 0;
 /* An empty anchor can still have a stale rotation record. Forget it on
  * a new placement candidate, without allocating a new record. */
 Cache *c=*cache;u16 *tile=tile_at(field,x,z);
 if(c && tile)for(int i=0;i<ROT_COUNT;i++)if(c->rotations[i].tile==tile)c->rotations[i].tile=0;
 if(tile&&*tile==0xfff1)state_clear(x,z);
 return 1;
}
