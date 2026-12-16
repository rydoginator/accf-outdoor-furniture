/* Keep the existing game-work headroom; test both aggregate and contiguous memory. */
#define FURNITURE_HEAP_HEADROOM (512u*1024u)
static int furniture_memory_safe(unsigned total,unsigned largest,unsigned required) {
 return total>=FURNITURE_HEAP_HEADROOM && required<=total-FURNITURE_HEAP_HEADROOM && required<=largest;
}

/* Reserve at most half of otherwise free MEM2, never the last 2 MiB.
 * The child heap is optional; leave room for native actor/audio allocations. */
#define FURNITURE_CACHE_MAX (4u*1024u*1024u)
#define FURNITURE_CACHE_MIN (512u*1024u)
#define FURNITURE_ROOT_RESERVE (2u*1024u*1024u)
static unsigned furniture_cache_budget(unsigned total,unsigned largest) {
 unsigned available=total>FURNITURE_ROOT_RESERVE?total-FURNITURE_ROOT_RESERVE:0;
 if(available>total/2)available=total/2;
 if(available>FURNITURE_CACHE_MAX)available=FURNITURE_CACHE_MAX;
 if(available>largest)available=largest;
 /* Native child heap header and alignment. */
 if(available<=4096u)return 0;
 available=(available-4096u)&~4095u;
 return available>=FURNITURE_CACHE_MIN?available:0;
}
static int furniture_cache_space(unsigned total,unsigned largest,unsigned required) {
 return required<=largest && required<=total;
}
