// Standalone A64 emitter checks: -DLSB_FIRST -Isrc/cpu/sh4.

#include <cstdio>
#include <initializer_list>
#include <cassert>
#include "sh3_arm64_v2.h"
static int Sizes(){
 uint16_t ops[20];for(unsigned i=0;i<20;i++)ops[i]=i&1?0x6312:0x2132;
 uint64_t generation=0;Sh3V2::GlobalStamp stamp={1,0,&generation};
 size_t bytes[3]={};
 for(unsigned v=0;v<3;v++){
  uint32_t words[Sh3V2::CompactEmitter::ResidentMaxWords];
  Sh3V2::GlobalBuild g={};g.stamp=&stamp;g.trusted=true;g.paged=true;g.c42=true;g.c44=true;g.c46=true;
  g.fineWatch=g.exactWatch=true;g.c47=g.c47Compact=g.c47IO=v!=0;g.c47Scratch=v==2;
  Sh3V2::CompactEmitter e(words);unsigned fix=0;
  if(!e.BuildResident(ops,20,0x8c000000,20,NULL,0,NULL,fix,false,0,&g))return 1;
  bytes[v]=size_t(e.End()-words)*4;
  printf("C47 size mode %u bytes %zu\n",v,bytes[v]);
 }
 return bytes[1]<bytes[0]&&bytes[2]<bytes[0]?0:1;
}

static void Idle(){
 static uint8_t *maps[8192];alignas(8) static uint32_t ram[16384];
 uint64_t gen=0;Sh3V2::GlobalStamp stamp={1,0,&gen};
 uint16_t ops[]={0x6312,0x7001};
 uint32_t words[Sh3V2::CompactEmitter::ResidentMaxWords],offset;
 Sh3V2::GlobalBuild g={};g.stamp=&stamp;g.trusted=true;g.c42=true;g.c44=true;g.c46=true;
 g.c47=g.c47Compact=g.c47IO=g.c47Scratch=true;g.fineWatch=g.exactWatch=true;
 Sh3V2::CompactEmitter e(words);unsigned fix=0;
 assert(e.BuildResident(ops,2,0x8c000000,2,NULL,0,NULL,fix,false,0,&g));
 Sh3V2::CodeCache cache;assert(cache.Publish(words,e.End()-words,offset));
 ram[4]=0x56781234;
 for(unsigned mode=0;mode<4;mode++){
  maps[0xc00]=(uint8_t*)(uintptr_t)(mode==2?2:1);
  uint32_t r[16]={},sr=0,ea=0x11223344;
  r[1]=mode==1?0x8c000014:0x8c000010;
  Sh3V2::ResidentContext c={};
  c.memory={maps,maps,maps,NULL,0,1,0x8c000000,mode==3?NULL:(uint8_t*)ram,0xc000014,0};
  c.token=1;c.frameToken=1;c.remaining=100;c.ppc=0x31415926;c.ioHelper=(const void*)&fbneo_sh3_c47_io;
  fbneo_sh3_v3_enter((const uint8_t*)cache.ExecBase()+offset,r,&sr,&ea,&c);
  if(mode==0)assert(c.ops==2&&c.remaining==98&&r[3]==0x12345678&&r[0]==1&&ea==r[1]&&c.directIdle==1);
  else assert(!c.ops&&c.remaining==100&&c.ppc==0x31415926&&c.memory.pc==0x8c000000&&c.reason==23&&c.guardAddress==r[1]&&r[3]==0&&ea==0x11223344&&!c.directIdle);
 }
 puts("C47 idle-page native alias, exact excluded address, wrong handler, revoked pointer, zero-op PPC PASS");
}

int main(){if(Sizes())return 1;Idle();return 0;}
