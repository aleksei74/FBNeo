// Standalone A64 emitter size fixture: -DLSB_FIRST -Isrc/cpu/sh4.

#include <cstdio>
#include <initializer_list>
#include "sh3_arm64_v2.h"
int main(){
 uint64_t gen=0;Sh3V2::GlobalStamp stamp={1,0,&gen};
 for(unsigned k=0;k<4;k++){
  uint16_t ops[20];for(unsigned i=0;i<20;i++)ops[i]=k==0?(i&1?0x6312:0x2132):k==1?(i&1?0x6312:0x2150):k==2?0x6312:0x2150;
  for(unsigned v=0;v<3;v++){
   uint32_t words[Sh3V2::CompactEmitter::ResidentMaxWords];
   Sh3V2::GlobalBuild g={};g.stamp=&stamp;g.trusted=true;g.paged=true;g.c42=true;g.c44=true;g.c46=true;g.fineWatch=g.exactWatch=true;
   g.c47=g.c47Compact=g.c47IO=g.c47Scratch=v!=0;
   g.c48DMA=g.c48Port=g.c48InlineIdle=v==2;
   Sh3V2::CompactEmitter e(words);unsigned fix=0;
   if(!e.BuildResident(ops,20,0x8c000000,20,NULL,0,NULL,fix,false,0,&g))return 1;
   printf("fixture %u mode %u bytes %zu\n",k,v,size_t(e.End()-words)*4);
  }
 }
}
