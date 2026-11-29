// V11 differential coverage of real resident arithmetic delay slots,
// fused stack restores and their exact guard-prefix fallback.
#define SH3_V11_TEST 1
#include "test_sh3_v10.cpp"

struct V11State {V9State core;UINT32 vbr;};
static V11State SaveV11(){return {V9Save(),m_vbr};}
static void LoadV11(const V11State &s){V9Load(s.core);m_vbr=s.vbr;}
static void CompareV11(const V11State &a,const V11State &b,unsigned test){
	V9Compare(a.core,b.core,test);
	Check(a.vbr==b.vbr,"exact VBR");
}
static V11State SeedV11(UINT32 pc,unsigned seed){
	V11State s={};
	for(unsigned i=0;i<16;i++)s.core.regs[i]=0x87654321u^(i*0x13579bu+seed*0x12345u);
	s.core.pc=pc;s.core.ppc=pc-2;s.core.ea=0x13579bdf;s.core.sr=0x30000300|(seed&1);
	s.core.pr=0x12345678;s.core.macl=0xaabbccdd;s.core.mach=0x11223344;
	s.core.gbr=0x22334455;s.core.total=123;s.vbr=0x0c042000;
	return s;
}
static void V11Init(bool slots=true,bool stack=true){
	setenv("FBNEO_CV1K_V11_SLOTS",slots?"1":"0",1);
	setenv("FBNEO_CV1K_V11_STACK",stack?"1":"0",1);
	V10Init();
	Check(cv1kV11Slots==slots&&cv1kV11Stack==stack,"V11 independent flags");
}
static void V11DefaultPolicy(){
	V11Init();
	auto reload=[](){
		Sh3SetCv1kNative(1);Sh3SetCv1kTrackedIO();
		Sh3SetCv1kFastMemory((UINT8*)ram.data(),0x800000,NULL);
		Sh3SetCv1kInternalIO(NoOpJ48);
	};
	unsetenv("FBNEO_CV1K_V11_SLOTS");unsetenv("FBNEO_CV1K_V11_STACK");
	reload();
	Check(cv1kPerformanceDefault&&cv1kV11Slots&&cv1kV11Stack&&
		cv1kV8Fusion&&cv1kV9Literal&&cv1kV10Copy&&cv1kV10Literal&&cv1kV10Flow,
		"V11 Linux ARM64 default preset");
	setenv("FBNEO_CV1K_V11_SLOTS","0",1);reload();
	Check(!cv1kV11Slots&&cv1kV11Stack,"slot opt-out");
	setenv("FBNEO_CV1K_V11_STACK","0",1);reload();
	Check(!cv1kV11Slots&&!cv1kV11Stack,"stack opt-out");
	puts("V11 default Linux ARM64 options and independent opt-out PASS");
}
static UINT16 SlotOp(unsigned kind,unsigned n,unsigned m){
	switch(kind){
	case 0:return 0x0007|(n<<8)|(m<<4);
	case 1:return 0x001a|(n<<8);
	case 2:return 0x000a|(n<<8);
	case 3:return 0x4011|(n<<8);
	case 4:return 0x400c|(n<<8)|(m<<4);
	case 5:return 0x400d|(n<<8)|(m<<4);
	case 6:return 0x200e|(n<<8)|(m<<4);
	default:return 0x200f|(n<<8)|(m<<4);
	}
}
static void SlotMatrix(){
	unsigned cases=0,fallbacks=0;
	for(unsigned n=0;n<16;n++){
		V11Init();
		for(unsigned k=0;k<8;k++)for(unsigned b=0;b<7;b++){
			const unsigned index=k*7+b;
			const UINT32 head=Base+0x100+index*0x40;
			UINT16 *p=ram.data()+((head-Base)>>1);
			const unsigned m=(n+k*3)%16;
			p[0]=0x2008; // TST R0,R0, original condition consumed before slot
			p[1]=b==0?0x8d0c:b==1?0x8f0c:b==2?0xa00c:b==3?0xb00c:
				b==4?0x402b|(n<<8):b==5?0x400b|(n<<8):0x000b;
			p[2]=SlotOp(k,n,m);p[3]=0x0022;
			PromoteAt(head);
			auto *d=Cv1kC4Find(head);
			Check(d&&d->count==3&&d->body==1,"V11 published delay slot");
		}
		// STS MACH was already admitted by C42; count only newly admitted slots.
		unsigned newlyAdmitted=0;
		for(unsigned k=0;k<8;k++)if(!Sh3V2::GlobalSafeSlot(SlotOp(k,n,(n+k*3)%16),true))newlyAdmitted+=7;
		Check(cv1kV2Stats.v11SlotCount>=newlyAdmitted,"all extended slots compiled");
		Sh3Cv1kFrameFence(true);
		for(unsigned k=0;k<8;k++)for(unsigned b=0;b<7;b++)for(unsigned c=0;c<4;c++){
			const UINT32 head=Base+0x100+(k*7+b)*0x40;
			const UINT16 *p=ram.data()+((head-Base)>>1);
			V11State s=SeedV11(head,c+17*k);
			s.core.regs[0]=(c&1)?0:0x80000001u;
			if(b==4||b==5)s.core.regs[n]=Base+0x6000;
			if(b==6)s.core.pr=Base+0x6000;
			const bool t=s.core.regs[0]==0;
			const bool taken=b>=2||(b==0?t:!t);
			const unsigned worst=3+Sh3V2::ExtraCycles(p[1])+Sh3V2::GlobalExtra(p[2],true);
			const unsigned cost=taken?worst:2;
			s.core.budget=cost;
			LoadV11(s);InterpretExact();
			auto expected=SaveV11();
			s.core.budget=worst;expected.core.budget+=worst-cost;
			LoadV11(s);cv1kC4EagerBudget=0;
			const unsigned done=Cv1kV2Try(head,false,true);
			if(done!=(taken?3u:2u)){
				fprintf(stderr,"slot count n=%u k=%u b=%u c=%u expected %u got %u\n",
					n,k,b,c,taken?3:2,done);exit(1);
			}
			CompareV11(expected,SaveV11(),n*10000+k*100+b*4+c);
			++cases;
			// Short budget returns before any condition, target or slot
			// write. Original dispatcher can still execute a prefix.
			s.core.budget=worst-1;LoadV11(s);cv1kC4EagerBudget=0;
			Check(!Cv1kV2Try(head,false,true),"delay slot full-path budget");
			CompareV11(s,SaveV11(),200000+n*10000+k*100+b*4+c);
			++fallbacks;
		}
		Sh3Cv1kFrameFence(false);
	}
	printf("V11 extended slots: %u exact cases and %u atomic budget guards; all 16 GPRs, BT/S BF/S BRA BSR JMP JSR RTS PASS\n",cases,fallbacks);
}
static unsigned RestoreProgram(UINT16 *p,unsigned sp,unsigned count,unsigned kind){
	const unsigned a=(sp+1)%16,b=(sp+3)%16,c=(sp+5)%16;
	const UINT16 words[]={
		UINT16(0x6006|(a<<8)|(sp<<4)),
		UINT16(0x6006|(b<<8)|(sp<<4)),
		UINT16(0x4017|(sp<<8)),UINT16(0x4016|(sp<<8)),
		UINT16(0x4006|(sp<<8)),UINT16(0x4026|(sp<<8)),
		UINT16(0x4027|(sp<<8)),UINT16(0x6006|(c<<8)|(sp<<4))};
	unsigned cycles=0;
	for(unsigned i=0;i<count;i++){
		p[i]=words[(i+kind)%8];cycles+=1+2*Sh3V2::V11ControlRestore(p[i]);
	}
	// Unsupported opcode terminates the native body.
	p[count]=0x0022;
	return cycles;
}
static void StackMatrix(){
	unsigned cases=0,guards=0;
	for(unsigned sp=0;sp<16;sp++){
		V11Init();
		for(unsigned n=2;n<=8;n++)for(unsigned kind=0;kind<8;kind++){
			const unsigned id=(n-2)*8+kind;
			const UINT32 head=Base+0x100+id*0x40;
			UINT16 *p=ram.data()+((head-Base)>>1);
			RestoreProgram(p,sp,n,kind);PromoteAt(head);
			auto *d=Cv1kC4Find(head);
			Check(d&&d->body==n,"V11 compiled restore run");
		}
		Check(cv1kV2Stats.v11StackRuns>=56,"restore run fusion");
		Sh3Cv1kFrameFence(true);
		for(unsigned n=2;n<=8;n++)for(unsigned kind=0;kind<8;kind++)for(unsigned c=0;c<6;c++){
			const UINT32 head=Base+0x100+((n-2)*8+kind)*0x40;
			const UINT16 *p=ram.data()+((head-Base)>>1);
			unsigned cost=0;for(unsigned i=0;i<n;i++)cost+=1+2*Sh3V2::V11ControlRestore(p[i]);
			// Include exact last-page-byte fits and virtual aliases.
			const UINT32 addr=(c&1?Mirror:Base)+0x20000+(c<4?0x100+c*4:65536-n*4);
			for(unsigned i=0;i<n*2;i++)ram[(addr&0x7fffffu)/2+i]=UINT16(0x9876u+i*0x1357u+c*17);
			V11State s=SeedV11(head,c+kind);
			s.core.regs[sp]=addr;s.core.budget=cost;
			LoadV11(s);InterpretExact();auto expected=SaveV11();
			LoadV11(s);cv1kC4EagerBudget=0;
			Check(Cv1kV2Try(head,false,true)==n,"exact fused restore op count");
			CompareV11(expected,SaveV11(),300000+sp*10000+n*100+kind*6+c);
			++cases;
			s.core.budget=cost-1;LoadV11(s);cv1kC4EagerBudget=0;
			Check(!Cv1kV2Try(head,false,true),"short restore budget");
			CompareV11(s,SaveV11(),400000+sp*10000+n*100+kind*6+c);
			++guards;
		}
		Sh3Cv1kFrameFence(false);
	}
	printf("V11 stack runs: %u exact cases and %u atomic budget guards, all base registers, 2..8 words, aliases and page ends PASS\n",cases,guards);
}
static void StackGuards(){
	V11Init();
	const UINT32 head=Base+0x100;UINT16 *p=ram.data()+0x80;
	p[0]=0x7001;RestoreProgram(p+1,15,8,0);
	PromoteAt(head);
	Sh3Cv1kFrameFence(true);
	for(UINT32 addr:{0xe0000000u,0x18000000u,Base+0x2fffc,Base+0x20001,Mirror+0x2fff0}){
		V11State s=SeedV11(head,0);s.core.regs[15]=addr;s.core.budget=64;
		LoadV11(s);cv1kC4EagerBudget=0;
		Check(Cv1kV2Try(head,false,true)==1,"restore guard exact committed prefix");
		auto expected=s;expected.core.regs[0]++;expected.core.pc+=2;
		expected.core.ppc=head+2;expected.core.budget--;expected.core.total++;
		CompareV11(expected,SaveV11(),500001);
	}
	Sh3Cv1kFrameFence(false);
	// The long map can be a handler even when the word/fetch map is RAM.
	Sh3MapReadLongHandler(1,0xc020000,0xc02ffff);
	Sh3SetReadLongHandler(1,Other47);
	Sh3SetCv1kTrackedIO();Sh3SetCv1kFastMemory((UINT8*)ram.data(),0x800000,NULL);
	Cv1kV2InvalidateAll();p[0]=0x7001;RestoreProgram(p+1,15,8,0);PromoteAt(head);
	Sh3Cv1kFrameFence(true);
	auto s=SeedV11(head,1);s.core.regs[15]=Base+0x20100;s.core.budget=64;read47calls=0;
	LoadV11(s);cv1kC4EagerBudget=0;
	Check(Cv1kV2Try(head,false,true)==1&&!read47calls,"no speculative long callback");
	auto expected=s;expected.core.regs[0]++;expected.core.pc+=2;
	expected.core.ppc=head+2;expected.core.budget--;expected.core.total++;
	CompareV11(expected,SaveV11(),500002);
	Sh3Cv1kFrameFence(false);
	V11Init();
	// SR/SSR/SPC and bank restore still require authoritative handlers.
	for(unsigned key:{0x4007u,0x4037u,0x4047u,0x4087u})
		Check(!Sh3V2::V11Stack(key|0xf00),"privileged restores excluded");
	for(UINT16 op:{UINT16(0x4f17),UINT16(0x4f27),UINT16(0x4f16),UINT16(0x4f06),UINT16(0x4f26)})
		Check(!Sh3V2::GlobalSafeSlot(op,true,true),"memory/control restores excluded in slots");
	puts("V11 stack prefix, cross-page, unaligned, P4 and long handler fallback PASS");
}
#ifndef SH3_V13_TEST
int main(){
	setvbuf(stdout,NULL,_IOLBF,0);
	V11DefaultPolicy();SlotMatrix();StackMatrix();StackGuards();
	setenv("FBNEO_CV1K_V11_SLOTS","0",1);setenv("FBNEO_CV1K_V11_STACK","0",1);
	setenv("FBNEO_CV1K_V10_COPY","0",1);setenv("FBNEO_CV1K_V10_LITERAL","0",1);
	setenv("FBNEO_CV1K_V10_FLOW","0",1);setenv("FBNEO_CV1K_V9_LITERAL","0",1);
	return RunV4BTests();
}
#endif
