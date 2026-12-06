// Production V13 closing-edge probe, single-entry resident loop and
// exact exit/guard/SMC differential tests.
#define SH3_V13_TEST 1
#include "test_sh3_v11.cpp"

static void LoopInit(bool on=true){
	setenv("FBNEO_CV1K_V13_LOOP",on?"1":"0",1);
	V11Init();
	Check(cv1kV13Enabled==on,"V13 option policy");
}
static UINT16 Branch13(UINT32 pc,UINT32 dst,bool bra,bool sense=false){
	const INT32 d=(INT32(dst)-INT32(pc+4))/2;
	return bra?UINT16(0xa000|(d&0xfff)):UINT16((sense?0x8d00:0x8f00)|(d&255));
}
static UINT16 *At13(UINT32 pc){return ram.data()+((pc-Base)>>1);}
struct Loop13 {
	UINT32 pc[4],exit;
	unsigned n;
};
static Loop13 Program13(unsigned n,unsigned width){
	Loop13 l={};l.n=n;l.pc[0]=Base+0x100;l.exit=Base+0x1c0;
	l.pc[1]=Base+0x120;
	if(n>=3)l.pc[2]=l.pc[1]+6;
	if(n==4)l.pc[3]=Base+0x160;
	auto *a=At13(l.pc[0]);
	a[0]=0x7501;a[1]=0x6760|width;a[2]=Branch13(l.pc[0]+4,l.pc[1],true);a[3]=0x0009;
	if(n>=3){
		auto *b=At13(l.pc[1]);b[0]=0x387c;b[1]=0x4911;
		b[2]=Branch13(l.pc[1]+4,l.exit,false,true);b[3]=0x7502;
	}
	if(n==4){
		auto *c=At13(l.pc[2]);c[0]=0x7502;c[1]=0x7a01;
		c[2]=Branch13(l.pc[2]+4,l.pc[3],true);c[3]=0x0009;
	}
	auto *z=At13(l.pc[n-1]);z[0]=n==3?0x7502:0x7a01;
	z[1]=0x7803;z[2]=0x4010;z[3]=Branch13(l.pc[n-1]+6,l.pc[0],false);
	z[4]=0x7801;z[5]=0x0022;
	At13(l.exit)[0]=0x7503;At13(l.exit)[1]=0x7801;At13(l.exit)[2]=0x0022;
	for(unsigned i=0;i<n;i++)PromoteAt(l.pc[i]);
	PromoteAt(l.exit);
	for(unsigned i=0;i<n;i++){
		auto *d=Cv1kC4Find(l.pc[i]);Check(d&&d->coherent,"coherent compiled member");
	}
	return l;
}
static void Step13(unsigned n){
	while(n--){
		UINT16 op;
		if(m_delay){op=sh3_cpu_readop16(m_delay&AM);m_delay=0;m_ppc=m_pc;}
		else {op=sh3_cpu_readop16(m_pc&AM);m_pc+=2;m_ppc=m_pc;}
		execute_one(op);EAT(1);
	}
}
static void Warm13(const Loop13 &l){
	Cv1kC4RefreshToken();
	for(unsigned i=0;i<l.n;i++)Check(Cv1kC4Warm(*Cv1kC4Find(l.pc[i])),"warm loop member");
	auto *exit=Cv1kC4Find(l.exit);Check(exit&&Cv1kC4Warm(*exit),"warm exit");
}
static V11State Seed13(UINT32 pc,unsigned n){
	auto s=SeedV11(pc,n);s.core.regs[0]=17;
	s.core.regs[6]=Mirror+0x20100;s.core.regs[9]=0x80000001;
	s.core.budget=1024;return s;
}
static unsigned Match13(const V11State &s,unsigned tag){
	LoadV11(s);cv1kC4EagerBudget=0;
	const unsigned got=Cv1kV2Try(s.core.pc,false,true);
	auto actual=SaveV11();Check(!m_delay,"native region has no pending slot");
	LoadV11(s);Step13(got);
	CompareV11(SaveV11(),actual,tag);
	Check(!m_delay,"reference ends on exact boundary");
	return got;
}
static Cv1kV13Probe &Install13(const Loop13 &l,bool firstGuard=false){
	Sh3Cv1kFrameFence(true);Warm13(l);
	cv1kV13FrameNumber=15;Cv1kV13Frame();
	Check(cv1kV13Count==1&&cv1kV13Probes[0].state==1,"bounded structural cycle probe");
	auto &p=cv1kV13Probes[0];
	Check(p.count==l.n,"all loop members discovered");
	auto s=Seed13(l.pc[0],0);s.core.regs[0]=40000;s.core.budget=800000;
	if(firstGuard)s.core.regs[9]=Mirror+0x20100;
	Match13(s,130000);
	Check(p.hits>=32768,"real closing-edge count reaches threshold");
	cv1kV13FrameNumber=31;Cv1kV13Frame();
	Check(p.state==2&&cv1kV13Built==1&&cv1kV13Bytes<=Cv1kV13ByteLimit,"actual profiled region published");
	return p;
}
static void Matrix13(){
	unsigned cases=0;UINT64 laps=0,sides=0,guards=0,budgets=0;
	for(unsigned n=2;n<=4;n++)for(unsigned width=0;width<3;width++){
		LoopInit();auto l=Program13(n,width);auto &p=Install13(l);
		for(unsigned i=0;i<256;i++){
			auto s=Seed13(l.pc[i%2?0:n-1],i+1);
			s.core.regs[0]=1+i%19;
			s.core.regs[9]=(i&4)?0:0x80000001;
			s.core.budget=(i%8==0)?5:(i%8==1)?24:8+(i*13)%380;
			s.core.regs[6]=((i&16)?Base:Mirror)+0x20100+(width==0?(i&1):0);
			for(unsigned j=0;j<8;j++)ram[0x10080+j]=UINT16(0x8000+i*37+j*271);
			Match13(s,131000+n*10000+width*1000+i);++cases;
		}
		for(UINT32 addr:{0xe0000000u,0x04000100u,0x0c020101u}){
			if(width==0&&addr==0x0c020101u)continue;
			auto s=Seed13(l.pc[n-1],44);s.core.regs[6]=addr;s.core.budget=128;
			const auto before=cv1kV2Stats.v13Guards;
			Match13(s,132000+n*10+width);
			Check(cv1kV2Stats.v13Guards>before,"region memory guard exact prefix");
			++cases;
		}
		Check(cv1kV2Stats.v13Laps&&cv1kV2Stats.v13Sides&&cv1kV2Stats.v13Budget,"actual full laps, side exits and budget tails");
		laps+=cv1kV2Stats.v13Laps;sides+=cv1kV2Stats.v13Sides;
		guards+=cv1kV2Stats.v13Guards;budgets+=cv1kV2Stats.v13Budget;
		// A mutation to a non-header member must fence the old region.
		const UINT32 member=l.pc[1];
		WW(Mirror+(member-Base),0x7503);
		auto s=Seed13(l.pc[n-1],3);s.core.budget=128;
		const auto gates=cv1kV2Stats.v13Gate;
		Match13(s,133000+n*10+width);
		Check(cv1kV2Stats.v13Gate>gates||p.state==3,"non-header write invalidates entry proof");
		Sh3Cv1kFrameFence(false);
	}
	printf("V13: %u exact states, %llu full laps, %llu side exits, %llu memory guards, %llu budget tails; 2..4 blocks, B/W/L, all actual probe promotions PASS\n",
		cases,(unsigned long long)laps,(unsigned long long)sides,(unsigned long long)guards,(unsigned long long)budgets);
}
static void Policy13(){
	LoopInit();unsetenv("FBNEO_CV1K_V13_LOOP");
	Sh3SetCv1kNative(1);Sh3SetCv1kTrackedIO();
	Sh3SetCv1kFastMemory((UINT8*)ram.data(),0x800000,NULL);Sh3SetCv1kInternalIO(NoOpJ48);
	Check(cv1kV13Enabled&&cv1kPerformanceDefault,"normal ARM64 Linux default");
	LoopInit(false);
	auto l=Program13(3,1);Sh3Cv1kFrameFence(true);
	cv1kV13FrameNumber=15;
	if(cv1kV13Enabled)Cv1kV13Frame();
	Check(!cv1kV13Count,"opt-out does not profile");
	Sh3Cv1kFrameFence(false);
	for(UINT16 op:{UINT16(0x2120),UINT16(0x2122),UINT16(0x2016),UINT16(0x401e),UINT16(0x410e),UINT16(0x4f17)})
		Check(!Sh3V2::CompactEmitter::V13Op(op),"stores and privileged operations excluded");
	Check(!Sh3V2::CompactEmitter::V13Op(0x6761,true),"memory delay slot excluded");
	puts("V13 default-on, independent opt-out and callback/store exclusions PASS");
}
// Force a fault at the FIRST instruction of the second member after
// the header changed R6. This specifically exercises the deferred PPC
// restoration, not just a guard after an already executed prefix.
static void FirstGuard14(){
	LoopInit();
	Loop13 l={};l.n=2;l.pc[0]=Base+0x100;l.pc[1]=Base+0x140;l.exit=Base+0x1c0;
	auto *a=At13(l.pc[0]);
	a[0]=0x6693;a[1]=0x7501;a[2]=Branch13(l.pc[0]+4,l.pc[1],true);a[3]=0x0009;
	auto *z=At13(l.pc[1]);
	z[0]=0x6761;z[1]=0x7801;z[2]=0x4010;
	z[3]=Branch13(l.pc[1]+6,l.pc[0],false);z[4]=0x0009;z[5]=0x0022;
	At13(l.exit)[0]=0x7503;At13(l.exit)[1]=0x7801;At13(l.exit)[2]=0x0022;
	PromoteAt(l.pc[0]);PromoteAt(l.pc[1]);PromoteAt(l.exit);
	auto &p=Install13(l,true);
	Check(p.state==2,"first guard region published");
	for(UINT32 address:{0xe0000000u,0x04000100u,Mirror+0x20101}){
		auto seed=Seed13(l.pc[1],7);
		seed.core.regs[6]=Mirror+0x20100;seed.core.regs[9]=address;
		seed.core.budget=128;
		const auto before=cv1kV2Stats.v13Guards;
		Match13(seed,140000+address%101);
		Check(cv1kV2Stats.v13Guards>before,"first-instruction guard in later member");
	}
	Sh3Cv1kFrameFence(false);
	puts("V14 first-instruction P4/handler/alignment guard PPC restoration PASS");
}
static void CompactSize14(){
	LoopInit();
	for(unsigned n=2;n<=4;n++){
		auto l=Program13(n,1);
		Sh3V2::V13Member m[4]={};
		for(unsigned i=0;i<n;i++){
			const auto &d=*Cv1kC4Find(l.pc[i]);
			m[i].ops=d.ops;m[i].stamp=&d.stamp;m[i].pc=d.pc;m[i].next=l.pc[(i+1)%n];
			m[i].count=d.count;m[i].body=d.body;
			for(unsigned j=0;j<d.body&&j+1<d.count;j++)
				m[i].fastDT[j]=Sh3V2::IsDT(d.ops[j])&&d.ops[j+1]!=0x8bfd;
		}
		UINT32 oldWords[Sh3V2::CompactEmitter::ResidentMaxWords],newWords[Sh3V2::CompactEmitter::ResidentMaxWords];
		Sh3V2::CompactEmitter oldEmit(oldWords),newEmit(newWords);
		Sh3V2::V13Build a={},b={};
		Check(oldEmit.BuildV13Loop(m,n,a,false)&&newEmit.BuildV13Loop(m,n,b,true),"both region emitters");
		Check(a.lapCycles==b.lapCycles&&a.lapOps==b.lapOps&&a.bindings==b.bindings,"same region work");
		printf("V14 %u members: %zu -> %zu code bytes; removed %u hot PPC instructions/lap\n",n,
			size_t(oldEmit.End()-oldWords)*4,size_t(newEmit.End()-newWords)*4,2*(n-1));
		LoopInit();
	}
}
int main(int argc,char **argv){
	setvbuf(stdout,NULL,_IOLBF,0);
	if(argc>1 && !strcmp(argv[1],"v14")){
		for(const char *mode:{"0","1"}){
			setenv("FBNEO_CV1K_V14_COMPACT_REGION",mode,1);
			LoopInit();Check(cv1kV14CompactRegion==(mode[0]=='1'),"V14 option policy");
			Matrix13();FirstGuard14();
		}
		CompactSize14();return 0;
	}
	Policy13();Matrix13();
	setenv("FBNEO_CV1K_V13_LOOP","0",1);
	V11DefaultPolicy();SlotMatrix();StackMatrix();StackGuards();
	setenv("FBNEO_CV1K_V11_SLOTS","0",1);setenv("FBNEO_CV1K_V11_STACK","0",1);
	setenv("FBNEO_CV1K_V10_COPY","0",1);setenv("FBNEO_CV1K_V10_LITERAL","0",1);
	setenv("FBNEO_CV1K_V10_FLOW","0",1);setenv("FBNEO_CV1K_V9_LITERAL","0",1);
	return RunV4BTests();
}
