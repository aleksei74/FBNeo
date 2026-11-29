// C43 regression recovery: exact backing-cell watches and safe pause/resume.
#define SH3_V2_C43_TEST 1
#include "test_sh3_v2_c42.cpp"

static constexpr UINT32 Base=0x8c000000u,Mirror=0x8c800000u;
static std::vector<UINT16> ram;
static void InitFine(bool automatic=false){
	setenv("FBNEO_CV1K_V2_C43","1",1);
	setenv("FBNEO_CV1K_V2_FINE_WATCH","1",1);
	setenv("FBNEO_CV1K_V2_AUTO",automatic?"1":"0",1);
	InitC42(automatic?7:4,true);
	Check(cv1kC43Enabled && cv1kC43FineWatch && cv1kC43Auto==automatic,"C43 policy");
	ram.assign(0x800000/2,0x0009);
	Sh3MapMemory((UINT8*)ram.data(),0xc000000,0xc7fffff,MAP_RAM);
	Sh3MapMemory((UINT8*)ram.data(),0xc800000,0xcffffff,MAP_RAM);
	Sh3SetCv1kTrackedIO();Sh3SetCv1kFastMemory((UINT8*)ram.data(),0x800000,NULL);
}
static unsigned TryAt(UINT32 pc,unsigned cycles=100){
	m_pc=pc;m_sh4_icount=cycles;sh3_end_run=0;
	return Cv1kV2Try(pc,false,true);
}
static void FineCells(){
	InitFine();
	const UINT32 dst=Base+0x400;
	ram[0]=0x7001;ram[1]=0x2131;ram[2]=0x7001;ram[3]=0x0022;
	ram[0x200]=0x7213;ram[0x201]=0x7001;ram[0x202]=0x0022;
	PromoteAt(Base);PromoteAt(dst);
	auto *a=Cv1kC4Find(Base),*b=Cv1kC4Find(dst);
	Check(a&&b&&a->trusted&&b->trusted,"trusted two blocks");
	Check(a->stamp.liveGeneration!=b->stamp.liveGeneration &&
		a->stamp.liveGeneration!=&cv1kV2Generations[a->watch],"separate fine generations");
	Sh3Cv1kFrameFence(true);
	m_r[1]=Mirror+0x300;m_r[3]=0x4567;
	Check(TryAt(Base)==3 && ram[0x180]==0x4567,"native store to unrelated same-page cell");
	Check(TryAt(dst)==2,"second block runs");
	const uint64_t g=*b->stamp.liveGeneration,checks=cv1kV2Stats.globalChecks;
	WW(Mirror+0x302,0x1234);
	Check(*b->stamp.liveGeneration==g && TryAt(dst)==2 &&
		cv1kV2Stats.globalChecks==checks,"interpreter data write no false revalidation");
	m_r[1]=Mirror+0x400;m_r[3]=0xe77f;
	Check(TryAt(Base)==1 && m_pc==Base+2 && ram[0x200]==0x7213,
		"native store to another compiled cell exits before write");
	WW(Mirror+0x400,0xe77f);
	Check(*b->stamp.liveGeneration!=g && TryAt(dst)==0 && !b->active,"alias code write invalidates");
	// Block spans two cells: use conservative coarse generation.
	ram[127]=0x7001;ram[128]=0x7213;ram[129]=0x0022;
	PromoteAt(Base+254);
	auto *cross=Cv1kC4Find(Base+254);
	Check(cross && cross->stamp.liveGeneration==&cv1kV2Generations[cross->watch],
		"cross-cell coarse fallback");
	Check(TryAt(Base+254)==2,"cross-cell execution");
	WW(Mirror+256,0xe77f);
	Check(TryAt(Base+254)==0&&!cross->active,"second cell write invalidates crossing block");
	// Cross-cell bulk write notification covers both cells. A write
	// spanning the page boundary still conservatively fences all.
	const uint64_t x=*Cv1kC43Generation(a->watch,0x4ff),y=*Cv1kC43Generation(a->watch,0x500);
	Cv1kV2NoteWrite(Mirror+0x4ff,3);
	Check(*Cv1kC43Generation(a->watch,0x4ff)==x+1 &&
		*Cv1kC43Generation(a->watch,0x500)==y+1,"bulk cell range");
	const uint64_t opaque=cv1kV2OpaqueEpoch;
	Cv1kV2NoteWrite(Mirror+0xffff,4);
	Check(cv1kV2OpaqueEpoch==opaque+1,"cross-page opaque fallback");
	Sh3Cv1kFrameFence(false);
	Sh3Scan(ACB_WRITE);
	Check(!cv1kC4Count && !cv1kC43CodeCells[Cv1kC43Cell(1,0)] &&
		cv1kC43CodeCells[Cv1kC43Cell(255,0)],"restore clears fine occupancy, preserves opaque guard");
	puts("C43 same-page data stores, mirrored SMC, cell crossing, bulk and restore PASS");
}
static void LegacyWrites(){
	InitFine();
	const UINT32 target=Base+0x400;
	ram[0]=0x2131;ram[1]=0x7001;ram[2]=0xaffc;ram[3]=0x0009;
	ram[0x200]=0x7213;ram[0x201]=0x7001;ram[0x202]=0x0022;
	PromoteAt(Base);PromoteAt(target);
	auto *s=Cv1kV2FindRaw(Base);
	Check(s && cv1kV2Table[s->id-1].repeat,"legacy compact repeat selected");
	auto *t=Cv1kC4Find(target);Check(t,"fine target compiled");
	Sh3Cv1kFrameFence(true);
	Check(TryAt(target)==2,"target first execution");
	const uint64_t gen=*t->stamp.liveGeneration;
	m_r[1]=Mirror+0x400;m_r[3]=0xe77f;
	Check(TryAt(Base,20)>0 && ram[0x200]==0xe77f &&
		*t->stamp.liveGeneration!=gen,"compact audit updates fine cell");
	Check(!TryAt(target)&&!t->active,"legacy native store invalidates target");
	Sh3Cv1kFrameFence(false);
	puts("C43 compact repeat write audit interoperability PASS");
}
static Snapshot StoreLoop(unsigned mode,bool fine,UINT64 &checks,UINT64 &groups,UINT64 &guards){
	setenv("FBNEO_CV1K_V2_FINE_WATCH",fine?"1":"0",1);
	setenv("FBNEO_CV1K_V2_AUTO","0",1);
	InitC42(mode,true);
	ram.assign(0x800000/2,0x0009);
	Sh3MapMemory((UINT8*)ram.data(),0xc000000,0xc7fffff,MAP_RAM);
	Sh3MapMemory((UINT8*)ram.data(),0xc800000,0xcffffff,MAP_RAM);
	Sh3SetCv1kTrackedIO();Sh3SetCv1kFastMemory((UINT8*)ram.data(),0x800000,NULL);
	ram[0]=0x7001;ram[1]=0x2131;ram[2]=0xa00c;ram[3]=0x0009;
	ram[16]=0x7213;ram[17]=0xafed;ram[18]=0x0009;
	m_r[1]=Mirror+0x500;m_r[3]=0x9876;m_pc=Base;
	if(mode){PromoteAt(Base);PromoteAt(Base+32);m_pc=Base;}
	m_sh4_icount=0;
	for(unsigned i=0;i<16;i++){
		Sh3Cv1kFrameFence(true);
		Sh3Run_timerhack(4096);
		Sh3Cv1kFrameFence(false);
	}
	Check(ram[0x280]==0x9876,"store-loop data correct");
	checks=cv1kV2Stats.globalChecks;groups=cv1kV2Stats.globalGroups;guards=cv1kV2Stats.globalGuard;
	return Snap(0);
}
static void StoreLoopCompare(){
	UINT64 c[3],g[3],q[3];
	const auto a=StoreLoop(0,false,c[0],g[0],q[0]);
	const auto b=StoreLoop(4,false,c[1],g[1],q[1]);
	const auto d=StoreLoop(4,true,c[2],g[2],q[2]);
	Compare(a,b,380,0);Compare(a,d,380,1);
	Check(q[1]>100 && q[2]==0 && c[2]<c[1] && g[2]<g[1],
		"fine watch reduces false store guards and validation");
	printf("C43 store loop coarse/fine checks %llu/%llu groups %llu/%llu guard %llu/%llu PASS\n",
		(unsigned long long)c[1],(unsigned long long)c[2],
		(unsigned long long)g[1],(unsigned long long)g[2],
		(unsigned long long)q[1],(unsigned long long)q[2]);
	setenv("FBNEO_CV1K_V2_FINE_WATCH","1",1);
}
static void Adaptive(){
	InitFine(true);
	ram[0]=0x7001;ram[1]=0x7213;ram[2]=0x0022;
	PromoteAt(Base);
	auto *d=Cv1kC4Find(Base);Check(d,"adaptive target");
	Check(!Cv1kC43BadWindow(383689,45591400,285234,120),"mmpork-like efficient window");
	Check(Cv1kC43BadWindow(1200000,36000000,2400000,120),"short expensive window");
	Sh3Cv1kFrameFence(true);Check(TryAt(Base)==2,"before pause");
	Sh3Cv1kFrameFence(false);
	for(unsigned i=1;i<120;i++){
		Sh3Cv1kFrameFence(true);
		cv1kV2Stats.globalGroups+=10000;cv1kV2Stats.globalOps+=300000;
		cv1kV2Stats.globalChecks+=20000;
		Sh3Cv1kFrameFence(false);
	}
	Check(cv1kC43PauseFrames==240 && cv1kV2Stats.c43Switches==1,"bad-window transition");
	const uint64_t groups=cv1kV2Stats.globalGroups;
	Sh3Cv1kFrameFence(true);
	Check(cv1kC43Paused && !cv1kV2WriteWatch && cv1kV2WatchStorage,"paused audit ownership");
	WW(Mirror,0xe77f);m_pc=Base;m_r[7]=0;
	Sh3Run_timerhack(1);
	Check(m_r[7]==0x7f && cv1kV2Stats.globalGroups==groups,"fallback executes live interpreter");
	Check(!TryAt(Base),"no JIT entry while paused");
	Sh3Cv1kFrameFence(false);
	Check(cv1kV2WriteWatch && !cv1kC43Paused,"watch restored");
	cv1kC43PauseFrames=0;
	Sh3Cv1kFrameFence(true);
	Check(!TryAt(Base) && !d->active,"pause write invalidated before resume");
	Sh3Cv1kFrameFence(false);
	// Map mutation during a fallback frame must rebind watch map.
	InitFine(true);ram[0]=0x7001;ram[1]=0x7213;ram[2]=0x0022;PromoteAt(Base);
	cv1kC43PauseFrames=1;
	Sh3Cv1kFrameFence(true);
	Sh3MapMemory((UINT8*)ram.data(),0x1000000,0x100ffff,MAP_WRITE);
	Sh3Cv1kFrameFence(false);
	Check(cv1kV2WriteWatch[0x100]==cv1kV2WriteWatch[0xc00],"resume rebind after mapping");
	// Save-state invalidation during pause must not leak an old map or old code.
	cv1kC43PauseFrames=1;Sh3Cv1kFrameFence(true);Sh3Scan(ACB_WRITE);
	Sh3Cv1kFrameFence(false);
	Check(cv1kV2WriteWatch==cv1kV2WatchStorage && !cv1kC4Count &&
		!cv1kV2WriteWatch[0xc00],"paused restore");
	Cv1kV2Reset();Sh3MapInit();
	puts("C43 adaptive pause, live interpreter, remap, restore and resume PASS");
}
#ifndef SH3_V2_C44_TEST
int main(){
	setenv("FBNEO_CV1K_V2_C44","0",1);
	setvbuf(stdout,NULL,_IOLBF,0);
	setenv("FBNEO_CV1K_V2_C43","1",1);
	setenv("FBNEO_CV1K_V2_FINE_WATCH","1",1);
	setenv("FBNEO_CV1K_V2_AUTO","0",1);
	FineCells();LegacyWrites();
	GlobalSMC();FrameFence();RepeatOnly();
	for(unsigned k=0;k<=10;k++){
		const auto a=GlobalCase(k,0),b=GlobalCase(k,4);
		for(unsigned i=0;i<a.size();i++)Compare(a[i],b[i],340+k,i);
	}
	for(bool unsupported:{false,true}){
		const auto a=MixedCase(0,false,unsupported,false),b=MixedCase(4,true,unsupported,false);
		for(unsigned i=0;i<a.size();i++)Compare(a[i],b[i],360+unsupported,i);
	}
	for(unsigned i=0;i<15;i++){
		const auto a=SlotCase(0,i),b=SlotCase(4,i);
		for(unsigned j=0;j<a.size();j++)Compare(a[j],b[j],370+i,j);
	}
	StoreLoopCompare();Adaptive();
	puts("C43 664 differential slices and watch/auto tests PASS");
	return 0;
}

#endif
