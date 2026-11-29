// V10 tests the actual resident AArch64 code against authoritative
// execute_one() and V9's independently tested literal kernel.
#define SH3_V10_TEST 1
#include "test_sh3_v9.cpp"

static void V10Init(bool copy=true,bool fold=true,bool flow=true){
	setenv("FBNEO_CV1K_V10_COPY",copy?"1":"0",1);
	setenv("FBNEO_CV1K_V10_LITERAL",fold?"1":"0",1);
	setenv("FBNEO_CV1K_V10_FLOW",flow?"1":"0",1);
	V9Init(2);
	Check(cv1kV10Copy==copy&&cv1kV10Literal==fold&&cv1kV10Flow==flow,"V10 independent flags");
}
struct CopyRegs {UINT8 src,dst,value,count;};
static void CopyProgram(UINT16 *w,const CopyRegs &r,unsigned width,bool delayed){
	const unsigned size=width==1?0:width==2?1:2;
	w[0]=0x6004|(r.value<<8)|(r.src<<4)|size;
	w[1]=0x2000|(r.dst<<8)|(r.value<<4)|size;
	w[delayed?2:3]=0x4010|(r.count<<8);
	w[delayed?3:4]=delayed?0x8ffb:0x8bfa;
	w[delayed?4:2]=0x7000|(r.dst<<8)|width;
}
static void InterpretExact(){
	while(m_sh4_icount>0){
		UINT16 op;
		if(m_delay){op=sh3_cpu_readop16(m_delay&AM);m_delay=0;m_ppc=m_pc;}
		else{op=sh3_cpu_readop16(m_pc&AM);m_pc+=2;m_ppc=m_pc;}
		execute_one(op);EAT(1);
	}
}
static void CopyMatrix(){
	unsigned accepted=0,guarded=0,cases=0;
	const UINT32 head=Base+0x100;
	for(unsigned layout=0;layout<16;layout++)for(unsigned width:{1u,2u,4u})for(bool delayed:{false,true}){
		V10Init();
		const CopyRegs r={UINT8(layout),UINT8((layout+3)%16),UINT8((layout+7)%16),UINT8((layout+11)%16)};
		auto *program=ram.data()+0x80;CopyProgram(program,r,width,delayed);
		PromoteAt(head);
		auto *d=Cv1kC4Find(head);
		Check(d&&d->v10Copy&&d->edges==1,"published counted copy");
		Sh3Cv1kFrameFence(true);
		for(unsigned c=0;c<40;c++){
			V9State s={};
			for(unsigned i=0;i<16;i++)s.regs[i]=0x87654321u^(i*0x13579bu+c*0x12345u);
			s.pc=head;s.ppc=head-2;s.ea=0x13579bdf;s.sr=0x30000300|(c&1);
			s.pr=0x12345678;s.macl=0xaabbccdd;s.mach=0x11223344;s.gbr=0x22334455;s.total=123;
			const unsigned count=(c%8)+1,cost=(delayed?6:7)*count-2,ops=5*count-unsigned(delayed);
			const unsigned si=0x20000+0x100+(c&1)*width;
			unsigned di=c%4==0?si+width:c%4==1?si:c%4==2?si-width:0x30000+0x100+width;
			s.regs[r.src]=Base+si;s.regs[r.dst]=Mirror+di;s.regs[r.count]=count;
			s.budget=cost;
			UINT16 beforeA[96],beforeB[96],expectedA[96],expectedB[96];
			auto *a=ram.data()+(0x20000+0xc0)/2,*b=ram.data()+(0x30000+0xc0)/2;
			for(unsigned i=0;i<96;i++){a[i]=beforeA[i]=UINT16(0x8b00u+i*37u+c);b[i]=beforeB[i]=UINT16(i*53u+c*3u);}
			V9Load(s);InterpretExact();
			const auto expected=V9Save();memcpy(expectedA,a,sizeof(expectedA));memcpy(expectedB,b,sizeof(expectedB));
			memcpy(a,beforeA,sizeof(beforeA));memcpy(b,beforeB,sizeof(beforeB));V9Load(s);
			cv1kC4EagerBudget=0;
			const UINT64 old=cv1kV2Stats.v10CopyOps;
			const unsigned done=Cv1kV2Try(head,false,true);
			if(done!=ops){fprintf(stderr,"V10 copy expected %u got %u width %u delayed %u layout %u c %u\n",ops,done,width,delayed,layout,c);exit(1);}
			Check(cv1kV2Stats.v10CopyOps-old==ops,"copy accounting");
			V9Compare(expected,V9Save(),layout*10000+width*1000+delayed*100+c);
			Check(!memcmp(a,expectedA,sizeof(expectedA))&&!memcmp(b,expectedB,sizeof(expectedB)),"copy exact overlapping memory");
			++accepted;
			// Rejection is checked before the first guest read/store.
			memcpy(a,beforeA,sizeof(beforeA));memcpy(b,beforeB,sizeof(beforeB));
			s.budget=cost-1;V9Load(s);cv1kC4EagerBudget=0;
			Check(!Cv1kV2Try(head,false,true),"short budget returns before writes");
			V9Compare(s,V9Save(),100000+layout*100+c);
			Check(!memcmp(a,beforeA,sizeof(beforeA))&&!memcmp(b,beforeB,sizeof(beforeB)),"short budget no write");
			++guarded;cases+=2;
		}
		Sh3Cv1kFrameFence(false);
	}
	printf("V10 copy matrix: %u cases, %u native %u atomic budget guards; byte/word/long, both branch forms, all GPRs, aliases PASS\n",cases,accepted,guarded);
}
static void CopyGuards(){
	V10Init();
	const CopyRegs r={7,5,3,2};const UINT32 head=Base+0x100;
	auto *p=ram.data()+0x80;CopyProgram(p,r,4,true);PromoteAt(head);
	auto *d=Cv1kC4Find(head);Check(d&&d->v10Copy,"copy guard fixture");
	Sh3Cv1kFrameFence(true);
	V9State s={};s.pc=head;s.ppc=head-2;s.ea=0x12345678;s.budget=104;
	s.regs[r.count]=8;s.regs[r.src]=Base+0x20000;s.regs[r.dst]=Mirror+0x30000;
	for(UINT32 dst:{head,Mirror+0x100,0xe1000000u,0x18000000u,Base+0x2fffc,Base+0x30001}){
		auto t=s;t.regs[r.dst]=dst;V9Load(t);cv1kC4EagerBudget=0;
		Check(!Cv1kV2Try(head,false,true),"copy watched/page/P4/device/unaligned dst");V9Compare(t,V9Save(),9100);
	}
	for(UINT32 src:{0xe1000000u,0x0400002cu,Base+0x2fffc,Base+0x20001}){
		auto t=s;t.regs[r.src]=src;V9Load(t);cv1kC4EagerBudget=0;
		Check(!Cv1kV2Try(head,false,true),"copy source guard");V9Compare(t,V9Save(),9101);
	}
	for(UINT32 count:{0u,4097u,0xffffffffu}){
		auto t=s;t.regs[r.count]=count;V9Load(t);cv1kC4EagerBudget=0;
		Check(!Cv1kV2Try(head,false,true),"copy count guard");V9Compare(t,V9Save(),9102);
	}
	// A long-only handler must never be bypassed by the word map.
	Sh3MapReadLongHandler(1,0xc020000,0xc02ffff);
	Sh3SetReadLongHandler(1,ChangedRead48);
	Sh3SetCv1kTrackedIO();Sh3SetCv1kFastMemory((UINT8*)ram.data(),0x800000,NULL);
	Cv1kV2InvalidateAll();CopyProgram(p,r,4,true);PromoteAt(head);
	V9Load(s);cv1kC4EagerBudget=0;
	Check(!Cv1kV2Try(head,false,true),"long handler respected");V9Compare(s,V9Save(),9103);
	Sh3Cv1kFrameFence(false);
	V10Init();p=ram.data()+0x80;CopyProgram(p,r,4,true);PromoteAt(head);d=Cv1kC4Find(head);
	Sh3Cv1kFrameFence(true);WW(Mirror+0x100+4,0x0009);V9Load(s);cv1kC4EagerBudget=0;
	Check(!Cv1kV2Try(head,false,true)&&!d->active,"copy code mutation retires");
	V9Compare(s,V9Save(),9104);Sh3Cv1kFrameFence(false);
	puts("V10 copy memory/code/handler/alias/alignment/count guards PASS");
}
static void ReleaseBranch(){
	V10Init();const V9Regs r={7,5,3,2,6,4,0};
	const UINT32 head=Base+0x100,tail=head+20;
	auto *p=ram.data()+0x80;V9Program(p,r);PromoteAt(head);PromoteAt(tail);
	auto *d=Cv1kC4Find(tail);
	Check(d&&d->edges==2&&cv1kV2Stats.v10Release>0,"protected branch linked to known head");
	Check(d->edge[0].pc==head&&d->edge[0].linked,"taken branch directly linked");
	Sh3Cv1kFrameFence(true);
	for(bool taken:{false,true}){
		V9State s={};s.pc=tail;s.ppc=tail-2;s.ea=0x12345678;s.sr=taken?0:T;
		s.regs[r.temp]=0x80;s.regs[r.flag]=0x55;s.budget=taken?3:1;
		V9Load(s);InterpretExact();const auto expected=V9Save();
		V9Load(s);cv1kC4EagerBudget=0;
		const auto done=Cv1kV2Try(tail,false,true);
		if(done)V9Compare(expected,V9Save(),9200+taken);
		else Check(!taken,"taken branch emitted");
	}
	// Invalidate the target and prove its incoming branch unlinks.
	WW(Mirror+0x100,0x0009);
	Check(!Cv1kC4Validate(*Cv1kC4Find(head))&&!d->edge[0].linked,"retired target unlinks branch");
	Sh3Cv1kFrameFence(false);
	puts("V10 protected branch linkage, taken/fallthrough, target retirement PASS");
}
static void V10DefaultPolicy(){
	V10Init();
	const char *options[]={"FBNEO_CV1K_V8_FUSION","FBNEO_CV1K_V9_LITERAL",
		"FBNEO_CV1K_V10_COPY","FBNEO_CV1K_V10_LITERAL","FBNEO_CV1K_V10_FLOW"};
	auto reload=[](){
		Sh3SetCv1kNative(1);Sh3SetCv1kTrackedIO();
		Sh3SetCv1kFastMemory((UINT8*)ram.data(),0x800000,NULL);
		Sh3SetCv1kInternalIO(NoOpJ48);
	};
	for(const char *opt:options)unsetenv(opt);
	reload();
	Check(cv1kPerformanceDefault && cv1kV8Fusion && cv1kV9Literal &&
		cv1kV10Copy && cv1kV10Literal && cv1kV10Flow,"Linux ARM64 V10 preset");
	Check(!cv1kV4CReuse&&!cv1kV4CStitch&&!cv1kV4DLiterals,"older experiments remain off");
	// V8 graphics uses this same platform-aware fallback parser.
	Check(Cv1kPerformanceOption(NULL)&&!Cv1kPerformanceOption("0")&&
		Cv1kPerformanceOption("1"),"preset environment override semantics");
	setenv("FBNEO_CV1K_V9_LITERAL","0",1);reload();
	Check(!cv1kV9Literal&&!cv1kV10Literal&&cv1kV10Copy&&cv1kV10Flow,"V9 dependency");
	setenv("FBNEO_CV1K_V10_COPY","0",1);reload();
	Check(!cv1kV10Copy&&!cv1kV10Flow,"FLOW dependency");
	for(const char *opt:options)setenv(opt,"0",1);
	reload();
	Check(!cv1kV8Fusion&&!cv1kV9Literal&&!cv1kV10Copy&&!cv1kV10Literal&&!cv1kV10Flow,
		"all explicit OFF");
	puts("V10 Linux ARM64 default preset / explicit opt-out / dependencies PASS");
}
#ifndef SH3_V11_TEST
int main(){
	setvbuf(stdout,NULL,_IOLBF,0);
	V10DefaultPolicy();
	// Re-run the entire original V9 literal matrix with the new folded
	// path, including exact short tails and original call/op counts.
	setenv("FBNEO_CV1K_V10_LITERAL","1",1);
	setenv("FBNEO_CV1K_V10_COPY","0",1);
	setenv("FBNEO_CV1K_V10_FLOW","0",1);
	V9Matrix();V9Guards();
	auto a=V9Loop(0),b=V9Loop(1),c=V9Loop(2);
	for(unsigned i=0;i<a.size();i++){
		Compare(a[i].cpu,b[i].cpu,1000,i);Compare(a[i].cpu,c[i].cpu,1001,i);
		Check(a[i].dataHash==b[i].dataHash&&a[i].dataHash==c[i].dataHash,"folded literal linked data equality");
	}
	puts("V10 folded literal: 80 interpreter / V9 C++ / new resident slices PASS");
	CopyMatrix();CopyGuards();ReleaseBranch();
	setenv("FBNEO_CV1K_V10_COPY","0",1);setenv("FBNEO_CV1K_V10_LITERAL","0",1);
	setenv("FBNEO_CV1K_V10_FLOW","0",1);setenv("FBNEO_CV1K_V9_LITERAL","0",1);
	return RunV4BTests();
}
#endif
