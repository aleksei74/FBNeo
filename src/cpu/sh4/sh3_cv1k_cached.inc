// V13 fallback experiment, inspired by the upstream cached interpreter
// at finalburnneo/FBNeo f3727295d97b1caef7b69c9d5bea5b4b874d39d3.
// Reuse only audited register-only single-cycle instructions. Native
// blocks, MMIO, writes, branches, delay slots, IRQ and timerhack retain
// their original paths. Validate *every* instruction in a cached run
// against the live fetch mapping, including aliases and state loads.
static bool cv1kCachedFallbackEnabled=false;
using Cv1kCachedFn=void (*)(UINT16);
using Cv1kCachedGroupFn=void (*)(const UINT16 *,unsigned);
template<Cv1kCachedFn Fn>
static void Cv1kCachedGroup(const UINT16 *ops,unsigned n)
{
	do { Fn(*ops++); } while(--n);
}
struct Cv1kCachedEntry {
	UINT32 pc=~UINT32(0);
	UINT8 count=0,groups=0,checked=0,window=0;
	UINT16 ops[16];
	struct Group {
		Cv1kCachedGroupFn fn;
		UINT8 first,count;
	} group[16];
};
static const unsigned Cv1kCachedEntries=512;
static Cv1kCachedEntry cv1kCachedEntries[Cv1kCachedEntries];
static UINT64 cv1kCachedProbes,cv1kCachedHits,cv1kCachedBuilds,cv1kCachedOps,cv1kCachedChanges;
static Cv1kCachedGroupFn Cv1kCachedResolve(UINT16 opcode)
{
	static const Cv1kCachedGroupFn handlers[]={
#define SH3_OPCODE(name) nullptr,
#define SH3_PURE_OPCODE(name) &Cv1kCachedGroup<&name>,
#include "sh3_decode_ops.inc"
#undef SH3_PURE_OPCODE
#undef SH3_OPCODE
	};
	const auto id=sh3OpIds[opcode];
	// CMP/PZ may be the V9/V10 resident literal kernel entry. Do
	// not bypass the interpreter's special head probe.
	return id==SH3_ID_CMPPZ ? nullptr : handlers[id];
}
static void Cv1kCachedReset()
{
	for(auto &e:cv1kCachedEntries){e.pc=~UINT32(0);e.count=e.groups=e.checked=e.window=0;}
	cv1kCachedProbes=cv1kCachedHits=cv1kCachedBuilds=cv1kCachedOps=cv1kCachedChanges=0;
}
// Cheap hot-path filter for grouped instructions. The high nibble is
// a necessary (not sufficient) condition for this conservative pilot.
// Inspect only four live words, never across the existing page/slice.
static inline __attribute__((always_inline)) bool Cv1kCachedCandidate(UINT32 pc,const UINT16 *fetch)
{
	if((pc&1) || pc>=0xe0000000u)return false;
	const UINT32 address=pc&AM;
	const UINT8 *page=MemMapF[address>>SH3_SHIFT];
	if((uintptr_t)page<SH3_MAXHANDLER)return false;
	UINT64 words;
	memcpy(&words,fetch,sizeof(words));
	return ((words^(words>>16))&UINT64(0x0000f000f000f000ULL))==0;
}
static __attribute__((noinline)) unsigned Cv1kCachedTry(UINT32 pc,const UINT16 *fetch,INT32 window)
{
#if defined(SH3_CV1K_OPSTAT) && SH3_CV1K_OPSTAT
	// Preserve the instruction-visit diagnostic exactly.
	return 0;
#else
	if(window<4 || pc>=0xe0000000u || (pc&1) || m_delay || m_test_irq || m_cpu_off)return 0;
	const UINT32 address=pc&AM;
	const UINT8 *page=MemMapF[address>>SH3_SHIFT];
	if((uintptr_t)page<SH3_MAXHANDLER || fetch!=(const UINT16*)(page+(address&SH3_PAGEM)))return 0;
	const unsigned limit=unsigned(window)<16?unsigned(window):16;
	++cv1kCachedProbes;
	auto &e=cv1kCachedEntries[((pc>>1)^(pc>>10)^(pc>>20))&(Cv1kCachedEntries-1)];
	if(e.pc==pc && e.count && e.count<=limit){
		if(!memcmp(fetch,e.ops,e.count*sizeof(UINT16))){
			++cv1kCachedHits;
			for(unsigned i=0;i<e.groups;i++){
				const auto &g=e.group[i];g.fn(e.ops+g.first,g.count);
			}
			cv1kCachedOps+=e.count;
			return e.count;
		}
		++cv1kCachedChanges;
	}
	// Keep exact negative results too. Never rescan a rejected shape
	// at the same PC/window unless its examined words have changed.
	if(e.pc==pc && !e.count && e.checked && e.window==limit &&
		!memcmp(fetch,e.ops,e.checked*sizeof(UINT16)))return 0;
	// Never execute on a cold admission: use the original dispatcher
	// and replay only on verified revisits.
	e.pc=pc;e.count=e.groups=e.checked=0;e.window=UINT8(limit);
	unsigned n=0;
	for(;n<limit;n++){
		const UINT16 op=fetch[n];
		e.ops[n]=op;e.checked=UINT8(n+1);
		const auto fn=Cv1kCachedResolve(op);
		if(!fn)break;
		if(e.groups && e.group[e.groups-1].fn==fn)e.group[e.groups-1].count++;
		else e.group[e.groups++]={fn,UINT8(n),1};
	}
	// Only admit runs with at least one useful grouped dispatch. A
	// chain of unrelated indirect calls loses to V13's flat labels.
	if(n>=4 && e.groups*2<=n){
		e.count=UINT8(n);
		++cv1kCachedBuilds;
	}else e.groups=0;
	return 0;
#endif
}
