// Actual generated AArch64 region A/B fixture, independent of game ROMs.
// aarch64-linux-gnu-g++ -O2 -std=c++11 -DLSB_FIRST -Isrc/cpu/sh4 tools/test_sh3_v14_emit.cpp -o /tmp/test_sh3_v14_emit
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <algorithm>
#include <initializer_list>
#include "sh3_arm64_v2.h"
#if !SH3_NATIVE_V2
#error AArch64 little-endian Linux native emitter required
#endif
static void Check(bool ok,const char *why){if(!ok){fprintf(stderr,"FAIL: %s\n",why);exit(1);}}
static uint8_t *maps[8192];
static const void *pages[65536];
alignas(8) static uint16_t data[32768];
struct Result{
	uint32_t r[16],sr,ea;
	uint32_t pc,ppc,pr,budget,ops,blocks,reason,guard,macl,mach,entries,laps,sides,guards,tails,gates;
};
struct Fixture {
	Sh3V2::CodeCache cache;
	uint64_t generations[4]={};
	Sh3V2::GlobalStamp stamp[4]={};
	Sh3V2::V13Member member[4]={};
	uint16_t ops[4][8]={};
	uint32_t offsets[2]={};
	size_t bytes[2]={};
	unsigned n;
	Fixture(unsigned count,bool sequential):n(count){
		const uint32_t base=0x0c000100;
		for(unsigned k=0;k<n;k++){
			stamp[k]={1,0,&generations[k]};
			auto &m=member[k];m.ops=ops[k];m.stamp=&stamp[k];m.pc=base+k*0x20;
			m.body=2;m.count=4;
			ops[k][0]=k==0?0x6693:0x6761; // copy address then load word at member entry
			ops[k][1]=0x7801;
			if(k+1==n){ops[k][0]=0x4010;m.fastDT[0]=true;ops[k][1]=0x7501;}
		}
		if(sequential)member[1].pc=base+4; // nonterminal first member
		for(unsigned k=0;k<n;k++){
			auto &m=member[k];m.next=member[(k+1)%n].pc;
			if(sequential&&k==0){m.count=m.body=2;continue;}
			const int32_t disp=(int32_t(m.next)-int32_t(m.pc+2*m.body+4))/2;
			ops[k][2]=uint16_t(k+1==n?0x8f00|(disp&255):0xa000|(disp&4095));ops[k][3]=0x0009;
		}
		for(unsigned mode=0;mode<2;mode++){
			uint32_t words[Sh3V2::CompactEmitter::ResidentMaxWords];
			Sh3V2::CompactEmitter e(words);Sh3V2::V13Build b={};
			Check(e.BuildV13Loop(member,n,b,mode),"build actual region");
			bytes[mode]=size_t(e.End()-words)*4;
			Check(cache.Publish(words,e.End()-words,offsets[mode]),"publish");
			// Budget/entry failure goes to the original header in the core.
			// Return here instead, preserving the exact exit state for A/B.
			uint32_t stub[]={0xd50324dfu,0x52800010u|((base&65535)<<5),
				0x72a00010u|((base>>16)<<5),0xd65f03c0u},target;
			Check(cache.Publish(stub,4,target),"fallback stub");
			for(unsigned i=0;i<b.fallbackCount;i++)
				Check(cache.PatchBranch(offsets[mode]+unsigned(b.fallback[i]-words)*4,target),"patch fallback");
		}
	}
	Result Run(unsigned mode,unsigned budget,uint32_t address,unsigned count,bool stale=false){
		Result r={};for(unsigned i=0;i<16;i++)r.r[i]=i*0x1234567u;
		r.r[0]=count;r.r[6]=0x0c020100;r.r[9]=address;r.sr=0x30000001;r.ea=0x76543210;
		Sh3V2::ResidentContext c={};
		c.memory={maps,maps,maps,NULL,0,1,member[0].pc,NULL,0,0x13572468};
		c.token=stale?2:1;c.dynamicMap=pages;c.remaining=budget;c.ppc=0xabcdef00;
		c.macl=0x11223344;c.mach=0xaabbccdd;
		fbneo_sh3_v3_enter((const uint8_t*)cache.ExecBase()+offsets[mode],r.r,&r.sr,&r.ea,&c);
		r.pc=c.memory.pc;r.ppc=c.ppc;r.pr=c.memory.pr;r.budget=c.remaining;r.ops=c.ops;r.blocks=c.blocks;
		r.reason=c.reason;r.guard=c.guardAddress;r.macl=c.macl;r.mach=c.mach;
		r.entries=c.v13Entries;r.laps=c.v13Laps;r.sides=c.v13Sides;r.guards=c.v13Guards;r.tails=c.v13Budget;r.gates=c.v13Gate;
		return r;
	}
};
int main(){
	maps[0xc02]=(uint8_t*)data;data[0x80]=0x5678;
	unsigned cases=0;
	for(unsigned n=2;n<=4;n++)for(bool seq:{false,true}){
		Fixture f(n,seq);
		printf("V14 %u-member %s: %zu -> %zu bytes\n",n,seq?"sequential":"branch",f.bytes[0],f.bytes[1]);
		for(unsigned budget=0;budget<=180;budget++)
		for(uint32_t address:{0x0c020100u,0x0c020101u,0x04000100u,0xe0000000u})
		for(unsigned count:{1u,3u,99u}){
			auto a=f.Run(0,budget,address,count),b=f.Run(1,budget,address,count);
			Check(!memcmp(&a,&b,sizeof(a)),"exact original/new native result");++cases;
		}
		auto a=f.Run(0,180,0x0c020100u,9,true),b=f.Run(1,180,0x0c020100u,9,true);
		Check(!memcmp(&a,&b,sizeof(a))&&a.gates==1,"stale entry unchanged");++cases;
	}
	printf("V14 standalone actual A64: %u exact A/B cases PASS\n",cases);
	Fixture f(4,false);
	double elapsed[2][3]={};
	volatile uint64_t checksum=0;
	for(unsigned trial=0;trial<3;trial++)for(unsigned k=0;k<2;k++){
		unsigned mode=(trial+k)&1;
		auto start=std::chrono::steady_clock::now();
		for(unsigned i=0;i<150;i++){auto r=f.Run(mode,100000,0x0c020100u,50000);checksum+=r.ops;}
		elapsed[mode][trial]=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
	}
	for(auto &e:elapsed)std::sort(e,e+3);
	printf("V14 native synthetic medians: %.3f -> %.3f ms, checksum %llu\n",elapsed[0][1],elapsed[1][1],(unsigned long long)checksum);
}
