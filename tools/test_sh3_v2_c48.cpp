// C48 uses the real SH3 internal handlers as the differential reference.
#define SH3_V2_C48_TEST 1
#include "test_sh3_v2_c47.cpp"
static unsigned portCalls48;
static void __fastcall NoOpJ48(UINT32 port,UINT32 data){
	if(port!=SH3_PORT_J){++portCalls48;trace^=data;}
}
static void __fastcall ChangedPort48(UINT32,UINT32){++portCalls48;}
static UINT32 __fastcall ChangedRead48(UINT32){return 0xdecafbad;}
static INT32 idleBurn48=11;
static UINT32 __fastcall IdleRead48(UINT32 a){
	if(a==0xc000014)Sh3BurnCycles(idleBurn48);
	return (UINT32(RW(a))<<16)|RW(a+2);
}
static void Init48(bool enabled=true,bool idle=false){
	setenv("FBNEO_CV1K_V2_C48",enabled?"1":"0",1);
	setenv("FBNEO_CV1K_V2_CHCR0","1",1);
	setenv("FBNEO_CV1K_V2_PJDR","1",1);
	setenv("FBNEO_CV1K_V2_INLINE_IDLE","1",1);
	Init47();
	Check(cv1kC48Enabled==enabled,"C48 policy");
	const unsigned id=SH3_MAXHANDLER-1;
	// Recreate the actual lower-internal mapping (test Setup resets maps).
	Sh3MapHandler(id,SH3_LOWER_REGBASE,SH3_LOWER_REGEND,MAP_READ|MAP_WRITE);
	Sh3SetReadByteHandler(id,Sh3LowerReadByte);Sh3SetReadWordHandler(id,Sh3LowerReadWord);
	Sh3SetReadLongHandler(id,Sh3LowerReadLong);
	Sh3SetWriteByteHandler(id,Sh3LowerWriteByte);Sh3SetWriteWordHandler(id,Sh3LowerWriteWord);
	Sh3SetWriteLongHandler(id,Sh3LowerWriteLong);
	Sh3SetWritePortHandler(NoOpJ48);
	if(idle){
		Sh3MapReadLongHandler(1,0xc000000,0xc00ffff);
		Sh3SetReadLongHandler(1,IdleRead48);
		Sh3SetCv1kIdleRead((UINT8*)ram.data(),0xc000014,Base&AM,&idleBurn48,IdleRead48);
	}
	Sh3SetCv1kTrackedIO();
	Sh3SetCv1kFastMemory((UINT8*)ram.data(),0x800000,NULL);
	Sh3SetCv1kInternalIO(NoOpJ48);
	Check(cv1kC48Chcr0==&m_SH4_CHCR0 && cv1kC48PortJ==&m_sh3internal_lower[PJDR_PKDR],"registered live internal handlers");
	m_SH4_CHCR0=0;m_sh3internal_lower[PJDR_PKDR]=0x12345678;
	portCalls48=0;
}
static void DMARead(){
	Init48();
	ram[0]=0x7001;ram[1]=0x6312;ram[2]=0x7213;ram[3]=0x0022;
	PromoteAt(Base);
	Sh3Cv1kFrameFence(true);
	for(UINT32 addr:{0x0400002cu,0x8400002cu,0xa400002cu,0xc400002cu}){
		for(UINT32 v:{0u,1u,0x80000102u,0x1234abcdu,0xffffffffu}){
			m_SH4_CHCR0=v;m_r[1]=addr;m_r[3]=0xaaaaaaaa;m_r[2]=7;m_ea=0x12345678;
			Check(RL(addr)==v,"real handler live read");
			Check(TryAt(Base)==3&&m_r[3]==v&&m_r[2]==26&&m_ea==addr&&m_sh4_icount==97,"native DMA live read EA and cycles");
		}
	}
	Check(cv1kV2Stats.c48DirectDMA==20,"DMA reads counted");
	// The DMA-completion callback mutates the original state, never a cache.
	m_SH4_CHCR0=0;m_SH4_DMATCR0=17;sh4_dmac_callback(0);
	m_r[1]=0x8400002c;
	Check(TryAt(Base)==3&&m_r[3]==m_SH4_CHCR0&&(m_r[3]&CHCR_TE)&&!m_SH4_DMATCR0,"DMA completion visible");
	m_r[1]=0x04000030;m_r[3]=0x99887766;m_ea=0xabcdef01;
	Check(TryAt(Base)==1&&m_r[3]==0x99887766&&m_ea==0xabcdef01&&m_sh4_icount==99,"other internal register fallback");
	Sh3Cv1kFrameFence(false);
	Sh3SetReadLongHandler(SH3_MAXHANDLER-1,ChangedRead48);
	Check(!cv1kC48Chcr0&&!cv1kC48PortJ,"replacement revokes contracts");
	Cv1kV2InvalidateAll();PromoteAt(Base);
	Sh3Cv1kFrameFence(true);m_r[1]=0x0400002c;
	Check(TryAt(Base)==1&&RL(m_r[1])==0xdecafbad,"replaced handler cannot bypass");
	Sh3Cv1kFrameFence(false);
	puts("C48 live CHCR0 values/aliases, actual DMA completion, other/replaced handler PASS");
}
static void PortWrite(){
	Init48();
	ram[0]=0x7001;ram[1]=0x2150;ram[2]=0x7213;ram[3]=0x0022;
	PromoteAt(Base);Sh3Cv1kFrameFence(true);
	for(UINT32 a:{0x04000130u,0x84000130u,0xa4000130u}){
		for(UINT32 v:{0u,0x1234567fu,0xffffffffu}){
			const UINT32 before=0xaabbccdd;
			m_sh3internal_lower[PJDR_PKDR]=before;
			WB(a,UINT8(v));
			const UINT32 expected=m_sh3internal_lower[PJDR_PKDR];
			Check(expected==((v&255)<<24|0x00bbccdd),"actual PJDR byte mask");
			m_sh3internal_lower[PJDR_PKDR]=before;
			m_r[1]=a;m_r[5]=v;m_ea=0x55555555;m_r[2]=3;
			Check(TryAt(Base)==3 && m_sh3internal_lower[PJDR_PKDR]==expected&&
				m_ea==a&&m_r[5]==v&&m_r[2]==22&&m_sh4_icount==97,"native PJDR merge, EA and cycles");
		}
	}
	Check(!portCalls48&&cv1kV2Stats.c48DirectPort==9,"J no-op contract and count");
	m_r[1]=0x84000131;m_r[5]=0x19;
	const UINT32 prev=m_sh3internal_lower[PJDR_PKDR];
	Check(TryAt(Base)==1&&m_sh3internal_lower[PJDR_PKDR]==prev,"adjacent byte falls back");
	Sh3Cv1kFrameFence(false);
	Sh3SetWritePortHandler(ChangedPort48);
	Check(!cv1kC48PortJ,"port replacement revokes");
	Cv1kV2InvalidateAll();PromoteAt(Base);
	Sh3Cv1kFrameFence(true);m_r[1]=0x84000130;
	Check(TryAt(Base)==1&&!portCalls48&&m_sh3internal_lower[PJDR_PKDR]==prev,"changed callback stays original");
	WB(m_r[1],0x33);Check(portCalls48==1&&m_sh3internal_lower[PJDR_PKDR]==(0x33000000u|(prev&0xffffff)),"real callback and shadow preserved");
	Sh3Cv1kFrameFence(false);
	puts("C48 PJDR byte mask, mirrors, adjacent byte and changed port callback PASS");
}
static void OtherWidthsAndAlias(){
	Init48();
	ram[0]=0x7001;ram[1]=0x2151;ram[2]=0x7213;ram[3]=0x0022;
	PromoteAt(Base);Sh3Cv1kFrameFence(true);m_r[1]=0x04000130;m_r[5]=0xffff;
	Check(TryAt(Base)==1&&!cv1kV2Stats.c48DirectPort&&m_sh3internal_lower[PJDR_PKDR]==0x12345678,"word write retained");
	Sh3Cv1kFrameFence(false);
	Init48();
	Sh3MapMemory((UINT8*)m_sh3internal_lower,0x1000000,0x100ffff,MAP_ROM);
	Sh3SetCv1kTrackedIO();Sh3SetCv1kFastMemory((UINT8*)ram.data(),0x800000,NULL);
	Sh3SetCv1kInternalIO(NoOpJ48);
	Check(!cv1kC48PortJ,"overlapping internal shadow fetch map rejected");
	puts("C48 other widths and possible executable alias PASS");
}
static void AddressForms(){
	// Ordinary direct, postincrement, postincrement same-reg, disp,
	// indexed, GBR-relative and special PR load all use the real DMA word.
	const UINT16 forms[]={0x6312,0x6316,0x6116,0x5310,0x031e,0xc600,0x4126};
	for(unsigned i=0;i<sizeof(forms)/2;i++){
		Init48();
		ram[0]=0x7001;ram[1]=forms[i];ram[2]=0x7213;ram[3]=0x0022;
		PromoteAt(Base);Sh3Cv1kFrameFence(true);
		const UINT32 addr=0x8400002c,v=0x1234abcd;
		m_SH4_CHCR0=v;m_r[0]=i==4?UINT32(-1):0;m_r[1]=addr;m_gbr=addr;
		m_r[3]=0x87654321;m_pr=0x23456789;m_ea=0xabcdef01;
		UINT32 regs[16];memcpy(regs,m_r,sizeof(regs));const UINT32 pr=m_pr,ea=m_ea;
		m_sh4_icount=100;m_pc=Base+2;execute_one(0x7001);m_pc=Base+4;execute_one(forms[i]);
		m_pc=Base+6;execute_one(0x7213);
		UINT32 expected[16];memcpy(expected,m_r,sizeof(expected));const UINT32 epr=m_pr,eea=m_ea;
		memcpy(m_r,regs,sizeof(regs));m_pr=pr;m_ea=ea;
		Check(TryAt(Base)==3&&!memcmp(expected,m_r,sizeof(regs))&&m_pr==epr&&m_ea==eea&&
			cv1kV2Stats.c48DirectDMA==1,"DMA addressing form differential");
		Sh3Cv1kFrameFence(false);
	}
	// Delay slots, including exact fallback for the neighboring register.
	Init48();
	ram[0]=0x7001;ram[1]=0xa00d;ram[2]=0x6312;ram[16]=0x7213;ram[17]=0x0022;
	PromoteAt(Base);Sh3Cv1kFrameFence(true);m_SH4_CHCR0=0x1234abcd;m_r[1]=0x8400002c;
	Check(TryAt(Base)==3&&m_pc==Base+32&&m_r[3]==0x1234abcd&&m_ea==m_r[1]&&m_sh4_icount==96,"DMA delay slot");
	m_r[1]=0x84000030;m_r[3]=0x77777777;m_ea=0x11111111;
	Check(TryAt(Base)==1&&m_pc==Base+2&&m_r[3]==0x77777777&&m_ea==0x11111111&&m_sh4_icount==99,"DMA delayed guard atomic");
	Sh3Cv1kFrameFence(false);
	Init48();
	ram[0]=0x7001;ram[1]=0xa00d;ram[2]=0x2150;ram[16]=0x7213;ram[17]=0x0022;
	PromoteAt(Base);Sh3Cv1kFrameFence(true);m_r[1]=0x84000130;m_r[5]=0x42;
	Check(TryAt(Base)==3&&m_pc==Base+32&&m_sh3internal_lower[PJDR_PKDR]==0x42345678&&m_ea==m_r[1]&&m_sh4_icount==96,"PJDR delay slot");
	Sh3Cv1kFrameFence(false);
	puts("C48 seven DMA addressing forms and two delayed slots PASS");
}
static void InlineIdle(){
	Init48(true,true);
	ram[0]=0x7001;ram[1]=0x6312;ram[2]=0x7213;ram[3]=0x0022;
	ram[0x200]=0x1234;ram[0x201]=0xabcd;
	PromoteAt(Base);Sh3Cv1kFrameFence(true);
	m_r[1]=Base+0x400;
	Check(TryAt(Base)==3&&m_r[3]==0x1234abcd&&!cv1kV2Stats.c47DirectIdle,"inline direct idle-page read");
	m_r[1]=Base+0x14;m_r[3]=0xabcdef00;
	Check(TryAt(Base)==1&&m_r[3]==0xabcdef00,"exact idle address fallback");
	const INT32 n=m_sh4_icount;RL(m_r[1]);Check(m_sh4_icount==n-idleBurn48,"original idle burn at matching PC");
	Sh3Cv1kFrameFence(false);
	Sh3SetReadLongHandler(1,ChangedRead48);
	Cv1kV2InvalidateAll();PromoteAt(Base);
	Sh3Cv1kFrameFence(true);m_r[1]=Base+0x400;
	Check(TryAt(Base)==1&&RL(m_r[1])==0xdecafbad,"changed idle handler cannot bypass");
	Sh3Cv1kFrameFence(false);puts("C48 inline idle backing, exact excluded address, handler replacement PASS");
}
struct IOResult48{std::vector<Snapshot> states;UINT32 chcr,port;UINT64 guards,groups,dma,writes;};
static IOResult48 Loop48(unsigned mode,bool enabled){
	setenv("FBNEO_CV1K_V2_C48",enabled?"1":"0",1);
	Init48(enabled);
	if(!mode)cv1kV2Enabled=false;
	ram[0]=0x6312;ram[1]=0x2450;ram[2]=0x7001;ram[3]=0x7303;
	ram[4]=0xa00a;ram[5]=0x0009; // jump to second native block
	ram[16]=0x7213;ram[17]=0xafed;ram[18]=0x0009; // return to base
	m_r[1]=0x8400002c;m_r[4]=0x84000130;m_r[5]=0x1234abcd;
	if(mode){PromoteAt(Base);PromoteAt(Base+32);}
	IOResult48 r={};m_pc=Base;m_sh4_icount=0;
	for(unsigned i=0;i<32;i++){
		m_SH4_CHCR0=i*0x10001u;
		Sh3Cv1kFrameFence(true);r.states.push_back(Snap(Sh3Run_timerhack(5+(i*79)%1021)));Sh3Cv1kFrameFence(false);
	}
	r.chcr=m_SH4_CHCR0;r.port=m_sh3internal_lower[PJDR_PKDR];r.guards=cv1kV2Stats.globalGuard;r.groups=cv1kV2Stats.globalGroups;
	r.dma=cv1kV2Stats.c48DirectDMA;r.writes=cv1kV2Stats.c48DirectPort;return r;
}
static int RunC48Tests(){
	setvbuf(stdout,NULL,_IOLBF,0);
	DMARead();PortWrite();OtherWidthsAndAlias();AddressForms();InlineIdle();
	const auto a=Loop48(0,false),b=Loop48(4,false),c=Loop48(4,true);
	for(unsigned i=0;i<a.states.size();i++){Compare(a.states[i],b.states[i],530,i);Compare(a.states[i],c.states[i],531,i);}
	Check(a.chcr==b.chcr&&b.chcr==c.chcr&&a.port==b.port&&b.port==c.port,"exact I/O end state");
	printf("C48 real-handler loop guards %llu/%llu groups %llu/%llu DMA %llu PJDR %llu\n",
		(unsigned long long)b.guards,(unsigned long long)c.guards,(unsigned long long)b.groups,(unsigned long long)c.groups,
		(unsigned long long)c.dma,(unsigned long long)c.writes);
	Check(b.guards>100 && !c.guards&&c.dma>100&&c.writes>100&&c.groups<b.groups,"internal rescue loop");
	puts("C48 real-handler loop differential PASS");
	// Prior tests run with new options available; only explicit contracts
	// enable the new internal-register paths.
	setenv("FBNEO_CV1K_V2_C48","1",1);
	IORead();for(unsigned size=0;size<3;size++)Scratch(size);ScratchAlias();DelaySlot();Profile();CompactSize();
	for(unsigned size=0;size<3;size++)ExactStore(size);
	OpaqueAndLookahead();HashIndex();Coherence();PauseCoherence();Kernels();FineCells();LegacyWrites();StoreLoopCompare();GlobalSMC();FrameFence();
	for(unsigned k=0;k<=10;k++){
		const auto x=GlobalCase(k,0),y=GlobalCase(k,4);
		for(unsigned i=0;i<x.size();i++)Compare(x[i],y[i],540+k,i);
	}
	RelativeEncodings();OddAndGuard();
	puts("C48 all real-handler and previous differential tests PASS");
	return 0;
}

#ifndef SH3_V4B_TEST
int main(){
	setenv("FBNEO_CV1K_V4B_SR","0",1);
	return RunC48Tests();
}
#endif
