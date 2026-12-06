#define main PriorInterpreterMain
#include "test_sh3_interpreter.cpp"
#undef main

static void CachedSetup(bool enabled,unsigned scenario=0){
	setenv("FBNEO_CV1K_CACHED_FALLBACK",enabled?"1":"0",1);
	Setup(10,scenario);
	Check(cv1kCachedFallbackEnabled==enabled,"cached policy");
}
static void Compare(const State &a,const State &b,const char *label){
	if(!memcmp(&a,&b,sizeof(a)))return;
	fprintf(stderr,"%s: PC %08x/%08x cycles %d/%d trace %llx/%llx\n",
		label,a.pc,b.pc,a.spent,b.spent,(unsigned long long)a.trace,(unsigned long long)b.trace);
	exit(1);
}
static State RunCached(bool on,unsigned scenario,unsigned seed){
	setenv("FBNEO_CV1K_CACHED_FALLBACK",on?"1":"0",1);
	return Run(10,scenario,seed);
}
static void Differential(){
	unsigned cases=0;
	for(unsigned scenario=0;scenario<14;scenario++)
	for(unsigned seed=0;seed<32;seed++){
		auto a=RunCached(false,scenario,seed);
		auto b=RunCached(true,scenario,seed);
		Compare(a,b,"existing interpreter matrix");++cases;
	}
	printf("cached fallback: %u callback, IRQ, timer, alias and budget comparisons PASS\n",cases);
}
static State Revisit(bool on,unsigned kind,unsigned budget){
	CachedSetup(on);
	const unsigned at=kind==3?32760:32;
	const UINT32 pc=0x80000000+at*2;
	for(unsigned i=0;i<16;i++)code[at+i]=UINT16(0x7001+((i&3)<<8));
	// Two revisits warm the cache, then alter the live memory/map.
	int spent=0;
	for(unsigned i=0;i<3;i++){
		m_pc=pc;m_ppc=pc;m_delay=0;
		spent+=Sh3Run_timerhack(budget);
	}
	if(kind==1){
		Sh3MapMemory((UINT8*)code,0xc000000,0xc00ffff,MAP_WRITE);
		WW(0xac000000+at*2+4,0xe77f);
	}else if(kind==2){
		memcpy(replacement,code,sizeof(code));replacement[at+2]=0x7709;Remap();
	}else if(kind==4)Sh3SetIRQLine(2,CPU_IRQSTATUS_HOLD);
	else if(kind==5)code[at+3]=0x61f2;
	else if(kind==6){code[at+1]=0x4115;} // CMP/PL; safe pure operation
	m_pc=pc;m_ppc=pc;
	spent+=Sh3Run_timerhack(budget);
	if(on && budget>=4 && kind!=3){
		Check(cv1kCachedHits>0,"real cached run used");
		if(kind==2 && budget>=4)
			Check(cv1kCachedChanges>0,"live code mismatch observed");
	}
	return Save(spent);
}
static void RevisitMatrix(){
	unsigned cases=0;
	for(unsigned kind=0;kind<7;kind++)
	for(unsigned budget=1;budget<=24;budget++){
		Compare(Revisit(false,kind,budget),Revisit(true,kind,budget),"cached revisit");
		++cases;
	}
	printf("cached fallback: %u warm reuse, live rewrite, remap, page and IRQ cases PASS\n",cases);
}
static double Bench(bool on,unsigned kind){
	CachedSetup(on);
	// Repeat short slices at the same virtual PC to exercise the
	// exact cached entry on revisits. Mixed blocks are ineligible.
	const UINT16 pure[]={0x7001,0x7103,0x7205,0x7307,0x7402,0x7504,0x7606,0x7708,
		0x7801,0x7903,0x7a05,0x7b07,0x7c02,0x7d04,0x7e06,0x7008};
	const UINT16 mixed[]={0x7001,0x6212,0x7203,0x2322,0x7201,0x6212,0x7001,0x2322};
	for(unsigned i=0;i<16;i++)code[i]=kind?mixed[i&7]:pure[i];
	m_r[1]=m_r[3]=0x8c000000;
	for(unsigned i=0;i<32;i++){m_pc=0x80000000;Sh3Run_timerhack(16);}
	const auto start=std::chrono::steady_clock::now();
	for(unsigned i=0;i<125000;i++){m_pc=0x80000000;Sh3Run_timerhack(16);}
	const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
	printf("bench %s %s %.3f ms hits %llu ops %llu\n",kind?"mixed":"grouped",
		on?"cached":"baseline",ms,(unsigned long long)cv1kCachedHits,(unsigned long long)cv1kCachedOps);
	return ms;
}
int main(int argc,char **argv){
	if(argc>1 && !strcmp(argv[1],"bench")){
		for(unsigned k=0;k<2;k++)for(unsigned r=0;r<3;r++){Bench(r&1,k);Bench(!(r&1),k);}
		return 0;
	}
	Differential();RevisitMatrix();
	return 0;
}
