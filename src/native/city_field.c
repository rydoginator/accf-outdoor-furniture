/* Resolve imported calls against this revision's DOL targets. */
static unsigned city_redirect(unsigned start,unsigned end,unsigned target,unsigned slot,int write){
    unsigned replacement=bridge_export(slot),matches=0;
    for(unsigned at=start;at<end;at+=4){
        unsigned op=BWORD(at,0);
        if((op&0xfc000003u)!=0x48000001u)continue;
        unsigned to=at+((int)(op<<6)>>6&~3);
        if(to!=target && to!=replacement)continue;
        int delta=replacement-at;
        if(delta< -0x2000000 || delta>=0x2000000)return 0;
        ++matches;
        if(write && to!=replacement){
            BWORD(at,0)=0x48000001u|(delta&0x03fffffcu);
            bridge_flush(at);
        }
    }
    return matches;
}
static int city_install(void){
    unsigned create=CITY_D_FIELD_C_CREATE;
    unsigned npc=CITY_D_NPC_CAN_PUT_ITEM_ON_UNIT;
    unsigned check=CITY_D_FD_BASE_C_CAN_NPC_PUT_ITEM;
    if(city_redirect(npc,npc+0x2e0,check,62,0)!=1)return 0;
    if(city_redirect(create,create+0x2ec,CITY_D_FD_BASE_C_REGISTER_BG,57,0)!=1)return 0;
    city_redirect(npc,npc+0x2e0,check,62,1);
    return city_redirect(create,create+0x2ec,CITY_D_FD_BASE_C_REGISTER_BG,57,1)==1;
}
unsigned city_scene_attr(unsigned scene,unsigned mask){
    if(scene==CITY_SCENE && mask==5 && CITY_ACTIVE)return 1;
    return BCALL(CITY_D_SCENE_IS_SCENE_ATTR,unsigned(*)(unsigned,unsigned))(scene,mask);
}
unsigned city_pickup_field(unsigned index){
    return BCALL(0x80190c44,unsigned(*)(unsigned))(CITY_ACTIVE?0:index);
}
unsigned city_prepare_actions(void){
    unsigned size=0xc08c,fg=bridge_rel(111,size);
    if(!fg)return 0;
    /* Match unrelocated instructions in pickUp, pickUpTown and findPutSpot.
     * Validate every import before changing any of the three functions. */
    unsigned pick=of_rel_site(fg,size,16,0x7cbf2b78,0x93c10018,0x7c9e2378);
    unsigned town=of_rel_site(fg,size,24,0x7c9a2378,0x7cbb2b78,0x38600001);
    unsigned put=of_rel_site(fg,size,20,0x7c771b78,0x7c982378,0x7cb92b78);
    if(!pick||!town||!put||pick>=town||town+0x28>fg+size||put+0x2d4>fg+size)return 0;
    for(int pass=0;pass<2;++pass){
        if(city_redirect(pick,town,CITY_D_SCENE_IS_SCENE_ATTR,58,pass)!=1 ||
           city_redirect(town,town+0x28,OF_NATIVE(0x80190c44),59,pass)!=1 ||
           city_redirect(put,put+0x2d4,CITY_D_SCENE_IS_SCENE_ATTR,58,pass)!=2)return 0;
    }
    return pick;
}
int city_can_place(unsigned field,unsigned x,unsigned z){
    if(x>=80||z>=80||x>=BWORD(field,8)*16||z>=BWORD(field,12)*16)return 0;
    /* City player start, Kicks, Phineas and both exit points. */
    if((x==24&&z==20)||(x==33&&z==12)||(x==20&&z==16)||
       (x==4&&z==13)||(x==8&&z==14))return 0;
    /* canPutItem also consults the city's STR_COL and STR_ENT bits. */

    return BCALL(0x8008cee4,int(*)(unsigned,int,int))(field,x,z) &&
           BCALL(CITY_D_FD_BASE_C_CAN_NPC_PUT_ITEM,int(*)(unsigned,int,int))(field,x,z);
}
/* pickCitySpots chooses visitors dynamically. Exclude secondary cells
 * as well as the tagged anchor, even before the first render tick. */
int city_npc_free(unsigned field,unsigned x,unsigned z){
    if(CITY_ACTIVE && x<80 && z<80 && field==city_pickup_field(0)){
        for(unsigned dz=0;dz<=1&&dz<=z;++dz)for(unsigned dx=0;dx<=1&&dx<=x;++dx){
            unsigned id=CITY_ACTIVE->items[(z-dz)*80+x-dx];
            if(!id)continue;
            unsigned char *b=rotation_bitm(id);
            if(!b)continue;
            unsigned size=b[0x166]==12?0:b[0x179]>>4;
            if((!dx&&!dz)||size==2||(size==1&&(id&1? !dx:!dz)))return 0;
        }
    }
    return BCALL(CITY_D_FD_BASE_C_CAN_NPC_PUT_ITEM,int(*)(unsigned,int,int))(field,x,z);
}
void city_register_bg(unsigned field){
    BCALL(CITY_D_FD_BASE_C_REGISTER_BG,void(*)(unsigned))(field);
    /* Town and city use different cell indices for the same coordinates. */
    TOP_DIRTY=1;LAST_MOVE->item=0;
    CITY_ACTIVE=0;
    if(!CITY_LIVE || BCALL(0x80162548,unsigned(*)(void))()!=CITY_SCENE)return;
    /* dFdInfo_c::create frees layer zero for blocks with no layout
     * records. Supply those arrays on the current field creation heap.
     * dFdInfo_c::release owns and frees each populated layer. */
    unsigned blocks=BWORD(field,4),w=BWORD(field,8),h=BWORD(field,12);
    if(w>5||h>5)return;
    for(unsigned i=0;blocks && i<w*h;++i){
        unsigned block=blocks+i*0x24;
        if(BWORD(block,4)||!BWORD(block,0x14))continue;
        unsigned short *items=BCALL(0x8043fea4,unsigned short*(*)(unsigned,unsigned,int))(512,0,4);
        if(!items)continue;
        for(unsigned j=0;j<256;++j)items[j]=EMPTY_ITEM;
        BWORD(block,4)=(unsigned)items;
    }
    CITY_ACTIVE=CITY_LIVE;
    city_prepare_actions();
    for(unsigned i=0;i<CELLS;++i){
        unsigned id=CITY_ACTIVE->items[i];
        if(!id)continue;
        unsigned x=i%80,z=i/80;
        unsigned char *b=rotation_bitm(id);
        if(!b)continue;
        unsigned size=b[0x166]==12?0:b[0x179]>>4;
        unsigned w=1+(size==2||(size==1&&!(id&1)));
        unsigned h=1+(size==2||(size==1&&(id&1)));
        for(unsigned dz=0;dz<h;++dz)for(unsigned dx=0;dx<w;++dx){
            if(!city_can_place(field,x+dx,z+dz))goto blocked;
            unsigned short *tile=BCALL(0x8008c850,unsigned short*(*)(unsigned,int,int,int))(field,x+dx,z+dz,0);
            if(!tile||*tile!=EMPTY_ITEM)goto blocked;
        }
        unsigned short tag=id|3;
        BCALL(0x8008c970,int(*)(unsigned,unsigned short*,int,int,int))(field,&tag,x,z,0);
blocked: ;
    }
}
