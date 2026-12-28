#include "regional_calls.h"
/* RUUE01 Rev 0. The save worker owns the transaction. All NAND data
 * addresses and splice boundaries must be 32-byte aligned. */
#include "sidecar_layout.h"
static TableLayer *town_tops(void);
static unsigned town_rotation(unsigned,unsigned);
static void bridge_rotation_clear(void);
static int bridge_rotation_restore(const Bank*,const TableLayer*);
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
#define NAND_OK 0
#define NAND_INVALID (-8)
#define NAND_NOEXISTS (-12)
#define NAND_MAXDEPTH (-15)
#define NAND_MAXPATH (-16)
#define SIDECAR_NAME_BYTES 12u /* 11 characters plus NUL */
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
    /* fg_furn.dat: fits the Wii NAND's 12-character basename limit. */
    path[0]=0x66675f66; path[1]=0x75726e2e; path[2]=0x64617400;
    path[3]=0; path[4]=0;
}
static void legacy_name(unsigned path[5]) {
    /* fg_furniture.dat: retained solely for migration of existing saves. */
    path[0]=0x66675f66; path[1]=0x75726e69; path[2]=0x74757265;
    path[3]=0x2e646174; path[4]=0;
}
/* Preserve the existing staged write transaction. IOS moves a file to its
 * destination directory using the same basename; do not rely on an IOS
 * rename that changes the legacy basename. */
static int store_book(const char *path, Book *book) {
    book->header_crc = crc(book,28);
    unsigned stage[6];
    stage[0] = 0x2f746d70; /* /tmp */
    char *staged_path = (char *)stage;
    staged_path[4] = '/';
    COPY(staged_path+5,path,SIDECAR_NAME_BYTES);
    unsigned char info[0x8c] __attribute__((aligned(32)));
    int result = CALL(0x800d2a50,int (*)(const char *))(staged_path);
    if (result != OK) return result;
    if (CALL(0x803a8a2c,int (*)(const char *,void *,unsigned))(staged_path,info,2) != NAND_OK)
        return ERROR;
    result = CALL(0x800d2f3c,int (*)(void *,const void *,unsigned))(info,book,book->version==2?32+sizeof(book->bank):sizeof(*book));
    int closed = CALL(0x800d2cac,int (*)(void *))(info);
    if (result != OK) return result;
    if (closed != OK) return closed;
    char destination[64];
    typedef void (*Resolve)(char *,const char *);
    CALL(0x803aa3f8,Resolve)(destination,path);
    int err = CALL(0x803f4e04,int (*)(const char *,const char *))(staged_path,destination);
    return err == NAND_OK ? OK : ERROR;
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
    /* Do not collapse a missing file into a successful read: initialization
     * and legacy migration must be able to distinguish the two. */
    if (result != OK) return result;
    if (book->magic != FGFD_MAGIC) return ERROR;
    /* v1 kept the actual placements in rvforest.dat. Its third word is
     * the state byte count, and only the state array has a checksum. */
    if (book->version == 1 && path[0]=='f') {
        Bank *bank=book->bank;
        if (book->header_size!=32 || book->active!=STATE_BYTES ||
            NREAD(path,32,bank->states,STATE_BYTES)!=OK ||
            crc(bank->states,STATE_BYTES)!=book->body_crc) return ERROR;
        unsigned char *raw=RAW();
        if (!raw || *(unsigned*)(raw+CHECKSUM)!=crc(raw+CHECKSUM+4,EXTRA-CHECKSUM-4)) return ERROR;
        bank->land=crc(raw+LAND_ID,21);
        bank->town_crc=*(unsigned*)(raw+CHECKSUM);
        const unsigned short *items=(const unsigned short*)(raw+ITEMS);
        for(unsigned i=0;i<CELLS;i++)
            if(tagged(items[i]) && !(items[CELLS+(i>>4)]&(1u<<(i&15))))
                bank->items[i]=items[i];
        book->active=0;
        return OK;
    }
    if ((book->version != 2 && book->version != 3) || book->header_size != 32 || book->active > 1) return ERROR;
    if (book->header_crc != crc(book,28)) return ERROR;
    unsigned bytes=book->version==2?sizeof(book->bank):sizeof(*book)-32;
    result = NREAD(path,32,book->bank,bytes);
    if (result != OK || crc(book->bank,bytes) != book->body_crc) return ERROR;
    return OK;
}

/* Probe the old basename with the raw, read-only NANDOpen already used by
 * store_book, not the game's error-translating file worker. A physical Wii
 * may reject the overlong name rather than report that it does not exist.
 * Only the legacy probe may interpret these path errors as absence. */
static int probe_legacy(const char *path) {
    unsigned char info[0x8c] __attribute__((aligned(32)));
    int result = CALL(0x803a8a2c,int (*)(const char *,void *,unsigned))(path,info,1);
    if (result == NAND_NOEXISTS || result == NAND_INVALID ||
        result == NAND_MAXDEPTH || result == NAND_MAXPATH) return MISSING;
    if (result != NAND_OK) return ERROR;
    return CALL(0x800d2cac,int (*)(void *))(info);
}

/* A complete, checksummed empty book */
static void init_book(Book *book) {
    ZERO(book,sizeof(*book));
    book->magic = FGFD_MAGIC;
    book->version = 2;
    book->header_size = 32;
    book->active = 0;
    book->body_crc = crc(book->bank,sizeof(book->bank));
    book->header_crc = crc(book,28);
}

/* Called by both load and save. The new file always takes precedence;
 * never overwrite a corrupt or unreadable new file with older data. */
#include "city.c"
static int prepare_book(const char *path, Book *book) {
    int result = read_book(path,book);
    if (result==OK && book->version==3) return OK;
    if (result!=OK && result!=MISSING) return result;

    unsigned old[5];
    legacy_name(old);
    const char *legacy = (const char *)old;
    int migrate=0;
    if (result==MISSING) {
        result=probe_legacy(legacy);
        if (result==OK) {
            result=read_book(legacy,book);
            if (result!=OK) return ERROR;
            migrate=1;
        } else if (result==MISSING) init_book(book);
        else return result;
    }
    /* read_book zeroes the entire allocation before reading a shorter
     * format. Preserve both v2 banks byte for byte and append empty tops. */
    book->version=3;
    book->body_crc=crc(book->bank,sizeof(*book)-32);

    /* Keep the source intact until the new file is committed and readable.
     * Both banks, land identity, rotations and state records are preserved. */
    result = store_book(path,book);
    if (result != OK) return result;
    unsigned header_crc = book->header_crc;
    unsigned body_crc = book->body_crc;
    result = read_book(path,book);
    if (result != OK) return result == MISSING ? ERROR : result;
    if (book->version!=3 || book->header_crc != header_crc || book->body_crc != body_crc) return ERROR;

    if (migrate) {
        /* A failed cleanup must not invalidate an already committed copy.
         * Future loads use the new file even if the old file remains. */
        CALL(0x800d2e5c,int (*)(const char *))(legacy);
    }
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
                unsigned native_id=town_rotation(id,i);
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
    int result = prepare_book((char *)file,book);
    if (result == OK) {
        unsigned previous = SELECTED >= 1 && SELECTED <= 2 ? SELECTED-1 : book->active;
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
        TableLayer *tops=&book->tops[previous^1];
        if(town_tops())COPY(tops,town_tops(),sizeof(*tops));
        else ZERO(tops,sizeof(*tops));
        book->version = 3;
        book->header_size = 32;
        book->active = previous;
        book->body_crc = crc(book->bank,sizeof(*book)-32);
        result = store_book((char *)file,book);
        /* Reuse the scratch book, leaving the filtered image untouched. */
        unsigned town_crc=next->town_crc;
        int city=city_needs_save(land);
        if(result==OK&&city)result=city_stage(book,land,town_crc);
        if (result == OK) {
            for (unsigned tries=0; tries<10; ++tries) {
                result = try_write_image(path,raw,middle,length);
                if (result != 5) break; /* dNand::RESULT_RETRY */
            }
            if (result == 5) result = ERROR;
        }
        if (result == OK) {
            if(city)result=read_book((char*)file,book);
            if(result!=OK){temp_free(book);return ERROR;}
            book->active ^= 1;
            SELECTED = book->active+1;
            result = store_book((char *)file,book);
            if(result==OK&&city)result=city_publish(book,land,town_crc);
        }
    }
    temp_free(book);
    return result;
}

int load_furniture_data(void) {
    /* Restore sidecar placements before the native field finishes loading. */
    bridge_transfer_clear();
    bridge_rotation_clear();
    city_reset();
    unsigned char *raw = RAW();
    unsigned disk_crc = *(unsigned *)(raw+CHECKSUM);
    /* Never make a damaged native save pass its checksum on load. */
    if (disk_crc != crc(raw+CHECKSUM+4,EXTRA-CHECKSUM-4)) return OK;
    Book *book = temp_alloc(sizeof(Book));
    if (!book) return ERROR;
    unsigned path[5];
    name(path);
    unsigned land = crc(raw+LAND_ID,21);
    int result = prepare_book((char *)path,book);
    if (result == OK) {
        unsigned index = select_bank(book,land,disk_crc);
        Bank *bank = &book->bank[index];
        SELECTED = index+1;
        ZERO(CONFLICTS,CELLS/8);
        ZERO(LIVE_STATES,STATE_BYTES);
        if (bank->land == land && book->magic == FGFD_MAGIC) {
            bridge_rotation_clear();
            if(!bridge_rotation_restore(bank,&book->tops[index]))result=ERROR;
            else {COPY(LIVE_STATES,bank->states,STATE_BYTES);
                if (restore_items((unsigned short *)(raw+ITEMS),bank,CONFLICTS))
                    *(unsigned *)(raw+CHECKSUM) = crc(raw+CHECKSUM+4,EXTRA-CHECKSUM-4);
            }
        }
    }
    if(result==OK)city_load(book,land,disk_crc);
    temp_free(book);
    return result;
}
int delete_furniture_data(void) {
    /* Remove the sidecars with the game's save deletion transaction.
     * Remove an accessible legacy copy first to prevent later resurrection. */
    bridge_transfer_clear();
    bridge_rotation_clear();
    unsigned path[5], old[5];
    name(path);
    legacy_name(old);
    SELECTED = 0;
    ZERO(CONFLICTS,CELLS/8);
    ZERO(LIVE_STATES,STATE_BYTES);
    city_reset();
    unsigned city[5];city_name(city);
    int result=CALL(0x800d34c4,int (*)(const char *))((char*)city);
    if(result==OK)result=CALL(0x800d2e5c,int (*)(const char *))((char*)city);
    if(result!=OK&&result!=MISSING)return result;
    result = probe_legacy((const char *)old);
    if (result == OK) {
        result = CALL(0x800d2e5c,int (*)(const char *))((char *)old);
        if (result != OK && result != MISSING) return result;
    } else if (result != MISSING) return result;
    result = CALL(0x800d34c4,int (*)(const char *))((char *)path);
    if (result == MISSING) return OK;
    if (result != OK) return result;
    return CALL(0x800d2e5c,int (*)(const char *))((char *)path);
}

#undef LIVE_STATES
#define LIVE_STATES (CITY_ACTIVE?(void*)CITY_ACTIVE->states:(void*)0x807ff120)
#include "native_bridge.c"
#include "city_field.c"
