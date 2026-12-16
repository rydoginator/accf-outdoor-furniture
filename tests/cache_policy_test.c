#include <assert.h>
#include <stdio.h>
#include "../changes/src/include/memory_policy.h"
#define MiB (1024u*1024u)
int main(void){
 assert(furniture_cache_budget(2*MiB,2*MiB)==0);
 assert(furniture_cache_budget(4*MiB,256*1024)==0);
 assert(furniture_cache_budget(64*MiB,64*MiB)<=4*MiB);
 assert(furniture_cache_space(200000,150000,130000));
 assert(!furniture_cache_space(200000,100000,130000));
 for(unsigned total=0;total<=64*MiB;total+=4096){
 unsigned n=furniture_cache_budget(total,total);
 assert(!n||(n<=total/2&&n+4096<=total-2*MiB&&n<=4*MiB&&n>=512*1024));
 }
 puts("Cache budget and allocation checks PASS");
}
