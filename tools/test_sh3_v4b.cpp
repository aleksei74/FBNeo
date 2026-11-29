// Exact conditional native SR write: production interpreter is reference.
#define SH3_V4B_TEST 1
#include "test_sh3_v2_c48.cpp"

static void StatusMatrix(){
	unsigned accepted=0,rejected=0,cases=0;
	for(unsigned n=0;n<16;n++){
		setenv("FBNEO_CV1K_V4B_SR","1",1);Init48();
		Check(cv1kV4BStatus,"V4B enabled");
		ram[0]=0x0009;ram[1]=0x400e|(n<<8);ram[2]=0x0a29;ram[3]=0x7b01;ram[4]=0x0022;
		PromoteAt(Base);
		Check(Cv1kC4Find(Base)!=NULL,"compiled status block");
		Sh3Cv1kFrameFence(true);
		for(unsigned state=0;state<4;state++)for(unsigned flags=0;flags<64;flags++){
			m_delay=m_test_irq=m_cpu_off=sh3_end_run=0;
			memset(m_exception_requesting,0,sizeof(m_exception_requesting));
			memset(m_exception_priority,0,sizeof(m_exception_priority));
			m_pending_irq=state?1:0;
			const unsigned irq=state==2?SH4_INTC_NMI:SH4_INTC_TUNI0;
			if(state){m_exception_requesting[irq]=1;m_exception_priority[irq]=15<<8;}
			m_sr=MD|I|((flags&1)?sRB:0)|((flags&2)?BL:0);
			// Include stale-priority state: don't use cached test_irq
			// as evidence that LDC's authoritative recompute is safe.
			if(state==3){m_sr&=~(I|BL);}
			for(unsigned i=0;i<16;i++)m_r[i]=0x12345678u+i*0x1020304u;
			for(unsigned i=0;i<8;i++){m_rbnk[0][i]=0xabc00000u+i;m_rbnk[1][i]=0xdef00000u+i;}
			UINT32 v=0x8c007c0cu|((flags&4)?BL:0)|((flags&8)?sRB:0)|
				((flags&16)?I:0)|((flags&32)?T:0)|((flags&2)?S|M|Q|FD:0)|MD;
			m_r[n]=v;
			UINT32 origR[16],origBank[2][8],expectedR[16],expectedBank[2][8];
			memcpy(origR,m_r,sizeof(origR));memcpy(origBank,m_rbnk,sizeof(origBank));
			const UINT32 origSR=m_sr;const UINT64 direct=cv1kV2Stats.v4bStatus,guards=cv1kV2Stats.c46Guard[Sh3V2::GuardSR];
			// The actual handler, not a second implementation of SR/IRQ.
			LDCSR(0x400e|(n<<8));
			const UINT32 expectedSR=m_sr;const int expectedIRQ=m_test_irq;
			memcpy(expectedR,m_r,sizeof(expectedR));memcpy(expectedBank,m_rbnk,sizeof(expectedBank));
			memcpy(m_r,origR,sizeof(origR));memcpy(m_rbnk,origBank,sizeof(origBank));m_sr=origSR;m_test_irq=0;
			m_ea=0x13579bdf;m_ppc=0x2468ace0;
			const INT32 total=sh3_total_cycles;
			const bool ok=((origSR^v)&sRB)==0 && (!state||((v&BL)&&state!=2));
			const unsigned done=TryAt(Base);
			if(ok){
				++accepted;
				expectedR[10]=expectedSR&T;expectedR[11]++;
				Check(done==4&&m_pc==Base+8&&m_ppc==Base+8&&m_sh4_icount==96&&sh3_total_cycles==total+4,"complete native SR state/cycles");
				Check(m_sr==expectedSR&&!expectedIRQ&&!m_test_irq&&!memcmp(m_r,expectedR,sizeof(expectedR))&&!memcmp(m_rbnk,expectedBank,sizeof(expectedBank)),"SR exact flags and register values");
				Check(cv1kV2Stats.v4bStatus==direct+1&&cv1kV2Stats.c46Guard[Sh3V2::GuardSR]==guards,"direct SR counter");
			}else{
				++rejected;
				Check(done==1&&m_pc==Base+2&&m_ppc==Base+2&&m_sh4_icount==99&&sh3_total_cycles==total+1,"SR guard exact prefix");
				Check(m_sr==origSR&&!m_test_irq&&!memcmp(m_r,origR,sizeof(origR))&&!memcmp(m_rbnk,origBank,sizeof(origBank)),"no partial SR/bank writes");
				Check(cv1kV2Stats.v4bStatus==direct&&cv1kV2Stats.c46Guard[Sh3V2::GuardSR]==guards+1,"SR fallback counter");
				// Resume precisely at the original instruction.
				LDCSR(0x400e|(n<<8));
				Check(m_sr==expectedSR&&m_test_irq==expectedIRQ&&!memcmp(m_r,expectedR,sizeof(expectedR))&&!memcmp(m_rbnk,expectedBank,sizeof(expectedBank)),"authoritative bank/IRQ fallback");
			}
			Check(m_ea==0x13579bdf,"SR does not change EA");
			++cases;
		}
		Sh3Cv1kFrameFence(false);
	}
	printf("V4B %u SR cases all 16 GPRs: %u direct %u guarded; exact flags/banks/pending/NMI/stale priorities/EA/cycles PASS\n",cases,accepted,rejected);
	Check(accepted&&rejected,"both paths tested");
}
struct StatusResult{
	std::vector<Snapshot> slices;
	UINT64 direct,groups,ops,guards;
};
static StatusResult StatusLoop(unsigned mode){
	setenv("FBNEO_CV1K_V4B_SR",mode==2?"1":"0",1);Init48();
	if(!mode)cv1kV2Enabled=false;
	// Two status transitions, MOVT users, and a call-free loop.
	const UINT16 prog[]={0x400e,0x0229,0x7301,0x410e,0x0429,0x7502,0xaff8,0x0009};
	memcpy(ram.data(),prog,sizeof(prog));
	m_sr=0;m_r[0]=MD|I|T;m_r[1]=MD;
	if(mode==2)PromoteAt(Base);
	if(mode){PromoteAt(Base+2);PromoteAt(Base+8);}
	m_pc=Base;m_sh4_icount=0;
	StatusResult r={};
	for(unsigned i=0;i<32;i++){
		Sh3Cv1kFrameFence(true);
		r.slices.push_back(Snap(Sh3Run_timerhack(5+(i*79)%1021)));
		Sh3Cv1kFrameFence(false);
	}
	r.direct=cv1kV2Stats.v4bStatus;r.groups=cv1kV2Stats.globalGroups;r.ops=cv1kV2Stats.globalOps;
	r.guards=cv1kV2Stats.c46Guard[Sh3V2::GuardSR];
	return r;
}
static std::vector<Snapshot> BoundaryLoop(unsigned mode,bool irq){
	setenv("FBNEO_CV1K_V4B_SR",mode==2?"1":"0",1);Init48();
	if(!mode)cv1kV2Enabled=false;
	ram[0]=0x7a01;ram[1]=0x400e;ram[2]=0x7301;ram[3]=0xa000;ram[4]=0x0009;
	ram[5]=0x7b01;ram[6]=0xaffd;ram[7]=0x0009; // normal continuation
	// Exception vector at VBR+0x600: a separate controlled loop.
	ram[0x300]=0x7b03;ram[0x301]=0xaffd;ram[0x302]=0x0009;
	m_vbr=Base;m_sr=I;m_r[0]=irq?0:MD|sRB|I;
	for(unsigned i=0;i<8;i++){m_rbnk[0][i]=0x100+i;m_rbnk[1][i]=0x200+i;}
	if(irq){
		m_exception_priority[SH4_INTC_TUNI0]=15<<8;
		sh4_exception_request(SH4_INTC_TUNI0);
		Check(m_pending_irq&&!m_test_irq,"initial masked IRQ");
	}
	// Old path only has one supported op before LDC, so the root
	// deliberately cannot be promoted until V4B.
	if(mode==2)PromoteAt(Base);
	if(mode){PromoteAt(Base+10);PromoteAt(Base+0x600);}
	m_pc=Base;m_sh4_icount=0;
	std::vector<Snapshot> r;
	for(unsigned i=0;i<8;i++){
		Sh3Cv1kFrameFence(true);
		r.push_back(Snap(Sh3Run_timerhack(40+i*13)));
		Sh3Cv1kFrameFence(false);
	}
	if(mode==2)Check(cv1kV2Stats.c46Guard[Sh3V2::GuardSR]>0,"real boundary guard reached");
	return r;
}
static void SlotGuard(){
	setenv("FBNEO_CV1K_V4B_SR","1",1);Init48();
	Check(!Sh3V2::GlobalSafeSlot(0x400e,true),"never native SR in a delay slot");
	ram[0]=0x7201;ram[1]=0x0009;ram[2]=0xa002;ram[3]=0x400e;
	PromoteAt(Base);
	Sh3Cv1kFrameFence(true);
	m_r[0]=I|T;m_sr=0;
	Check(TryAt(Base)==2&&m_pc==Base+4&&m_sr==0,"uncommitted branch+SR slot");
	Sh3Cv1kFrameFence(false);
	puts("V4B delay-slot exclusion PASS");
}
static int RunV4BTests(){
	setvbuf(stdout,NULL,_IOLBF,0);
	StatusMatrix();SlotGuard();
	const auto a=StatusLoop(0),b=StatusLoop(1),c=StatusLoop(2);
	for(unsigned i=0;i<a.slices.size();i++){Compare(a.slices[i],b.slices[i],700,i);Compare(a.slices[i],c.slices[i],701,i);}
	printf("V4B loop counters old groups %llu ops %llu; new groups %llu ops %llu direct %llu guards %llu\n",(unsigned long long)b.groups,(unsigned long long)b.ops,(unsigned long long)c.groups,(unsigned long long)c.ops,(unsigned long long)c.direct,(unsigned long long)c.guards);
	// The old interpreter can consume almost the whole loop, so total
	// native-group count alone is not a valid efficiency criterion.
	Check(c.direct>100&&!c.guards&&c.ops>b.ops&&b.groups&&c.groups&&
		c.ops*b.groups>b.ops*c.groups,"status continuation improves native coverage and ops/group");
	printf("V4B 32 slices: old groups %llu ops %llu; new groups %llu ops %llu status %llu; identical complete state PASS\n",
		(unsigned long long)b.groups,(unsigned long long)b.ops,(unsigned long long)c.groups,(unsigned long long)c.ops,(unsigned long long)c.direct);
	for(bool irq:{false,true}){
		const auto x=BoundaryLoop(0,irq),y=BoundaryLoop(1,irq),z=BoundaryLoop(2,irq);
		for(unsigned i=0;i<x.size();i++){Compare(x[i],y[i],710+irq,i);Compare(x[i],z[i],720+irq,i);}
	}
	puts("V4B real bank-change and IRQ-unmask dispatcher slices PASS");
	setenv("FBNEO_CV1K_V4B_SR","1",1);
	return RunC48Tests();
}

#ifndef SH3_V4C_TEST
int main(){return RunV4BTests();}
#endif
