// Stage C-2 frontend. Compact write watches and guarded static native
// links. Only link stubs are patched; retired descriptors stay pinned.
#if SH3_NATIVE_V2
static constexpr unsigned Cv1kV2Sets=2048,Cv1kV2Ways=4;
static constexpr unsigned Cv1kV2Entries=Cv1kV2Sets*Cv1kV2Ways;
static constexpr unsigned Cv1kV2LearnEntries=1024,Cv1kV2Hot=3,Cv1kV2Min=12;
// A bounded, time-stratified sample in each CPU slice replaces the
// global increment on every backward miss. Active physical-page
// bitmaps reject absent entries before accessing the 64 KiB directory.
static constexpr unsigned Cv1kV2PageCount=(AM>>SH3_SHIFT)+1;
// Exact halfword-entry bits on active physical pages. Sticky on retire
// (other virtual aliases may share a bit); reset frees all bitmaps.
static UINT8 *cv1kV2PageTags[Cv1kV2PageCount];
static void Cv1kV2ClearPages(){
	for(auto &p:cv1kV2PageTags){delete[] p;p=NULL;}
}
static constexpr UINT32 Cv1kV2Blocked=0x80000000u;
struct Cv1kV2Slot {
	UINT32 pc,id; // 0 = empty; 1-based metadata index; high bit = pinned/disabled
};
struct Cv1kV2Set { Cv1kV2Slot way[Cv1kV2Ways]; };
static_assert(sizeof(Cv1kV2Set)*Cv1kV2Sets==65536,"64 KiB hot directory");
struct Cv1kV2Entry {
	const UINT16 *source;
	UINT32 offset;
	UINT16 ops[Sh3Native::MaxOps];
	UINT8 count,shortExits,kind; // 0 legacy, 1 compact-leaf, 2 compact-wide
	UINT8 body,extra,longRead; // body<count iff a terminal branch is emitted
	UINT8 repeat,writes;
	UINT16 watch,link,region,global;
	UINT8 regionMember;
	uint64_t regionTried;
	uint64_t generation,opaqueEpoch,sliceEpoch;
};
struct Cv1kV2Learn {
	UINT32 pc,epoch;
	UINT16 first;
	UINT8 heat,rejected;
};
struct Cv1kV2Stats {
	UINT64 probes,hits,ops,built,rejected,changed,guards,full,negative;
	UINT64 samples,ready,setFull,retired,disabled,skipped;
	UINT64 compactBuilt,compactCalls,compactOps,compactBytes,legacyBuilt,resets;
	UINT64 terminalBuilt,terminalCalls,taken,notTaken,extendedBuilt,cycles;
	UINT64 dirtyChecks,untracked,chainGroups,chainJoined,selfLaps,selfBuilt;
	UINT64 verifyChecks,verifySkipped;
	UINT64 linkGroups,linkBodies,linkEdges,linkPatched,linkBuilt,linkStops;
	UINT64 residentGroups,residentBlocks,residentOps,residentBuilt,residentReject,residentInvalid,residentChecks;
	UINT64 globalGroups,globalBlocks,globalOps,globalBuilt,globalPatched,globalChecks,globalInvalid;
	UINT64 globalFence,globalCold,globalBudget,globalGuard,globalEager,globalSkipped,globalFull,globalDT,globalCooldown,globalMasked,globalReenabled;
	UINT64 c41Negative,c41PageFull,c41DirectoryFull,c41Static,c41Dynamic,c41Sequential,c41Return,c41TrustedChecks,c41UnknownChecks,c41WarmVisits,c41EagerDeferred;
	UINT64 c42Unsupported,c42Footprint,c42Limit,c42Terminal,c42Kernel,c42FastNegative,c42Samples,c42Tier3Built,c42Tier3Ops,c42ShortCompare;
	UINT64 c43FineBlocks,c43CoarseBlocks,c43GenerationChecks,c43TokenChecks,c43BothChecks,c43AdmissionStopped;
	UINT64 c43JitFrames,c43InterpFrames,c43BadWindows,c43Switches;
	UINT64 c44Relative,c44Calls,c44EarlySwitches,c44EarlyChecks;
	UINT64 c45RamBlocks,c45RomBlocks,c45CmpAllowed,c45CmpProtected,c45BranchAllowed,c45BranchProtected;
	UINT64 c46Guard[Sh3V2::GuardKinds],c46PreciseStores;
	UINT64 c47DirectIO,c47DirectScratch,c47DirectIdle,c47Samples,c47Region[33];
	UINT64 c48DirectDMA,c48DirectPort;
	UINT64 v4bStatus,v4bBlocks;
	UINT64 v4c2Adapters,v4c2Direct,v4c2Bytes,v4c2Saved,v4c2Carried,v4c2Fallback;
	UINT64 v4dLiterals,v8Pairs,v8Branches,v9Built,v9Calls,v9Rounds,v9Ops,v9Rejects;
	UINT64 v10CopyBuilt,v10CopyCalls,v10CopyRounds,v10CopyOps,v10CopyRejects,v10Release;
	UINT64 v11SlotCount,v11StackRuns,v11StackWords;
	UINT64 v13Probes,v13Built,v13Bytes,v13Entries,v13Laps,v13Sides,v13Guards,v13Budget,v13Gate,v13Retired,v13Hits;
};
static Cv1kV2Stats cv1kV2Stats;
static Cv1kV2Set *cv1kV2Fast;
static Cv1kV2Entry *cv1kV2Table;
static Cv1kV2Learn cv1kV2Learn[Cv1kV2LearnEntries];
static Sh3V2::CodeCache cv1kV2Code;
static Sh3V2::LinkDesc *cv1kV2Links;
static unsigned cv1kV2LinkCount;
static bool cv1kV2LinkEnabled;
// Fixed-size immutable regions; generated code has no references to
// movable directory entries. Regions share the existing 8 MiB cache.
static constexpr unsigned Cv1kC3MaxMembers=12,Cv1kC3MaxRegions=512;
struct Cv1kC3Member {
	const UINT16 *source;
	UINT32 pc,offset;
	UINT16 ops[Sh3Native::MaxOps];
	UINT16 watch;
	UINT8 count,body;
	bool trusted,hasPrediction;
	UINT32 prediction;
	uint64_t generation;
};
struct Cv1kC3Region {
	uint64_t mapVersion,opaque,slice,buildEpoch;
	unsigned count;
	bool active;
	Cv1kC3Member members[Cv1kC3MaxMembers];
};
static Cv1kC3Region *cv1kC3Regions;
static unsigned cv1kC3Count;
static bool cv1kC3Enabled;
// C4 pinned descriptors, one native body per promoted guest entry.
// The generated entry gate checks both an exact validation token and
// the live backing-page generation, even for an old incoming edge.
struct Cv1kC4Edge {UINT32 pc,at,linked,next;bool reuseSafe;UINT32 normalAt;};
struct Cv1kC4Block {
	Sh3V2::GlobalStamp stamp;
	uint64_t mapVersion;
	const UINT16 *source;
	UINT32 pc,offset,reuseOffset;
	UINT16 reloadMask,dirtyMask;
	UINT16 ops[Sh3Native::MaxOps];
	UINT8 count,body,watch,edges;
	bool active,trusted,v9Literal,v10Copy;
	UINT8 coherent,verifyCount;
	UINT32 trialGroups,trialOps;
	uint64_t retrySlice;
	Cv1kC4Edge edge[3];
};
struct Cv1kC4Target {UINT32 pc,pad;const void *entry;};
static_assert(sizeof(Cv1kC4Target)==16 && offsetof(Cv1kC4Target,entry)==8,"C4 indirect map ABI");
static constexpr unsigned Cv1kC4MaxBlocks=Cv1kV2Entries;
static constexpr unsigned Cv1kC4MapSize=8192;
static Cv1kC4Block *cv1kC4Blocks;
struct Cv1kV4CProfile {Sh3V2::V4CEdgeProfile live;uint64_t previous[3];};
static Cv1kV4CProfile *cv1kV4CProfiles;
static bool cv1kV4CReuse,cv1kV4CStitch,cv1kV4DLiterals,cv1kV8Fusion,cv1kV9Literal;
static bool cv1kV10Copy,cv1kV10Literal,cv1kV10Flow,cv1kV11Slots,cv1kV11Stack;
static unsigned cv1kV4CAdapterBytes;
static bool cv1kV13Enabled,cv1kV14CompactRegion;
static constexpr unsigned Cv1kV13ProbeLimit=128,Cv1kV13ActiveLimit=8,Cv1kV13RegionLimit=4,Cv1kV13ByteLimit=32*1024;
struct Cv1kV13Probe {
	UINT64 hits,frame;
	UINT16 ids[4];
	UINT8 count,closingEdge,state;
	UINT32 stub,region;
};
static Cv1kV13Probe cv1kV13Probes[Cv1kV13ProbeLimit];
static unsigned cv1kV13Count,cv1kV13Scan,cv1kV13Built,cv1kV13Bytes;
static UINT64 cv1kV13FrameNumber;
static void Cv1kV13Frame();
static void Cv1kV13Invalidate(const Cv1kC4Block &d);
// Both emitters allocate non-hot GPRs in ascending guest-register
// order to w9..w15. The target's list must be a nonempty prefix of
// the source's list, not merely a subset.
static bool Cv1kV4CCompatible(unsigned source,unsigned target){
	if(!target)return false;
	while(target){
		if(!source || (source&-source)!=(target&-target))return false;
		source&=source-1;target&=target-1;
	}
	return true;
}
static Cv1kC4Target *cv1kC4Map;
static unsigned cv1kC4Count,cv1kC4Unknown,cv1kC4EagerBudget,cv1kC4MinOps;
static bool cv1kC4Enabled,cv1kC4FrameOption,cv1kC4InFrame,cv1kC4LastInFrame,cv1kV2RepeatOnly;
static uint64_t cv1kC4Token,cv1kC4UnknownToken,cv1kC4LastFence,cv1kC4LastOpaque,cv1kC4LastMap,cv1kC4FrameEpoch;
static UINT16 cv1kC4CooldownQueue[Cv1kC4MaxBlocks];
static unsigned cv1kC4CooldownRead,cv1kC4CooldownWrite;
// Exact virtual-PC directory. Only touched 64 KiB guest pages allocate
// leaves. Native targets are the first member, shared with generated BR.
// Slot IDs and incoming links are pinned independently of lookup placement.
static constexpr unsigned Cv1kC41PageLimit=64,Cv1kC41Halfwords=SH3_PAGE_SIZE/2;
struct Cv1kC41Page {
	const void *entry[Cv1kC41Halfwords];
	UINT16 slot[Cv1kC41Halfwords];
	UINT32 incoming[Cv1kC41Halfwords];
	UINT8 policy[Cv1kC41Halfwords];
	uint64_t policyEpoch;
};
static_assert(SH3_SHIFT==16 && offsetof(Cv1kC41Page,entry)==0,"C41 native directory ABI");
static Cv1kC41Page **cv1kC41Pages;
static Cv1kV2Slot *cv1kC41Slots;
static UINT16 cv1kC41Free[Cv1kV2Entries],cv1kC41UsedPages[Cv1kC41PageLimit];
static unsigned cv1kC41FreeCount,cv1kC41PageCount;
static bool cv1kC42Enabled,cv1kC43Enabled,cv1kC43Auto,cv1kC43Paused,cv1kC44Enabled,cv1kC44Early,cv1kC45Enabled,cv1kC45Kernel,cv1kC46Enabled,cv1kC47Enabled,cv1kC47Compact,cv1kC47IO,cv1kC47Scratch,cv1kC47Profile,cv1kC48Enabled,cv1kC48DMA,cv1kC48Port,cv1kC48InlineIdle,cv1kV4BStatus;
struct Cv1kC47HotIO {UINT32 pc,address;UINT16 op,slot;UINT64 count,error;};
static constexpr unsigned Cv1kC47HotSize=64;
static Cv1kC47HotIO cv1kC47Hot[Cv1kC47HotSize];
static void Cv1kC47SampleIO(UINT32 pc,UINT32 addr){
	const UINT32 a=addr>=0xe0000000?addr:addr&AM;
	++cv1kV2Stats.c47Samples;
	++cv1kV2Stats.c47Region[a>=0xe0000000?32:a>>24];
	if((pc&1)||pc>=0xe0000000)return;
	const UINT8 *base=MemMapF[(pc&AM)>>SH3_SHIFT];
	if((uintptr_t)base<SH3_MAXHANDLER)return;
	UINT16 op,slot=0;
	memcpy(&op,base+(pc&SH3_PAGEM),2);
	if(Sh3V2::Delayed(op) && (pc&SH3_PAGEM)<SH3_PAGEM-1)
		memcpy(&slot,base+(pc&SH3_PAGEM)+2,2);
	auto *least=&cv1kC47Hot[0];
	for(auto &h:cv1kC47Hot){
		if(h.count && h.pc==pc && h.address==a && h.op==op && h.slot==slot){++h.count;return;}
		if(h.count<least->count)least=&h;
	}
	const UINT64 old=least->count;
	*least={pc,a,op,slot,old+1,old};
}
static uint64_t cv1kC45Token,cv1kC45ScannedEpoch=~uint64_t(0);
static bool cv1kC45LastScoped;
static unsigned cv1kC43PauseFrames,cv1kC43Window,cv1kC43TrialFrames,cv1kC43Backoff;
static UINT64 cv1kC43LastGroups,cv1kC43LastOps,cv1kC43LastChecks;
static UINT64 cv1kC43WindowGroups,cv1kC43WindowOps,cv1kC43WindowChecks;
static void Cv1kC43ResetPolicy(){
	cv1kC43Paused=false;cv1kC43PauseFrames=cv1kC43TrialFrames=0;
	cv1kC43Backoff=240;cv1kC43Window=120;
	cv1kC43LastGroups=cv1kC43LastOps=cv1kC43LastChecks=0;
	cv1kC43WindowGroups=cv1kC43WindowOps=cv1kC43WindowChecks=0;
}
static bool Cv1kC43BadWindow(UINT64 groups,UINT64 ops,UINT64 checks,unsigned frames){
	// Structural risk, not a claim of measured wall-clock speedup.
	// Thresholds derived from C42's 120-frame logs across four games.
	return groups>=UINT64(frames)*4000 && ops<groups*48 &&
		(checks*4>=groups*3 || groups>=UINT64(frames)*8000);
}
static void Cv1kC43Frame(bool on){
	if(!cv1kC43Auto)return;
	if(on){
		if(cv1kC43PauseFrames){
			--cv1kC43PauseFrames;cv1kC43Paused=true;
			Cv1kC43PauseWatch(true);++cv1kV2Stats.c43InterpFrames;
		}else ++cv1kV2Stats.c43JitFrames;
		return;
	}
	if(cv1kC43Paused){
		Cv1kC43PauseWatch(false);cv1kC43Paused=false;
		return;
	}
	++cv1kC43TrialFrames;
	const bool early=cv1kC44Early && cv1kC43TrialFrames<cv1kC43Window;
	if(early && cv1kC43TrialFrames%30)return;
	if(!cv1kC44Early && cv1kC43TrialFrames<cv1kC43Window)return;
	const UINT64 groups=cv1kV2Stats.globalGroups-cv1kC43LastGroups;
	const UINT64 ops=cv1kV2Stats.globalOps-cv1kC43LastOps;
	const UINT64 checks=cv1kV2Stats.globalChecks-cv1kC43LastChecks;
	// Strict early guard: much more conservative than the normal
	// 120-frame rule. Do not discard a partial good window.
	if(early){
		++cv1kV2Stats.c44EarlyChecks;
		if(groups<UINT64(cv1kC43TrialFrames)*12000 || ops>=groups*40)return;
		++cv1kV2Stats.c44EarlySwitches;
	}
	cv1kC43LastGroups=cv1kV2Stats.globalGroups;
	cv1kC43LastOps=cv1kV2Stats.globalOps;cv1kC43LastChecks=cv1kV2Stats.globalChecks;
	cv1kC43WindowGroups=groups;cv1kC43WindowOps=ops;cv1kC43WindowChecks=checks;
	if(Cv1kC43BadWindow(groups,ops,checks,cv1kC43TrialFrames)){
		++cv1kV2Stats.c43BadWindows;++cv1kV2Stats.c43Switches;
		cv1kC43PauseFrames=cv1kC43Backoff;
		if(cv1kC43Backoff<1920)cv1kC43Backoff*=2;
		cv1kC43Window=30;
	}else{cv1kC43Backoff=240;cv1kC43Window=120;}
	cv1kC43TrialFrames=0;
}
struct Cv1kC42HotExit {UINT32 pc;UINT16 op;UINT8 reason;UINT32 count,error;};
static constexpr unsigned Cv1kC42HotSize=32;
static Cv1kC42HotExit cv1kC42Hot[Cv1kC42HotSize];
static uint64_t cv1kC42PolicyEpoch;
static inline unsigned Cv1kC41Index(UINT32 pc){return (pc&SH3_PAGEM)>>1;}
static inline Cv1kC41Page *Cv1kC41Get(UINT32 pc){return cv1kC41Pages[pc>>SH3_SHIFT];}
static Cv1kC41Page *Cv1kC41Alloc(UINT32 pc){
	if(auto *p=Cv1kC41Get(pc))return p;
	if(cv1kC41PageCount>=Cv1kC41PageLimit){++cv1kV2Stats.c41PageFull;return NULL;}
	auto *p=new(std::nothrow) Cv1kC41Page();
	if(!p){++cv1kV2Stats.c41PageFull;return NULL;}
	cv1kC41UsedPages[cv1kC41PageCount++]=pc>>SH3_SHIFT;
	return cv1kC41Pages[pc>>SH3_SHIFT]=p;
}
static void Cv1kC41Clear(){
	if(!cv1kC41Pages)return;
	for(unsigned i=0;i<cv1kC41PageCount;i++){
		auto &p=cv1kC41Pages[cv1kC41UsedPages[i]];
		delete p;p=NULL;
	}
	cv1kC41PageCount=0;cv1kC41FreeCount=Cv1kV2Entries;
	memset(cv1kC42Hot,0,sizeof(cv1kC42Hot));cv1kC42PolicyEpoch=cv1kV2SliceEpoch/28800;
	for(unsigned i=0;i<Cv1kV2Entries;i++)cv1kC41Free[i]=Cv1kV2Entries-i;
}
static bool Cv1kC41Enable(){
	cv1kC41Pages=new(std::nothrow) Cv1kC41Page*[SH3_PAGE_COUNT]();
	cv1kC41Slots=new(std::nothrow) Cv1kV2Slot[Cv1kV2Entries]();
	if(!cv1kC41Pages || !cv1kC41Slots){
		delete[] cv1kC41Pages;cv1kC41Pages=NULL;
		delete[] cv1kC41Slots;cv1kC41Slots=NULL;return false;
	}
	Cv1kC41Clear();return true;
}
// Negative information never grants execution. Periodic relearning
// allows changed code to become hot, even for untracked external writes.
static UINT8 *Cv1kC41Policy(UINT32 pc){
	auto *p=Cv1kC41Alloc(pc);if(!p)return NULL;
	const uint64_t epoch=cv1kV2SliceEpoch/28800;
	if(p->policyEpoch!=epoch){memset(p->policy,0,sizeof(p->policy));p->policyEpoch=epoch;}
	return &p->policy[Cv1kC41Index(pc)];
}
static inline uint64_t Cv1kC4BlockToken(const Cv1kC4Block &d){
	return d.coherent?cv1kC45Token:d.trusted?cv1kC4Token:cv1kC4UnknownToken;
}
static inline unsigned Cv1kC4MapIndex(UINT32 pc){return (pc>>1)&(Cv1kC4MapSize-1);}
static void Cv1kC4ResetCode(){
	cv1kC4Count=cv1kC4Unknown=cv1kC4EagerBudget=0;
	cv1kV4CAdapterBytes=0;
	cv1kV13Count=cv1kV13Scan=cv1kV13Built=cv1kV13Bytes=0;
	cv1kV13FrameNumber=0;memset(cv1kV13Probes,0,sizeof(cv1kV13Probes));
	cv1kC4CooldownRead=cv1kC4CooldownWrite=0;++cv1kC4UnknownToken;
	if(cv1kC4Map)memset(cv1kC4Map,0,sizeof(Cv1kC4Target)*Cv1kC4MapSize);
	++cv1kC4Token;++cv1kC45Token;cv1kC45LastScoped=false;cv1kC45ScannedEpoch=~uint64_t(0);
	cv1kC4LastFence=~uint64_t(0);
}
static void Cv1kC4FrameScope(bool on){
	if(!cv1kC4Enabled||!cv1kC4FrameOption)return;
	const bool begin=on&&!cv1kC4InFrame;
	// Capture the final backing before external ownership is returned.
	// Otherwise A -> tracked B (recompiled) -> external A could match
	// an obsolete start-of-frame shadow and keep B's native body live.
	if(cv1kC45Enabled && !on && cv1kC4InFrame && !cv1kC43Paused)Cv1kC45Scan();
	if(on!=cv1kC4InFrame)Cv1kC43Frame(on);
	cv1kC4InFrame=on;++cv1kC4FrameEpoch;
	if(cv1kC45Enabled && begin && !cv1kC43Paused){
		Cv1kC45Scan();cv1kC45ScannedEpoch=cv1kC4FrameEpoch;
	}
	if(begin && cv1kV13Enabled && !cv1kC43Paused)Cv1kV13Frame();
}
static inline void Cv1kC4RefreshToken(){
	const uint64_t fence=cv1kC4InFrame?cv1kC4FrameEpoch:cv1kV2SliceEpoch;
	// Unknown blocks get a fresh token on each outer invocation.
	// They cannot force all registered RAM/ROM blocks to revalidate.
	if(!cv1kC41Pages || cv1kC4Unknown)++cv1kC4UnknownToken;
	const bool changed=cv1kV2OpaqueEpoch!=cv1kC4LastOpaque || cv1kV2MapVersion!=cv1kC4LastMap;
	const bool newFence=fence!=cv1kC4LastFence || cv1kC4InFrame!=cv1kC4LastInFrame;
	if(cv1kC45Enabled){
		const bool scoped=cv1kC4InFrame && cv1kC45ScannedEpoch==cv1kC4FrameEpoch;
		if(changed || scoped!=cv1kC45LastScoped || (!scoped && newFence))++cv1kC45Token;
		cv1kC45LastScoped=scoped;
	}
	if(newFence || changed){
		++cv1kC4Token;cv1kC4LastFence=fence;cv1kC4LastInFrame=cv1kC4InFrame;
		cv1kC4LastOpaque=cv1kV2OpaqueEpoch;cv1kC4LastMap=cv1kV2MapVersion;
	}
}
static void Cv1kC4Disable(Cv1kC4Block &d);

struct Cv1kC3Prediction {
	UINT32 pc,target,hits;
	uint64_t mapVersion;
};
static constexpr unsigned Cv1kC3PredCount=1024;
static Cv1kC3Prediction cv1kC3Pred[Cv1kC3PredCount];
static UINT32 cv1kC3PredSerial;
static inline Cv1kC3Prediction &Cv1kC3PredictSlot(UINT32 pc){
	return cv1kC3Pred[((pc>>1)^(pc>>11)^(pc>>21))&(Cv1kC3PredCount-1)];
}
static void Cv1kC3RecordDynamic(UINT32 pc,UINT32 target){
	if(target&1)return;
	auto &p=Cv1kC3PredictSlot(pc);
	if(p.pc!=pc || p.mapVersion!=cv1kV2MapVersion || p.target!=target || !p.hits){
		p={pc,target,1,cv1kV2MapVersion};
	}else if(p.hits<2){
		++p.hits;++cv1kC3PredSerial;
	}
}
static bool Cv1kC3Predict(UINT32 pc,UINT32 &target){
	const auto &p=Cv1kC3PredictSlot(pc);
	if(p.pc!=pc || p.hits<2 || p.mapVersion!=cv1kV2MapVersion)return false;
	target=p.target;return true;
}

static uint64_t Cv1kC3BuildEpoch(){
	return (cv1kV2Stats.built<<32)|cv1kC3PredSerial;
}
static bool cv1kV2Full,cv1kV2LookupOnly,cv1kV2Compact,cv1kV2Blocks,cv1kV2Chain,cv1kV2SelfLoop;
static inline unsigned Cv1kV2Minimum(){return cv1kV2Blocks?2:Cv1kV2Min;}
static UINT32 cv1kV2SampleClock,cv1kV2Random;
static INT32 cv1kV2SampleAt=-1;
static void Cv1kV2InvalidateAll(){
	if(!cv1kV2Fast)return;
	memset(cv1kV2Fast,0,sizeof(Cv1kV2Set)*Cv1kV2Sets);
	Cv1kC41Clear();Cv1kV2ClearPages();Cv1kV2WatchClear();
	cv1kV2LinkCount=0;cv1kC3Count=0;Cv1kC4ResetCode();
	memset(cv1kC3Pred,0,sizeof(cv1kC3Pred));cv1kC3PredSerial=0;
	memset(cv1kV2Learn,0,sizeof(cv1kV2Learn));
	cv1kV2Code.Reset();cv1kV2Full=false;cv1kV2SampleAt=-1;
	cv1kV2SampleClock=0;cv1kV2Random=0x957fea31u;
	++cv1kV2Stats.resets;
	if(cv1kC43Enabled){
		cv1kC43TrialFrames=0;
		cv1kC43LastGroups=cv1kV2Stats.globalGroups;
		cv1kC43LastOps=cv1kV2Stats.globalOps;cv1kC43LastChecks=cv1kV2Stats.globalChecks;
	}
}
static void Cv1kV2Reset(){
	Cv1kC41Clear();delete[] cv1kC41Pages;cv1kC41Pages=NULL;
	delete[] cv1kC41Slots;cv1kC41Slots=NULL;
	delete[] cv1kV2Fast;cv1kV2Fast=NULL;
	delete[] cv1kV2Table;cv1kV2Table=NULL;
	delete[] cv1kV2Links;cv1kV2Links=NULL;cv1kV2LinkCount=0;cv1kV2LinkEnabled=false;
	delete[] cv1kC3Regions;cv1kC3Regions=NULL;cv1kC3Count=0;cv1kC3Enabled=false;
	delete[] cv1kC4Blocks;cv1kC4Blocks=NULL;
	delete[] cv1kV4CProfiles;cv1kV4CProfiles=NULL;cv1kV4CReuse=cv1kV4CStitch=cv1kV4DLiterals=cv1kV8Fusion=cv1kV9Literal=cv1kV10Copy=cv1kV10Literal=cv1kV10Flow=cv1kV11Slots=cv1kV11Stack=cv1kV13Enabled=cv1kV14CompactRegion=false;
	delete[] cv1kC4Map;cv1kC4Map=NULL;Cv1kC4ResetCode();
	cv1kC4Enabled=cv1kC4FrameOption=cv1kC4InFrame=cv1kV2RepeatOnly=cv1kC42Enabled=false;
	cv1kC43Enabled=cv1kC43Auto=cv1kC44Enabled=cv1kC44Early=cv1kC45Enabled=cv1kC45Kernel=cv1kC46Enabled=cv1kC47Enabled=cv1kC47Compact=cv1kC47IO=cv1kC47Scratch=cv1kC47Profile=cv1kC48Enabled=cv1kC48DMA=cv1kC48Port=cv1kC48InlineIdle=cv1kV4BStatus=false;Cv1kC43ResetPolicy();
	memset(cv1kC47Hot,0,sizeof(cv1kC47Hot));
	memset(cv1kC3Pred,0,sizeof(cv1kC3Pred));cv1kC3PredSerial=0;
	memset(cv1kV2Learn,0,sizeof(cv1kV2Learn));
	cv1kV2Code.Reset();cv1kV2Stats={};cv1kV2Full=false;
	cv1kV2LookupOnly=false;cv1kV2Compact=false;cv1kV2Blocks=false;cv1kV2SampleClock=0;
	cv1kV2Chain=cv1kV2SelfLoop=false;
	cv1kV2Random=0x957fea31u;cv1kV2SampleAt=-1;
	Cv1kV2ClearPages();Cv1kV2WatchReset();
}
static bool Cv1kV2Enable(){
	cv1kV2Fast=new(std::nothrow) Cv1kV2Set[Cv1kV2Sets]();
	cv1kV2Table=new(std::nothrow) Cv1kV2Entry[Cv1kV2Entries]();
	if(!cv1kV2Fast || !cv1kV2Table){Cv1kV2Reset();return false;}
	const char *lookup=getenv("FBNEO_CV1K_V2_LOOKUP_ONLY");
	cv1kV2LookupOnly=lookup && !strcmp(lookup,"1");
	cv1kV2Compact=Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_COMPACT"),true);
	cv1kV2Blocks=cv1kV2Compact && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_BLOCKS"),true);
	cv1kV2Chain=cv1kV2Blocks && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_CHAIN"),true);
	cv1kV2SelfLoop=cv1kV2Chain && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_SELF_LOOP"),true);
	cv1kV2RepeatOnly=cv1kV2SelfLoop && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_REPEAT_ONLY"),false);
	if(!cv1kV2RepeatOnly && cv1kV2Chain && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_LINK"),true)){
		cv1kV2Links=new(std::nothrow) Sh3V2::LinkDesc[Cv1kV2Entries];
		cv1kV2LinkEnabled=cv1kV2Links!=NULL;
	}
	Cv1kV2WatchEnable();
	if(!cv1kV2RepeatOnly && cv1kV2Chain && cv1kV2WriteWatch &&
		Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_RESIDENT"),true)){
		if(!cv1kV2LookupOnly && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_GLOBAL"),true)){
			cv1kC4Blocks=new(std::nothrow) Cv1kC4Block[Cv1kC4MaxBlocks]();
			cv1kC4Map=new(std::nothrow) Cv1kC4Target[Cv1kC4MapSize]();
			cv1kC4Enabled=cv1kC4Blocks && cv1kC4Map;
			cv1kC4FrameOption=cv1kC4Enabled &&
				Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_FRAME_FENCE"),true);
			cv1kC4MinOps=8;
			if(const char *minOps=getenv("FBNEO_CV1K_V2_GLOBAL_MIN_OPS")){
				char *end=NULL;
				const unsigned long n=strtoul(minOps,&end,10);
				if(end!=minOps && !*end && n<=128)cv1kC4MinOps=unsigned(n);
			}
			if(!cv1kC4Enabled){
				delete[] cv1kC4Blocks;cv1kC4Blocks=NULL;
				delete[] cv1kC4Map;cv1kC4Map=NULL;
			}
		}
		if(!cv1kC4Enabled)cv1kC3Regions=new(std::nothrow) Cv1kC3Region[Cv1kC3MaxRegions]();
		cv1kC3Enabled=cv1kC4Enabled||cv1kC3Regions!=NULL;
		if(cv1kC3Enabled){
			delete[] cv1kV2Links;cv1kV2Links=NULL;cv1kV2LinkEnabled=false;
		}
	}
	if((cv1kC4Enabled || cv1kV2RepeatOnly) &&
		Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_C41"),true))Cv1kC41Enable();
	cv1kC42Enabled=cv1kC41Pages && cv1kC4Enabled &&
		Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_C42"),true);
	cv1kC43Enabled=cv1kC42Enabled &&
		Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_C43"),true);
	cv1kC43FineWatch=cv1kC43Enabled &&
		Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_FINE_WATCH"),true);
	cv1kC43Auto=cv1kC43Enabled && cv1kC4FrameOption &&
		Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_AUTO"),true);
	cv1kC44Enabled=cv1kC43Enabled && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_C44"),true);
	cv1kC44Early=cv1kC44Enabled && cv1kC43Auto &&
		Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_EARLY"),true);
	cv1kC45Enabled=cv1kC44Enabled && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_C45"),true);
	cv1kC45Ram=cv1kC45Enabled && cv1kC4FrameOption && cv1kC43FineWatch &&
		Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_COHERENT_RAM"),true);
	cv1kC45Rom=cv1kC45Enabled && cv1kC4FrameOption && cv1kC43FineWatch &&
		Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_COHERENT_ROM"),true);
	cv1kC45Kernel=cv1kC45Enabled && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_KERNEL"),true);
	cv1kC46Enabled=cv1kC45Enabled && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_C46"),true);
	cv1kC46ExactWatch=cv1kC46Enabled && cv1kC43FineWatch &&
		Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_EXACT_WATCH"),true);
	cv1kC46PageHash=cv1kC46Enabled && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_WATCH_HASH"),true);
	cv1kC47Enabled=cv1kC46Enabled && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_C47"),true);
	cv1kC47Compact=cv1kC47Enabled && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_COMPACT_GUARD"),true);
	cv1kC47IO=cv1kC47Enabled && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_PURE_IO"),true);
	cv1kC47Scratch=cv1kC47Enabled && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_SCRATCH"),true);
	cv1kC47Profile=cv1kC47Enabled && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_IO_PROFILE"),true);
	cv1kC48Enabled=cv1kC47Enabled && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_C48"),true);
	cv1kC48DMA=cv1kC48Enabled && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_CHCR0"),true);
	cv1kC48Port=cv1kC48Enabled && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_PJDR"),true);
	cv1kC48InlineIdle=cv1kC48Enabled && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V2_INLINE_IDLE"),true);
	cv1kV4BStatus=cv1kC48Enabled && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V4B_SR"),true);
	cv1kV4CReuse=cv1kC48Enabled && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V4C_REUSE"),false);
	cv1kV4CStitch=cv1kC48Enabled && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V4C_STITCH"),false);
	cv1kV4DLiterals=cv1kC48Enabled && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V4D_LITERAL"),false);
	cv1kV8Fusion=cv1kC48Enabled && cv1kC42Enabled && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V8_FUSION"));
	// Normal Linux ARM64 libretro preset; older stitch/reuse experiments
	// remain independent and do not mix with the new paths.
	cv1kV11Slots=cv1kC48Enabled && cv1kC42Enabled && !cv1kV4CReuse && !cv1kV4CStitch &&
		Cv1kPerformanceOption(getenv("FBNEO_CV1K_V11_SLOTS"));
	cv1kV11Stack=cv1kC48Enabled && cv1kC42Enabled && !cv1kV4CReuse && !cv1kV4CStitch &&
		Cv1kPerformanceOption(getenv("FBNEO_CV1K_V11_STACK"));
	cv1kV13Enabled=cv1kC48Enabled && cv1kC42Enabled && cv1kC45Enabled && cv1kC4FrameOption &&
		!cv1kV4CReuse && !cv1kV4CStitch &&
		Cv1kPerformanceOption(getenv("FBNEO_CV1K_V13_LOOP"));
	cv1kV14CompactRegion=cv1kV13Enabled && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V14_COMPACT_REGION"));

	if(cv1kC48Enabled && Cv1kPerformanceOption(getenv("FBNEO_CV1K_V4C_PROFILE"),false))
		cv1kV4CProfiles=new(std::nothrow) Cv1kV4CProfile[Cv1kC4MaxBlocks*3]();
	return true;
}
static inline __attribute__((always_inline)) unsigned Cv1kV2Hash(UINT32 pc){
	const UINT32 h=pc>>1;
	return (h^(h>>11)^(h>>22))&(Cv1kV2Sets-1);
}
static inline __attribute__((always_inline)) Cv1kV2Slot *Cv1kV2FindRaw(UINT32 pc){
	if(cv1kC41Pages){
		if(pc&1)return NULL;
		const auto *p=Cv1kC41Get(pc);
		const unsigned id=p?p->slot[Cv1kC41Index(pc)]:0;
		return id?&cv1kC41Slots[id-1]:NULL;
	}
	Cv1kV2Slot *w=cv1kV2Fast[Cv1kV2Hash(pc)].way;
	for(unsigned i=0;i<Cv1kV2Ways;i++){
		if(!w[i].id)return NULL; // sets are packed, even after retirement
		if(w[i].pc==pc)return w+i;
	}
	return NULL;
}
static inline __attribute__((always_inline)) Cv1kV2Slot *Cv1kV2Find(UINT32 pc){
	const UINT8 *bits=cv1kV2PageTags[(pc&AM)>>SH3_SHIFT];
	if(!bits || !(bits[(pc&SH3_PAGEM)>>4]&(1u<<((pc>>1)&7))))return NULL;
	return Cv1kV2FindRaw(pc);
}
static Cv1kV2Slot *Cv1kV2ReserveSlot(UINT32 pc,UINT32 &id){
	if(cv1kC41Pages){
		if(!cv1kC41FreeCount){++cv1kV2Stats.c41DirectoryFull;return NULL;}
		if(!Cv1kC41Alloc(pc))return NULL;
		id=cv1kC41Free[cv1kC41FreeCount-1];return &cv1kC41Slots[id-1];
	}
	const unsigned set=Cv1kV2Hash(pc);
	auto *ways=cv1kV2Fast[set].way;
	unsigned way=0;
	while(way<Cv1kV2Ways && ways[way].id)++way;
	if(way==Cv1kV2Ways){++cv1kV2Stats.setFull;return NULL;}
	id=set*Cv1kV2Ways+way+1;return &ways[way];
}
static void Cv1kV2PublishSlot(Cv1kV2Slot &slot,UINT32 pc,UINT32 id){
	slot={pc,id};
	if(cv1kC41Pages){
		--cv1kC41FreeCount;
		Cv1kC41Get(pc)->slot[Cv1kC41Index(pc)]=id;
	}
}
static void Cv1kC4MaskRoot(Cv1kC4Block &d){
	const unsigned id=unsigned(&d-cv1kC4Blocks)+1;
	if(cv1kC4CooldownWrite-cv1kC4CooldownRead>=Cv1kC4MaxBlocks)return;
	cv1kC4CooldownQueue[cv1kC4CooldownWrite++%Cv1kC4MaxBlocks]=id;
	// A physical bit is shared by up to eight virtual aliases. Do not
	// mask an unrelated live entry or a compact self-repeat.
	for(unsigned alias=0;alias<8;alias++){
		const UINT32 pc=(d.pc&AM)|(alias<<29);
		const auto *slot=Cv1kV2FindRaw(pc);
		if(!slot || (slot->id&Cv1kV2Blocked))continue;
		const auto &b=cv1kV2Table[slot->id-1];
		if(!b.global || cv1kC4Blocks[b.global-1].retrySlice<=cv1kV2SliceEpoch)return;
	}
	UINT8 *bits=cv1kV2PageTags[(d.pc&AM)>>SH3_SHIFT];
	if(bits){
		bits[(d.pc&SH3_PAGEM)>>4]&=~(1u<<((d.pc>>1)&7));
		++cv1kV2Stats.globalMasked;
	}
}
static void Cv1kC4WakeRoots(){
	while(cv1kC4CooldownRead!=cv1kC4CooldownWrite){
		const auto &d=cv1kC4Blocks[cv1kC4CooldownQueue[cv1kC4CooldownRead%Cv1kC4MaxBlocks]-1];
		if(d.retrySlice>cv1kV2SliceEpoch)break;
		++cv1kC4CooldownRead;
		if(!d.active)continue;
		UINT8 *bits=cv1kV2PageTags[(d.pc&AM)>>SH3_SHIFT];
		if(bits){bits[(d.pc&SH3_PAGEM)>>4]|=1u<<((d.pc>>1)&7);++cv1kV2Stats.globalReenabled;}
	}
}
static Sh3V2::LinkDesc *Cv1kV2LinkedTarget(UINT32 pc){
	const Cv1kV2Slot *s=Cv1kV2Find(pc);
	if(!s || (s->id&Cv1kV2Blocked))return NULL;
	const auto &b=cv1kV2Table[s->id-1];
	if(!b.link)return NULL;
	auto &d=cv1kV2Links[b.link-1];
	return d.active && d.mapVersion==cv1kV2MapVersion?&d:NULL;
}
static void Cv1kV2PatchLink(Sh3V2::LinkDesc &d,unsigned edge,UINT32 target){
	if(d.edge[edge]==target)return;
	const unsigned at=d.offset+(edge?Sh3V2::LinkFallOffset:Sh3V2::LinkTakenOffset);
	if(cv1kV2Code.PatchBranch(at,target?target:d.offset+Sh3V2::LinkExitOffset)){
		d.edge[edge]=target;++cv1kV2Stats.linkPatched;
	}
}
static void Cv1kV2DisableLink(Cv1kV2Entry &b){
	if(!b.link)return;
	auto &d=cv1kV2Links[b.link-1];
	d.active=0; // even an obsolete incoming B cannot enter this body
	for(unsigned i=0;i<cv1kV2LinkCount;i++){
		auto &s=cv1kV2Links[i];
		if(!s.active)continue;
		for(unsigned e=0;e<2;e++)if(s.edge[e]==d.offset)Cv1kV2PatchLink(s,e,0);
	}
}
static void Cv1kV2PublishLink(Cv1kV2Entry &b,UINT32 pc){
	// Preserve the C-1 self-loop fast path. Other compact blocks can
	// link without changing their existing leaf/wide register layout.
	if(!cv1kV2LinkEnabled || !b.kind || b.repeat || cv1kV2LinkCount>=Cv1kV2Entries)return;
	auto &d=cv1kV2Links[cv1kV2LinkCount];d={};
	d.body=(const UINT8*)cv1kV2Code.ExecBase()+b.offset;
	d.source=b.source;d.mapVersion=cv1kV2MapVersion;
	d.generation=b.generation;d.opaque=b.opaqueEpoch;d.slice=b.sliceEpoch;
	d.pc=pc;d.count=b.count;d.extra=b.extra;d.watch=b.watch;
	d.flags=b.kind==2?Sh3V2::LinkWide:0;
	if(b.watch && Cv1kV2TrustedCode(pc,MemMapF[(pc&AM)>>SH3_SHIFT]))d.flags|=Sh3V2::LinkTrusted;
	d.takenPC=d.fallPC=pc+b.count*2;
	if(b.body<b.count){
		const UINT16 op=b.ops[b.body];d.flags|=Sh3V2::LinkTerminal;
		if(Sh3V2::Delayed(op))d.flags|=Sh3V2::LinkDelayed;
		if(Sh3V2::Call(op))d.flags|=Sh3V2::LinkCall;
		if(Sh3V2::Dynamic(op))d.flags|=Sh3V2::LinkDynamic;
		if(Sh3V2::Conditional(op))d.flags|=Sh3V2::LinkConditional;
		d.takenPC=Sh3V2::StaticTarget(op,pc+b.body*2);
		d.fallPC=pc+(b.body+1)*2;
	}
	memcpy(d.ops,b.ops,b.count*sizeof(UINT16));
	if(!Sh3V2::PublishLink(cv1kV2Code,d))return;
	d.active=1;b.link=++cv1kV2LinkCount;++cv1kV2Stats.linkBuilt;
	if(!(d.flags&Sh3V2::LinkDynamic)){
		if(auto *t=Cv1kV2LinkedTarget(d.takenPC))Cv1kV2PatchLink(d,0,t->offset);
	}
	if(d.flags&Sh3V2::LinkConditional)
		if(auto *t=Cv1kV2LinkedTarget(d.fallPC))Cv1kV2PatchLink(d,1,t->offset);
	for(unsigned i=0;i+1<cv1kV2LinkCount;i++){
		auto &s=cv1kV2Links[i];
		if(!s.active || s.mapVersion!=cv1kV2MapVersion)continue;
		if(!(s.flags&Sh3V2::LinkDynamic) && s.takenPC==pc)Cv1kV2PatchLink(s,0,d.offset);
		if((s.flags&Sh3V2::LinkConditional) && s.fallPC==pc)Cv1kV2PatchLink(s,1,d.offset);
	}
}
static void Cv1kV2Retire(Cv1kV2Slot &slot){
	auto &retired=cv1kV2Table[(slot.id&~Cv1kV2Blocked)-1];
	Cv1kV2DisableLink(retired);
	if(retired.global)Cv1kC4Disable(cv1kC4Blocks[retired.global-1]);
	if(cv1kC41Pages){
		auto *p=Cv1kC41Get(slot.pc);const unsigned at=Cv1kC41Index(slot.pc);
		p->slot[at]=0;p->policy[at]=0;
		cv1kC41Free[cv1kC41FreeCount++]=slot.id&~Cv1kV2Blocked;
		slot={};return;
	}
	Cv1kV2Slot *ways=cv1kV2Fast[Cv1kV2Hash(slot.pc)].way;
	unsigned last=0;
	while(last+1<Cv1kV2Ways && ways[last+1].id)++last;
	if(&slot!=ways+last){
		const UINT32 id=slot.id&~Cv1kV2Blocked;
		cv1kV2Table[id-1]=cv1kV2Table[(ways[last].id&~Cv1kV2Blocked)-1];
		slot={ways[last].pc,id|(ways[last].id&Cv1kV2Blocked)};
	}
	ways[last]={};
}
static bool Cv1kV2Candidate(UINT16 op){
	// Preserve the existing full-literal CMP/PZ dispatch hook.
	return (op&0xf0ff)!=0x4011 && (cv1kV2Blocks?Sh3V2::ExtendedCandidate(op):Sh3V2::Candidate(op));
}
static inline bool Cv1kV2Allowed(){
	return !cv1kC43Paused && m_cpu_type==CPU_TYPE_SH3 && !m_delay && !m_test_irq &&
		!m_cpu_off && !sh3_end_run && m_sh4_icount>=INT32(Cv1kV2Minimum()) && !(m_pc&1);
}
static const UINT16 *Cv1kV2Source(UINT32 pc,unsigned &available){
	const UINT32 physical=pc&AM,inpage=physical&SH3_PAGEM;
	const UINT8 *page=MemMapF[physical>>SH3_SHIFT];
	available=(SH3_PAGE_SIZE-inpage)/2;
	if(available>Sh3Native::MaxOps)available=Sh3Native::MaxOps;
	if((uintptr_t)page<SH3_MAXHANDLER || available<Cv1kV2Minimum())return NULL;
	return reinterpret_cast<const UINT16*>(page+inpage);
}
static void Cv1kV2Reject(Cv1kV2Learn &learn){
	learn.rejected=1;++cv1kV2Stats.rejected;++cv1kNativeRejected;
	if(cv1kC41Pages)if(auto *p=Cv1kC41Get(learn.pc))p->policy[Cv1kC41Index(learn.pc)]=255;
}
static bool Cv1kV2Terminal(const UINT16 *code,unsigned body,unsigned available,UINT32 pc,bool relative=false){
	const UINT16 op=code[body];
	if(!cv1kV2Blocks || !Sh3V2::GlobalTerminal(op,relative))return false;
	// Match the original Flow exclusions. Even a not-taken condition
	// is left to the interpreter when a taken edge could enter a kernel.
	if((op>>8)==0x8b && (cv1kInterpLoopsEnabled || (op==0x8bfa && cv1kDataLoopsEnabled)))return false;
	if((op>>12)==10 && (op&0xfff)==0xffe)return false; // BRA self burn
	if(!Sh3V2::Delayed(op))return true;
	if(body+1>=available || !(pc+body*2+2) ||
		!(cv1kC4Enabled?Sh3V2::GlobalSafeSlot(code[body+1],cv1kC42Enabled,cv1kV11Slots):Sh3V2::SafeSlot(code[body+1])))return false;
	const UINT16 slot=code[body+1];
	const UINT32 next=pc+body*2+2;
	const bool dynamic=Sh3V2::GlobalDynamic(op,relative);
	const UINT32 distance=next-Sh3V2::StaticTarget(op,next-2);
	const bool addSmall=(slot>>12)==7 && ((slot&255)==1||(slot&255)==2||(slot&255)==4);
	if(cv1kDataLoopsEnabled &&
		(((dynamic||distance==22)&&(slot&0xf00f)==0x600e)||((dynamic||distance==8)&&addSmall)))return false;
	if(cv1kInterpLoopsEnabled && (slot==0x0009||(slot>>12)==7) &&
		(dynamic||distance==4||distance==6||distance==8))return false;
	return true;
}
static bool Cv1kC45ReleaseBranch(const UINT16 *code,unsigned body,unsigned available,UINT32 pc){
	const UINT16 op=code[body];
	const bool delayed=(op>>8)==0x8f;
	if(!cv1kV2Blocks || (!delayed && (op>>8)!=0x8b))return false;
	// Non-delayed BF 0x8bfa probes the copy decoder even on a
	// fallthrough. Its successor is outside the executed span.
	if(!delayed && op==0x8bfa && cv1kDataLoopsEnabled){
		++cv1kV2Stats.c45BranchProtected;return false;
	}
	if(delayed && (body+1>=available || !(pc+body*2+2) ||
		!Sh3V2::GlobalSafeSlot(code[body+1],cv1kC42Enabled,cv1kV11Slots)))return false;
	const INT32 target=INT32(body)+2+INT8(op);
	// Forward branches cannot enter a backward-loop kernel.
	if(INT8(op)>=0){++cv1kV2Stats.c45BranchAllowed;return true;}
	const unsigned length=unsigned(INT32(body)+1+unsigned(delayed)-target);
	const UINT16 slot=delayed?code[body+1]:0;
	const bool data=cv1kDataLoopsEnabled && (!delayed?op==0x8bfa:
		(length==12 && (slot&0xf00f)==0x600e) ||
		(length==5 && (slot>>12)==7 && ((slot&255)==1||(slot&255)==2||(slot&255)==4)));
	const bool interp=cv1kInterpLoopsEnabled && (!delayed?
		(op>=0x8bfa&&op<=0x8bfc && !data):
		(length>=3&&length<=5&&(slot==0x0009||(slot>>12)==7)));
	if(data || interp){
		// Unseen loop heads and page boundaries retain the old guard.
		if(target<0 || unsigned(target)>body){++cv1kV2Stats.c45BranchProtected;return false;}
		const UINT16 *head=code+target;
		Cv1kDataPlan plan={};
		if((data && Cv1kDataDecode(plan,head,length,delayed?(length==12?1:3):2)) ||
			(interp && body && (code[body-1]&0xf0ff)==0x4010)){
			++cv1kV2Stats.c45BranchProtected;return false;
		}
	}
	++cv1kV2Stats.c45BranchAllowed;return true;
}
static Cv1kC4Block *Cv1kC4Find(UINT32 pc){
	const auto *slot=Cv1kV2FindRaw(pc);
	if(!slot || (slot->id&Cv1kV2Blocked))return NULL;
	const auto &b=cv1kV2Table[slot->id-1];
	if(!b.global)return NULL;
	auto &d=cv1kC4Blocks[b.global-1];
	return d.active && d.pc==pc?&d:NULL;
}
static void Cv1kC4MapTarget(const Cv1kC4Block &d){
	const void *entry=(const UINT8*)cv1kV2Code.ExecBase()+d.offset;
	if(cv1kC41Pages){Cv1kC41Get(d.pc)->entry[Cv1kC41Index(d.pc)]=entry;return;}
	auto &slot=cv1kC4Map[Cv1kC4MapIndex(d.pc)];
	if(slot.entry!=entry)slot={d.pc,0,entry};
}
// Static edge stitching. A value may remain dirty only when the
// destination's own unconditional union writeback covers that GPR,
// including its zero-op validity/budget exits. All other writes reach
// guest state before shuffling any registers. No runtime allocations,
// helper calls or new guest instructions in an adapter.
static unsigned Cv1kV4CAdapter(unsigned sourceMask,unsigned sourceDirty,
		unsigned targetMask,unsigned targetDirty,UINT32 *words,unsigned &carried){
	unsigned from[16]={},to[16]={};
	for(unsigned g=0,r=9,t=9;g<16;g++){
		if(sourceMask&(1u<<g))from[g]=r++;
		if(targetMask&(1u<<g))to[g]=t++;
	}
	const unsigned carry=sourceDirty&targetDirty;
	carried=__builtin_popcount(carry);
	unsigned n=0;
	for(unsigned g=0;g<16;g++)if((sourceDirty&~carry)&(1u<<g))
		words[n++]=0xb9000000u|(19<<5)|(g<<10)|from[g];
	// Parallel copies and missing loads. A load must also wait until
	// its destination is no longer a source for a pending copy.
	unsigned pending=targetMask;
	for(unsigned g=0;g<16;g++)if(from[g] && from[g]==to[g])pending&=~(1u<<g);
	while(pending){
		bool progress=false;
		for(unsigned g=0;g<16;g++)if(pending&(1u<<g)){
			bool needed=false;
			for(unsigned h=0;h<16;h++)if(h!=g && (pending&(1u<<h)) && from[h]==to[g]){needed=true;break;}
			if(needed)continue;
			words[n++]=from[g]?0x2a0003e0u|(from[g]<<16)|to[g]:
				0xb9400000u|(19<<5)|(g<<10)|to[g];
			pending&=~(1u<<g);progress=true;
		}
		// Ascending guest-order allocations cannot produce copy cycles.
		// Refuse any unexpected layout rather than publish unsafe code.
		if(!progress)return ~0u;
	}
	return n;
}
static bool Cv1kV4CStitchEdge(const Cv1kC4Block &source,Cv1kC4Edge &edge,const Cv1kC4Block &target){
	UINT32 words[32];unsigned carried;
	const unsigned n=Cv1kV4CAdapter(source.reloadMask,source.dirtyMask,target.reloadMask,target.dirtyMask,words,carried);
	const unsigned ordinary=__builtin_popcount(source.dirtyMask)+__builtin_popcount(target.reloadMask);
	if(n==~0u || n>=ordinary || !target.reuseOffset)return false;
	UINT32 dest=target.reuseOffset;
	if(n){
		// Keep adapter publication bounded; leave the original normal
		// path available even if the code cache has no spare space.
		const unsigned bytes=((n+1)*4+15)&~15u;
		if(cv1kV4CAdapterBytes+bytes>512*1024 ||
			cv1kV2Code.Used()+bytes>Sh3V2::CodeCache::Capacity-256*1024)return false;
		words[n]=0x14000000u; // patch B only after publishing immutable adapter
		UINT32 offset;
		if(!cv1kV2Code.Publish(words,n+1,offset))return false;
		cv1kV4CAdapterBytes+=bytes;
		cv1kV2Stats.v4c2Bytes+=bytes;
		if(!cv1kV2Code.PatchBranch(offset+n*4,dest))return false;
		dest=offset;
		++cv1kV2Stats.v4c2Adapters;
	}else ++cv1kV2Stats.v4c2Direct;
	if(!cv1kV2Code.PatchBranch(edge.at,dest))return false;
	cv1kV2Stats.v4c2Saved+=ordinary-n;
	cv1kV2Stats.v4c2Carried+=carried;
	return true;
}
static void Cv1kC4Patch(Cv1kC4Block &source,Cv1kC4Edge &edge,const Cv1kC4Block *target){
	const UINT32 id=target?unsigned(target-cv1kC4Blocks)+1:0;
	if(edge.linked==id)return;
	const bool compatible=target && edge.reuseSafe && Cv1kV4CCompatible(source.reloadMask,target->reloadMask);
	const bool reuse=cv1kV4CReuse && compatible && target->reuseOffset;
	bool patched=false,stitched=false;
	if(cv1kV4CStitch && edge.normalAt){
		if(target)stitched=Cv1kV4CStitchEdge(source,edge,*target);
		if(stitched)patched=true;
		else{
			// Revert the inner branch first so an unlink always reaches
			// the source's flush+cold tail, not an old target.
			patched=cv1kV2Code.PatchBranch(edge.normalAt,target?target->offset:edge.normalAt+4) &&
				cv1kV2Code.PatchBranch(edge.at,edge.at+4);
			if(target && patched)++cv1kV2Stats.v4c2Fallback;
		}
	}else{
		const UINT32 dest=target?(reuse?target->reuseOffset:target->offset):edge.at+4;
		patched=cv1kV2Code.PatchBranch(edge.at,dest);
	}
	if(patched){
		edge.linked=id;++cv1kV2Stats.globalPatched;
		if(cv1kV4CProfiles){
			auto &p=cv1kV4CProfiles[(&source-cv1kC4Blocks)*3+(&edge-source.edge)];
			p.live.mode=!target?0:(cv1kV4CStitch?stitched:compatible)?2:1;
		}
	}
}
static void Cv1kV4CReport(){
	if(!cv1kV4CProfiles)return;
	struct Hot {UINT64 total;UINT32 block,edge;UINT64 modes[3];};
	Hot hot[12]={};UINT64 totals[3]={};
	for(unsigned i=0;i<cv1kC4Count;i++)for(unsigned j=0;j<cv1kC4Blocks[i].edges;j++){
		auto &p=cv1kV4CProfiles[i*3+j];Hot h={};h.block=i;h.edge=j;
		for(unsigned k=0;k<3;k++){
			h.modes[k]=p.live.count[k]-p.previous[k];p.previous[k]=p.live.count[k];
			totals[k]+=h.modes[k];h.total+=h.modes[k];
		}
		for(unsigned k=0;h.total && k<12;k++)if(h.total>hot[k].total){
			for(unsigned m=11;m>k;m--)hot[m]=hot[m-1];
			hot[k]=h;break;
		}
	}
	bprintf(PRINT_UI,_T("CV1K V4C edges: cold %llu linked %llu compatible %llu reuse %u epoch %llu\n"),
		(unsigned long long)totals[0],(unsigned long long)totals[1],(unsigned long long)totals[2],
		unsigned(cv1kV4CReuse),(unsigned long long)cv1kV2Stats.resets);
	for(const auto &h:hot)if(h.total){
		const auto &d=cv1kC4Blocks[h.block];const auto &e=d.edge[h.edge];
		bprintf(PRINT_UI,_T("CV1K V4C hot: from %08x to %08x cold %llu linked %llu compatible %llu mask %04x safe %u\n"),
			d.pc,e.pc,(unsigned long long)h.modes[0],(unsigned long long)h.modes[1],
			(unsigned long long)h.modes[2],unsigned(d.reloadMask),unsigned(e.reuseSafe));
	}
}
// Reverse edge chains are stable until the executable cache resets.
static void Cv1kC41Incoming(Cv1kC4Block &d,const Cv1kC4Block *target){
	const auto *p=Cv1kC41Get(d.pc);
	if(!p)return;
	for(unsigned link=p->incoming[Cv1kC41Index(d.pc)];link;){
		auto &src=cv1kC4Blocks[(link-1)/3];
		auto &edge=src.edge[(link-1)%3];link=edge.next;
		if(src.active && (!target || src.mapVersion==cv1kV2MapVersion))Cv1kC4Patch(src,edge,target);
	}
}
static void Cv1kC4Disable(Cv1kC4Block &d){
	if(!d.active)return;
	if(cv1kV13Enabled)Cv1kV13Invalidate(d);
	d.stamp.token=0;d.active=false;
	if(!d.trusted)--cv1kC4Unknown;
	if(cv1kC41Pages){
		Cv1kC41Get(d.pc)->entry[Cv1kC41Index(d.pc)]=NULL;
		Cv1kC41Incoming(d,NULL);return;
	}
	auto &indirect=cv1kC4Map[Cv1kC4MapIndex(d.pc)];
	if(indirect.entry==(const UINT8*)cv1kV2Code.ExecBase()+d.offset)indirect={};
	const unsigned id=unsigned(&d-cv1kC4Blocks)+1;
	for(unsigned i=0;i<cv1kC4Count;i++){
		auto &src=cv1kC4Blocks[i];
		if(src.active)for(unsigned j=0;j<src.edges;j++)
			if(src.edge[j].linked==id)Cv1kC4Patch(src,src.edge[j],NULL);
	}
}
// Exact short snapshots; memcpy permits unaligned source and never
// reads beyond the mapped page or the compiled instruction count.
static inline bool Cv1kC42Equal(const UINT16 *a,const UINT16 *b,unsigned n){
	while(n>=4){
		uint64_t x,y;memcpy(&x,a,8);memcpy(&y,b,8);
		if(x!=y)return false;
		a+=4;b+=4;n-=4;
	}
	if(n>=2){
		uint32_t x,y;memcpy(&x,a,4);memcpy(&y,b,4);
		if(x!=y)return false;
		a+=2;b+=2;n-=2;
	}
	return !n||*a==*b;
}
static bool Cv1kC4Validate(Cv1kC4Block &d){
	if(!d.active)return false;
	const uint64_t gen=*d.stamp.liveGeneration;
	const bool tokenOK=d.stamp.token==Cv1kC4BlockToken(d),genOK=d.stamp.generation==gen;
	if(tokenOK && genOK)return true;
	++cv1kV2Stats.globalChecks;
	if(cv1kC43Enabled){
		if(tokenOK)++cv1kV2Stats.c43GenerationChecks;
		else if(genOK)++cv1kV2Stats.c43TokenChecks;
		else ++cv1kV2Stats.c43BothChecks;
	}
	if(cv1kC41Pages){
		if(d.trusted)++cv1kV2Stats.c41TrustedChecks;else ++cv1kV2Stats.c41UnknownChecks;
	}
	unsigned available;
	const UINT16 *source=Cv1kV2Source(d.pc,available);
	if(d.mapVersion!=cv1kV2MapVersion || !source || source!=d.source ||
		d.verifyCount>available || (cv1kC42Enabled && d.verifyCount<=16?
			(++cv1kV2Stats.c42ShortCompare,!Cv1kC42Equal(source,d.ops,d.verifyCount)):
			memcmp(source,d.ops,d.verifyCount*sizeof(UINT16))!=0)){
		const UINT32 pc=d.pc;
		++cv1kV2Stats.globalInvalid;
		auto *slot=Cv1kV2FindRaw(pc);
		if(slot && cv1kV2Table[(slot->id&~Cv1kV2Blocked)-1].global==unsigned(&d-cv1kC4Blocks)+1){
			Cv1kV2Retire(*slot);++cv1kV2Stats.changed;++cv1kV2Stats.retired;
		}else Cv1kC4Disable(d);
		return false;
	}
	d.stamp.generation=gen;d.stamp.token=Cv1kC4BlockToken(d);
	return true;
}
// V13 profiles only a bounded number of structurally eligible
// closing edges. A selected closing edge alone enters the region;
// ordinary incoming/static/dynamic/RAS entries keep their V11
// blocks. There is no global linker rewrite or duplicated graph.
static bool Cv1kV13Member(const Cv1kC4Block &d,unsigned &mask){
	return d.active && d.coherent && d.trusted && !d.v9Literal && !d.v10Copy &&
		d.mapVersion==cv1kV2MapVersion && d.edges && d.edges<=2 &&
		Sh3V2::CompactEmitter::V13Mask(d.ops,d.count,d.body,mask);
}
static Cv1kC4Edge &Cv1kV13Closing(Cv1kV13Probe &p){
	return cv1kC4Blocks[p.ids[p.count-1]-1].edge[p.closingEdge];
}
static bool Cv1kV13Live(const Cv1kV13Probe &p){
	unsigned mask=0;
	for(unsigned i=0;i<p.count;i++){
		auto &d=cv1kC4Blocks[p.ids[i]-1];
		if(!Cv1kV13Member(d,mask))return false;
		const UINT16 next=p.ids[(i+1)%p.count];bool found=false;
		for(unsigned j=0;j<d.edges;j++)if(d.edge[j].linked==next)found=true;
		if(!found)return false;
	}
	return true;
}
static void Cv1kV13Retire(Cv1kV13Probe &p){
	if(p.state!=1 && p.state!=2)return;
	auto &edge=Cv1kV13Closing(p);
	// Only the pinned closing link can point to this probe/region.
	// The ordinary invalidation machinery subsequently unlinks
	// retired targets. No executing code exists at this boundary.
	if(edge.linked==p.ids[0]){
		const auto &head=cv1kC4Blocks[p.ids[0]-1];
		cv1kV2Code.PatchBranch(edge.at,head.active?head.offset:edge.at+4);
	}
	if(p.state==1)cv1kV2Stats.v13Hits+=p.hits;
	p.state=3;++cv1kV2Stats.v13Retired;
}
static void Cv1kV13Invalidate(const Cv1kC4Block &d){
	const unsigned id=unsigned(&d-cv1kC4Blocks)+1;
	for(unsigned k=0;k<cv1kV13Count;k++){
		auto &p=cv1kV13Probes[k];
		if(p.state!=1&&p.state!=2)continue;
		for(unsigned i=0;i<p.count;i++)if(p.ids[i]==id){Cv1kV13Retire(p);break;}
	}
}
static bool Cv1kV13Promote(Cv1kV13Probe &p){
	if(cv1kV13Built>=Cv1kV13RegionLimit || !Cv1kV13Live(p))return false;
	Sh3V2::V13Member members[4]={};
	for(unsigned i=0;i<p.count;i++){
		const auto &d=cv1kC4Blocks[p.ids[i]-1];auto &m=members[i];
		m.ops=d.ops;m.stamp=&d.stamp;m.pc=d.pc;m.next=cv1kC4Blocks[p.ids[(i+1)%p.count]-1].pc;
		m.count=d.count;m.body=d.body;
		// Match V11's exact DT lookahead proof; never bypass a
		// separate DATA map or the busy-loop special case.
		const unsigned page=(d.pc&AM)>>SH3_SHIFT;
		if(MemMapR[page]==MemMapF[page])
			for(unsigned j=0;j<d.body&&j+1<d.count;j++)
				m.fastDT[j]=Sh3V2::IsDT(d.ops[j])&&d.ops[j+1]!=0x8bfd;
	}
	UINT32 words[Sh3V2::CompactEmitter::ResidentMaxWords];
	Sh3V2::CompactEmitter emit(words);Sh3V2::V13Build build={};
	if(!emit.BuildV13Loop(members,p.count,build,cv1kV14CompactRegion))return false;
	const unsigned bytes=unsigned(emit.End()-words)*4;
	if(bytes>Cv1kV13ByteLimit-cv1kV13Bytes ||
		cv1kV2Code.Used()+bytes+16>Sh3V2::CodeCache::Capacity)return false;
	if(!cv1kV2Code.Publish(words,emit.End()-words,p.region))return false;
	const auto &header=cv1kC4Blocks[p.ids[0]-1];
	for(unsigned i=0;i<build.fallbackCount;i++)
		if(!cv1kV2Code.PatchBranch(p.region+unsigned(build.fallback[i]-words)*4,header.offset))return false;
	if(!cv1kV2Code.PatchBranch(Cv1kV13Closing(p).at,p.region))return false;
	cv1kV2Stats.v13Hits+=p.hits;p.state=2;
	++cv1kV13Built;cv1kV13Bytes+=bytes;
	++cv1kV2Stats.v13Built;cv1kV2Stats.v13Bytes+=bytes;
	bprintf(PRINT_UI,_T("CV1K V13 region: pc %08x members %u bindings %u lap ops %u cycles %u bytes %u probe %llu\n"),
		header.pc,p.count,build.bindings,build.lapOps,build.lapCycles,bytes,(unsigned long long)p.hits);
	return true;
}
static bool Cv1kV13ProbeEdge(const UINT16 *ids,unsigned n,unsigned edgeIndex){
	if(cv1kV13Count>=Cv1kV13ProbeLimit)return false;
	// Avoid duplicate candidates, rotated copies of a cycle, and
	// overlapping active regions. Failed probes are never retried
	// with the same pinned member sequence.
	for(unsigned j=0;j<cv1kV13Count;j++){
		const auto &q=cv1kV13Probes[j];bool overlap=false;
		for(unsigned a=0;a<n;a++)for(unsigned b=0;b<q.count;b++)if(ids[a]==q.ids[b])overlap=true;
		if((q.state==1||q.state==2)&&overlap)return false;
		if(q.count==n&&!memcmp(ids,q.ids,n*sizeof(UINT16)))return false;
	}
	auto &p=cv1kV13Probes[cv1kV13Count];p={};
	p.frame=cv1kV13FrameNumber;p.count=n;p.closingEdge=edgeIndex;memcpy(p.ids,ids,n*sizeof(UINT16));
	// Only this selected edge pays the counter cost, and only
	// until it is promoted/retired. Scratch x6/x17 and NZCV are
	// not live across an ordinary V11 edge.
	const UINT64 ptr=(uintptr_t)&p.hits;
	UINT32 words[]={0x580000d1u,0xf9400226u,0x910004c6u,0xf9000226u,
		0x14000001u,0xd503201fu,UINT32(ptr),UINT32(ptr>>32)};
	if(cv1kV2Code.Used()+sizeof(words)+16>Sh3V2::CodeCache::Capacity ||
		!cv1kV2Code.Publish(words,8,p.stub))return false;
	const auto &head=cv1kC4Blocks[ids[0]-1];
	if(!cv1kV2Code.PatchBranch(p.stub+16,head.offset) ||
		!cv1kV2Code.PatchBranch(Cv1kV13Closing(p).at,p.stub))return false;
	p.state=1;++cv1kV13Count;++cv1kV2Stats.v13Probes;
	return true;
}
static bool Cv1kV13Search(UINT16 *ids,unsigned n,unsigned mask,unsigned ops,unsigned oldSpills){
	const auto &d=cv1kC4Blocks[ids[n-1]-1];
	if(!Cv1kV13Member(d,mask))return false;
	ops+=d.count;if(ops>48)return false;
	oldSpills+=__builtin_popcount(d.reloadMask)+__builtin_popcount(d.dirtyMask);
	for(unsigned j=0;j<d.edges;j++){
		const UINT16 next=d.edge[j].linked;
		if(!next||next>cv1kC4Count)continue;
		if(next==ids[0]){
			if(n>=2 && oldSpills>=4 && Cv1kV13ProbeEdge(ids,n,j))return true;
			continue;
		}
		if(n==4||cv1kC4Blocks[next-1].pc<cv1kC4Blocks[ids[0]-1].pc)continue;
		bool seen=false;for(unsigned k=0;k<n;k++)if(ids[k]==next)seen=true;
		if(seen)continue;ids[n]=next;
		if(Cv1kV13Search(ids,n+1,mask,ops,oldSpills))return true;
	}
	return false;
}
static void Cv1kV13Frame(){
	++cv1kV13FrameNumber;
	if(cv1kV13FrameNumber%16)return;
	unsigned active=0;
	for(unsigned j=0;j<cv1kV13Count;j++){
		auto &p=cv1kV13Probes[j];
		if(p.state!=1)continue;
		if(!Cv1kV13Live(p)||cv1kV13Built>=Cv1kV13RegionLimit){Cv1kV13Retire(p);continue;}
		if(p.hits>=32768){
			if(!Cv1kV13Promote(p))Cv1kV13Retire(p);
		}else if(cv1kV13FrameNumber-p.frame>=64)Cv1kV13Retire(p);
		else ++active;
	}
	if(cv1kV13Built>=Cv1kV13RegionLimit||cv1kV13Count>=Cv1kV13ProbeLimit||
		active>=Cv1kV13ActiveLimit||!cv1kC4Count)return;
	unsigned admitted=0;
	for(unsigned i=0;i<512&&i<cv1kC4Count&&admitted<2&&active<Cv1kV13ActiveLimit;i++){
		if(cv1kV13Scan>=cv1kC4Count)cv1kV13Scan=0;
		UINT16 ids[4]={UINT16(++cv1kV13Scan)};
		if(Cv1kV13Search(ids,1,0,0,0)){++active;++admitted;}
	}
}
// Return false only when the old, proven native self-repeat path
// should compile this exact span instead of a global block.
static bool Cv1kC4Compile(UINT32 pc,const UINT16 *code,unsigned available,Cv1kV2Learn &learn){
	unsigned body=0,verifyEnd=0;
	Cv1kDataPlan v9Plan={};
	const unsigned sourcePage=(pc&AM)>>SH3_SHIFT;
	// Live data/fetch equivalence is necessary because both DTs
	// inspect their following branch through the word-read map.
	const bool v9=cv1kV9Literal && available>=12 &&
		Cv1kDataRam(pc,false) &&
		MemMapR[sourcePage]==MemMapF[sourcePage] &&
		Cv1kV2TrustedCode(pc,MemMapF[sourcePage]) &&
		Cv1kDataDecode(v9Plan,code,available,1);
	Cv1kDataPlan v10Plan={};
	const bool v10=cv1kV10Copy && !v9 && available>=5 &&
		Cv1kDataRam(pc,false) && MemMapR[sourcePage]==MemMapF[sourcePage] &&
		Cv1kV2TrustedCode(pc,MemMapF[sourcePage]) &&
		Cv1kDataDecode(v10Plan,code,available,0) && v10Plan.kind>=2;
	if(v9)body=12;
	if(v10)body=5;
	while(!v9 && !v10 && body<available && Sh3V2::GlobalCandidate(code[body],cv1kC42Enabled,cv1kV4BStatus,cv1kV11Stack) &&
		Sh3V2::CompactEmitter::ResidentEligible(code,body+1,body+1)){
		if((code[body]&0xf0ff)==0x4011){
			if(!cv1kC45Kernel)break;
			Cv1kDataPlan plan={};
			if(cv1kDataLoopsEnabled && (available-body<12 ||
				Cv1kDataDecode(plan,code+body,available-body,1))){
				++cv1kV2Stats.c45CmpProtected;break;
			}
			// Keep negative structural decisions exact, including the
			// lookahead not executed by this native body.
			if(cv1kDataLoopsEnabled && verifyEnd<body+12)verifyEnd=body+12;
			++cv1kV2Stats.c45CmpAllowed;
		}
		++body;
	}
	bool terminal=!v9 && !v10 && body<available && Cv1kV2Terminal(code,body,available,pc,cv1kC44Enabled);
	bool relaxed=false;
	if(!v9 && !v10 && !terminal && body<available && cv1kC45Kernel)
		terminal=relaxed=Cv1kC45ReleaseBranch(code,body,available,pc);
	// A known resident data kernel can receive the exact ordinary
	// branch and slot directly. If the head retires, its incoming
	// edge is unlinked by the existing generation machinery. This
	// changes only fast-path dispatch, never guest branch semantics.
	bool v10Released=false;
	if(cv1kV10Flow && !v9 && !v10 && !terminal && body<available){
		const UINT16 op=code[body];
		if(op==0x8ff4 || op==0x8ffb || op==0x8bfa){
			const bool delayed=Sh3V2::Delayed(op);
			auto *target=Cv1kC4Find(Sh3V2::StaticTarget(op,pc+body*2));
			if(target && ((op==0x8ff4 && target->v9Literal) ||
				(op!=0x8ff4 && target->v10Copy)) &&
				(!delayed || (body+1<available && Sh3V2::GlobalSafeSlot(code[body+1],cv1kC42Enabled,cv1kV11Slots)))){
				terminal=relaxed=v10Released=true;
			}
		}
	}
	unsigned count=body+(terminal?1+unsigned(Sh3V2::Delayed(code[body])):0);
	if(terminal && !Sh3V2::CompactEmitter::ResidentEligible(code,count,body,cv1kC44Enabled)){
		terminal=false;v10Released=false;count=body;
	}
	if(terminal && cv1kV2SelfLoop && !Sh3V2::GlobalDynamic(code[body],cv1kC44Enabled) &&
		!Sh3V2::GlobalCall(code[body],cv1kC44Enabled) && Sh3V2::StaticTarget(code[body],pc+body*2)==pc){
		bool old=true;
		for(unsigned i=0;i<body;i++)old&=Cv1kV2Candidate(code[i]);
		if(Sh3V2::Delayed(code[body]))old&=Sh3V2::SafeSlot(code[body+1]);
		if(old && count>=2 && !verifyEnd && !relaxed)return false;
	}
	if(count<(terminal?1u:2u)){Cv1kV2Reject(learn);return true;}
	UINT32 id;auto *slot=Cv1kV2ReserveSlot(pc,id);
	if(!slot){Cv1kV2Reject(learn);return true;}
	if(cv1kC4Count>=Cv1kC4MaxBlocks){++cv1kV2Stats.globalFull;Cv1kV2Reject(learn);return true;}
	const unsigned watch=Cv1kV2WatchCode(MemMapF[(pc&AM)>>SH3_SHIFT]);
	if(!watch){Cv1kV2Reject(learn);return true;}
	auto &d=cv1kC4Blocks[cv1kC4Count];d={};
	d.pc=pc;d.count=count;d.verifyCount=count>verifyEnd?count:verifyEnd;d.body=body;d.source=code;d.watch=watch;d.v9Literal=v9;d.v10Copy=v10;
	d.mapVersion=cv1kV2MapVersion;d.stamp.liveGeneration=&cv1kV2Generations[watch];
	const unsigned cellOff=pc&SH3_PAGEM;
	if(cv1kC43FineWatch && (cellOff>>8)==((cellOff+d.verifyCount*2-1)>>8))
		d.stamp.liveGeneration=Cv1kC43Generation(watch,cellOff);
	d.trusted=Cv1kV2TrustedCode(pc,MemMapF[(pc&AM)>>SH3_SHIFT]);
	memcpy(d.ops,code,d.verifyCount*sizeof(UINT16));
	d.coherent=Cv1kC45Mark(watch,pc,d.verifyCount*2,d.trusted);
	UINT32 words[Sh3V2::CompactEmitter::ResidentMaxWords];
	Sh3V2::GlobalBuild global={};global.stamp=&d.stamp;global.trusted=d.trusted;global.paged=cv1kC41Pages!=NULL;
	global.c42=cv1kC42Enabled;global.fineWatch=cv1kC43FineWatch;global.c44=cv1kC44Enabled;global.frameToken=cv1kC45Enabled && d.trusted && !d.coherent;global.c46=cv1kC46Enabled;global.exactWatch=cv1kC46ExactWatch;
	global.c47=cv1kC47Enabled;global.c47Compact=cv1kC47Compact;global.c47IO=cv1kC47IO;
	// No additional P4 rescue code for CPUs without the explicit board contract.
	global.c47Scratch=cv1kC47Scratch && cv1kV2ScratchRam;
	global.c48DMA=cv1kC48DMA && cv1kC48Chcr0;global.c48Port=cv1kC48Port && cv1kC48PortJ;
	global.c48InlineIdle=cv1kC48InlineIdle;global.v4bSR=cv1kV4BStatus;global.v8Fusion=cv1kV8Fusion;global.v10Literal=cv1kV10Literal;
	global.v11Slots=cv1kV11Slots;global.v11Stack=cv1kV11Stack;
	global.v4cReuse=cv1kV4CReuse||cv1kV4CStitch;global.v4cStitch=cv1kV4CStitch;
	if(cv1kV4CProfiles)for(unsigned i=0;i<3;i++){
		auto &p=cv1kV4CProfiles[cv1kC4Count*3+i];p={};global.v4cProfile[i]=&p.live;
	}
	if(cv1kC42Enabled && !terminal){
		// Classify the actual reason the emitter could not extend.
		global.sequentialReason=body==available?12:
			(code[body]&0xf0ff)==0x4011?14:
			Sh3V2::GlobalTerminal(code[body],cv1kC44Enabled)?13:
			Sh3V2::GlobalCandidate(code[body],true,cv1kV4BStatus,cv1kV11Stack)?11:10;
	}
	unsigned nDT=0;
	// Only an included, guarded next instruction on the very same DATA
	// and FETCH backing may remove DT's live lookahead.
	const unsigned page=(pc&AM)>>SH3_SHIFT;
	if(MemMapR[page]==MemMapF[page])
		for(unsigned i=0;i<body && i+1<count;i++)
			if(Sh3V2::IsDT(code[i]) && code[i+1]!=0x8bfd){global.fastDT[i]=true;++nDT;}
	unsigned nLiterals=0;
	if(cv1kV4DLiterals && d.trusted)for(unsigned i=0;i<body;i++){
		const unsigned top=code[i]>>12;
		if(top!=9 && top!=13)continue;
		const bool word=top==9;
		const UINT32 opPC=pc+i*2;
		const UINT32 ea=(word?opPC+4:(opPC+4)&~3u)+(code[i]&255)*(word?2:4);
		if(ea>=0xe0000000u)continue;
		const unsigned dataPage=(ea&AM)>>SH3_SHIFT;
		const auto *base=word?MemMapR[dataPage]:MemMapRL[dataPage];
		// Reuse the explicit board backing proof, but check the
		// actual DATA map (long handlers can differ from fetch).
		if((uintptr_t)base<SH3_MAXHANDLER || !Cv1kV2TrustedCode(ea,base))continue;
		global.v4dLiteral[i]=base+(ea&SH3_PAGEM);
		++nLiterals;
	}
	Sh3V2::CompactEmitter emit(words);unsigned unused=0;
	const uint8_t v9Regs[]={v9Plan.flag,v9Plan.src,v9Plan.dst,v9Plan.value,
		v9Plan.counter,v9Plan.bits,v9Plan.temp};
	const uint8_t v10Regs[]={v10Plan.src,v10Plan.dst,v10Plan.value,v10Plan.counter};
	if(!(v9?emit.BuildV9Literal(code,pc,v9Regs,global):
		v10?emit.BuildV10Copy(pc,v10Regs,v10Plan.width,v10Plan.kind==3,global):
		emit.BuildResident(code,count,pc,body,NULL,0,NULL,unused,false,0,&global))){
		Cv1kV2Reject(learn);return true;
	}
	UINT8 *&bits=cv1kV2PageTags[page];
	if(!bits)bits=new(std::nothrow) UINT8[SH3_PAGE_SIZE/16]();
	if(!bits){Cv1kV2Reject(learn);return true;}
	if(!cv1kV2Code.Publish(words,emit.End()-words,d.offset)){
		cv1kV2Full=true;++cv1kV2Stats.full;++cv1kV2Stats.globalFull;
		return true;
	}
	d.edges=global.count;d.reloadMask=global.v4cReloadMask;d.dirtyMask=global.v4cDirtyMask;
	if(global.v4cReuseEntry)d.reuseOffset=d.offset+UINT32((global.v4cReuseEntry-words)*4);
	for(unsigned i=0;i<d.edges;i++)
		d.edge[i]={global.target[i],d.offset+UINT32((global.patch[i]-words)*4),0,0,global.v4cSafeEdge[i],
			global.v4cNormalPatch[i]?d.offset+UINT32((global.v4cNormalPatch[i]-words)*4):0};
	Cv1kC43MarkCode(watch,pc,d.verifyCount*2);
	if(d.coherent==1)++cv1kV2Stats.c45RamBlocks;
	if(d.coherent==2)++cv1kV2Stats.c45RomBlocks;
	if(cv1kC43FineWatch){
		if(d.stamp.liveGeneration==&cv1kV2Generations[watch])++cv1kV2Stats.c43CoarseBlocks;
		else ++cv1kV2Stats.c43FineBlocks;
	}
	d.active=true;if(!d.trusted)++cv1kC4Unknown;
	const unsigned globalID=++cv1kC4Count;
	auto &b=cv1kV2Table[id-1];b={};
	b.source=code;b.offset=d.offset;b.count=count;b.body=body;b.kind=3;b.watch=watch;
	b.global=globalID;b.extra=terminal?Sh3V2::ExtraCycles(code[body]):0;
	b.generation=cv1kV2Generations[watch];b.opaqueEpoch=cv1kV2OpaqueEpoch;b.sliceEpoch=cv1kV2SliceEpoch;
	memcpy(b.ops,code,count*sizeof(UINT16));Cv1kV2PublishSlot(*slot,pc,id);
	bits[(pc&SH3_PAGEM)>>4]|=1u<<((pc>>1)&7);
	Cv1kC4MapTarget(d);
	for(unsigned i=0;i<d.edges;i++){
		auto &e=d.edge[i];
		if(cv1kC41Pages && !(e.pc&1) && e.pc<0xe0000000u){
			unsigned targetAvailable;
			if(auto *p=Cv1kV2Source(e.pc,targetAvailable)?Cv1kC41Alloc(e.pc):NULL){
				auto &head=p->incoming[Cv1kC41Index(e.pc)];
				e.next=head;head=(globalID-1)*3+i+1;
			}
		}
		if(auto *t=Cv1kC4Find(e.pc))Cv1kC4Patch(d,e,t);
	}
	if(cv1kC41Pages)Cv1kC41Incoming(d,&d);
	else for(unsigned i=0;i+1<cv1kC4Count;i++){
		auto &src=cv1kC4Blocks[i];
		if(src.active && src.mapVersion==cv1kV2MapVersion)
			for(unsigned j=0;j<src.edges;j++)if(src.edge[j].pc==pc)Cv1kC4Patch(src,src.edge[j],&d);
	}
	++cv1kV2Stats.globalBuilt;cv1kV2Stats.globalDT+=nDT;cv1kV2Stats.v4dLiterals+=nLiterals;
	if(v9){++cv1kV2Stats.v9Built;cv1kDataHeadPC=pc;}
	if(v10)++cv1kV2Stats.v10CopyBuilt;
	if(v10Released)++cv1kV2Stats.v10Release;
	cv1kV2Stats.v8Pairs+=global.v8Pairs;cv1kV2Stats.v8Branches+=global.v8Branches;
	cv1kV2Stats.v11SlotCount+=global.v11SlotCount;cv1kV2Stats.v11StackRuns+=global.v11StackRuns;cv1kV2Stats.v11StackWords+=global.v11StackWords;
	if(cv1kV4BStatus)for(unsigned i=0;i<body;i++)if(Sh3V2::V4BStatus(code[i])){
		++cv1kV2Stats.v4bBlocks;break;
	}
	if(cv1kC42Enabled){
		unsigned added=0;
		for(unsigned i=0;i<count;i++)if(Sh3V2::Tier3Candidate(code[i]))++added;
		if(added){++cv1kV2Stats.c42Tier3Built;cv1kV2Stats.c42Tier3Ops+=added;}
	}
	++cv1kV2Stats.compactBuilt;cv1kV2Stats.compactBytes+=(emit.End()-words)*4;
	++cv1kV2Stats.extendedBuilt;
	if(terminal){
		++cv1kV2Stats.terminalBuilt;
		if(cv1kC44Enabled && Sh3V2::RelativeBranch(code[body])){
			++cv1kV2Stats.c44Relative;
			if(Sh3V2::GlobalCall(code[body],true))++cv1kV2Stats.c44Calls;
		}
	}
	++cv1kV2Stats.built;++cv1kNativeBuilt;
	return true;
}
// The large emission scratch and all compile work belong to a cold
// function; neither the compiled-hit nor the inline miss path needs it.
static __attribute__((noinline,cold)) void Cv1kV2Compile(
	UINT32 pc,const UINT16 *code,unsigned available,Cv1kV2Learn &learn)
{
	if(cv1kC4Enabled && Cv1kC4Compile(pc,code,available,learn))return;
	unsigned body=0;
	while(body<available && Cv1kV2Candidate(code[body]))++body;
	bool terminal=body<available && Cv1kV2Terminal(code,body,available,pc);
	unsigned n=body+(terminal?(1+unsigned(Sh3V2::Delayed(code[body]))):0);
	// Short straight-line snippets still pay the full invocation cost.
	// Admit terminal blocks from two ops, other extended spans from four.
	if(n<(terminal?2u:cv1kV2Blocks?4u:Cv1kV2Min)){Cv1kV2Reject(learn);return;}
	UINT32 id;auto *slot=Cv1kV2ReserveSlot(pc,id);
	if(!slot){Cv1kV2Reject(learn);return;}
	UINT32 words[Sh3Native::MaxWords];
	unsigned kind=0,wordCount=0;
	bool repeat=cv1kV2SelfLoop && terminal && !Sh3V2::Dynamic(code[body]) &&
		!Sh3V2::Call(code[body]) && Sh3V2::StaticTarget(code[body],pc+body*2)==pc;
	if(cv1kV2RepeatOnly && !repeat){Cv1kV2Reject(learn);return;}
	if(cv1kV2Compact){
		Sh3V2::CompactEmitter emit(words);
		if(emit.Build(code,n,pc,body,cv1kV2Blocks,cv1kV2WriteWatch!=NULL,repeat,cv1kC43FineWatch)){
			wordCount=emit.End()-words;kind=emit.Wide()?2:1;
		}
	}
	if(!kind){
		if(cv1kV2RepeatOnly){Cv1kV2Reject(learn);return;}
		// Wide footprints or unsupported compact forms use the audited
		// V1 emitter. Keep the previous emitter for same-binary A/B.
		n=0;
		while(n<body && Sh3Native::Candidate(code[n]))++n;
		if(n<Cv1kV2Min){Cv1kV2Reject(learn);return;}
		body=n;terminal=false;repeat=false;
		Sh3Native::Emitter emit(words);
		for(unsigned i=0;i<n;i++)if(!emit.Emit(code[i],i)){
			Cv1kV2Reject(learn);return;
		}
		emit.Finish(n);wordCount=emit.End()-words;
	}
	UINT8 *&bits=cv1kV2PageTags[(pc&AM)>>SH3_SHIFT];
	if(!bits)bits=new(std::nothrow) UINT8[SH3_PAGE_SIZE/16]();
	if(!bits){Cv1kV2Reject(learn);return;}
	UINT32 offset;
	if(!cv1kV2Code.Publish(words,wordCount,offset)){
		cv1kV2Full=true;++cv1kV2Stats.full;++cv1kNativeFull;
		bprintf(PRINT_UI,_T("CV1000 SH3 V2 cache: %s; no new promotions\n"),
			cv1kV2Code.Denied()?_T("RW/RX allocation denied"):_T("full"));
		return;
	}
	Cv1kV2Entry &b=cv1kV2Table[id-1];
	b.source=code;b.offset=offset;b.count=n;b.shortExits=0;b.kind=kind;
	b.body=body;b.extra=terminal?Sh3V2::ExtraCycles(code[body]):0;b.longRead=0;
	b.repeat=repeat;b.writes=0;b.link=0;b.region=0;b.global=0;b.regionMember=0;b.regionTried=~uint64_t(0);
	b.watch=Cv1kV2WatchCode(MemMapF[(pc&AM)>>SH3_SHIFT]);
	// If a published fallback span cannot be tracked, disable fine
	// admission for its host page conservatively via the existing
	// opaque contract. In C43 the global path has a watch already;
	// a legacy allocation must succeed before it can be used.
	if(cv1kC43FineWatch && !b.watch){Cv1kV2Reject(learn);return;}
	Cv1kC43MarkCode(b.watch,pc,n*2);
	b.generation=b.watch?cv1kV2Generations[b.watch]:0;
	b.opaqueEpoch=cv1kV2OpaqueEpoch;b.sliceEpoch=cv1kV2SliceEpoch;
	bool extended=terminal;
	for(unsigned i=0;i<body;i++){
		const UINT16 op=code[i];const unsigned t=op>>12,f=op&15;
		if(t==13 || t==5 || (t==6 && (f==2||f==6)))b.longRead=1;
		if(Sh3V2::MemoryOp(op)&&(t==1||t==2))b.writes=1;
		extended|=Sh3V2::PcRelative(op)||Sh3V2::IsDT(op);
	}
	memcpy(b.ops,code,n*sizeof(UINT16));
	Cv1kV2PublishSlot(*slot,pc,id);
	bits[(pc&SH3_PAGEM)>>4]|=1u<<((pc>>1)&7);
	if(!cv1kC3Enabled)Cv1kV2PublishLink(b,pc);
	if(repeat)++cv1kV2Stats.selfBuilt;
	if(terminal)++cv1kV2Stats.terminalBuilt;
	if(extended)++cv1kV2Stats.extendedBuilt;
	if(kind){++cv1kV2Stats.compactBuilt;cv1kV2Stats.compactBytes+=wordCount*4;}
	else ++cv1kV2Stats.legacyBuilt;
	++cv1kV2Stats.built;++cv1kNativeBuilt;
}
static inline bool Cv1kC43AdmissionClosed(){
	return cv1kC43Enabled && (!cv1kC41FreeCount || cv1kC4Count>=Cv1kC4MaxBlocks);
}
static inline unsigned Cv1kC43Heat(unsigned normal){
	if(!cv1kC43Enabled)return normal;
	return cv1kC41FreeCount<=512?16:cv1kC41FreeCount<=2048?8:normal;
}
static __attribute__((noinline,cold)) void Cv1kV2Observe(UINT32 pc){
	if(Cv1kC43AdmissionClosed()){++cv1kV2Stats.c43AdmissionStopped;return;}
	if(cv1kV2Full || !cv1kV2Fast || !Cv1kV2Allowed() || (cv1kC4Enabled?Cv1kV2FindRaw(pc):Cv1kV2Find(pc)))return;
	++cv1kV2Stats.samples;++cv1kV2Stats.probes;
	unsigned available;
	const UINT16 *code=Cv1kV2Source(pc,available);
	if(!code)return;
	// Rejection is a read-only decision on later sampled visits.
	// Map epoch/first-op changes allow relearning; interior changes
	// to a negative site may delay promotion, never guest execution.
	const UINT32 key=pc>>1;
	Cv1kV2Learn &l=cv1kV2Learn[(key^(key>>10)^(key>>20))&(Cv1kV2LearnEntries-1)];
	const UINT16 first=code[0];
	if(cv1kC41Pages){
		auto *policy=Cv1kC41Policy(pc);if(!policy)return;
		if(*policy==255){++cv1kV2Stats.c41Negative;return;}
		const unsigned hot=Cv1kC43Heat(Cv1kV2Hot);
		if(*policy<hot)++*policy;
		if(*policy<hot){++cv1kNativeMisses;return;}
		l={pc,sh3FetchMapEpoch,first,Cv1kV2Hot,0};
		Cv1kV2Compile(pc,code,available,l);return;
	}
	if(l.pc!=pc || l.epoch!=sh3FetchMapEpoch || l.first!=first || !l.heat){
		l={pc,sh3FetchMapEpoch,first,1,0};++cv1kNativeMisses;
		return;
	}
	if(l.rejected){++cv1kV2Stats.negative;return;}
	if(++l.heat<Cv1kV2Hot)return;
	Cv1kV2Compile(pc,code,available,l);
}
static __attribute__((noinline)) unsigned Cv1kV2Run(Cv1kV2Slot &slot,bool chain=false,bool *cont=NULL){
	if(cont)*cont=false;
	if(!Cv1kV2Allowed())return 0;
	++cv1kV2Stats.ready;++cv1kV2Stats.probes;
	Cv1kV2Entry &b=cv1kV2Table[slot.id-1];
	unsigned available;
	const UINT32 pc=m_pc;
	const UINT16 *code=Cv1kV2Source(pc,available);
	const uint64_t generation=b.watch?cv1kV2Generations[b.watch]:0;
	const bool dirty=b.watch && (generation!=b.generation || b.opaqueEpoch!=cv1kV2OpaqueEpoch);
	if(dirty)++cv1kV2Stats.dirtyChecks;
	const bool verify=dirty || b.sliceEpoch!=cv1kV2SliceEpoch || !b.watch ||
		!Cv1kV2TrustedCode(pc,MemMapF[(pc&AM)>>SH3_SHIFT]);
	if(verify)++cv1kV2Stats.verifyChecks;else ++cv1kV2Stats.verifySkipped;
	if(!code || b.source!=code || b.count>available ||
		(verify && memcmp(b.ops,code,b.count*sizeof(UINT16)))){
		// Live code/remap invalidation, never a hash collision. Retire
		// the immutable code; its storage is not reused mid-execution.
		if(b.watch && !dirty)++cv1kV2Stats.untracked;
		Cv1kV2Retire(slot);++cv1kV2Stats.changed;++cv1kV2Stats.retired;
		return 0;
	}
	if(verify){b.generation=generation;b.opaqueEpoch=cv1kV2OpaqueEpoch;b.sliceEpoch=cv1kV2SliceEpoch;}
	// Reserve the worst-case complete branch+slot budget; exact tails
	// and pending slots are handled by the original interpreter.
	if(unsigned(b.count)+b.extra>unsigned(m_sh4_icount))return 0;
	if(cv1kV2LookupOnly){++cv1kV2Stats.skipped;return 0;}
	const UINT8 *idle=NULL;
	if(cv1kV2Blocks && b.longRead && cv1kIdleBatchEnabled && Cv1kIsIdlePage(MemMapRL[0xc00]))idle=cv1kIdlePage;
	unsigned iterations=1;
	const unsigned lapCost=b.count+b.extra;
	if(chain && b.repeat){
		iterations=unsigned(m_sh4_icount)/lapCost;
		if(iterations>4096)iterations=4096;
	}
	const Sh3Native::Memory memory={MemMapR,MemMapRL,MemMapW,code,
		size_t(b.count)*sizeof(UINT16),iterations,pc,idle,cv1kIdleAddress,m_pr,cv1kV2WriteWatch,cv1kV2Generations};
	const unsigned result=b.kind?
		cv1kV2Code.RunCompact(b.offset,m_r,&m_sr,&m_ea,memory,b.kind==2):
		cv1kV2Code.Run(b.offset,m_r,&m_sr,&m_ea,memory);
	const unsigned done=result&255u,flags=result&0x300u,laps=b.repeat?result>>10:0;
	if(!b.kind && b.writes)Cv1kV2NoteOpaqueWrite();
	const unsigned total=done+laps*b.count;
	const bool terminal=b.body<b.count;
	const bool guard=terminal?!flags:done!=b.count;
	unsigned spent=done+laps*lapCost;
	UINT32 next=pc+done*2,ppc=next;
	if(laps){
		cv1kV2Stats.selfLaps+=laps;cv1kV2Stats.terminalCalls+=laps;cv1kV2Stats.taken+=laps;
		if(!done)ppc=Sh3V2::Delayed(b.ops[b.body])?pc:pc+(b.body+1)*2;
	}
	if(terminal && flags){
		++cv1kV2Stats.terminalCalls;
		const UINT16 op=b.ops[b.body];
		const UINT32 branchNext=pc+(b.body+1)*2;
		if(flags==Sh3V2::ExitTaken){
			++cv1kV2Stats.taken;spent+=b.extra;
			next=m_ea;ppc=Sh3V2::Delayed(op)?next:branchNext;
			if(Sh3V2::Call(op))m_pr=branchNext+2;
		}else ++cv1kV2Stats.notTaken;
	}
	if(b.kind){++cv1kV2Stats.compactCalls;cv1kV2Stats.compactOps+=total;}
	++cv1kV2Stats.hits;++cv1kNativeSpans;
	if(guard)++cv1kV2Stats.guards;
	if(guard && total<Cv1kV2Min){
		if(++b.shortExits>=8){
			slot.id|=Cv1kV2Blocked;++cv1kV2Stats.disabled;
			Cv1kV2DisableLink(b);
		}
	}else if(b.shortExits)b.shortExits=0;
	if(!total)return 0;
	m_pc=next;m_ppc=ppc;EAT(spent);
	cv1kV2Stats.ops+=total;cv1kV2Stats.cycles+=spent;cv1kNativeOps+=total;
	if(cont)*cont=!guard;
	return total;
}
// C-1: do not force an interpreter block after a complete native exit.
// Keep guards and budget misses on the exact interpreter fallback.
static __attribute__((noinline)) unsigned Cv1kV2RunChain(Cv1kV2Slot &first){
	unsigned total=0;Cv1kV2Slot *slot=&first;
	for(unsigned i=0;i<64;i++){
		bool cont=false;const unsigned done=Cv1kV2Run(*slot,true,&cont);
		if(!done)break;
		if(!i)++cv1kV2Stats.chainGroups;else ++cv1kV2Stats.chainJoined;
		total+=done;
		if(!cont || !Cv1kV2Allowed())break;
		slot=Cv1kV2Find(m_pc);
		if(!slot || (slot->id&Cv1kV2Blocked))break;
	}
	return total;
}
// One C++ entry into a bounded group of patched ARM64 links. No
// callbacks occur inside the group; debit the exact slice cost on exit.
static __attribute__((noinline)) unsigned Cv1kV2RunLinked(Sh3V2::LinkDesc &d){
	if(!Cv1kV2Allowed())return 0;
	const UINT8 *idle=NULL;
	if(cv1kV2Blocks && cv1kIdleBatchEnabled && Cv1kIsIdlePage(MemMapRL[0xc00]))idle=cv1kIdlePage;
	Sh3V2::LinkContext c={};
	c.memory={MemMapR,MemMapRL,MemMapW,d.source,size_t(d.count)*2,1,m_pc,
		idle,cv1kIdleAddress,m_pr,cv1kV2WriteWatch,cv1kV2Generations};
	c.mapVersion=cv1kV2MapVersion;c.slice=cv1kV2SliceEpoch;
	c.remaining=m_sh4_icount;c.ppc=m_ppc;c.limit=128;
	fbneo_sh3_v2_link_enter((const UINT8*)cv1kV2Code.ExecBase()+d.offset,m_r,&m_sr,&m_ea,&c);
	++cv1kV2Stats.linkGroups;cv1kV2Stats.linkBodies+=c.blocks;
	cv1kV2Stats.linkEdges+=c.attempts?c.attempts-1:0;
	if(c.status)++cv1kV2Stats.linkStops;
	cv1kV2Stats.ready+=c.attempts;cv1kV2Stats.probes+=c.attempts;
	cv1kV2Stats.hits+=c.blocks;cv1kNativeSpans+=c.blocks;
	cv1kV2Stats.compactCalls+=c.blocks;cv1kV2Stats.compactOps+=c.ops;
	cv1kV2Stats.verifyChecks+=c.checks;cv1kV2Stats.verifySkipped+=c.skips;
	cv1kV2Stats.dirtyChecks+=c.dirty;cv1kV2Stats.untracked+=c.untracked;
	cv1kV2Stats.terminalCalls+=c.taken+c.notTaken;
	cv1kV2Stats.taken+=c.taken;cv1kV2Stats.notTaken+=c.notTaken;
	cv1kV2Stats.guards+=c.guards;
	if(c.status==1){
		if(auto *s=Cv1kV2Find(c.memory.pc)){
			Cv1kV2Retire(*s);++cv1kV2Stats.changed;++cv1kV2Stats.retired;
		}
	}else if(c.status==2){
		if(auto *s=Cv1kV2Find(c.guardPC)){
			auto &b=cv1kV2Table[s->id-1];
			if(b.link && cv1kV2Links[b.link-1].shortExits>=8){
				s->id|=Cv1kV2Blocked;++cv1kV2Stats.disabled;Cv1kV2DisableLink(b);
			}
		}
	}
	if(!c.ops)return 0;
	const unsigned spent=unsigned(m_sh4_icount)-c.remaining;
	m_pc=c.memory.pc;m_ppc=c.ppc;m_pr=c.memory.pr;EAT(spent);
	cv1kV2Stats.ops+=c.ops;cv1kV2Stats.cycles+=spent;cv1kNativeOps+=c.ops;
	++cv1kV2Stats.chainGroups;
	const unsigned completed=c.blocks-unsigned(c.status==2 && !c.guardOps);
	if(completed)cv1kV2Stats.chainJoined+=completed-1;
	return c.ops;
}
// C-3: compile a bounded region of already learned exact blocks. Each
// internal edge goes directly to a body in the same immutable region.
// No external pointer survives the region invocation (including RAS).
static Cv1kV2Entry *Cv1kC3Candidate(UINT32 pc){
	auto *s=Cv1kV2Find(pc);
	if(!s || (s->id&Cv1kV2Blocked))return NULL;
	auto &b=cv1kV2Table[s->id-1];
	if(!b.kind || b.repeat || !b.watch ||
		!Sh3V2::CompactEmitter::ResidentEligible(b.ops,b.count,b.body))return NULL;
	unsigned available;
	const UINT16 *source=Cv1kV2Source(pc,available);
	if(!source || source!=b.source || b.count>available ||
		memcmp(source,b.ops,b.count*sizeof(UINT16)))return NULL;
	return &b;
}
static __attribute__((noinline,cold)) bool Cv1kC3Build(UINT32 pc,Cv1kV2Entry &root){
	const uint64_t epoch=Cv1kC3BuildEpoch();
	if(root.regionTried==epoch || cv1kC3Count>=Cv1kC3MaxRegions)return false;
	root.regionTried=epoch;
	unsigned available;
	const UINT16 *source=Cv1kV2Source(pc,available);
	if(!source || source!=root.source || root.count>available ||
		memcmp(source,root.ops,root.count*sizeof(UINT16))){
		if(auto *slot=Cv1kV2Find(pc)){
			Cv1kV2Retire(*slot);++cv1kV2Stats.changed;++cv1kV2Stats.retired;
		}
		return false;
	}
	Cv1kC3Region region={};
	UINT32 pcs[Cv1kC3MaxMembers];
	auto add=[&](UINT32 target){
		if(region.count==Cv1kC3MaxMembers)return;
		for(unsigned i=0;i<region.count;i++)if(pcs[i]==target)return;
		auto *b=Cv1kC3Candidate(target);
		if(!b)return;
		auto &m=region.members[region.count];
		pcs[region.count++]=target;
		m.pc=target;m.source=b->source;m.count=b->count;m.body=b->body;
		m.watch=b->watch;m.generation=cv1kV2Generations[b->watch];
		m.trusted=Cv1kV2TrustedCode(target,MemMapF[(target&AM)>>SH3_SHIFT]);
		memcpy(m.ops,b->ops,b->count*sizeof(UINT16));
	};
	add(pc);
	for(unsigned i=0;i<region.count;i++){
		auto &m=region.members[i];
		if(m.body==m.count){add(m.pc+m.count*2);continue;}
		const UINT16 op=m.ops[m.body];
		const UINT32 branchPC=m.pc+m.body*2;
		if(!Sh3V2::Dynamic(op))add(Sh3V2::StaticTarget(op,branchPC));
		else if(op!=0x000b && Cv1kC3Predict(branchPC,m.prediction)){
			m.hasPrediction=true;add(m.prediction);
		}
		if(Sh3V2::Conditional(op))add(branchPC+2);
		if(Sh3V2::Call(op))add(branchPC+4);
	}
	if(region.count<2)return false;
	// Each member has independent bounded emission scratch. The final
	// linked region is published atomically with its local B/ADR fixups.
	const unsigned capacity=region.count*Sh3V2::CompactEmitter::ResidentMaxWords;
	UINT32 *words=new(std::nothrow) UINT32[capacity];
	if(!words)return false;
	Sh3V2::ResidentFixup fix[Cv1kC3MaxMembers*4];
	unsigned nFix=0,used=0;
	bool ok=true;
	for(unsigned i=0;i<region.count;i++){
		auto &m=region.members[i];m.offset=used*4;
		Sh3V2::CompactEmitter emit(words+used);
		if(!emit.BuildResident(m.ops,m.count,m.pc,m.body,pcs,region.count,fix,nFix,m.hasPrediction,m.prediction)){
			ok=false;break;
		}
		used=emit.End()-words;
		if(used>capacity){ok=false;break;}
	}
	if(ok)for(unsigned i=0;i<nFix;i++){
		unsigned j=0;
		while(j<region.count && pcs[j]!=fix[i].target)++j;
		if(j==region.count){ok=false;break;}
		const int32_t disp=int32_t(region.members[j].offset/4)-int32_t(fix[i].at-words);
		if(fix[i].adr){
			const int32_t bytes=disp*4;
			if(bytes<-(1<<20)||bytes>=(1<<20)){ok=false;break;}
			*fix[i].at=0x10000010u|((uint32_t(bytes)&3)<<29)|
				(((uint32_t(bytes)>>2)&0x7ffffu)<<5);
		}else{
			if(disp<-(1<<25)||disp>=(1<<25)){ok=false;break;}
			*fix[i].at=0x14000000u|(uint32_t(disp)&0x3ffffffu);
		}
	}
	UINT32 offset=0;
	if(ok)ok=cv1kV2Code.Publish(words,used,offset);
	delete[] words;
	if(!ok){++cv1kV2Stats.residentReject;return false;}
	region.mapVersion=cv1kV2MapVersion;region.opaque=cv1kV2OpaqueEpoch;
	region.slice=cv1kV2SliceEpoch;region.active=true;region.buildEpoch=epoch;
	for(unsigned i=0;i<region.count;i++)region.members[i].offset+=offset;
	const unsigned id=++cv1kC3Count;
	cv1kC3Regions[id-1]=region;
	for(unsigned i=0;i<region.count;i++){
		// All members can be entered directly from the interpreter.
		// Existing regions remain immutable and independently validated.
		if(auto *b=Cv1kC3Candidate(pcs[i])){
			b->region=id;b->regionMember=i;
		}
	}
	++cv1kV2Stats.residentBuilt;
	return true;
}
static bool Cv1kC3Validate(Cv1kC3Region &r){
	if(!r.active || r.mapVersion!=cv1kV2MapVersion)return false;
	const bool fence=r.opaque!=cv1kV2OpaqueEpoch || r.slice!=cv1kV2SliceEpoch;
	for(unsigned i=0;i<r.count;i++){
		auto &m=r.members[i];
		const uint64_t generation=cv1kV2Generations[m.watch];
		// Unknown backing memory keeps exact comparisons at each group.
		// No code checks are needed between the members: no MMIO or
		// callbacks run inside the region; watched stores exit before write.
		if(!m.trusted || fence || m.generation!=generation){
			++cv1kV2Stats.residentChecks;
			unsigned available;
			const UINT16 *source=Cv1kV2Source(m.pc,available);
			if(!source||source!=m.source||m.count>available||
				memcmp(source,m.ops,m.count*sizeof(UINT16)))return false;
			m.generation=generation;
		}
	}
	r.opaque=cv1kV2OpaqueEpoch;r.slice=cv1kV2SliceEpoch;
	return true;
}
static __attribute__((noinline)) unsigned Cv1kC3Run(UINT32 pc,Cv1kV2Entry &b){
	if(!Cv1kV2Allowed())return 0;
	if(b.region && !cv1kC3Regions[b.region-1].active){b.region=0;b.regionTried=~uint64_t(0);}
	if(!b.region && !Cv1kC3Build(pc,b))return 0;
	if(!b.region)return 0;
	auto &r=cv1kC3Regions[b.region-1];
	if(!Cv1kC3Validate(r)){
		r.active=false;b.region=0;b.regionTried=~uint64_t(0);++cv1kV2Stats.residentInvalid;
		for(unsigned i=0;i<r.count;i++){
			const auto &m=r.members[i];
			auto *slot=Cv1kV2Find(m.pc);
			if(!slot || (slot->id&Cv1kV2Blocked))continue;
			const auto &entry=cv1kV2Table[slot->id-1];
			unsigned available;
			const UINT16 *source=Cv1kV2Source(m.pc,available);
			if(!source || source!=entry.source || entry.count>available ||
				memcmp(source,entry.ops,entry.count*sizeof(UINT16))){
				Cv1kV2Retire(*slot);++cv1kV2Stats.changed;++cv1kV2Stats.retired;
			}
		}
		// The next interpreter visit and ordinary learning can rebuild.
		// Do not dereference a stale native address or replay instructions.
		return 0;
	}
	const auto &member=r.members[b.regionMember];
	if(member.pc!=pc)return 0;
	const UINT8 *idle=NULL;
	if(cv1kIdleBatchEnabled && Cv1kIsIdlePage(MemMapRL[0xc00]))idle=cv1kIdlePage;
	Sh3V2::ResidentContext c={};
	c.memory={MemMapR,MemMapRL,MemMapW,NULL,0,1,pc,idle,cv1kIdleAddress,m_pr,
		cv1kV2WriteWatch,cv1kV2Generations};
	c.remaining=m_sh4_icount;c.ppc=m_ppc;
	fbneo_sh3_v3_enter((const UINT8*)cv1kV2Code.ExecBase()+member.offset,
		m_r,&m_sr,&m_ea,&c);
	++cv1kV2Stats.residentGroups;
	cv1kV2Stats.residentBlocks+=c.blocks;cv1kV2Stats.residentOps+=c.ops;
	if(c.dynamicSite){
		const UINT32 site=c.dynamicSite&~1u;
		Cv1kC3RecordDynamic(site,c.dynamicTarget);
		UINT32 predicted;
		if(r.buildEpoch!=Cv1kC3BuildEpoch() && Cv1kC3Predict(site,predicted) &&
			predicted==c.dynamicTarget && Cv1kC3Candidate(predicted)){
			// Rebuild only after new learning/compilation, outside native execution.
			r.active=false;b.region=0;b.regionTried=~uint64_t(0);
		}
	}
	if(!c.ops)return 0;
	const unsigned spent=unsigned(m_sh4_icount)-c.remaining;
	m_pc=c.memory.pc;m_ppc=c.ppc;m_pr=c.memory.pr;EAT(spent);
	cv1kV2Stats.hits+=c.blocks;cv1kV2Stats.compactCalls+=c.blocks;
	cv1kV2Stats.compactOps+=c.ops;cv1kNativeSpans+=c.blocks;
	cv1kV2Stats.ops+=c.ops;cv1kV2Stats.cycles+=spent;cv1kNativeOps+=c.ops;
	return c.ops;
}
// Compile the actually reached successor (or a bounded known static
// frontier), without waiting for another sparse sampling hit.
static __attribute__((noinline,cold)) bool Cv1kC4Eager(UINT32 pc){
	if(Cv1kC43AdmissionClosed()){++cv1kV2Stats.c43AdmissionStopped;return false;}
	if(!cv1kC4EagerBudget || cv1kV2Full || cv1kC4Count>=Cv1kC4MaxBlocks || Cv1kV2FindRaw(pc))return false;
	if(cv1kC41Pages){
		const auto *p=Cv1kC41Get(pc);
		if(p && p->policyEpoch==cv1kV2SliceEpoch/28800 && p->policy[Cv1kC41Index(pc)]==255){
			++cv1kV2Stats.c41Negative;return false;
		}
	}
	unsigned available;
	const UINT16 *code=Cv1kV2Source(pc,available);
	if(!code)return false;
	const UINT32 key=pc>>1;
	auto &l=cv1kV2Learn[(key^(key>>10)^(key>>20))&(Cv1kV2LearnEntries-1)];
	if(cv1kC41Pages){
		auto *policy=Cv1kC41Policy(pc);if(!policy)return false;
		if(*policy==255){++cv1kV2Stats.c41Negative;return false;}
		const unsigned hot=Cv1kC43Heat(2);
		if(*policy<hot){++*policy;if(*policy<hot){++cv1kV2Stats.c41EagerDeferred;return false;}}
	}else if(l.pc==pc && l.epoch==sh3FetchMapEpoch && l.first==code[0] && l.rejected)return false;
	--cv1kC4EagerBudget;
	l={pc,sh3FetchMapEpoch,code[0],Cv1kV2Hot,0};
	Cv1kV2Compile(pc,code,available,l);
	if(Cv1kV2FindRaw(pc)){++cv1kV2Stats.globalEager;return true;}
	return false;
}
static __attribute__((noinline,cold)) bool Cv1kC4Warm(Cv1kC4Block &root){
	if(!Cv1kC4Validate(root))return false;
	// Validate a small reachable frontier once per fence, not all
	// blocks in the cache on every entry. Every native target still
	// has its own exact token/generation guard.
	Cv1kC4Block *queue[16]={&root};
	unsigned size=1;
	for(unsigned i=0;i<size;i++){
		auto &d=*queue[i];
		for(unsigned j=0;j<d.edges && size<16;j++){
			const UINT32 pc=d.edge[j].pc;
			auto *t=cv1kC42Enabled && d.edge[j].linked?
				&cv1kC4Blocks[d.edge[j].linked-1]:Cv1kC4Find(pc);
			if(t && (!t->active || t->pc!=pc))t=NULL;
			if(!t && !cv1kC41Pages && Cv1kC4Eager(pc))t=Cv1kC4Find(pc);
			if(!t)continue;
			if(cv1kC41Pages){
				++cv1kV2Stats.c41WarmVisits;
				// Already validated targets need no redundant graph walk.
				if(t->stamp.token==Cv1kC4BlockToken(*t) && t->stamp.generation==*t->stamp.liveGeneration)continue;
			}
			if(!Cv1kC4Validate(*t))continue;
			bool seen=false;
			for(unsigned k=0;k<size;k++)if(queue[k]==t){seen=true;break;}
			if(!seen)queue[size++]=t;
		}
	}
	return true;
}
// One bounded sample per 256 sequential exits. Space-Saving counters
// provide approximate heavy hitters (count/error) without allocating
// a per-PC histogram or touching the device read handlers.
static __attribute__((noinline,cold)) void Cv1kC42SampleExit(UINT32 pc,unsigned reason){
	if((pc&1)||pc>=0xe0000000u)return;
	const auto *page=MemMapF[(pc&AM)>>SH3_SHIFT];
	if((uintptr_t)page<SH3_MAXHANDLER)return;
	const UINT16 op=*reinterpret_cast<const UINT16*>(page+(pc&SH3_PAGEM));
	++cv1kV2Stats.c42Samples;
	auto *least=&cv1kC42Hot[0];
	for(auto &h:cv1kC42Hot){
		if(h.count && h.pc==pc && h.op==op && h.reason==reason){++h.count;return;}
		if(h.count<least->count)least=&h;
	}
	const UINT32 n=least->count;
	*least={pc,op,UINT8(reason),n+1,n};
}
static inline bool Cv1kC42KnownNegative(UINT32 pc){
	if(pc&1)return false;
	const auto *p=Cv1kC41Get(pc);if(!p)return false;
	const unsigned i=Cv1kC41Index(pc);
	return p->policyEpoch==cv1kC42PolicyEpoch && !p->slot[i] && p->policy[i]==255;
}
static __attribute__((noinline)) unsigned Cv1kC4Run(UINT32 pc,Cv1kC4Block *root){
	if(!Cv1kV2Allowed())return 0;
	Cv1kC4RefreshToken();
	unsigned total=0,groups=0;
	auto finish=[&](){
		// Sample native entry value, not merely number of compiled ops.
		// A short/guard-heavy root cools down without unpatching incoming
		// edges: it may still be profitable inside someone else's chain.
		if(cv1kC4MinOps && groups && root->active){
			root->trialGroups+=groups;root->trialOps+=total;
			if(root->trialGroups>=32){
				if(root->trialOps<root->trialGroups*cv1kC4MinOps){
					unsigned delay=480;
					if(cv1kC41Pages)delay=2400;
					root->retrySlice=cv1kV2SliceEpoch+delay;Cv1kC4MaskRoot(*root);
					++cv1kV2Stats.globalCooldown;
				}
				root->trialGroups=root->trialOps=0;
			}
		}
		return total;
	};
	// Bounded cold retries: validation/link learning happens outside
	// generated execution. Ordinary memory/MMIO/budget exits return
	// immediately to the exact original interpreter.
	for(unsigned retry=0;retry<6;retry++){
		auto *d=retry?Cv1kC4Find(pc):root;
		if(!d){
			if(!retry || !Cv1kC4Eager(pc))break;
			d=Cv1kC4Find(pc);if(!d)break;
		}
		if(d->stamp.token!=Cv1kC4BlockToken(*d) || d->stamp.generation!=*d->stamp.liveGeneration){
			if(!Cv1kC4Warm(*d))break;
		}
		if(unsigned(m_sh4_icount)<(d->v9Literal||d->v10Copy?4u:unsigned(d->count)))break;
		if(!cv1kC41Pages)Cv1kC4MapTarget(*d);
		const UINT8 *idle=NULL;
		if(cv1kIdleBatchEnabled && Cv1kIsIdlePage(MemMapRL[0xc00]))idle=cv1kIdlePage;
		// RAS starts with depth zero in the trampoline. No zeroing
		// or reading of uninitialized slots is needed.
		Sh3V2::ResidentContext c;
		c.memory={MemMapR,MemMapRL,MemMapW,NULL,0,1,pc,idle,cv1kIdleAddress,m_pr,
			cv1kV2WriteWatch,cv1kV2Generations};
		c.remaining=m_sh4_icount;c.ppc=m_ppc;c.token=cv1kC45Enabled?cv1kC45Token:cv1kC4Token;c.frameToken=cv1kC4Token;
		c.dynamicMap=cv1kC41Pages?(const void*)cv1kC41Pages:(const void*)cv1kC4Map;c.reason=0;c.gbr=m_gbr;c.macl=m_macl;c.unknownToken=cv1kC4UnknownToken;c.mach=m_mach;c.fineWatch=cv1kC43CodeCells;c.exactWatch=cv1kC46CodeBits;c.preciseStores=0;
		if(cv1kC47Enabled){
			c.guardAddress=0;
			c.scratch=cv1kC47Scratch&&!cv1kV2ScratchWatched?(const UINT8*)cv1kV2ScratchRam:NULL;
			c.blitterBusy=cv1kC47IO?cv1kC47Busy:NULL;
			c.ioHelper=cv1kC48Enabled?(const void*)&fbneo_sh3_c48_io:(const void*)&fbneo_sh3_c47_io;
			c.directIO=c.directScratch=c.directIdle=0;
			if(cv1kC48Enabled){
				c.dmaChcr0=cv1kC48DMA?cv1kC48Chcr0:NULL;
				c.portJ=cv1kC48Port?cv1kC48PortJ:NULL;
				c.directDMA=c.directPort=0;
			}
		}
		// This is a snapshot of real state, not a cached IRQ decision.
		// Every native I/O rescue is callback-free. A real handler,
		// timer or interrupt boundary returns to C++ first.
		static_assert(Sh3V2::V4BSRMask==FLAGS,"SR flag contract");
		if(cv1kV4BStatus){
			c.irqState=m_pending_irq?(m_exception_requesting[SH4_INTC_NMI]?2u:1u):0u;
			c.srDirect=0;
		}
		if(cv1kV9Literal)c.v9Calls=c.v9Rounds=c.v9Ops=0;
		if(cv1kV10Copy)c.v10CopyCalls=c.v10CopyRounds=c.v10CopyOps=0;
		if(cv1kV11Stack)c.vbr=m_vbr;
		if(cv1kV13Enabled)c.v13Entries=c.v13Laps=c.v13Sides=c.v13Guards=c.v13Budget=c.v13Gate=0;
		fbneo_sh3_v3_enter((const UINT8*)cv1kV2Code.ExecBase()+d->offset,
			m_r,&m_sr,&m_ea,&c);
		if(cv1kV9Literal){
			cv1kV2Stats.v9Calls+=c.v9Calls;cv1kV2Stats.v9Rounds+=c.v9Rounds;cv1kV2Stats.v9Ops+=c.v9Ops;
		}
		if(cv1kV10Copy){
			cv1kV2Stats.v10CopyCalls+=c.v10CopyCalls;cv1kV2Stats.v10CopyRounds+=c.v10CopyRounds;cv1kV2Stats.v10CopyOps+=c.v10CopyOps;
		}
		if(cv1kV13Enabled){
			cv1kV2Stats.v13Entries+=c.v13Entries;cv1kV2Stats.v13Laps+=c.v13Laps;
			cv1kV2Stats.v13Sides+=c.v13Sides;cv1kV2Stats.v13Guards+=c.v13Guards;
			cv1kV2Stats.v13Budget+=c.v13Budget;cv1kV2Stats.v13Gate+=c.v13Gate;
		}
		cv1kV2Stats.c46PreciseStores+=c.preciseStores;
		if(cv1kV4BStatus)cv1kV2Stats.v4bStatus+=c.srDirect;
		if(cv1kC47Enabled){
			cv1kV2Stats.c47DirectIO+=c.directIO;
			cv1kV2Stats.c47DirectScratch+=c.directScratch;
			cv1kV2Stats.c47DirectIdle+=c.directIdle;
			if(cv1kC48Enabled){
				cv1kV2Stats.c48DirectDMA+=c.directDMA;
				cv1kV2Stats.c48DirectPort+=c.directPort;
			}
		}
		++groups;++cv1kV2Stats.globalGroups;cv1kV2Stats.globalBlocks+=c.blocks;cv1kV2Stats.globalOps+=c.ops;
		if(c.ops){
			const unsigned spent=unsigned(m_sh4_icount)-c.remaining;
			m_pc=c.memory.pc;m_ppc=c.ppc;m_pr=c.memory.pr;m_macl=c.macl;
			if(cv1kC42Enabled){m_mach=c.mach;m_gbr=c.gbr;}
			if(cv1kV11Stack)m_vbr=c.vbr;
			EAT(spent);
			cv1kV2Stats.hits+=c.blocks;cv1kV2Stats.compactCalls+=c.blocks;
			cv1kV2Stats.compactOps+=c.ops;cv1kNativeSpans+=c.blocks;
			cv1kV2Stats.ops+=c.ops;cv1kV2Stats.cycles+=spent;cv1kNativeOps+=c.ops;
			total+=c.ops;
		}
		switch(c.reason){
		case 1:++cv1kV2Stats.globalFence;break;
		case 5:++cv1kV2Stats.c41Static;++cv1kV2Stats.globalCold;break;
		case 6:++cv1kV2Stats.c41Dynamic;++cv1kV2Stats.globalCold;break;
		case 10:++cv1kV2Stats.c42Unsupported;goto sequential;
		case 11:++cv1kV2Stats.c42Footprint;goto sequential;
		case 12:++cv1kV2Stats.c42Limit;goto sequential;
		case 13:++cv1kV2Stats.c42Terminal;goto sequential;
		case 14:++cv1kV2Stats.c42Kernel;goto sequential;
		case 7:
		sequential:
			++cv1kV2Stats.c41Sequential;++cv1kV2Stats.globalCold;
			if(cv1kC42Enabled && !((cv1kV2Stats.c41Sequential^(cv1kV2Stats.c41Sequential>>8))&255u))
				Cv1kC42SampleExit(c.memory.pc,c.reason);
			break;
		case 8:++cv1kV2Stats.c41Return;++cv1kV2Stats.globalCold;break;
		case 2:++cv1kV2Stats.globalCold;break;
		case 3:++cv1kV2Stats.globalBudget;return finish();
		case 28:++cv1kV2Stats.v9Rejects;return finish();
		case 29:++cv1kV2Stats.v10CopyRejects;return finish();
		case 20:case 21:case 22:case 23:case 24:case 25:case 26:case 27:
			++cv1kV2Stats.c46Guard[c.reason-20];
			if(cv1kC47Profile && (c.reason==20+Sh3V2::GuardP4 || c.reason==20+Sh3V2::GuardHandler)){
				// Stagger the sample phase between 128-exit groups.
				const UINT64 n=cv1kV2Stats.globalGuard;
				if((n&127u)==((n>>7)&127u))Cv1kC47SampleIO(c.memory.pc,c.guardAddress);
			}
			// Preserve the old aggregate and exact interpreter fallback.
			// fall through
		case 4:++cv1kV2Stats.globalGuard;return finish();
		default:return finish();
		}
		pc=c.memory.pc;
		if(!Cv1kV2Allowed() || m_sh4_icount<2)break;
		if(cv1kC42Enabled && c.reason!=1 && Cv1kC42KnownNegative(pc)){
			++cv1kV2Stats.c42FastNegative;++cv1kV2Stats.c41Negative;break;
		}
		// Even a zero-op invalid edge still has the previous exact PC.
		if(!c.ops && m_pc!=pc)break;
	}
	return finish();
}
static inline __attribute__((always_inline)) unsigned Cv1kV2Try(UINT32 pc,bool backward=false,bool chain=false){
	// Only selected in a dispatcher with an allocated directory.
	// Ordinary misses do not enter a C function or touch large metadata.
	Cv1kV2Slot *s=Cv1kV2Find(pc);
	if(s){
		if(s->id&Cv1kV2Blocked)return 0;
		if(cv1kC4Enabled && cv1kV2Table[s->id-1].global){
			auto &d=cv1kC4Blocks[cv1kV2Table[s->id-1].global-1];
			if(d.retrySlice>cv1kV2SliceEpoch){++cv1kV2Stats.globalSkipped;return 0;}
			return Cv1kC4Run(pc,&d);
		}
		if(cv1kV2RepeatOnly){
			if(!cv1kV2Table[s->id-1].repeat)return 0;
			const unsigned done=Cv1kV2Run(*s,chain);
			if(done && chain)++cv1kV2Stats.chainGroups;
			return done;
		}
		if(chain && cv1kV2Chain){
			if(cv1kC3Enabled && !cv1kV2LookupOnly){
				auto &b=cv1kV2Table[s->id-1];
				if(!b.repeat)return cv1kC4Enabled?0:Cv1kC3Run(pc,b);
				const unsigned done=Cv1kV2Run(*s,true);
				if(done)++cv1kV2Stats.chainGroups;
				return done;
			}
			if(!cv1kV2LinkEnabled)return Cv1kV2RunChain(*s);
			const auto &b=cv1kV2Table[s->id-1];
			if(!cv1kV2LookupOnly && b.link){
				auto &d=cv1kV2Links[b.link-1];
				if(d.active && d.mapVersion==cv1kV2MapVersion && (d.edge[0]||d.edge[1]))
					return Cv1kV2RunLinked(d);
			}
			// No expensive C++ chain in the C-2 default path.
			// Tiny unlinked blocks stay in the interpreter until a link exists.
			if(!cv1kV2LookupOnly && !b.repeat && b.count<Cv1kV2Min)return 0;
			const unsigned done=Cv1kV2Run(*s,true);
			if(done)++cv1kV2Stats.chainGroups;
			return done;
		}
		return Cv1kV2Run(*s);
	}
	if((backward || (cv1kV2Blocks && !(cv1kC41Pages && cv1kV2RepeatOnly))) && cv1kV2SampleAt>=m_sh4_icount && m_sh4_icount>=INT32(Cv1kV2Minimum()) && !cv1kV2Full){
		cv1kV2SampleAt=-1;
		Cv1kV2Observe(pc);
	}
	return 0;
}
static __attribute__((noinline)) unsigned Cv1kC41TrySlow(UINT32 pc,bool backward){
	return Cv1kV2Try(pc,backward,true);
}
template<bool Repeat> static inline __attribute__((always_inline)) unsigned Cv1kC41Try(UINT32 pc,bool backward){
	const UINT8 *bits=cv1kV2PageTags[(pc&AM)>>SH3_SHIFT];
	if(bits && (bits[(pc&SH3_PAGEM)>>4]&(1u<<((pc>>1)&7))))
		return Cv1kC41TrySlow(pc,backward);
	if((!Repeat || backward) && cv1kV2SampleAt>=m_sh4_icount &&
		m_sh4_icount>=2 && !cv1kV2Full)
		return Cv1kC41TrySlow(pc,backward);
	return 0;
}
static inline __attribute__((always_inline)) void Cv1kV2SliceSample(){
	++cv1kV2SliceEpoch; // fence external RAM access between CPU slices
	if(cv1kC42Enabled)cv1kC42PolicyEpoch=cv1kV2SliceEpoch/28800;
	if(cv1kC4Enabled){cv1kC4EagerBudget=4;Cv1kC4WakeRoots();}
	// One time-stratified backward-miss sample per slice, plus a
	// low-rate entry sample. No RMW on ordinary backward misses.
	cv1kV2SampleAt=-1;
	if(Cv1kC43AdmissionClosed() || cv1kV2Full || m_sh4_icount<INT32(Cv1kV2Minimum()))return;
	UINT32 r=cv1kV2Random;r^=r<<13;r^=r>>17;r^=r<<5;cv1kV2Random=r;
	cv1kV2SampleAt=INT32((UINT64(r)*UINT32(m_sh4_icount))>>32);
	if(!(++cv1kV2SampleClock&15u))Cv1kV2Observe(m_pc);
}
#else
static void Cv1kV2InvalidateAll(){}
static inline void Cv1kC4FrameScope(bool){}
static inline unsigned Cv1kV2Try(UINT32,bool=false,bool=false){return 0;}
static inline void Cv1kV2SliceSample(){}
#endif
