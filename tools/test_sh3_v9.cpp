// Production resident literal emitter vs original C++ kernel and dispatcher.
#define SH3_V4C_TEST 1
#include "test_sh3_v4b.cpp"
struct V9Regs {UINT8 flag,src,dst,value,count,bits,temp;};
static void V9Init(unsigned mode){
	setenv("FBNEO_CV1K_V9_LITERAL",mode==2?"1":"0",1);
	setenv("FBNEO_CV1K_V8_FUSION","1",1);
	setenv("FBNEO_CV1K_V4C_REUSE","0",1);
	setenv("FBNEO_CV1K_V4C_STITCH","0",1);
	Init48();
	// The legacy harness disables data loops by default. Reinitialize
	// via the real option parser, then register the board contract.
	setenv("FBNEO_CV1K_DATA_LOOPS",mode?"1":"0",1);
	setenv("FBNEO_CV1K_DATA_FULL",mode?"1":"0",1);
	Sh3SetCv1kNative(1);Sh3SetCv1kTrackedIO();
	Sh3SetCv1kFastMemory((UINT8*)ram.data(),0x800000,NULL);
	Sh3SetCv1kInternalIO(NoOpJ48);
	Check(cv1kV9Literal==(mode==2) && cv1kDataFullEnabled==(mode!=0),"V9 actual option policy");
	if(!mode)cv1kV2Enabled=false;
}
static void V9Program(UINT16 *p,const V9Regs &r){
	p[0]=0x4011|(r.flag<<8);p[1]=0x8b15;
	p[2]=0x6004|(r.value<<8)|(r.src<<4);p[3]=0x2000|(r.dst<<8)|(r.value<<4);
	p[4]=0x7001|(r.dst<<8);p[5]=0x4010|(r.count<<8);
	p[6]=0x8d1c;p[7]=0x6003|(r.temp<<8)|(r.flag<<4);
	p[8]=0x300c|(r.temp<<8)|(r.temp<<4);p[9]=0x4010|(r.bits<<8);
	p[10]=0x8ff4;p[11]=0x600e|(r.flag<<8)|(r.temp<<4);
}
struct V9State {
	UINT32 regs[16],pc,ppc,ea,sr,pr,macl,mach,gbr;
	INT32 budget,total;
};
static V9State V9Save(){
	V9State s={};memcpy(s.regs,m_r,sizeof(m_r));
	s.pc=m_pc;s.ppc=m_ppc;s.ea=m_ea;s.sr=m_sr;s.pr=m_pr;
	s.macl=m_macl;s.mach=m_mach;s.gbr=m_gbr;s.budget=m_sh4_icount;s.total=sh3_total_cycles;return s;
}
static void V9Compare(const V9State &a,const V9State &b,unsigned test){
	if(!memcmp(&a,&b,sizeof(a)))return;
	fprintf(stderr,"V9 mismatch test=%u pc=%08x/%08x ppc=%08x/%08x ea=%08x/%08x sr=%08x/%08x budget=%d/%d total=%d/%d\n",
		test,a.pc,b.pc,a.ppc,b.ppc,a.ea,b.ea,a.sr,b.sr,a.budget,b.budget,a.total,b.total);
	for(unsigned i=0;i<16;i++)if(a.regs[i]!=b.regs[i])fprintf(stderr,"r%u %08x/%08x\n",i,a.regs[i],b.regs[i]);
	exit(1);
}
static void V9Load(const V9State &s){
	memcpy(m_r,s.regs,sizeof(m_r));m_pc=s.pc;m_ppc=s.ppc;m_ea=s.ea;m_sr=s.sr;m_pr=s.pr;
	m_macl=s.macl;m_mach=s.mach;m_gbr=s.gbr;m_sh4_icount=s.budget;sh3_total_cycles=s.total;
	m_delay=m_test_irq=m_cpu_off=sh3_end_run=0;
}
static void V9Matrix(){
	unsigned accepted=0,rejected=0,cases=0;
	const UINT32 head=Base+0x100;
	for(unsigned layout=0;layout<17;layout++){
		V9Init(2);
		V9Regs r;
		if(layout==16)r={5,6,7,8,9,10,11}; // all seven non-hot bindings
		else r={UINT8(layout),UINT8((layout+3)%16),UINT8((layout+6)%16),
			UINT8((layout+9)%16),UINT8((layout+12)%16),UINT8((layout+1)%16),UINT8((layout+4)%16)};
		auto *program=ram.data()+0x80;V9Program(program,r);
		PromoteAt(head);
		auto *d=Cv1kC4Find(head);
		Check(d&&d->v9Literal&&d->edges==3,"published three-exit literal block");
		Cv1kDataPlan plan={};Check(Cv1kDataDecode(plan,program,12,1),"reference shape");
		Sh3Cv1kFrameFence(true);
		const UINT32 flags[]={0,1,3,0x20,0x40,0x7f,0xffffff80,0x80000000,0xffffffff,0x100,0x800};
		const unsigned budgets[]={4,8,9,12,13,16,24,26,39,104,111};
		for(unsigned c=0;c<264;c++){
			V9State before={};
			for(unsigned i=0;i<16;i++)before.regs[i]=0x87654321u^(i*0x13579bu+c*0x12345u);
			before.pc=head;before.ppc=head-2;before.ea=0x13579bdf;before.sr=0x30000300|(c&1);
			before.pr=0x12345678;before.macl=0xaabbccdd;before.mach=0x11223344;before.gbr=0x22334455;
			before.total=123;before.budget=budgets[(c/11)%11];
			before.regs[r.flag]=flags[c%11];
			before.regs[r.bits]=(c%10);before.regs[r.count]=(c%5==0)?0:c%11==0?1:20;
			const unsigned si=0x20000+0x100+(c&1),di=(c%4==0)?si+1:(c%4==1)?si:(c%4==2)?si-1:0x30000+0x101;
			before.regs[r.src]=Base+si;before.regs[r.dst]=Mirror+di;
			UINT16 memA[64],memB[64],expectA[64],expectB[64];
			auto *a=ram.data()+(0x20000+0xc0)/2,*b=ram.data()+(0x30000+0xc0)/2;
			for(unsigned i=0;i<64;i++){a[i]=memA[i]=UINT16(0x8b00u+i*37u+c);b[i]=memB[i]=UINT16(i*53u+c*3u);}
			V9Load(before);
			const UINT64 oldOps=cv1kDataStats.ops;
			const bool ref=Cv1kTryLiteralFull(plan,program,head,head&AM,(UINT8*)ram.data());
			const UINT64 ops=cv1kDataStats.ops-oldOps;
			const auto expected=V9Save();memcpy(expectA,a,sizeof(expectA));memcpy(expectB,b,sizeof(expectB));
			memcpy(a,memA,sizeof(memA));memcpy(b,memB,sizeof(memB));V9Load(before);
			cv1kC4EagerBudget=0;const UINT64 oldV9=cv1kV2Stats.v9Ops;
			const unsigned done=Cv1kV2Try(head,false,true);
			if(done){
				Check(ref&&done==ops&&cv1kV2Stats.v9Ops-oldV9==ops,"native op/cycle accounting");
				V9Compare(expected,V9Save(),layout*1000+c);
				Check(!memcmp(a,expectA,sizeof(expectA))&&!memcmp(b,expectB,sizeof(expectB)),"native physical alias byte order");
				++accepted;
			}else{
				V9Compare(before,V9Save(),layout*1000+c);
				Check(!memcmp(a,memA,sizeof(memA))&&!memcmp(b,memB,sizeof(memB)),"guard has no write");
				++rejected;
			}
			++cases;
		}
		Sh3Cv1kFrameFence(false);
	}
	Check(accepted>500&&rejected>500,"both paths exercised");
	printf("V9 literal matrix: %u cases, %u native, %u exact fallbacks; all guest register bindings, flags/counts/budgets and overlap PASS\n",cases,accepted,rejected);
}
static void V9Guards(){
	V9Init(2);const V9Regs r={7,5,3,2,6,4,0};
	const UINT32 head=Base+0x100;auto *program=ram.data()+0x80;
	V9Program(program,r);PromoteAt(head);
	auto *d=Cv1kC4Find(head);Check(d&&d->v9Literal,"native guard fixture");
	Sh3Cv1kFrameFence(true);
	V9State s={};s.pc=head;s.ppc=head-2;s.ea=0x12345678;s.budget=104;s.regs[r.flag]=0;s.regs[r.count]=20;s.regs[r.bits]=8;
	s.regs[r.src]=Base+0x20000;
	for(UINT32 dst:{head,Mirror+0x100,0xe1000000u,0x18000000u,Base+0x2fffc}){
		s.regs[r.dst]=dst;V9Load(s);cv1kC4EagerBudget=0;
		Check(!Cv1kV2Try(head,false,true),"watched/page/P4/device destination rejected");
		V9Compare(s,V9Save(),9001);
	}
	s.regs[r.dst]=Base+0x30000;
	for(UINT32 src:{0xe1000000u,0x0400002cu,Base+0x2fffc}){
		s.regs[r.src]=src;V9Load(s);cv1kC4EagerBudget=0;
		Check(!Cv1kV2Try(head,false,true),"unsafe source rejected");V9Compare(s,V9Save(),9002);
	}
	s.regs[r.src]=Base+0x20000;V9Load(s);
	WW(Mirror+0x100+16,0x0009); // alter interior word, same physical code page
	cv1kC4EagerBudget=0;Check(!Cv1kV2Try(head,false,true)&&!d->active,"tracked code mutation retired");
	V9Compare(s,V9Save(),9003);Sh3Cv1kFrameFence(false);
	V9Init(2);program=ram.data()+0x80;V9Program(program,r);PromoteAt(head);d=Cv1kC4Find(head);
	Sh3Cv1kFrameFence(true);Sh3Cv1kFrameFence(false);
	program[8]=0x0009;
	Sh3Cv1kFrameFence(true);V9Load(s);cv1kC4EagerBudget=0;
	Check(!Cv1kV2Try(head,false,true)&&!d->active,"external code mutation retired");
	V9Compare(s,V9Save(),9004);Sh3Cv1kFrameFence(false);
	V9Init(2);program=ram.data()+0x80;V9Program(program,r);PromoteAt(head);d=Cv1kC4Find(head);
	// Different DATA backing for DT must invalidate the compiled shape.
	Sh3MapMemory((UINT8*)replacement,0xc000000,0xc00ffff,MAP_READ);
	Sh3Cv1kFrameFence(true);V9Load(s);cv1kC4EagerBudget=0;
	Check(!Cv1kV2Try(head,false,true)&&!d->active,"DT map change retired");
	V9Compare(s,V9Save(),9005);Sh3Cv1kFrameFence(false);
	puts("V9 exact guard, watched aliases, stale code, external writes and DT remap PASS");
}
struct V9LoopState{Snapshot cpu;UINT64 dataHash;};
static std::vector<V9LoopState> V9Loop(unsigned mode){
	V9Init(mode);const V9Regs r={7,5,3,2,6,4,0};
	const UINT32 head=Base+0x100;auto *p=ram.data()+0x80;V9Program(p,r);
	for(unsigned at:{12u,24u,36u}){
		p[at]=0xe700|(at==24?0x40:0);
		p[at+1]=0xe408;p[at+2]=0xe614;
		p[at+3]=0xa000|((-int(at+3)-2)&0xfff);p[at+4]=0x0009;
	}
	// Alternate source and destination physical pages, never code.
	for(unsigned i=0;i<32768;i++)ram[0x10000+i]=UINT16(i*257u+0x81);
	if(mode){
		if(mode==2)PromoteAt(head);
		for(unsigned at:{12u,24u,36u})PromoteAt(head+at*2);
	}
	if(mode==2){
		auto *d=Cv1kC4Find(head);
		Check(d&&d->v9Literal&&d->edge[0].linked&&d->edge[1].linked&&d->edge[2].linked,"native literal exits directly linked");
	}
	m_pc=head;m_ppc=head-2;m_ea=0x12345678;m_sr=0x301;
	m_r[r.src]=Base+0x20000;m_r[r.dst]=Mirror+0x30000;
	m_r[r.flag]=0;m_r[r.count]=20;m_r[r.bits]=8;m_sh4_icount=0;sh3_total_cycles=0;
	std::vector<V9LoopState> v;
	for(unsigned i=0;i<80;i++){
		Sh3Cv1kFrameFence(true);
		V9LoopState s={};s.cpu=Snap(Sh3Run_timerhack(1+(i*79)%701));
		for(unsigned j=0;j<4096;j++)s.dataHash=s.dataHash*1099511628211ull^ram[0x18000+j];
		v.push_back(s);Sh3Cv1kFrameFence(false);
	}
	if(mode==2){
		Check(cv1kV2Stats.v9Calls>100&&cv1kV2Stats.v9Rounds>100,"resident literal path exercised");
		printf("V9 linked loop: calls %llu rounds %llu ops %llu guards %llu native groups %llu\n",
			(unsigned long long)cv1kV2Stats.v9Calls,(unsigned long long)cv1kV2Stats.v9Rounds,
			(unsigned long long)cv1kV2Stats.v9Ops,(unsigned long long)cv1kV2Stats.v9Rejects,
			(unsigned long long)cv1kV2Stats.globalGroups);
	}
	return v;
}
#ifndef SH3_V10_TEST
int main(){
	setvbuf(stdout,NULL,_IOLBF,0);V9Matrix();V9Guards();
	auto a=V9Loop(0),b=V9Loop(1),c=V9Loop(2);
	for(unsigned i=0;i<a.size();i++){
		Compare(a[i].cpu,b[i].cpu,900,i);Compare(a[i].cpu,c[i].cpu,901,i);
		Check(a[i].dataHash==b[i].dataHash&&a[i].dataHash==c[i].dataHash,"linked loop data equality");
	}
	puts("V9 80 real dispatcher slices: interpreter / V4 data kernel / linked resident kernel PASS");
	setenv("FBNEO_CV1K_V9_LITERAL","0",1);
	return RunV4BTests();
}
#endif
