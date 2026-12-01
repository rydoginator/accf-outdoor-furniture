/* Keep the existing game-work headroom; test both aggregate and contiguous memory. */
#define FURNITURE_HEAP_HEADROOM (512u*1024u)
static int furniture_memory_safe(unsigned total,unsigned largest,unsigned required) {
 return total>=FURNITURE_HEAP_HEADROOM && required<=total-FURNITURE_HEAP_HEADROOM && required<=largest;
}
