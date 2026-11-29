// V4C: real patched static links reuse matching GPR bindings only.
// Both paths still execute the target's original validity/budget gate.
#define SH3_V4C_TEST 1
#include "test_sh3_v4b.cpp"

static unsigned PatchedDestination(const Cv1kC4Edge &e){
	uint32_t word;memcpy(&word,(const UINT8*)cv1kV2Code.ExecBase()+e.at,4);
	Check((word&0xfc000000u)==0x14000000u,"static edge B encoding");
	return e.at+((word&0x03ffffffu)<<2 | ((word&0x02000000u)?0xf0000000u:0));
}
static const Cv1kC4Edge &FindEdge(const Cv1kC4Block &a,UINT32 target){
	for(unsigned i=0;i<a.edges;i++)if(a.edge[i].pc==target)return a.edge[i];
	Check(false,"expected edge");return a.edge[0];
}
static void SetV4C(unsigned mode,bool profile){
	setenv("FBNEO_CV1K_V4D_LITERAL","0",1);
	setenv("FBNEO_CV1K_V4C_REUSE",mode==2?"1":"0",1);
	setenv("FBNEO_CV1K_V4C_STITCH",mode==3?"1":"0",1);
	setenv("FBNEO_CV1K_V4C_PROFILE",profile?"1":"0",1);
	setenv("FBNEO_CV1K_V4B_SR","1",1);Init48();
	Check(cv1kV4CReuse==(mode==2),"V4C toggle");
	Check(cv1kV4CStitch==(mode==3),"V4C2 toggle");
	Check(bool(cv1kV4CProfiles)==profile,"V4C profile toggle");
	if(!mode)cv1kV2Enabled=false;
}
static void PairProgram(bool mismatch){
	const UINT16 a[]={0x7601,0xa00d,0x7702}; // R6++; BRA Base+0x20; R7+=2
	const UINT16 b[]={0x7603,0x7704,0xafec,0x0009}; // R6+=3; R7+=4; BRA Base
	memcpy(ram.data(),a,sizeof(a));memcpy(ram.data()+0x10,b,sizeof(b));
	if(mismatch)ram[0x10]=0x7503; // R5 binds w9 instead of R6; no reuse.
}
struct PairResult{std::vector<Snapshot> snapshots;UINT64 compatible,ordinary,cold;};
static PairResult PairLoop(unsigned mode,bool profile,bool mismatch){
	SetV4C(mode,profile);PairProgram(mismatch);
	m_r[5]=0x12345678;m_r[6]=100;m_r[7]=123;
	if(mode){
		PromoteAt(Base);PromoteAt(Base+0x20);
		auto *a=Cv1kC4Find(Base),*b=Cv1kC4Find(Base+0x20);
		Check(a&&b,"both static blocks published");
		const auto &ab=FindEdge(*a,b->pc),&ba=FindEdge(*b,a->pc);
		Check(ab.reuseSafe&&ba.reuseSafe,"ordinary static transfers are eligible");
		Check(a->reloadMask==0xc0 && b->reloadMask==(mismatch?0xa0:0xc0),"expected mapping footprints");
		if(mode==3){
			Check(a->dirtyMask==a->reloadMask&&b->dirtyMask==b->reloadMask,"source and target dirty masks");
			if(!mismatch){
				Check(PatchedDestination(ab)==b->reuseOffset&&PatchedDestination(ba)==a->reuseOffset,"direct carried binding edges");
				Check(cv1kV2Stats.v4c2Direct>=2,"direct carry counted");
			}else{
				Check(PatchedDestination(ab)!=ab.at+4&&PatchedDestination(ba)!=ba.at+4,"mismatched edges use adapters");
				Check(cv1kV2Stats.v4c2Adapters>=2,"mismatched layouts stitched");
			}
			Check(cv1kV2Stats.v4c2Carried>0&&cv1kV2Stats.v4c2Saved>0,"writeback elision measured");
		}else{
			Check(PatchedDestination(ab)==((mode==2&&!mismatch)?b->reuseOffset:b->offset),"incoming edge selects only safe entry");
			Check(PatchedDestination(ba)==((mode==2&&!mismatch)?a->reuseOffset:a->offset),"back edge selects only safe entry");
		}
	}
	m_pc=Base;m_sh4_icount=0;
	PairResult out={};
	for(unsigned i=0;i<64;i++){
		Sh3Cv1kFrameFence(true);
		out.snapshots.push_back(Snap(Sh3Run_timerhack(3+(i*79)%1019)));
		Sh3Cv1kFrameFence(false);
	}
	if(profile){
		for(unsigned i=0;i<cv1kC4Count*3;i++){
			out.cold+=cv1kV4CProfiles[i].live.count[0];out.ordinary+=cv1kV4CProfiles[i].live.count[1];
			out.compatible+=cv1kV4CProfiles[i].live.count[2];
		}
		if(!mismatch||mode==3)Check(out.compatible>100,"executed optimized edges counted");
		else Check(out.ordinary>100&&!out.compatible,"incompatible edges counted, never reused");
	}
	return out;
}
static void CheckGate(unsigned mode){
	SetV4C(mode,true);PairProgram(false);PromoteAt(Base);PromoteAt(Base+0x20);
	auto *a=Cv1kC4Find(Base),*b=Cv1kC4Find(Base+0x20);
	Check(a&&b,"gate pair compiled");
	Sh3Cv1kFrameFence(true);
	m_r[6]=10;m_r[7]=20;
	// Target has four ops + branch cost. Source fits; target doesn't.
	Check(TryAt(Base,4)==3&&m_pc==Base+0x20&&m_r[6]==11&&m_r[7]==22&&m_sh4_icount==0,"target budget gate retains completed source state");
	// A changed target must not run stale instructions via its alternate entry.
	Sh3Cv1kFrameFence(false);
	WW(Base+0x20,0x7609);
	Sh3Cv1kFrameFence(true);
	m_r[6]=10;m_r[7]=20;
	const UINT64 invalid=cv1kV2Stats.globalInvalid;
	Check(TryAt(Base,100)==3&&m_pc==Base+0x20&&m_r[6]==11&&m_r[7]==22,"stale alternate gate exits before target");
	Check(cv1kV2Stats.globalInvalid>invalid&&!Cv1kC4Find(Base+0x20),"target generation invalidates linked alternate");
	Sh3Cv1kFrameFence(false);
	puts("V4C exact target budget and watched-code invalidation PASS");
}
static void CheckRAS(unsigned mode){
	SetV4C(mode,true);
	// BSR Base+0x20; return Base+6; caller/return use same R6 binding.
	ram[0]=0x7601;ram[1]=0xb00d;ram[2]=0x0009;
	ram[3]=0x7604;ram[4]=0x7602;ram[5]=0x0022;
	ram[0x10]=0x7503;ram[0x11]=0x000b;ram[0x12]=0x0009;
	PromoteAt(Base);PromoteAt(Base+6);PromoteAt(Base+0x20);
	auto *a=Cv1kC4Find(Base),*ret=Cv1kC4Find(Base+6);
	Check(a&&ret&&a->reloadMask==ret->reloadMask,"RAS caller and continuation bindings match");
	const auto &edge=FindEdge(*a,Base+6);
	Check(!edge.reuseSafe&&PatchedDestination(edge)==ret->offset,"RAS continuation always reloads");
	Sh3Cv1kFrameFence(true);
	m_r[5]=10;m_r[6]=20;
	Check(TryAt(Base)==8&&m_r[5]==13&&m_r[6]==27&&m_pc==Base+10,"callee clobbers w9 but return reloads exact R6");
	Sh3Cv1kFrameFence(false);
	puts("V4C RAS continuation reload and callee binding change PASS");
}
static std::vector<Snapshot> ShiftedLoop(unsigned mode){
	SetV4C(mode,false);
	// Same guest values cross edges in DIFFERENT host registers.
	const UINT16 a[]={0x7601,0x7702,0x7803,0xa00b,0x0009};
	const UINT16 b[]={0x7504,0x7605,0x7706,0xafeb,0x0009};
	memcpy(ram.data(),a,sizeof(a));memcpy(ram.data()+16,b,sizeof(b));
	for(unsigned i=5;i<=8;i++)m_r[i]=i*0x12345678u;
	if(mode){
		PromoteAt(Base);PromoteAt(Base+32);
		if(mode==3)Check(cv1kV2Stats.v4c2Adapters>=2&&cv1kV2Stats.v4c2Carried>=4,"parallel moves and missing loads admitted");
	}
	m_pc=Base;m_sh4_icount=0;
	std::vector<Snapshot> out;
	for(unsigned i=0;i<64;i++){
		Sh3Cv1kFrameFence(true);out.push_back(Snap(Sh3Run_timerhack(7+(i*37)%809)));Sh3Cv1kFrameFence(false);
	}
	return out;
}
static void CheckCarriedGuard(){
	SetV4C(3,false);
	const UINT16 a[]={0x7601,0xa00d,0x7702};
	const UINT16 b[]={0x6812,0x7603,0x7704,0x0022};
	memcpy(ram.data(),a,sizeof(a));memcpy(ram.data()+16,b,sizeof(b));
	PromoteAt(Base);PromoteAt(Base+32);
	Check(cv1kV2Stats.v4c2Carried>=2,"carried register values on guarded edge");
	Sh3Cv1kFrameFence(true);
	m_r[1]=Base+1;m_r[6]=10;m_r[7]=20;m_r[8]=30;
	Check(TryAt(Base)==3&&m_pc==Base+32&&m_r[6]==11&&m_r[7]==22&&m_r[8]==30&&m_sh4_icount==96,"zero-op target memory guard commits carried GPRs");
	Sh3Cv1kFrameFence(false);
	puts("V4C2 zero-op target memory guard commits carried registers PASS");
}
static void CheckLiterals(){
	setenv("FBNEO_CV1K_V4C_STITCH","1",1);
	setenv("FBNEO_CV1K_V4D_LITERAL","1",1);Init48();
	Check(cv1kV4DLiterals,"V4D enabled");
	// MOV.W @(disp,PC),R6 and MOV.L @(disp,PC),R7.
	ram[0]=0x960e;ram[1]=0xd707;ram[2]=0x7601;ram[3]=0x0022;
	ram[16]=0x8123;ram[16+1]=0x5678;
	PromoteAt(Base);
	Check(cv1kV2Stats.v4dLiterals==2,"two trusted literal sites");
	Sh3Cv1kFrameFence(true);
	m_r[6]=m_r[7]=0;m_ea=0;
	Check(TryAt(Base)==3&&m_r[6]==0xffff8124u&&m_r[7]==RL(Base+32)&&m_ea==Base+32,"live signed word, swapped long, EA and cycle prefix");
	Sh3Cv1kFrameFence(false);
	// Direct data modification, not a code write, must be visible.
	WW(Base+32,0x1234);WW(Base+34,0xabcd);
	Sh3Cv1kFrameFence(true);
	Check(TryAt(Base)==3&&m_r[6]==0x1235&&m_r[7]==RL(Base+32),"literal value is live, not folded");
	Sh3Cv1kFrameFence(false);
	// Replace the data mapping, leave fetch mapping alone.
	std::vector<UINT16> replacement(0x8000,0);
	replacement[16]=0x5555;replacement[17]=0x7777;
	Sh3MapMemory((UINT8*)replacement.data(),Base&AM,(Base&AM)+0xffff,MAP_READ);
	Sh3Cv1kFrameFence(true);
	m_r[6]=0;m_r[7]=0;
	// Stale embedded pointer must never be used; retire/recompile or fallback.
	const unsigned done=TryAt(Base);
	if(done)Check(m_r[6]==(done>=3?0x5556u:0x5555u),"remap cannot read stale word");
	if(done>=2)Check(m_r[7]==RL(Base+32),"remap cannot read stale long");
	Sh3Cv1kFrameFence(false);
	puts("V4D live signed word/long, changed data and remap PASS");
}
int main(){
	setvbuf(stdout,NULL,_IOLBF,0);
	for(unsigned s=0;s<1024;s++)for(unsigned t=0;t<1024;t++){
		std::vector<unsigned> a,b;
		for(unsigned i=0;i<10;i++){if(s&(1u<<i))a.push_back(i);if(t&(1u<<i))b.push_back(i);}
		const bool expect=!b.empty()&&a.size()>=b.size()&&std::equal(b.begin(),b.end(),a.begin());
		Check(Cv1kV4CCompatible(s<<5,t<<5)==expect,"exact prefix mapping");
	}
	for(bool mismatch:{false,true}){
		const auto ref=PairLoop(0,false,mismatch),old=PairLoop(1,false,mismatch),neo=PairLoop(2,false,mismatch),profile=PairLoop(2,true,mismatch),profileOld=PairLoop(1,true,mismatch);
		for(unsigned i=0;i<ref.snapshots.size();i++){
			Compare(ref.snapshots[i],old.snapshots[i],800+mismatch,i);
			Compare(ref.snapshots[i],neo.snapshots[i],810+mismatch,i);
			Compare(ref.snapshots[i],profile.snapshots[i],820+mismatch,i);
			Compare(ref.snapshots[i],profileOld.snapshots[i],830+mismatch,i);
		}
		const auto stitched=PairLoop(3,true,mismatch),stitchedBare=PairLoop(3,false,mismatch);
		for(unsigned i=0;i<ref.snapshots.size();i++){
			Compare(ref.snapshots[i],stitched.snapshots[i],840+mismatch,i);
			Compare(ref.snapshots[i],stitchedBare.snapshots[i],850+mismatch,i);
		}
		Check(stitched.compatible==profile.compatible+profile.ordinary&&!stitched.ordinary,"stitch covers both layouts");
		Check(profile.compatible==profileOld.compatible&&profile.ordinary==profileOld.ordinary&&profile.cold==profileOld.cold,"same edge workload, profile independent of reuse");
		printf("V4C 64 slices mismatch=%u compatible=%llu ordinary=%llu cold=%llu exact state PASS\n",unsigned(mismatch),(unsigned long long)profile.compatible,(unsigned long long)profile.ordinary,(unsigned long long)profile.cold);
	}
	for(unsigned mode:{2u,3u}){CheckGate(mode);CheckRAS(mode);}
	const auto shiftRef=ShiftedLoop(0),shiftStitch=ShiftedLoop(3);
	for(unsigned i=0;i<shiftRef.size();i++)Compare(shiftRef[i],shiftStitch[i],860,i);
	puts("V4C2 64 slices with shifted register bindings and parallel copies PASS");
	CheckCarriedGuard();CheckLiterals();
	setenv("FBNEO_CV1K_V4C_REUSE","0",1);setenv("FBNEO_CV1K_V4C_STITCH","1",1);setenv("FBNEO_CV1K_V4C_PROFILE","0",1);setenv("FBNEO_CV1K_V4D_LITERAL","1",1);
	return RunV4BTests();
}
