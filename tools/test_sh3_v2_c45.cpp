// C45 independent scoped backing verification and kernel classification.
#define SH3_V2_C45_TEST 1
#include "test_sh3_v2_c44.cpp"
static std::vector<UINT16> rom45;
static void Init45(bool on=true,bool autoMode=false){
	setenv("FBNEO_CV1K_V2_C44","1",1);
	setenv("FBNEO_CV1K_V2_C45",on?"1":"0",1);
	setenv("FBNEO_CV1K_V2_COHERENT_RAM","1",1);
	setenv("FBNEO_CV1K_V2_COHERENT_ROM","1",1);
	setenv("FBNEO_CV1K_V2_KERNEL","1",1);
	InitFine(autoMode);
	Check(cv1kC45Enabled==on,"C45 policy");
}
static void Simple(UINT16 *p){p[0]=0x7001;p[1]=0x7213;p[2]=0x0022;}
static void Coherence(){
	Init45();
	const UINT32 dst=Base+0x400,rompc=0x80000000;
	rom45.assign(0x400000/2,0x0009);
	Sh3MapMemory((UINT8*)rom45.data(),0,0x3fffff,MAP_ROM);
	Sh3SetCv1kTrackedIO();Sh3SetCv1kFastMemory((UINT8*)ram.data(),0x800000,(UINT8*)rom45.data());
	Simple(ram.data());Simple(ram.data()+0x200);Simple(rom45.data());
	PromoteAt(Base);PromoteAt(dst);PromoteAt(rompc);
	auto *a=Cv1kC4Find(Base),*b=Cv1kC4Find(dst),*r=Cv1kC4Find(rompc);
	Check(a&&b&&r&&a->coherent==1&&b->coherent==1&&r->coherent==2,"classified RAM and ROM");
	Sh3Cv1kFrameFence(true);
	Check(TryAt(Base)==2 && TryAt(dst)==2 && TryAt(rompc)==2,"initial entries");
	Sh3Cv1kFrameFence(false);
	const uint64_t checks=cv1kV2Stats.globalChecks,token=cv1kC45Token;
	for(unsigned i=0;i<120;i++){
		Sh3Cv1kFrameFence(true);
		Check(TryAt(Base)==2 && TryAt(dst)==2 && TryAt(rompc)==2,"coherent frame entries");
		Sh3Cv1kFrameFence(false);
	}
	Check(cv1kV2Stats.globalChecks==checks && cv1kC45Token==token,"unchanged frames avoid block verification");
	ram[0x200]=0xe77f;rom45[0]=0xe76f;
	Sh3Cv1kFrameFence(true);
	Check(TryAt(Base)==2 && cv1kV2Stats.globalChecks==checks,"unrelated cell unaffected");
	Check(!TryAt(dst)&&!b->active && !TryAt(rompc)&&!r->active,"external RAM and ROM changes caught");
	// ABA: tracked B is compiled in this frame, raw A is restored after
	// frame end. The end snapshot must remember B, not the old A.
	WW(Mirror,0xe77f);
	Check(!TryAt(Base)&&!a->active,"tracked mirror invalidates");
	PromoteAt(Base);a=Cv1kC4Find(Base);
	Check(a&&TryAt(Base)==2,"recompiled B");
	Sh3Cv1kFrameFence(false);
	ram[0]=0x7001;
	Sh3Cv1kFrameFence(true);
	Check(!TryAt(Base)&&!a->active,"ABA tracked/recompiled/external write");
	PromoteAt(Base);a=Cv1kC4Find(Base);
	Check(TryAt(Base)==2,"recompiled A");
	// Opaque in-scope mutation uses the original full token fence.
	ram[0]=0xe77f;Cv1kV2NoteOpaqueWrite();
	Check(!TryAt(Base)&&!a->active,"opaque in-frame mutation");
	Sh3Cv1kFrameFence(false);
	ram[0]=0x7001;PromoteAt(Base);a=Cv1kC4Find(Base);
	Check(TryAt(Base)==2,"unscoped execution");
	ram[0]=0xe77f;++cv1kV2SliceEpoch;
	Check(!TryAt(Base)&&!a->active,"unscoped strict verification");
	ram[0]=0x7001;PromoteAt(Base);a=Cv1kC4Find(Base);
	Sh3Cv1kFrameFence(true);Check(TryAt(Base)==2,"before remap");
	Sh3MapMemory((UINT8*)ram.data(),0xc000000,0xc00ffff,MAP_RAM);
	Check(!TryAt(Base)&&!a->active,"remap rejects prior compiled block");
	Sh3Cv1kFrameFence(false);
	Sh3Scan(ACB_WRITE);
	for(auto *p:cv1kC45Shadow)Check(!p,"restore frees shadow");
	puts("C45 ROM/RAM classification, 120 unchanged frames, alias/ABA/opaque/raw/remap/restore PASS");
}
static void PauseCoherence(){
	Init45(true,true);Simple(ram.data());PromoteAt(Base);
	auto *d=Cv1kC4Find(Base);
	Sh3Cv1kFrameFence(true);Check(TryAt(Base)==2,"before adaptive pause");Sh3Cv1kFrameFence(false);
	cv1kC43PauseFrames=2;
	for(unsigned i=0;i<2;i++){
		Sh3Cv1kFrameFence(true);Check(cv1kC43Paused,"paused");
		WW(Mirror,0xe77f);Sh3Cv1kFrameFence(false);
	}
	Sh3Cv1kFrameFence(true);
	Check(!TryAt(Base)&&!d->active,"pause writes invalidate coherent block before resume");
	Sh3Cv1kFrameFence(false);puts("C45 adaptive pause and resume PASS");
}
static const UINT16 literal45[]={0x4711,0x8b35,0x6254,0x2320,0x7301,0x4610,0x8d20,0x6073,0x300c,0x4410,0x8ff4,0x670e};
static void Kernels(){
	Init45();cv1kDataLoopsEnabled=cv1kDataFullEnabled=cv1kInterpLoopsEnabled=true;
	Cv1kDataPlan p={};
	Check(Cv1kDataDecode(p,literal45,12,1),"reference literal recognized");
	memcpy(ram.data(),literal45,sizeof(literal45));ram[11]=0x0009;
	PromoteAt(Base);auto *d=Cv1kC4Find(Base);
	Check(d&&d->body==1&&d->count==2&&d->verifyCount==12&&d->coherent==1,
		"nonkernel CMP/PZ and forward BF compiled with lookahead");
	Sh3Cv1kFrameFence(true);m_r[7]=0xffffffffu;
	Check(TryAt(Base)==2,"ordinary CMP/PZ branch runs");Sh3Cv1kFrameFence(false);
	// Change only a byte beyond executed instructions; the old negative
	// structural decision must become invalid before the next entry.
	ram[11]=literal45[11];Sh3Cv1kFrameFence(true);
	Check(!TryAt(Base)&&!d->active,"lookahead raw edit invalidates");
	Cv1kV2Learn learn={};learn.pc=Base;
	Cv1kC4Compile(Base,ram.data(),64,learn);
	Check(!Cv1kC4Find(Base)&&cv1kV2Stats.c45CmpProtected,"true literal retained");
	Sh3Cv1kFrameFence(false);
	// A scheduled copy loop must stay with the existing interpreter
	// helper; a plain compare loop of the same length need not.
	const UINT16 copy[]={0x6254,0x2320,0x4610,0x8ffb,0x7301};
	Check(Cv1kDataDecode(p,copy,5,3),"reference scheduled copy recognized");
	Check(!Cv1kC45ReleaseBranch(copy,3,5,Base),"scheduled copy protected");
	const UINT16 normal[]={0x7001,0x7213,0x3300,0x8ffb,0x7401};
	Check(Cv1kC45ReleaseBranch(normal,3,5,Base),"ordinary delayed BF released");
	Check(!Cv1kC45ReleaseBranch(normal+3,0,2,Base+6),"unseen backward head conservative");
	const UINT16 dt[]={0x7001,0x4210,0x8ffc,0x0009};
	Check(!Cv1kC45ReleaseBranch(dt,2,4,Base),"counted DT loop protected");
	puts("C45 literal, scheduled copy, counted loop, negative dependency and BF/S classification PASS");
}
static std::vector<Snapshot> CompareLoop(unsigned mode,bool enabled){
	setenv("FBNEO_CV1K_V2_C45",enabled?"1":"0",1);
	Init44(mode,false,true);
	cv1kDataLoopsEnabled=cv1kDataFullEnabled=cv1kInterpLoopsEnabled=true;
	// Plain CMP/PZ and BF/S loop, not a literal or counted-copy kernel.
	code[0]=0x7001;code[1]=0x7213;code[2]=0x4311;code[3]=0x8ffb;code[4]=0x7401;
	code[5]=0x0022;m_r[3]=0xffffffffu;
	if(mode&&enabled){PromoteAt(0x80000000);auto *d=Cv1kC4Find(0x80000000);
		Check(d&&d->count==5&&d->verifyCount>=14,"plain CMP/PZ BF/S body");}
	m_pc=0x80000000;m_sh4_icount=0;
	std::vector<Snapshot> r;
	for(unsigned i=0;i<96;i++)r.push_back(Snap(Sh3Run_timerhack(1+(i*71)%417)));
	if(mode&&enabled)Check(cv1kV2Stats.globalOps>1000,"new loop native");
	return r;
}
#ifndef SH3_V2_C46_TEST
int main(){
	setenv("FBNEO_CV1K_V2_C46","0",1);
	setvbuf(stdout,NULL,_IOLBF,0);
	Coherence();PauseCoherence();Kernels();
	const auto a=CompareLoop(0,false);
	for(bool enabled:{false,true}){
		const auto b=CompareLoop(4,enabled);
		for(unsigned i=0;i<a.size();i++)Compare(a[i],b[i],450+enabled,i);
	}
	setenv("FBNEO_CV1K_V2_C45","1",1);
	FineCells();LegacyWrites();StoreLoopCompare();GlobalSMC();FrameFence();
	for(unsigned k=0;k<=10;k++){
		const auto x=GlobalCase(k,0),y=GlobalCase(k,4);
		for(unsigned i=0;i<x.size();i++)Compare(x[i],y[i],460+k,i);
	}
	RelativeEncodings();OddAndGuard();
	puts("C45 differential, coherent fence and kernel tests PASS");
	return 0;
}

#endif
