// C44: relative indirect branches and early fallback.
#define SH3_V2_C44_TEST 1
#include "test_sh3_v2_c43.cpp"

static void Init44(unsigned mode,bool automatic=false,bool enabled=true){
	setenv("FBNEO_CV1K_V2_C43","1",1);
	setenv("FBNEO_CV1K_V2_C44",enabled?"1":"0",1);
	setenv("FBNEO_CV1K_V2_FINE_WATCH","1",1);
	setenv("FBNEO_CV1K_V2_AUTO",automatic?"1":"0",1);
	setenv("FBNEO_CV1K_V2_EARLY","1",1);
	InitC42(mode,automatic);
	Check(cv1kC44Enabled==bool(mode>=4 && mode!=6 && enabled),"C44 policy");
}
static Snapshot RelativeCase(unsigned mode,bool call,unsigned n,unsigned slotKind,bool backward){
	Init44(mode);
	const unsigned origin=backward?32:0,target=backward?0:32;
	const UINT32 base=0x80000000u,pc=base+origin*2,dst=base+target*2;
	const unsigned a=(n+1)&15,b=(n+2)&15;
	m_r[n]=dst-pc-4;m_r[a]=0x8c000100;m_r[b]=0x31415926;
	m_ea=0x13572468;m_pr=0xabcdef00;
	// Capture the original target before the slot overwrites Rn.
	const UINT16 slots[]={UINT16(0xe000|(n<<8)|0x55),UINT16(0x7007|(n<<8)),
		UINT16(0x6002|(b<<8)|(a<<4)),UINT16(0x2001|(a<<8)|(b<<4)),
		UINT16(0x6006|(b<<8)|(a<<4)),UINT16(0x2005|(a<<8)|(b<<4)),
		UINT16(0x4024|(n<<8)),UINT16(0x0009)};
	code[origin]=UINT16((call?0x0003:0x0023)|(n<<8));
	code[origin+1]=slots[slotKind];
	code[target]=0x7403;code[target+1]=0x7509;
	code[target+2]=0x0022;
	if(mode){
		PromoteAt(pc);PromoteAt(dst);
		Check(cv1kV2Stats.c44Relative==1 && cv1kV2Stats.c44Calls==unsigned(call),"relative compiled");
	}
	m_pc=pc;m_sh4_icount=0;
	const auto r=Snap(Sh3Run_timerhack(5));
	if(mode)Check(cv1kV2Stats.globalOps>=2,"relative branch native executed");
	return r;
}
static void RelativeEncodings(){
	unsigned tested=0;
	for(bool call:{false,true})for(unsigned n=0;n<16;n++)
		for(unsigned slot=0;slot<8;slot++)for(bool back:{false,true}){
			const auto a=RelativeCase(0,call,n,slot,back),b=RelativeCase(4,call,n,slot,back);
			Compare(a,b,400+slot,tested++);
		}
	printf("C44 relative: %u register/slot/direction cases PASS\n",tested);
}
static std::vector<Snapshot> RelativeChain(unsigned mode,bool enabled){
	Init44(mode,false,enabled);
	const UINT32 pc=0x80000000u;
	code[0]=0x7001;code[1]=0x0503;code[2]=0x7607; // BSRF R5, callee at +64
	code[3]=0x7701;code[4]=0x0623;code[5]=0x7409; // BRAF R6, return to root
	code[32]=0x7301;code[33]=0x000b;code[34]=0x7213;
	// R6 is not stable after the BSRF slot; use R8 as the BRAF source.
	code[4]=0x0823;m_r[5]=64-6;m_r[8]=UINT32(-12);
	if(mode){
		if(enabled){for(unsigned i:{0u,3u,32u})PromoteAt(pc+i*2);}
		else PromoteAt(pc+64); // C43 rejects the one-op prefixes.
		if(enabled)Check(cv1kV2Stats.c44Relative==2,"both relative sites compiled");
		else Check(!cv1kV2Stats.c44Relative,"C43 control");
	}
	m_pc=pc;m_sh4_icount=0;
	std::vector<Snapshot> states;
	for(unsigned i=0;i<64;i++)states.push_back(Snap(Sh3Run_timerhack(1+(i*73)%401)));
	if(mode&&enabled)Check(cv1kV2Stats.globalBlocks>cv1kV2Stats.globalGroups,"chained relative calls and RAS");
	printf("C44 chain mode %u enabled %d groups %llu blocks %llu ops %llu\n",mode,enabled,
		(unsigned long long)cv1kV2Stats.globalGroups,(unsigned long long)cv1kV2Stats.globalBlocks,
		(unsigned long long)cv1kV2Stats.globalOps);
	return states;
}
static void OddAndGuard(){
	Init44(4);
	code[0]=0x0123;code[1]=0xe155;code[16]=0x0022;
	const UINT32 pc=0x80000000;
	PromoteAt(pc);m_r[1]=29; // pc+4+29 = odd
	m_pc=pc;m_ea=0x12345678;m_sh4_icount=100;
	Check(!Cv1kV2Try(pc,false,true) && m_r[1]==29 && m_ea==0x12345678 &&
		m_pc==pc && m_sh4_icount==100,"odd target leaves branch and slot uncommitted");
	// Unaligned memory slot cannot partially commit PR or EA.
	Init44(4);code[0]=0x0103;code[1]=0x6232;PromoteAt(pc);
	m_pc=pc;m_r[1]=28;m_r[3]=0x8c000101;m_pr=0x1234;m_ea=0x5678;m_sh4_icount=100;
	Check(!Cv1kV2Try(pc,false,true) && m_pr==0x1234 && m_ea==0x5678 &&
		m_pc==pc && m_sh4_icount==100,"relative memory slot guard atomic");
	puts("C44 odd target and guarded memory slot PASS");
}
static void EarlyPolicy(){
	Init44(7,true);
	// Good partial windows don't reset the accumulated observation.
	for(unsigned i=0;i<90;i++){
		Sh3Cv1kFrameFence(true);cv1kV2Stats.globalGroups+=3000;
		cv1kV2Stats.globalOps+=300000;cv1kV2Stats.globalChecks+=2000;
		Sh3Cv1kFrameFence(false);
	}
	Check(cv1kC43TrialFrames==90 && cv1kV2Stats.c44EarlyChecks==3 &&
		!cv1kV2Stats.c44EarlySwitches,"efficient early windows preserved");
	for(unsigned i=0;i<30;i++){
		Sh3Cv1kFrameFence(true);cv1kV2Stats.globalGroups+=3000;
		cv1kV2Stats.globalOps+=300000;Sh3Cv1kFrameFence(false);
	}
	Check(!cv1kC43PauseFrames && !cv1kC43TrialFrames,"normal good evaluation");
	for(unsigned i=0;i<30;i++){
		Sh3Cv1kFrameFence(true);cv1kV2Stats.globalGroups+=15000;
		cv1kV2Stats.globalOps+=450000;Sh3Cv1kFrameFence(false);
	}
	Check(cv1kC43PauseFrames==240 && cv1kV2Stats.c44EarlySwitches==1 &&
		cv1kV2Stats.c43BadWindows==1 && !cv1kC43TrialFrames,"severe early pause");
	Sh3Cv1kFrameFence(true);Check(cv1kC43Paused&&!cv1kV2WriteWatch,"early pause uses old safe fallback");
	Sh3Cv1kFrameFence(false);
	puts("C44 conservative early evaluation PASS");
}
#ifndef SH3_V2_C45_TEST
int main(){
	setenv("FBNEO_CV1K_V2_C45","0",1);
	setvbuf(stdout,NULL,_IOLBF,0);
	RelativeEncodings();OddAndGuard();
	const auto a=RelativeChain(0,false);
	for(bool enabled:{false,true}){
		const auto b=RelativeChain(4,enabled);
		for(unsigned i=0;i<a.size();i++)Compare(a[i],b[i],420+enabled,i);
	}
	EarlyPolicy();
	// Reuse the actual C43 watch and pause tests in the new mode,
	// except the C43 fixed-window expectation requires C44 off.
	setenv("FBNEO_CV1K_V2_C44","1",1);
	FineCells();LegacyWrites();StoreLoopCompare();GlobalSMC();FrameFence();
	for(unsigned k=0;k<=10;k++){
		const auto x=GlobalCase(k,0),y=GlobalCase(k,4);
		for(unsigned i=0;i<x.size();i++)Compare(x[i],y[i],430+k,i);
	}
	puts("C44 all relative, existing branch and watch regression tests PASS");
	return 0;
}

#endif
