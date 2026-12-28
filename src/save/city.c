/* City is SCENE_TOWN (0x2d), whose foreground belongs to field 0 and
 * disappears on every shop/bus transition. Keep one MEM2 bank per load.
 * Header and bank sizes match fg_furn.dat. City cell i is (i%80,i/80). */
#define CITY_SCENE 0x2du
#define CITY_LIVE (*(Bank **)0x8080c100u)
#define CITY_ACTIVE (*(Bank **)0x8080c104u)
#define CITY_SELECTED (*(unsigned *)0x8080c108u)
#define CITY_LAYOUT 0x43545931u
static int city_install(void);
/* The city has its own ground grid and slot identities. Keep Bank at
 * offset zero for the field, rotation and interaction adapters. */
typedef struct { Bank bank; TableLayer tops; } CityFurniture;
static TableLayer *city_tops(void){return &((CityFurniture*)CITY_LIVE)->tops;}
static void city_name(unsigned path[5]){
    name(path);
    path[0]=0x63745f66; /* ct_furn.dat */
}
static void city_reset(void){
    CITY_ACTIVE=0;
    if(CITY_LIVE)CALL(0x80440220,void(*)(unsigned,void*))(*(unsigned*)0x8074e888,CITY_LIVE);
    CITY_LIVE=0;
    CITY_SELECTED=0;
}
static void city_load(Book *book,unsigned land,unsigned disk_crc){
    unsigned path[5];
    city_name(path);
    int result=read_book((char*)path,book);
    /* A bad city file must neither block town loading nor be overwritten. */
    if(result!=OK && result!=MISSING)return;
    if(result==MISSING)init_book(book);
    unsigned index=select_bank(book,land,disk_crc);
    Bank *saved=book->bank+index;
    if(saved->land==land && saved->reserved[1]!=CITY_LAYOUT)return;
    unsigned heap=*(unsigned*)0x8074e888;
    if(!heap || !city_install())return;
    Bank *live=CALL(0x804401a8,Bank*(*)(unsigned,unsigned,int))(heap,sizeof(CityFurniture),32);
    if(!live)return;
    if(saved->land==land)COPY(live,saved,sizeof(Bank));
    else ZERO(live,sizeof(Bank));
    live->land=land;
    live->reserved[0]=FGFD_ROTATION_IDS;
    live->reserved[1]=CITY_LAYOUT;
    CITY_LIVE=live;
    if(saved->land==land&&book->version==3)COPY(city_tops(),book->tops+index,sizeof(TableLayer));
    else ZERO(city_tops(),sizeof(TableLayer));
    if(result==OK)CITY_SELECTED=index+1;
    else live->town_crc=disk_crc;
}
/* Stage the alternate city bank before the vanilla transaction. The same
 * town CRC selects both staged banks if power fails before publication. */
static int city_needs_save(unsigned land){
    if(!CITY_LIVE||CITY_LIVE->land!=land)return 0;
    if(!CITY_SELECTED){
        unsigned i=0;
        while(i<CELLS&&!CITY_LIVE->items[i])++i;
        if(i==CELLS)return 0;
    }
    return 1;
}
static int city_stage(Book *book,unsigned land,unsigned town_crc){
    unsigned path[5];
    city_name(path);
    int result=read_book((char*)path,book);
    if(result==MISSING&&!CITY_SELECTED)init_book(book);
    else if(result!=OK)return ERROR;
    unsigned previous=CITY_SELECTED?CITY_SELECTED-1:book->active;
    if(!CITY_SELECTED){
        /* A failed first save must leave a valid empty fallback. */
        Bank *prior=&book->bank[previous];
        ZERO(prior,sizeof(Bank));
        ZERO(book->tops+previous,sizeof(TableLayer));
        prior->land=land;
        prior->town_crc=CITY_LIVE->town_crc;
        prior->reserved[0]=FGFD_ROTATION_IDS;
        prior->reserved[1]=CITY_LAYOUT;
    }
    Bank *next=&book->bank[previous^1];
    COPY(next,CITY_LIVE,sizeof(Bank));
    next->town_crc=town_crc;
    book->active=previous;
    /* read_book zero-extends v2. Upgrade only on a successful staged
     * write, keeping the previous bank available for CRC recovery. */
    COPY(book->tops+(previous^1),city_tops(),sizeof(TableLayer));
    book->version=3;
    book->body_crc=crc(book->bank,sizeof(*book)-32);
    return store_book((char*)path,book);
}
static int city_publish(Book *book,unsigned land,unsigned town_crc){
    unsigned path[5];city_name(path);
    int result=read_book((char*)path,book);
    if(result!=OK)return ERROR;
    unsigned next=book->active^1;
    if(book->bank[next].land!=land||book->bank[next].town_crc!=town_crc)return ERROR;
    book->active=next;
    CITY_SELECTED=next+1;
    return store_book((char*)path,book);
}
