// C42: new callback-free integer operations and sequential cold exits.
#define SH3_V2_C42_TEST 1
#include "test_sh3_v2_c4.cpp"

static void InitC42(unsigned mode,bool frame=false,bool enabled=true){
	setenv("FBNEO_CV1K_V2_C41","1",1);
	setenv("FBNEO_CV1K_V2_C42",enabled?"1":"0",1);
	InitC4(mode,frame);
	Check(cv1kC42Enabled==(mode>=4 && mode!=6 && enabled),"C42 policy");
}
static void Tier3Encodings(){
	InitC42(4);
	const UINT32 pc=0x80000000u;
	Sh3V2::CodeCache cache;
	uint64_t generation=0;
	Sh3V2::GlobalStamp stamp={1,0,&generation};
	unsigned tested=0;
	for(unsigned raw=0;raw<65536;raw++){
		const UINT16 op=raw;
		if(!Sh3V2::Tier3Candidate(op))continue;
		if(!(tested%128))cache.Reset();
		UINT32 words[Sh3V2::CompactEmitter::ResidentMaxWords],offset;
		Sh3V2::GlobalBuild g={};g.stamp=&stamp;g.trusted=true;g.c42=true;
		g.paged=true;g.sequentialReason=10;
		Sh3V2::CompactEmitter emit(words);unsigned fix=0;
		Check(emit.BuildResident(&op,1,pc,1,NULL,0,NULL,fix,false,0,&g),"tier3 emit");
		Check(cache.Publish(words,emit.End()-words,offset),"tier3 publish");
		for(unsigned trial=0;trial<12;trial++){
			UINT32 r[16];for(unsigned i=0;i<16;i++)r[i]=RandB2();
			const unsigned n=(op>>8)&15,m=(op>>4)&15;
			const UINT32 v[]={0u,1u,0xffffffffu,0x80000000u,0x7fffffffu,0x01010101u};
			if(trial<6){r[n]=v[trial];r[m]=v[(trial+3)%6];}
			UINT32 gbr=RandB2(),pr=RandB2(),macl=RandB2(),mach=RandB2(),sr=RandB2(),ea=RandB2();
			sr=(sr&~0x301u)|(trial&1)|((trial&6)<<7);
			memcpy(m_r,r,sizeof(r));m_sr=sr;m_ea=ea;m_pr=pr;m_macl=macl;m_mach=mach;m_gbr=gbr;
			m_pc=m_ppc=pc+2;m_sh4_icount=100;sh3_total_cycles=0;
			execute_one(op);
			UINT32 expected[16];memcpy(expected,m_r,sizeof(expected));
			const unsigned cost=1+100-m_sh4_icount;
			Sh3V2::ResidentContext c={};
			c.memory={MemMapR,MemMapRL,MemMapW,NULL,0,1,pc,NULL,0,pr,cv1kV2WriteWatch,cv1kV2Generations};
			c.remaining=100;c.ppc=pc;c.token=1;c.dynamicMap=cv1kC41Pages;
			c.gbr=gbr;c.macl=macl;c.mach=mach;
			fbneo_sh3_v3_enter((const UINT8*)cache.ExecBase()+offset,r,&sr,&ea,&c);
			if(c.ops!=1 || c.remaining!=100-cost || memcmp(expected,r,sizeof(r)) ||
				sr!=m_sr || ea!=m_ea || c.memory.pr!=m_pr || c.macl!=m_macl ||
				c.mach!=m_mach || c.gbr!=m_gbr){
				fprintf(stderr,"tier3 mismatch %04x trial %u ops %u cost %u/%u SR %08x/%08x MACH %08x/%08x MACL %08x/%08x GBR %08x/%08x\n",
					op,trial,c.ops,100-c.remaining,cost,sr,m_sr,c.mach,m_mach,c.macl,m_macl,c.gbr,m_gbr);
				for(unsigned i=0;i<16;i++)if(expected[i]!=r[i])fprintf(stderr,"R%u %08x/%08x\n",i,r[i],expected[i]);
				exit(1);
			}
		}
		++tested;
	}
	printf("C42 Tier3: %u encodings x 12 states PASS\n",tested);
}
static void FillMixed(bool unsupported){
	// Arithmetic across two branches, carry/borrow, DIV1, MAC,
	// rotations, GBR read/write, and a register-only delay slot.
	// STC VBR is intentionally left interpreted for the negative case.
	const UINT16 body[]={0x7001,0x7213,0x301e,0x312a,0x623a,0x334f,
		0x345b,0x204c,0x2347,0x3344,0x301d,0x020a,0x041a,
		0x4324,0x4425,0x401e,0x0112,0xcb80,0x0028,0x0019};
	for(unsigned i=0;i<sizeof(body)/2;i++)code[i]=body[i];
	if(unsupported)code[7]=0x0022;
	BranchAt(sizeof(body)/2,0);code[sizeof(body)/2+1]=0x4004;
	m_pc=0x80000000u;m_sh4_icount=0;
	m_r[0]=0x7fffffffu;m_r[1]=0xffffffffu;m_r[2]=0x80000000u;
	m_r[3]=0x10000001u;m_r[4]=0x00000001u;m_sr|=1;
}
static std::vector<Snapshot> MixedCase(unsigned mode,bool enabled,bool unsupported,bool bench,double *ms=NULL){
	InitC42(mode,true,enabled);FillMixed(unsupported);
	static std::vector<UINT16> rom(0x400000/2);
	std::fill(rom.begin(),rom.end(),UINT16(0x0009));
	memcpy(rom.data(),code,sizeof(code));
	Sh3MapMemory((UINT8*)rom.data(),0,0x3fffff,MAP_ROM);
	Sh3SetCv1kTrackedIO();Sh3SetCv1kFastMemory(NULL,0,(UINT8*)rom.data());
	if(mode){
		// C41 can promote the prefix only; C42 can cover the full loop.
		m_pc=0x80000000u;m_sh4_icount=1000;
		for(unsigned i=0;i<Cv1kV2Hot;i++)Cv1kV2Observe(m_pc);
		m_pc=0x80000000u;m_sh4_icount=0;
	}
	std::vector<Snapshot> result;
	const unsigned slices=bench?600:96;
	const auto before=std::chrono::steady_clock::now();
	for(unsigned i=0;i<slices;i++){
		if(!(i%240))Sh3Cv1kFrameFence(true);
		const int spent=Sh3Run_timerhack(bench?8333:1+(i*73)%401);
		if(!bench)result.push_back(Snap(spent));
		if(i%240==239)Sh3Cv1kFrameFence(false);
	}
	Sh3Cv1kFrameFence(false);
	if(ms)*ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-before).count();
	if(bench)result.push_back(Snap(0));
	if(mode&&enabled){
		Check(cv1kV2Stats.c42Tier3Built && cv1kV2Stats.globalOps,"new instructions execute");
		if(unsupported && bench){
			Check(cv1kV2Stats.c42Unsupported && cv1kV2Stats.c42FastNegative,"classified cold exit and negative fast path");
			if(mode==4)Check(cv1kV2Stats.c42Samples,"sampled cold exit");
			if(mode==7)Check(cv1kV2Stats.globalCooldown && cv1kV2Stats.globalMasked,"default adaptive root mask");
		}
	}
	printf("C42 mixed mode %u c42 %d unsupported %d blocks %llu groups %llu ops %llu seq %llu fastneg %llu\n",
		mode,enabled,unsupported,(unsigned long long)cv1kV2Stats.globalBlocks,
		(unsigned long long)cv1kV2Stats.globalGroups,(unsigned long long)cv1kV2Stats.globalOps,
		(unsigned long long)cv1kV2Stats.c41Sequential,(unsigned long long)cv1kV2Stats.c42FastNegative);
	return result;
}
static std::vector<Snapshot> SlotCase(unsigned mode,unsigned slotIndex){
	InitC42(mode);
	const UINT16 slots[]={0x301e,0x301a,0x611a,0x301f,0x301b,0x201c,
		0x2017,0x3014,0x4024,0x4125,0x401e,0x0112,0x0102,0x0028,0x0019};
	code[0]=0x7001;code[1]=0x410b;code[2]=slots[slotIndex];
	code[3]=0x7701;BranchAt(4,0);
	code[16]=0x7401;code[17]=0x000b;code[18]=slots[slotIndex];
	m_r[1]=0x80000020u;m_r[0]=0xffffffffu;m_r[2]=0x80000000u;m_sr|=1;
	// Slot may overwrite the dynamic branch source. The target must
	// still be the captured pre-slot value. Reinitialize each slice.
	std::vector<Snapshot> states;
	for(unsigned i=0;i<8;i++){
		m_pc=0x80000000u;m_delay=0;m_test_irq=0;m_r[1]=0x80000020u;
		if(mode && i==0){PromoteAt(m_pc);PromoteAt(0x80000020u);m_pc=0x80000000u;}
		// Execute call+slot and callee with a bounded exact budget;
		// avoid interpreting arbitrary addresses if R1 is modified.
		states.push_back(Snap(Sh3Run_timerhack(6)));
	}
	return states;
}
static void SnapshotCompare(){
	UINT16 a[64],b[64];
	for(unsigned n=1;n<=64;n++){
		for(unsigned j=0;j<n;j++)a[j]=b[j]=UINT16(j*333+29);
		Check(Cv1kC42Equal(a,b,n),"equal short snapshot");
		for(unsigned j=0;j<n;j++){
			b[j]^=0x8000;Check(!Cv1kC42Equal(a,b,n),"exact mismatch");
			b[j]^=0x8000;
		}
	}
	puts("C42 exact snapshot compare: all lengths and differing positions PASS");
}
#ifndef SH3_V2_C43_TEST
int main(int argc,char **argv){
	setenv("FBNEO_CV1K_V2_C43","0",1); // historical C42 controls
	setvbuf(stdout,NULL,_IOLBF,0);
	if(argc>1 && (!strcmp(argv[1],"bench") || !strcmp(argv[1],"bench-default"))){
		const unsigned mode=!strcmp(argv[1],"bench-default")?7:4;
		for(bool unsupported:{false,true}){
			double ms[3][3];Snapshot states[3];
			for(unsigned i=0;i<3;i++){
				for(unsigned j=0;j<3;j++){
					const unsigned n=(i+j)%3;
					states[n]=MixedCase(n?mode:0,n==2,unsupported,true,&ms[n][i])[0];
					printf("C42 bench %d variant %u %.3f ms\n",unsupported,n,ms[n][i]);
				}
				Compare(states[0],states[1],240+unsupported,i);Compare(states[0],states[2],242+unsupported,i);
			}
			for(auto &x:ms)std::sort(x,x+3);
			printf("C42 median mode %u unsupported %d interpreter %.3f C41 %.3f C42 %.3f ms\n",mode,unsupported,ms[0][1],ms[1][1],ms[2][1]);
		}
		return 0;
	}
	Tier3Encodings();SnapshotCompare();
	GlobalSMC();FrameFence();RepeatOnly();
	// RepeatOnly leaves the environment enabled but C42 is disabled by policy.
	for(unsigned k=0;k<=10;k++){
		const auto a=GlobalCase(k,0),b=GlobalCase(k,4);
		for(unsigned i=0;i<a.size();i++)Compare(a[i],b[i],270+k,i);
	}
	for(bool unsupported:{false,true}){
		const auto a=MixedCase(0,false,unsupported,false);
		for(bool enabled:{false,true}){
			const auto b=MixedCase(4,enabled,unsupported,false);
			for(unsigned i=0;i<a.size();i++)Compare(a[i],b[i],290+unsupported,i);
		}
	}
	for(unsigned i=0;i<15;i++){
		const auto a=SlotCase(0,i),b=SlotCase(4,i);
		for(unsigned j=0;j<a.size();j++)Compare(a[j],b[j],310+i,j);
	}
	puts("C42 856 differential slice comparisons PASS");
	return 0;
}

#endif
