// C46: exact halfword occupancy, classified guard exits and host index.
#define SH3_V2_C46_TEST 1
#include "test_sh3_v2_c45.cpp"
static void Init46(bool on=true,bool automatic=false){
	setenv("FBNEO_CV1K_V2_C46",on?"1":"0",1);
	setenv("FBNEO_CV1K_V2_EXACT_WATCH","1",1);
	setenv("FBNEO_CV1K_V2_WATCH_HASH","1",1);
	Init45(true,automatic);
	Check(cv1kC46Enabled==on && cv1kC46ExactWatch==on && cv1kC46PageHash==on,"C46 mode");
}
static void ExactStore(unsigned size){
	Init46();
	ram[0]=0x7001;ram[1]=0x2130|size;ram[2]=0x7213;ram[3]=0x0022;
	// Only the second halfword of an aligned long is compiled code.
	Simple(ram.data()+0x41);
	PromoteAt(Base);PromoteAt(Base+0x82);
	auto *a=Cv1kC4Find(Base),*b=Cv1kC4Find(Base+0x82);
	Check(a&&b&&a->trusted&&b->trusted,"registered blocks");
	Sh3Cv1kFrameFence(true);
	m_r[1]=Mirror+0x40;m_r[3]=0x12345678;
	Check(TryAt(Base)==3 && cv1kV2Stats.c46PreciseStores==1,"same-cell data native");
	if(!size)Check(RB(Mirror+0x40)==0x78,"byte lane");
	if(size==1)Check(RW(Mirror+0x40)==0x5678,"word");
	if(size==2)Check(RL(Mirror+0x40)==0x12345678,"long halfword order");
	const UINT32 dest=Mirror+(size==2?0x80:0x82);
	const UINT16 prev=ram[0x41],prev2=ram[0x40];
	m_r[1]=dest;m_r[3]=0x87654321;
	Check(TryAt(Base)==1 && m_pc==Base+2 && ram[0x41]==prev &&
		ram[0x40]==prev2 && cv1kV2Stats.c46Guard[Sh3V2::GuardWatch]==1,"code overlap rejected");
	if(!size){
		m_r[1]=Mirror+0x83;
		Check(TryAt(Base)==1 && ram[0x41]==prev &&
			cv1kV2Stats.c46Guard[Sh3V2::GuardWatch]==2,"other byte of same halfword rejected");
	}
	if(size==2){
		m_r[1]=Mirror+0x41;
		Check(TryAt(Base)==1 && cv1kV2Stats.c46Guard[Sh3V2::GuardAlign]==1,"unaligned guard");
	}
	m_r[1]=0xf0000000;
	Check(TryAt(Base)==1 && cv1kV2Stats.c46Guard[Sh3V2::GuardP4]==1,"P4 guard");
	m_r[1]=0x84000000;
	Check((uintptr_t)MemMapW[0x400]<SH3_MAXHANDLER,"handler mapping");
	Check(TryAt(Base)==1 && cv1kV2Stats.c46Guard[Sh3V2::GuardHandler]==1,"handler guard");
	Sh3Cv1kFrameFence(false);
	// Code occupancy and the host hash must be reset with published code.
	const unsigned id=a->watch;
	Sh3Scan(ACB_WRITE);
	Check(!cv1kV2WatchCount && !cv1kC46CodeBits[id*Cv1kC46Bytes] &&
		cv1kC46CodeBits[255*Cv1kC46Bytes]==255,"reset exact occupancy");
	for(unsigned v:cv1kC46WatchIndex)Check(!v,"reset host index");
}
static void OpaqueAndLookahead(){
	Init46();
	// A write mapping whose host pointer is shifted relative to the
	// code backing must not use the exact shortcut.
	Sh3MapMemory((UINT8*)ram.data()+2,0x1000000,0x100ffff,MAP_WRITE);
	ram[0]=0x7001;ram[1]=0x2131;ram[2]=0x7213;ram[3]=0x0022;
	PromoteAt(Base);
	Check(cv1kV2WriteWatch[0x100]==255,"overlap is opaque");
	Sh3Cv1kFrameFence(true);m_r[1]=0x81000040;m_r[3]=0x1234;
	Check(TryAt(Base)==1 && cv1kV2Stats.c46Guard[Sh3V2::GuardWatch]==1 &&
		!cv1kV2Stats.c46PreciseStores && ram[0x21]==0x0009,"opaque write rejected");
	Sh3Cv1kFrameFence(false);

	Init46();cv1kDataLoopsEnabled=cv1kDataFullEnabled=cv1kInterpLoopsEnabled=true;
	memcpy(ram.data(),literal45,sizeof(literal45));ram[11]=0x0009;
	ram[128]=0x7001;ram[129]=0x2131;ram[130]=0x7213;ram[131]=0x0022;
	PromoteAt(Base);PromoteAt(Base+256);
	auto *d=Cv1kC4Find(Base);
	Check(d&&d->verifyCount==12&&d->count==2,"lookahead compiled");
	Sh3Cv1kFrameFence(true);m_r[1]=Mirror+22;m_r[3]=literal45[11];
	Check(TryAt(Base+256)==1 && ram[11]==0x0009 &&
		cv1kV2Stats.c46Guard[Sh3V2::GuardWatch]==1,"nonexecuted lookahead protected");
	WW(Mirror+22,literal45[11]);
	Check(!TryAt(Base) && !d->active,"lookahead invalidated after authoritative write");
	Sh3Cv1kFrameFence(false);
	puts("C46 ambiguous mapping and lookahead coverage PASS");
}
static void HashIndex(){
	Init46();
	// Many distinct host bases sharing a hash bucket: exact pointers,
	// never truncated host tags, must determine the watch ID.
	auto *base=(UINT8*)ram.data();
	for(unsigned i=0;i<254;i++)Check(Cv1kV2WatchCode(base+i*16)==i+1,"watch registration");
	for(unsigned i=254;i-->0;)Check(Cv1kV2WatchCode(base+i*16)==i+1,"colliding watch lookup");
	Check(!Cv1kV2WatchCode(base+254*16),"bounded capacity");
	Cv1kV2WatchClear();
	Check(Cv1kV2WatchCode(base+253*16)==1,"index reuse");
	puts("C46 254 colliding pinned watch IDs, capacity and reset PASS");
}
static Snapshot SameCellLoop(unsigned mode,bool enabled,UINT64 &guards,UINT64 &groups,UINT64 &precise){
	setenv("FBNEO_CV1K_V2_C46",enabled?"1":"0",1);
	setenv("FBNEO_CV1K_V2_EXACT_WATCH","1",1);
	setenv("FBNEO_CV1K_V2_AUTO","0",1);
	InitC42(mode,true);
	ram.assign(0x800000/2,0x0009);
	Sh3MapMemory((UINT8*)ram.data(),0xc000000,0xc7fffff,MAP_RAM);
	Sh3MapMemory((UINT8*)ram.data(),0xc800000,0xcffffff,MAP_RAM);
	Sh3SetCv1kTrackedIO();Sh3SetCv1kFastMemory((UINT8*)ram.data(),0x800000,NULL);
	ram[0]=0x7001;ram[1]=0x2131;ram[2]=0xa00c;ram[3]=0x0009;
	ram[16]=0x7213;ram[17]=0xafed;ram[18]=0x0009;
	m_r[1]=Mirror+0x80;m_r[3]=0x9876;m_pc=Base;
	if(mode){PromoteAt(Base);PromoteAt(Base+32);m_pc=Base;}
	m_sh4_icount=0;
	for(unsigned i=0;i<16;i++){
		Sh3Cv1kFrameFence(true);Sh3Run_timerhack(4096);Sh3Cv1kFrameFence(false);
	}
	Check(ram[0x40]==0x9876,"same-cell store loop result");
	guards=cv1kV2Stats.globalGuard;groups=cv1kV2Stats.globalGroups;precise=cv1kV2Stats.c46PreciseStores;
	return Snap(0);
}
#ifndef SH3_V2_C47_TEST
int main(){
	setenv("FBNEO_CV1K_V2_C47","0",1);
	setvbuf(stdout,NULL,_IOLBF,0);
	for(unsigned size=0;size<3;size++)ExactStore(size);
	puts("C46 byte/word/long, alias, second-halfword overlap, P4/align/handler guards PASS");
	OpaqueAndLookahead();HashIndex();
	UINT64 q[3],g[3],p[3];
	const auto a=SameCellLoop(0,false,q[0],g[0],p[0]),b=SameCellLoop(4,false,q[1],g[1],p[1]),
		c=SameCellLoop(4,true,q[2],g[2],p[2]);
	Compare(a,b,480,0);Compare(a,c,480,1);
	Check(q[1]>100 && !q[2] && p[2]>100 && g[2]<g[1],"exact occupancy reduces false guards");
	printf("C46 same-cell loop guards %llu/%llu groups %llu/%llu precise %llu PASS\n",
		(unsigned long long)q[1],(unsigned long long)q[2],(unsigned long long)g[1],(unsigned long long)g[2],(unsigned long long)p[2]);
	setenv("FBNEO_CV1K_V2_C46","1",1);
	Coherence();PauseCoherence();Kernels();FineCells();LegacyWrites();StoreLoopCompare();GlobalSMC();FrameFence();
	for(unsigned k=0;k<=10;k++){
		const auto x=GlobalCase(k,0),y=GlobalCase(k,4);
		for(unsigned i=0;i<x.size();i++)Compare(x[i],y[i],490+k,i);
	}
	RelativeEncodings();OddAndGuard();
	puts("C46 exact guard and previous coherence/branch tests PASS");
	return 0;
}

#endif
