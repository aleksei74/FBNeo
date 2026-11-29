// C47: compact guard tail, explicit MMIO/scratch contracts, sampled exits.
#define SH3_V2_C47_TEST 1
#include "test_sh3_v2_c46.cpp"
static INT32 busy47;
static unsigned read47calls;
static UINT32 __fastcall Read47(UINT32 a){
	++read47calls;
	if(a==0x18000010){if(busy47){Sh3BurnCycles(11);return 0;}return 16;}
	if(a==0x18000024||a==0x18000028)return 0xffffffff;
	return 0x31415926;
}
static UINT32 __fastcall Other47(UINT32){++read47calls;return 0x12345678;}
static std::vector<UINT8> scratch47;
static void Init47(bool enabled=true){
	setenv("FBNEO_CV1K_V2_C47",enabled?"1":"0",1);
	setenv("FBNEO_CV1K_V2_COMPACT_GUARD","1",1);
	setenv("FBNEO_CV1K_V2_PURE_IO","1",1);
	setenv("FBNEO_CV1K_V2_SCRATCH","1",1);
	setenv("FBNEO_CV1K_V2_IO_PROFILE","1",1);
	Init46();
	Check(cv1kC47Enabled==enabled,"C47 mode");
	busy47=0;read47calls=0;
}
static void RegisterIO(){
	Sh3MapHandler(0,0x18000000,0x1800ffff,MAP_READ);
	Sh3SetReadLongHandler(0,Read47);
	Sh3SetCv1kTrackedIO();Sh3SetCv1kFastMemory((UINT8*)ram.data(),0x800000,NULL);
	Sh3SetCv1kReadyRead(&busy47,Read47);
	Check(cv1kC47Busy==&busy47,"registered ready-read contract");
}
static void IORead(){
	Init47();RegisterIO();
	ram[0]=0x7001;ram[1]=0x6312;ram[2]=0x7213;ram[3]=0x0022;
	PromoteAt(Base);
	Sh3Cv1kFrameFence(true);
	for(UINT32 a:{0x98000010u,0x18000024u,0xb8000028u}){
		m_r[1]=a;m_r[3]=0xaaaaaaaa;m_r[2]=5;m_ea=0x22222222;
		Check(TryAt(Base)==3 && m_r[3]==((a&AM)==0x18000010?16u:0xffffffffu)
			&& m_r[2]==24 && m_ea==a && m_sh4_icount==97,"pure read value, EA, cycles and following op");
	}
	Check(!read47calls && cv1kV2Stats.c47DirectIO==3,"three native pure reads");
	busy47=1;m_r[1]=0x18000010;m_r[3]=0xabcdef01;m_ea=0x11111111;
	Check(TryAt(Base)==1 && m_pc==Base+2 && m_r[3]==0xabcdef01 &&
		m_sh4_icount==99 && m_ea==0x11111111 && !read47calls,"busy read leaves exact fallback");
	const unsigned before=m_sh4_icount;
	m_pc=Base+4;execute_one(0x6312);
	Check(read47calls==1 && m_r[3]==0 && m_sh4_icount==INT32(before)-11,"busy original cycle burn");
	busy47=0;m_r[1]=0x18000050;
	Check(TryAt(Base)==1 && read47calls==1,"dynamic DIP/read remains original");
	Sh3Cv1kFrameFence(false);
	Sh3SetReadLongHandler(0,Other47);
	Check(!cv1kC47Busy,"handler replacement revokes registration");
	// Relearn after map/handler mutation, even if old source is unchanged.
	Cv1kV2InvalidateAll();PromoteAt(Base);
	Sh3Cv1kFrameFence(true);m_r[1]=0x18000010;
	Check(TryAt(Base)==1 && cv1kV2Stats.c46Guard[Sh3V2::GuardHandler]>=3,"changed handler cannot bypass");
	Sh3Cv1kFrameFence(false);
	puts("C47 ready/constant long reads, alias, busy-cycle and handler replacement PASS");
}
static void RegisterScratch(bool alias=false){
	scratch47.assign(0x10000,0); // padded host fixture, guest contract is only 16KiB
	Sh3MapMemory(scratch47.data(),0xf0000000,0xf0003fff,MAP_RAM);
	if(alias)Sh3MapMemory(scratch47.data(),0x1000000,0x100ffff,MAP_RAM);
	Sh3SetCv1kTrackedIO();Sh3SetCv1kFastMemory((UINT8*)ram.data(),0x800000,NULL);
	Sh3SetCv1kCacheRAM(scratch47.data(),0x4000);
	Check(cv1kV2ScratchRam==(uintptr_t)scratch47.data(),"registered scratch");
}
static void Scratch(unsigned size){
	Init47();RegisterScratch();
	ram[0]=0x7001;ram[1]=0x2130|size;ram[2]=0x6410|size;ram[3]=0x7213;ram[4]=0x0022;
	PromoteAt(Base);
	Sh3Cv1kFrameFence(true);
	const UINT32 a=0xf0004000-(1u<<size);
	const UINT64 opaque=cv1kV2OpaqueEpoch;
	m_r[1]=a;m_r[3]=0x12345678;m_r[4]=0;
	Check(TryAt(Base)==4 && m_r[4]==(size==0?0x78u:size==1?0x5678u:0x12345678u) &&
		m_ea==a && m_sh4_icount==96,"scratch native read/write endian and bounds");
	Check(cv1kV2Stats.c47DirectScratch==2 && cv1kV2OpaqueEpoch==opaque &&
		!cv1kV2WriteWatch[Cv1kV2WatchMapSize],"scratch sentinel and opaque epoch");
	m_r[1]=0xf0004000;m_r[3]=0x77777777;
	Check(TryAt(Base)==1 && m_pc==Base+2 && cv1kV2Stats.c46Guard[Sh3V2::GuardP4]==1,"scratch end guard");
	m_r[1]=0xff000010;
	Check(TryAt(Base)==1 && cv1kV2Stats.c46Guard[Sh3V2::GuardP4]==2,"unregistered P4 guard");
	if(size){m_r[1]=0xf0000001;Check(TryAt(Base)==1 && cv1kV2Stats.c46Guard[Sh3V2::GuardP4]==3,"unaligned scratch guard");}
	Sh3Cv1kFrameFence(false);
}
static void ScratchAlias(){
	Init47();RegisterScratch(true);
	ram[0]=0x7001;ram[1]=0x2132;ram[2]=0x7213;ram[3]=0x0022;
	Simple((UINT16*)scratch47.data());PromoteAt(0x81000000);PromoteAt(Base);
	Check(cv1kV2ScratchWatched,"compiled alias disables direct scratch");
	Sh3Cv1kFrameFence(true);m_r[1]=0xf0000040;m_r[3]=0x87654321;
	Check(TryAt(Base)==1 && !cv1kV2Stats.c47DirectScratch,"watched alias uses interpreter");
	Sh3Cv1kFrameFence(false);
}
static void DelaySlot(){
	Init47();RegisterIO();
	ram[0]=0x7001;ram[1]=0xa00d;ram[2]=0x6312;
	ram[16]=0x7213;ram[17]=0x0022;
	PromoteAt(Base); // branch + load slot
	Sh3Cv1kFrameFence(true);m_r[1]=0x18000010;
	Check(TryAt(Base)==3 && m_pc==Base+32 && m_r[3]==16 && m_ea==0x18000010 && m_sh4_icount==96,"pure read in delayed branch");
	busy47=1;m_r[1]=0x18000010;m_r[3]=0x87654321;m_ea=0x31415926;
	Check(TryAt(Base)==1 && m_pc==Base+2 && m_r[3]==0x87654321 && m_ea==0x31415926 &&
		m_sh4_icount==99,"guarded delayed slot leaves original branch");
	Sh3Cv1kFrameFence(false);
	puts("C47 delayed-slot direct read and atomic busy fallback PASS");
}
static void Profile(){
	Init47();RegisterIO();
	ram[0]=0x7001;ram[1]=0x6312;ram[2]=0x7213;ram[3]=0x0022;
	PromoteAt(Base);
	Sh3Cv1kFrameFence(true);
	for(unsigned i=0;i<512;i++){
		m_r[1]=0x90000000;Check(TryAt(Base)==1,"sampled handler fallback");
	}
	Check(cv1kV2Stats.c47Samples==4 && cv1kV2Stats.c47Region[0x10]==4,"staggered sampled region");
	bool found=false;
	for(auto &h:cv1kC47Hot)if(h.count){Check(h.pc==Base+2&&h.op==0x6312&&h.address==0x10000000&&h.count==4,"exact address and opcode sample");found=true;}
	Check(found,"hot entry");
	Sh3Cv1kFrameFence(false);puts("C47 sampled exact PC/opcode/address PASS");
}
static void CompactSize(){
	UINT16 ops[20];for(unsigned i=0;i<20;i++)ops[i]=i&1?0x6312:0x2132;
	uint64_t generation=0;Sh3V2::GlobalStamp stamp={1,0,&generation};
	unsigned bytes[2]={};
	for(unsigned v=0;v<2;v++){
		UINT32 words[Sh3V2::CompactEmitter::ResidentMaxWords];
		Sh3V2::GlobalBuild g={};g.stamp=&stamp;g.trusted=true;g.paged=true;g.c42=true;g.c44=true;g.c46=true;
		g.fineWatch=g.exactWatch=true;g.c47=g.c47Compact=g.c47IO=v!=0;
		// Measure compact guard with scratch disabled, then account
		// for the additional optional P4 rescue at each access.
		Sh3V2::CompactEmitter emit(words);unsigned fix=0;
		Check(emit.BuildResident(ops,20,Base,20,NULL,0,NULL,fix,false,0,&g),"guard size fixture");
		bytes[v]=(emit.End()-words)*4;
	}
	Check(bytes[1]<bytes[0],"shared tail is smaller");
	printf("C47 20-op memory fixture code bytes %u/%u PASS\n",bytes[0],bytes[1]);
}
#ifndef SH3_V2_C48_TEST
int main(){
	setenv("FBNEO_CV1K_V2_C48","0",1);
	setvbuf(stdout,NULL,_IOLBF,0);
	IORead();for(unsigned size=0;size<3;size++)Scratch(size);ScratchAlias();
	puts("C47 scratch byte/word/long, bounds, alignment and watched alias PASS");
	DelaySlot();Profile();CompactSize();
	for(unsigned size=0;size<3;size++)ExactStore(size);
	OpaqueAndLookahead();HashIndex();
	UINT64 q[3],g[3],p[3];
	const auto a=SameCellLoop(0,false,q[0],g[0],p[0]),b=SameCellLoop(4,false,q[1],g[1],p[1]),
		c=SameCellLoop(4,true,q[2],g[2],p[2]);
	Compare(a,b,500,0);Compare(a,c,500,1);
	Check(q[1]>100 && !q[2] && p[2]>100,"exact stores retained");
	setenv("FBNEO_CV1K_V2_C46","1",1);
	Coherence();PauseCoherence();Kernels();FineCells();LegacyWrites();StoreLoopCompare();GlobalSMC();FrameFence();
	for(unsigned k=0;k<=10;k++){
		const auto x=GlobalCase(k,0),y=GlobalCase(k,4);
		for(unsigned i=0;i<x.size();i++)Compare(x[i],y[i],510+k,i);
	}
	RelativeEncodings();OddAndGuard();
	puts("C47 all targeted and previous differential tests PASS");
	return 0;
}

#endif
