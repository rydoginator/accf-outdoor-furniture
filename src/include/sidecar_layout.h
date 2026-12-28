/* Big-endian RUUE01 structs. One dense layer covers every playable field
 * block including placements that have never allocated interaction state. */
#define CELLS (25*16*16)
#define ITEMS (0x68414+0x62)
#define CHECKSUM 0x5ec60
#define EXTRA 0x735e0
#define LAND_ID 0x683fe
#define EMPTY_ITEM 0xfff1
#define FGFD_MAGIC 0x46474644u
#define FGFD_ROTATION_IDS 0x524f5431u /* Bank.reserved[0]: item IDs contain native rotation */
typedef struct { unsigned short id,x,z,angle,song,index; } SideState;
#define STATE_BYTES (128*sizeof(SideState))
typedef struct {
    /* The marker distinguishes canonical item-ID rotations from older banks. */
    unsigned land,town_crc,reserved[6];
    /* Keep this record layout aligned with the save-side interaction state. */
    SideState states[128];
    /* One 16x16 item layer for each of the town's 25 field blocks. */
    unsigned short items[CELLS];
} Bank;
/* A parent anchor plus a unit offset survives actor eviction. Keep the
 * original bank stride, including both v2 CRC recovery candidates. */
typedef struct {
    unsigned short item,parent;
    unsigned char x,z,dx,dz,angle,flags;
    unsigned short song;
} TableItem;
typedef struct { TableItem slots[128]; } TableLayer;
/* The 800-byte occupancy map ends at c460. The visitor copy is volatile. */
typedef struct {
 TableLayer layer;
 unsigned char rotation[128];
 unsigned sequence[16],role,serial;
} TableSession;
_Static_assert(sizeof(TableSession)<=0xb80,"visitor state overlaps trampolines");

typedef struct {
    /* Two banks let the save worker write a complete snapshot before selection. */
    unsigned magic;
    unsigned short version,header_size;
    unsigned active,body_crc,reserved[3],header_crc;
    Bank bank[2];
    TableLayer tops[2];
} Book;
static unsigned short bank_native_item(const Bank*bank,unsigned i){
 /* Older banks kept quarter-turns in SideState; normalize them on restore. */
 unsigned short item=bank->items[i];if(!item)return 0;
 if(bank->reserved[0]==FGFD_ROTATION_IDS)return item;
 unsigned x=16+(i/256%5)*16+i%16,z=16+(i/1280)*16+(i/16)%16,rotation=0;
 for(unsigned j=0;j<128;j++)if(bank->states[j].id==item&&bank->states[j].x==x&&bank->states[j].z==z){rotation=bank->states[j].angle&3;break;}
 return (item&0xfffc)|(rotation&3);
}
_Static_assert(__builtin_offsetof(Book,bank)==32,"aligned NAND body");
_Static_assert(__builtin_offsetof(Bank,states)==32,"aligned state records");
_Static_assert(sizeof(Book)%32==0,"aligned town snapshot");
static unsigned select_bank(const Book *book,unsigned land,unsigned town_crc) {
    unsigned active = book->active;
    const Bank *other = &book->bank[active^1];
    const Bank *first = &book->bank[active];
    if (first->land == land && first->town_crc == town_crc) return active;
    if (other->land == land && other->town_crc == town_crc) return active^1;
    return active;
}
static int restore_items(unsigned short *items,const Bank *bank,unsigned char *conflicts) {
    /* Never overwrite a tile changed by vanilla or another save operation. */
    int changed = 0;
    for (unsigned i=0; i<CELLS; ++i) {
        unsigned short id = bank->items[i];
        if (!id) continue;
        if(bank->reserved[0]==FGFD_ROTATION_IDS)id=(id&0xfffc)|3;
        if (items[i] == EMPTY_ITEM) {
            items[i] = id;
            changed = 1;
        } else if (items[i] != id) {
            conflicts[i>>3] |= 1u << (i&7);
        }
    }
    return changed;
}
static void preserve_hidden_state(Bank *next,const Bank *prior,unsigned i) {
    unsigned x = 16 + (i/256 % 5)*16 + i%16;
    unsigned z = 16 + (i/1280)*16 + (i/16)%16;
    const SideState *old = 0;
    SideState *slot = 0;
    for (int j=0; j<128; ++j) {
        const SideState *p = &prior->states[j];
        if (p->id == ((prior->items[i]&0xfffc)|3) && p->x == x && p->z == z) old = p;
        SideState *q = &next->states[j];
        if (q->id == ((next->items[i]&0xfffc)|3) && q->id && q->x == x && q->z == z) return;
        if (!slot && !q->id) slot = q;
    }
    if (slot && old) *slot = *old;
}
