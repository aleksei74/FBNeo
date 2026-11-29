// C-2: compact alias-aware write generations. P4 and ambiguous
// mappings use the opaque epoch. Only registered CV1000 backing pages
// may skip comparisons, and a new CPU slice always revalidates them.
#if SH3_NATIVE_V2
static constexpr unsigned Cv1kV2WatchLimit=254,Cv1kV2Opaque=255;
static constexpr unsigned Cv1kV2WatchMapSize=(AM>>SH3_SHIFT)+1;
static uintptr_t cv1kV2WatchPages[Cv1kV2WatchLimit];
// C43: a 256-byte physical backing cell, indexed by the same
// alias-aware page ID. The first 256 counters keep the old ABI.
static constexpr unsigned Cv1kC43CellShift=8,Cv1kC43Cells=SH3_PAGE_SIZE>>Cv1kC43CellShift;
static_assert(Cv1kC43Cells==256,"C43 emitter cell ABI");
static uint64_t cv1kV2Generations[256+256*Cv1kC43Cells];
static UINT8 cv1kC43CodeCells[256*Cv1kC43Cells];
static bool cv1kC43FineWatch;
static UINT8 *cv1kV2WatchStorage;
static uint64_t cv1kC43PausedMap;
static inline unsigned Cv1kC43Cell(unsigned id,unsigned off){
	return id*Cv1kC43Cells+(off>>Cv1kC43CellShift);
}
static inline uint64_t *Cv1kC43Generation(unsigned id,unsigned off){
	return cv1kV2Generations+256+Cv1kC43Cell(id,off);
}
static void Cv1kC43ClearCells(){
	memset(cv1kV2Generations+256,0,sizeof(cv1kV2Generations)-256*sizeof(uint64_t));
	memset(cv1kC43CodeCells,0,sizeof(cv1kC43CodeCells));
	memset(cv1kC43CodeCells+255*Cv1kC43Cells,1,Cv1kC43Cells);
}
static void Cv1kC43MarkCode(unsigned id,UINT32 pc,unsigned bytes){
	if(!cv1kC43FineWatch||!id||!bytes)return;
	const unsigned off=pc&SH3_PAGEM;
	// All compiled spans fit one source page. Sticky occupancy is
	// conservative on retirement and is cleared only with code cache.
	const unsigned first=Cv1kC43Cell(id,off);
	const unsigned last=Cv1kC43Cell(id,off+bytes-1);
	memset(cv1kC43CodeCells+first,1,last-first+1);
}
static uint64_t &cv1kV2OpaqueEpoch=cv1kV2Generations[Cv1kV2Opaque];
static UINT8 *cv1kV2WriteWatch;
static unsigned cv1kV2WatchCount;
static uint64_t cv1kV2MapVersion,cv1kV2SliceEpoch;
static UINT8 cv1kV2TrackedHandlers;
static UINT8 *cv1kV2TrustedRam,*cv1kV2TrustedRom;
static UINT32 cv1kV2TrustedRamSize;
static uintptr_t cv1kV2ScratchRam;
static bool cv1kV2ScratchWatched;
static bool cv1kV2VerifyAlways;
static bool Cv1kV2RangesOverlap(uintptr_t a,size_t n,uintptr_t b,size_t m){
	return a<=b?b-a<n:a-b<m;
}
static void Cv1kV2BindWritePage(unsigned id){
	const uintptr_t base=cv1kV2WatchPages[id-1];
	for(unsigned i=0;i<Cv1kV2WatchMapSize;i++){
		const uintptr_t w=(uintptr_t)MemMapW[i];
		if(w<SH3_MAXHANDLER || !Cv1kV2RangesOverlap(w,SH3_PAGE_SIZE,base,SH3_PAGE_SIZE))continue;
		UINT8 &entry=cv1kV2WriteWatch[i];
		entry=(w!=base || (entry && entry!=id))?Cv1kV2Opaque:id;
	}
}
static void Cv1kV2RevokeTrust(){
	if(cv1kV2TrustedRam || cv1kV2TrustedRom || cv1kV2ScratchRam)++cv1kV2MapVersion;
	cv1kV2TrustedRam=cv1kV2TrustedRom=NULL;cv1kV2TrustedRamSize=0;
	cv1kV2ScratchRam=0;cv1kV2ScratchWatched=false;
}
static void Cv1kV2WriteMapChanged(){
	++cv1kV2MapVersion;Cv1kV2RevokeTrust();
	if(!cv1kV2WriteWatch)return;
	++cv1kV2OpaqueEpoch;
	memset(cv1kV2WriteWatch,0,Cv1kV2WatchMapSize);
	for(unsigned i=1;i<=cv1kV2WatchCount;i++)Cv1kV2BindWritePage(i);
}
static unsigned Cv1kV2WatchCode(const void *base){
	if(!cv1kV2WriteWatch)return 0;
	const uintptr_t a=(uintptr_t)base;
	for(unsigned i=0;i<cv1kV2WatchCount;i++)if(cv1kV2WatchPages[i]==a)return i+1;
	if(cv1kV2WatchCount==Cv1kV2WatchLimit)return 0;
	cv1kV2WatchPages[cv1kV2WatchCount++]=a;
	if(cv1kV2ScratchRam && Cv1kV2RangesOverlap(a,SH3_PAGE_SIZE,cv1kV2ScratchRam,0x4000))
		cv1kV2ScratchWatched=true;
	cv1kV2Generations[cv1kV2WatchCount]=0;
	if(cv1kC43FineWatch){
		memset(Cv1kC43Generation(cv1kV2WatchCount,0),0,Cv1kC43Cells*sizeof(uint64_t));
		memset(cv1kC43CodeCells+Cv1kC43Cell(cv1kV2WatchCount,0),0,Cv1kC43Cells);
	}
	Cv1kV2BindWritePage(cv1kV2WatchCount);return cv1kV2WatchCount;
}
static inline __attribute__((always_inline)) void Cv1kV2NoteWrite(UINT32 a,unsigned n){
	if(!cv1kV2WriteWatch)return;
	if(a>=0xe0000000 || n>SH3_PAGE_SIZE-(a&SH3_PAGEM)){
		// Explicit CV1000 board contract, exact 16 KiB P4 backing only.
		// All remaps revoke it; any watched host alias restores opacity.
		const UINT32 off=a-0xf0000000u;
		if(cv1kV2ScratchRam && !cv1kV2ScratchWatched &&
			off<0x4000 && n<=0x4000-off)return;
		++cv1kV2OpaqueEpoch;return;
	}
	const unsigned id=cv1kV2WriteWatch[(a&AM)>>SH3_SHIFT];
	if(id){
		++cv1kV2Generations[id];
		if(cv1kC43FineWatch && id!=Cv1kV2Opaque && n){
			const unsigned off=a&SH3_PAGEM;
			auto *first=Cv1kC43Generation(id,off);
			auto *last=Cv1kC43Generation(id,off+n-1);
			do{++*first++;}while(first<=last);
		}
	}
}
static inline void Cv1kV2NoteOpaqueWrite(){
	if(cv1kV2WriteWatch)++cv1kV2OpaqueEpoch;
}
static inline void Cv1kV2NoteHandlerWrite(unsigned id){
	if(!(cv1kV2TrackedHandlers&(1u<<id)))Cv1kV2NoteOpaqueWrite();
}
static void Cv1kV2SetTracked(unsigned i,bool tracked){
	if(i>=SH3_MAXHANDLER)return;
	cv1kV2TrackedHandlers=(cv1kV2TrackedHandlers&~(1u<<i))|(unsigned(tracked)<<i);
	Cv1kV2NoteOpaqueWrite();
}
static void Cv1kV2WatchClear(){
	cv1kV2WatchCount=0;cv1kV2ScratchWatched=false;++cv1kV2OpaqueEpoch;++cv1kV2MapVersion;++cv1kV2SliceEpoch;
	if(cv1kV2WatchStorage)memset(cv1kV2WatchStorage,0,Cv1kV2WatchMapSize);
	Cv1kC43ClearCells();
}
static void Cv1kV2WatchReset(){
	delete[] cv1kV2WatchStorage;cv1kV2WatchStorage=cv1kV2WriteWatch=NULL;
	cv1kC43FineWatch=false;Cv1kC43ClearCells();
	cv1kV2WatchCount=0;cv1kV2ScratchRam=0;cv1kV2ScratchWatched=false;
	memset(cv1kV2Generations,0,sizeof(cv1kV2Generations));
	++cv1kV2MapVersion;++cv1kV2SliceEpoch;cv1kV2VerifyAlways=true;
}
static void Cv1kV2WatchEnable(){
	cv1kV2VerifyAlways=Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_VERIFY_ALWAYS"),false);
	if(!Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_WRITE_AUDIT"),true))return;
	cv1kV2WriteWatch=cv1kV2WatchStorage=new(std::nothrow) UINT8[Cv1kV2WatchMapSize]();
}
// During an interpreter-only synchronous CPU frame, no native code
// can execute. Restore ownership and force a fresh exact validation
// fence before any subsequent native entry, even after raw writes.
static void Cv1kC43PauseWatch(bool on){
	if(on){
		cv1kC43PausedMap=cv1kV2MapVersion;cv1kV2WriteWatch=NULL;return;
	}
	if(!cv1kV2WatchStorage || cv1kV2WriteWatch)return;
	cv1kV2WriteWatch=cv1kV2WatchStorage;
	if(cv1kC43PausedMap!=cv1kV2MapVersion){
		memset(cv1kV2WriteWatch,0,Cv1kV2WatchMapSize);
		for(unsigned i=1;i<=cv1kV2WatchCount;i++)Cv1kV2BindWritePage(i);
	}
	++cv1kV2OpaqueEpoch;++cv1kV2SliceEpoch;
}
static bool Cv1kV2TrustedCode(UINT32 pc,const UINT8 *base){
	if(cv1kV2VerifyAlways || !cv1kV2WriteWatch || pc>=0xe0000000)return false;
	const UINT32 a=(pc&AM)&~SH3_PAGEM;
	if(cv1kV2TrustedRom && a<0x400000 && base==cv1kV2TrustedRom+a)return true;
	return cv1kV2TrustedRam && a>=0xc000000 && a<0xd000000 &&
		base==cv1kV2TrustedRam+((a-0xc000000)&(cv1kV2TrustedRamSize-1));
}
static void Cv1kV2TrustScratch(UINT8 *ram,UINT32 size){
	cv1kV2ScratchRam=0;cv1kV2ScratchWatched=false;
	if(!cv1kV2WriteWatch || !(cv1kV2TrackedHandlers&1u) || !ram || size!=0x4000)return;
	const unsigned page=0xf0000000u>>SH3_SHIFT;
	if(MemMapW[page]!=ram || MemMapR[page]!=ram || MemMapF[page]!=ram)return;
	cv1kV2ScratchRam=(uintptr_t)ram;
	for(unsigned i=0;i<cv1kV2WatchCount;i++)
		if(Cv1kV2RangesOverlap(cv1kV2WatchPages[i],SH3_PAGE_SIZE,cv1kV2ScratchRam,size))
			cv1kV2ScratchWatched=true;
}
static void Cv1kV2TrustMemory(UINT8 *ram,UINT32 size,UINT8 *rom){
	Cv1kV2RevokeTrust();
	if(!(cv1kV2TrackedHandlers&1u))return; // explicit board contract
	bool ramOK=ram && (size==0x800000 || size==0x1000000);
	for(UINT32 off=0;ramOK && off<0x1000000;off+=SH3_PAGE_SIZE){
		const unsigned idx=(0xc000000+off)>>SH3_SHIFT;
		UINT8 *p=ram+(off&(size-1));
		if(MemMapR[idx]!=p || MemMapW[idx]!=p || MemMapF[idx]!=p)ramOK=false;
	}
	bool romOK=rom!=NULL;
	for(UINT32 off=0;romOK && off<0x400000;off+=SH3_PAGE_SIZE)
		if(MemMapF[off>>SH3_SHIFT]!=rom+off)romOK=false;
	if(ramOK){cv1kV2TrustedRam=ram;cv1kV2TrustedRamSize=size;}
	if(romOK)cv1kV2TrustedRom=rom;
	if(cv1kV2WriteWatch)bprintf(PRINT_UI,_T("CV1000 SH3 V2 verification backing: RAM %s, ROM %s\n"),
		ramOK && !cv1kV2VerifyAlways?_T("registered"):_T("always compare"),
		romOK && !cv1kV2VerifyAlways?_T("registered"):_T("always compare"));
}
#else
static inline void Cv1kV2WriteMapChanged(){}
static inline void Cv1kV2NoteWrite(UINT32,unsigned){}
static inline void Cv1kV2NoteOpaqueWrite(){}
static inline void Cv1kV2NoteHandlerWrite(unsigned){}
static inline void Cv1kV2SetTracked(unsigned,bool){}
static inline void Cv1kV2TrustMemory(UINT8*,UINT32,UINT8*){}
static inline void Cv1kV2TrustScratch(UINT8*,UINT32){}
static inline void Cv1kV2RevokeTrust(){}
#endif
