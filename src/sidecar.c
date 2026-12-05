#include "regional_calls.h"
/* RUUE01 Rev 0. The save worker owns the transaction. All NAND data
 * addresses and splice boundaries must be 32-byte aligned. */
#include "sidecar_layout.h"
unsigned native_bridge_rotation_get(unsigned,unsigned,unsigned);
static void bridge_rotation_clear(void);
static int bridge_rotation_restore(const Bank*);
static void bridge_transfer_clear(void);
#include "native_behaviors.h"

#define CALL(address, type) ((type)(OF_NATIVE(address)))
#define RAW() CALL(0x8010dc3c, unsigned char *(*)(void))()
#define NREAD CALL(0x800d332c, FileIO)
typedef int (*FileIO)(const char *, unsigned, void *, unsigned);
#define COPY CALL(0x80004338, void *(*)(void *,const void *,unsigned))
#define ZERO(p,n) CALL(0x8000443c, void *(*)(void *,int,unsigned))(p,0,n)
#define LIVE_STATES ((void *)0x807ff120)
#define CONFLICTS ((unsigned char *)0x807fff00)
#define SELECTED (*(unsigned *)0x80800220)
#define OK 1
#define MISSING 4
#define ERROR 6

static unsigned crc(const void *data, unsigned size) {
    return CALL(0x802a98fc, unsigned (*)(const void *,unsigned,unsigned,unsigned))
        (data,size,~0u,~0u);
}
static void *temp_alloc(unsigned size) {
    void *heap = *(void *volatile *)0x8074f054; /* mHeap::g_gameHeap */
    if (!heap || (*(unsigned short *)((char *)heap+0x1c) & 1)) return 0;
    return CALL(0x804401a8, void *(*)(void *,unsigned,int))(heap,size,32);
}
static void temp_free(void *ptr) {
    CALL(0x80440220, void (*)(void *,void *))(*(void **)0x8074f054,ptr);
}
static void name(unsigned path[5]) {
    path[0]=0x66675f66; path[1]=0x75726e69; path[2]=0x74757265;
    path[3]=0x2e646174; path[4]=0;
}
/* IOS only moves files between directories with the same basename.
 * Use an ordinary NANDOpen for this private staging file: SimpleSafeOpen
 * copies the basename into a 13-byte buffer, too small for our filename. */
static int store_book(const char *path, Book *book) {
    /* Write a staged image so interruption cannot replace the selected bank. */
    book->header_crc = crc(book,28);
    unsigned stage[6];
    stage[0] = 0x2f746d70; /* /tmp */
    char *staged_path = (char *)stage;
    staged_path[4] = '/';
    COPY(staged_path+5,path,17); /* filename, including its terminator */
    unsigned char info[0x8c] __attribute__((aligned(32)));
    int result = CALL(0x800d2a50,int (*)(const char *))(staged_path);
    if (result != OK) return result;
    if (CALL(0x803a8a2c,int (*)(const char *,void *,unsigned))(staged_path,info,2) != 0)
        return ERROR;
    result = CALL(0x800d2f3c,int (*)(void *,const void *,unsigned))(info,book,sizeof(*book));
    int closed = CALL(0x800d2cac,int (*)(void *))(info);
    if (result != OK) return result;
    if (closed != OK) return closed;
    char destination[64];
    typedef void (*Resolve)(char *,const char *);
    CALL(0x803aa3f8,Resolve)(destination,path);
    int err = CALL(0x803f4e04,int (*)(const char *,const char *))(staged_path,destination);
    return err == 0 ? OK : ERROR;
}
static int tagged(unsigned short id) {
    return id >= 0x9000 && id <= 0xcfff && (id & 3) == 3;
}
static int furniture_kind(unsigned kind) { return outdoor_display_kind(kind); }

/* Called only at the two unburied-item BITM lookups in assess/assessLive. */
void *assessment_item(void *bank, unsigned short *item) {
    unsigned char *bitm = CALL(0x800c27e0, void *(*)(void *,unsigned short *))(bank,item);
    if (bitm && tagged(*item) && furniture_kind(bitm[0x166])) return 0;
    return bitm;
}

static int read_book(const char *path, Book *book) {
    ZERO(book,sizeof(*book));
    int result = NREAD(path,0,book,32);
    if (result == MISSING) return OK;
    if (result != OK) return result;
    if (book->magic != FGFD_MAGIC) return ERROR;
    if (book->version != 2 || book->header_size != 32 || book->active > 1) return ERROR;
    if (book->header_crc != crc(book,28)) return ERROR;
    result = NREAD(path,32,book->bank,sizeof(book->bank));
    if (result != OK || crc(book->bank,sizeof(book->bank)) != book->body_crc) return ERROR;
    return OK;
}

static int extract(Bank *next, const Bank *prior, unsigned char *middle) {
    /* Merge only outdoor furniture while carrying forward non-default state. */
    unsigned short *items = (unsigned short *)(middle + ITEMS - CHECKSUM);
    const unsigned short *buried = items + CELLS;
    COPY(next->states,LIVE_STATES,STATE_BYTES);
    next->reserved[0]=0;
    for (unsigned i=0; i<CELLS; ++i) {
        unsigned short id = items[i];
        if (tagged(id) && !(buried[i>>4] & (1u << (i&15)))) {
            void *bank = CALL(0x800c24cc,void *(*)(void))();
            if (!bank) return ERROR;
            unsigned char *bitm = CALL(0x800c27e0,void *(*)(void *,const unsigned short *))(bank,&id);
            if (!bitm) return ERROR;
            unsigned kind = bitm[0x166];
            if (furniture_kind(kind)) {
                unsigned x=16+(i/256%5)*16+i%16,z=16+(i/1280)*16+(i/16)%16;
                unsigned native_id=native_bridge_rotation_get(id,x,z);
                next->items[i]=id;
                next->items[i]=native_id?native_id:bank_native_item(next,i);
                items[i] = EMPTY_ITEM;
                continue;
            }
        }
        /* Vanilla play can put an item on a hidden placement. Preserve both. */
        if (next->land == prior->land && (CONFLICTS[i>>3] & (1u << (i&7)))) {
            next->items[i] = bank_native_item(prior,i);
            /* Preserve state if the live renderer discarded the hidden record. */
            preserve_hidden_state(next,prior,i);
        }
    }
    next->reserved[0]=FGFD_ROTATION_IDS;
    return OK;
}

static int try_write_image(const char *path, const unsigned char *raw,
                       const unsigned char *middle, unsigned length) {
    unsigned char info[0x8c] __attribute__((aligned(32)));
    unsigned char buffer[0x4000] __attribute__((aligned(32)));
    int result = CALL(0x800d2a50,int (*)(const char *))(path);
    if (result != OK) return result;
    result = CALL(0x800d2acc,int (*)(void *,const char *,void *,unsigned))
        (info,path,buffer,sizeof(buffer));
    if (result != OK) {
        CALL(0x800d2b78,int (*)(void *))(info);
        return result;
    }
    /* One native safe-open transaction for the entire vanilla file. Only
       the checksummed town interval needs a private, filtered copy. */
    typedef int (*Write)(void *,const void *,unsigned);
    Write put = CALL(0x800d2f3c,Write);
    result = put(info,raw,CHECKSUM);
    if (result == OK) result = put(info,middle,EXTRA-CHECKSUM);
    if (result == OK) result = put(info,raw+EXTRA,length-EXTRA);
    if (result != OK) {
        CALL(0x800d2b78,int (*)(void *))(info);
        return result;
    }
    result = CALL(0x800d2bd4,int (*)(void *))(info);
    if (result != OK) CALL(0x800d2b78,int (*)(void *))(info);
    return result;
}
int write_furniture_town(const char *path, unsigned offset, unsigned char *raw, unsigned length) {
    /* Called from the native town-save worker with its current file image. */
    if (offset || length <= EXTRA || raw != RAW()) return ERROR;
    Book *book = temp_alloc(sizeof(Book)+EXTRA-CHECKSUM);
    if (!book) return ERROR;
    unsigned char *middle = (unsigned char *)(book+1);
    unsigned file[5];
    name(file);
    unsigned land = crc(raw+LAND_ID,21);
    int result = read_book((char *)file,book);
    if (result == OK) {
        unsigned previous = book->version == 2 && SELECTED >= 1 && SELECTED <= 2 ? SELECTED-1 : book->active;
        Bank *prior = &book->bank[previous];
        Bank *next = &book->bank[previous^1];
        ZERO(next,sizeof(*next));
        next->land = land;
        COPY(middle,raw+CHECKSUM,EXTRA-CHECKSUM);
        result = extract(next,prior,middle);
        if (result != OK) { temp_free(book); return result; }
        next->town_crc = crc(middle+4,EXTRA-CHECKSUM-4);
        *(unsigned *)middle = next->town_crc;
        book->magic = FGFD_MAGIC;
        book->version = 2;
        book->header_size = 32;
        book->active = previous;
        book->body_crc = crc(book->bank,sizeof(book->bank));
        result = store_book((char *)file,book);
        if (result == OK) {
            for (unsigned tries=0; tries<10; ++tries) {
                result = try_write_image(path,raw,middle,length);
                if (result != 5) break; /* dNand::RESULT_RETRY */
            }
            if (result == 5) result = ERROR;
        }
        if (result == OK) {
            book->active ^= 1;
            SELECTED = book->active+1;
            result = store_book((char *)file,book);
        }
    }
    temp_free(book);
    return result;
}

int load_furniture_data(void) {
    /* Restore sidecar placements before the native field finishes loading. */
    bridge_transfer_clear();
    bridge_rotation_clear();
    unsigned char *raw = RAW();
    unsigned disk_crc = *(unsigned *)(raw+CHECKSUM);
    /* Never make a damaged native save pass its checksum on load. */
    if (disk_crc != crc(raw+CHECKSUM+4,EXTRA-CHECKSUM-4)) return OK;
    Book *book = temp_alloc(sizeof(Book));
    if (!book) return ERROR;
    unsigned path[5];
    name(path);
    unsigned land = crc(raw+LAND_ID,21);
    int result = read_book((char *)path,book);
    if (result == OK) {
        unsigned index = select_bank(book,land,disk_crc);
        Bank *bank = &book->bank[index];
        SELECTED = index+1;
        ZERO(CONFLICTS,CELLS/8);
        ZERO(LIVE_STATES,STATE_BYTES);
        if (bank->land == land && book->magic == FGFD_MAGIC) {
            bridge_rotation_clear();
            if(!bridge_rotation_restore(bank))result=ERROR;
            else {COPY(LIVE_STATES,bank->states,STATE_BYTES);
                if (restore_items((unsigned short *)(raw+ITEMS),bank,CONFLICTS))
                    *(unsigned *)(raw+CHECKSUM) = crc(raw+CHECKSUM+4,EXTRA-CHECKSUM-4);
            }
        }
    }
    temp_free(book);
    return result;
}
int delete_furniture_data(void) {
    /* Remove the sidecar with the game's save deletion transaction. */
    bridge_transfer_clear();
    bridge_rotation_clear();
    unsigned path[5];
    name(path);
    SELECTED = 0;
    ZERO(CONFLICTS,CELLS/8);
    ZERO(LIVE_STATES,STATE_BYTES);
    int result = CALL(0x800d34c4,int (*)(const char *))((char *)path);
    if (result == MISSING) return OK;
    if (result != OK) return result;
    return CALL(0x800d2e5c,int (*)(const char *))((char *)path);
}

#include "native_bridge.c"
