// Exercise production emitted AArch64 and authoritative SH3 dispatch.
#define SH3_V4C_TEST 1
#include "test_sh3_v4b.cpp"

static void InitV8(unsigned mode){
	setenv("FBNEO_CV1K_V8_FUSION",mode==2?"1":"0",1);
	setenv("FBNEO_CV1K_V4B_SR","1",1);
	setenv("FBNEO_CV1K_V4C_REUSE","0",1);
	setenv("FBNEO_CV1K_V4C_STITCH","0",1);
	setenv("FBNEO_CV1K_V4D_LITERAL","0",1);
	Init48();
	Check(cv1kV8Fusion==(mode==2),"V8 fusion policy");
	if(!mode)cv1kV2Enabled=false;
}
static void SeedV8(unsigned seed){
	for(unsigned i=0;i<16;i++)m_r[i]=0x87654321u^(0x13579bdu*(i+1))^(0x9e3779b9u*(seed+1));
	m_sr=(seed&1)|0x30000000u;m_macl=0x12345678u^seed;m_mach=0x89abcdefu;
	m_pc=Base;m_ppc=Base-2;m_ea=0x13579bdfu;m_delay=0;
	m_test_irq=m_cpu_off=sh3_end_run=0;m_sh4_icount=0;
}
static std::vector<Snapshot> Pair(unsigned mode,UINT16 a,UINT16 b){
	InitV8(mode);
	ram[0]=a;ram[1]=b;ram[2]=0x0009;ram[3]=0x0022;
	if(mode){
		PromoteAt(Base);
		if(mode==2)Check(cv1kV2Stats.v8Pairs==1,"one pair compiled");
	}
	std::vector<Snapshot> r;
	for(unsigned seed=0;seed<8;seed++){
		SeedV8(seed);
		unsigned budget=1+seed%4;
		if((a&0xf00f)!=0x0007&&budget>3)budget=3;
		Sh3Cv1kFrameFence(true);r.push_back(Snap(Sh3Run_timerhack(budget)));Sh3Cv1kFrameFence(false);
	}
	return r;
}
static void Pairs(){
	unsigned cases=0;
	for(unsigned n=0;n<16;n++)for(unsigned k=0;k<16;k++){
		const unsigned m=(n+k)%16;
		const UINT16 mv=0x6003|(n<<8)|(m<<4),reg=UINT16(n<<8);
		const UINT16 adds[]={0x70ff,0x7080,0x707f,0x7001};
		UINT16 a,b;
		switch(k){
		case 0:case 1:case 2:case 3:a=mv;b=adds[k]|reg;break;
		case 4:a=adds[1]|reg;b=adds[1]|reg;break;
		case 5:a=adds[2]|reg;b=adds[2]|reg;break;
		case 6:case 7:case 8:case 9:a=mv;b=0x600c|(n<<8)|(n<<4)|(k-6);break;
		case 10:a=mv;b=0x4028|reg;break;
		case 11:a=0x4028|reg;b=0x4028|reg;break;
		case 12:a=0x4019|reg;b=0x4029|reg;break;
		case 13:a=mv;b=0x4009|reg;break;
		case 14:a=0x0007|(n<<8)|(m<<4);b=0x001a|reg;break;
		default:a=0x0007|(n<<8)|(m<<4);b=0x001a|(m<<8);break;
		}
		auto x=Pair(0,a,b),y=Pair(1,a,b),z=Pair(2,a,b);
		for(unsigned i=0;i<x.size();i++){Compare(x[i],y[i],810+k,i);Compare(x[i],z[i],820+k,i);cases++;}
	}
	printf("V8 pure pairs: %u exact interpreter/V4/V8 slice comparisons, all 16 registers, signed immediates, shifts, MACL PASS\n",cases);
}
static std::vector<Snapshot> BranchCase(unsigned mode,UINT16 cmp,UINT16 branch,bool truth){
	InitV8(mode);
	ram[0]=cmp;ram[1]=branch|0x0d;
	// Delay slot changes T: the original condition must already have
	// been consumed before any slot instruction touches guest SR.
	ram[2]=truth?0x0008:0x0018;ram[3]=0x7201;ram[4]=0xaffa;ram[5]=0x0009;
	ram[16]=0x7301;ram[17]=0xafed;ram[18]=0x0009;
	if(mode){
		PromoteAt(Base);PromoteAt(Base+4);PromoteAt(Base+0x20);
		if(mode==2)Check(cv1kV2Stats.v8Branches>0,"compare branch compiled");
	}
	SeedV8(0);
	// Fixed compare operands chosen for both signs, equality, masks.
	switch(cmp){
	case 0x2678:m_r[6]=truth?0:0x12345678;m_r[7]=0xffffffff;break;
	case 0x3670:m_r[6]=truth?7:3;m_r[7]=7;break;
	case 0x3672:case 0x3676:m_r[6]=truth?0xffffffff:0;m_r[7]=1;break;
	case 0x3673:case 0x3677:m_r[6]=truth?0:0xffffffff;m_r[7]=truth?0xffffffff:0;break;
	case 0x4611:m_r[6]=truth?0:0xffffffff;break;
	case 0x4615:m_r[6]=truth?1:0;break;
	case 0x887f:m_r[0]=truth?127:0;break;
	case 0xc87f:m_r[0]=truth?0x80:0x7f;break;
	}
	m_pc=Base;
	std::vector<Snapshot> r;
	for(unsigned i=0;i<32;i++){
		Sh3Cv1kFrameFence(true);r.push_back(Snap(Sh3Run_timerhack(1+(i*79)%357)));Sh3Cv1kFrameFence(false);
	}
	return r;
}
static void BranchesV8(){
	unsigned cases=0;
	for(UINT16 cmp:{0x2678,0x3670,0x3672,0x3673,0x3676,0x3677,0x4611,0x4615,0x887f,0xc87f})
	for(UINT16 branch:{0x8900,0x8b00,0x8d00,0x8f00})for(bool truth:{false,true}){
		auto x=BranchCase(0,cmp,branch,truth),y=BranchCase(1,cmp,branch,truth),z=BranchCase(2,cmp,branch,truth);
		for(unsigned i=0;i<x.size();i++){Compare(x[i],y[i],830,i);Compare(x[i],z[i],831,i);cases++;}
	}
	printf("V8 compare branches: %u exact taken/fallthrough/delayed slot comparisons PASS\n",cases);
}
int main(){
	setvbuf(stdout,NULL,_IOLBF,0);
	Pairs();BranchesV8();
	setenv("FBNEO_CV1K_V8_FUSION","1",1);
	return RunV4BTests();
}
