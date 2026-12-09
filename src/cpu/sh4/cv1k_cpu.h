#pragma once
// Board-local backend dispatch. Set only before CPU initialization, never mid-game.
#include "cv1k_official_api.h"
namespace Cv1kCpu {
enum Backend { V13, Cached, Timing };
extern Backend backend;
inline bool Official() { return backend != V13; }
inline bool TimingEnabled() { return backend == Timing; }
inline void Select() {
    const char *e = getenv("FBNEO_CV1K_CPU");
    backend = e && !strcmp(e,"cached") ? Cached : e && !strcmp(e,"timing") ? Timing : V13;
    bprintf(PRINT_UI, _T("CV1000 CPU backend: %s\n"), backend==Timing ? _T("official SH7709S timing") : backend==Cached ? _T("official cached interpreter") : _T("V13"));
}
inline void Sh3Init(INT32 num, INT32 hz, char md0, char md1, char md2, char md3, char md4, char md5, char md6, char md7, char md8 ) { if (Official()) return Cv1kOfficial::Sh3Init(num, hz, md0, md1, md2, md3, md4, md5, md6, md7, md8); return ::Sh3Init(num, hz, md0, md1, md2, md3, md4, md5, md6, md7, md8); }
inline void Sh3Exit() { if (Official()) return Cv1kOfficial::Sh3Exit(); return ::Sh3Exit(); }
inline void sh4_set_cave_blitter_delay_func(void (*pfunc)(int)) { if (Official()) return Cv1kOfficial::sh4_set_cave_blitter_delay_func(pfunc); return ::sh4_set_cave_blitter_delay_func(pfunc); }
inline void sh4_set_cave_blitter_delay_timer(int cycles) { if (Official()) return Cv1kOfficial::sh4_set_cave_blitter_delay_timer(cycles); return ::sh4_set_cave_blitter_delay_timer(cycles); }
inline INT32 sh4_get_cpu_speed() { if (Official()) return Cv1kOfficial::sh4_get_cpu_speed(); return ::sh4_get_cpu_speed(); }
inline void Sh3SetClockCV1k(INT32 clock) { if (Official()) return Cv1kOfficial::Sh3SetClockCV1k(clock); return ::Sh3SetClockCV1k(clock); }
inline void Sh3SetTimerGranularity(INT32 timergransh) { if (!Official()) ::Sh3SetTimerGranularity(timergransh); }
inline void Sh3Open(const INT32 i) { if (Official()) return Cv1kOfficial::Sh3Open(i); return ::Sh3Open(i); }
inline void Sh3Close() { if (Official()) return Cv1kOfficial::Sh3Close(); return ::Sh3Close(); }
inline void Sh3Reset() { if (Official()) return Cv1kOfficial::Sh3Reset(); return ::Sh3Reset(); }
inline INT32 Sh3Run(INT32 cycles) { if (Official()) return Cv1kOfficial::Sh3Run(cycles); return ::Sh3Run(cycles); }
inline void Sh3SetIRQLine(INT32 line, INT32 state) { if (Official()) return Cv1kOfficial::Sh3SetIRQLine(line, state); return ::Sh3SetIRQLine(line, state); }
inline INT32 Sh3MapMemory(UINT8* pMemory, UINT32 nStart, UINT32 nEnd, INT32 nType) { if (Official()) return Cv1kOfficial::Sh3MapMemory(pMemory, nStart, nEnd, nType); return ::Sh3MapMemory(pMemory, nStart, nEnd, nType); }
inline INT32 Sh3MapReadLongHandler(uintptr_t nHandler, UINT32 nStart, UINT32 nEnd) { if (Official()) return Cv1kOfficial::Sh3MapHandler(nHandler,nStart,nEnd,MAP_READ); return ::Sh3MapReadLongHandler(nHandler, nStart, nEnd); }
inline void Sh3SetCv1kNative(INT32 enable) { if (!Official()) ::Sh3SetCv1kNative(enable); }
inline void Sh3SetCv1kTrackedIO() { if (!Official()) ::Sh3SetCv1kTrackedIO(); }
inline void Sh3SetCv1kCacheRAM(UINT8 *ram,UINT32 size) { if (!Official()) ::Sh3SetCv1kCacheRAM(ram, size); }
inline void Sh3SetCv1kReadyRead(const INT32 *busy,pSh3ReadLongHandler handler) { if (!Official()) ::Sh3SetCv1kReadyRead(busy, handler); }
inline void Sh3SetCv1kInternalIO(pSh3WriteLongHandler noOpJ) { if (!Official()) ::Sh3SetCv1kInternalIO(noOpJ); }
inline void Sh3SetCv1kFastMemory(UINT8 *ram,UINT32 ramSize,UINT8 *rom) { if (!Official()) ::Sh3SetCv1kFastMemory(ram, ramSize, rom); }
inline void Sh3Cv1kOpStatsFrame() { if (!Official()) ::Sh3Cv1kOpStatsFrame(); }
inline void Sh3Cv1kV2Report() { if (!Official()) ::Sh3Cv1kV2Report(); }
inline void Sh3Cv1kFrameFence(bool on) { if (!Official()) ::Sh3Cv1kFrameFence(on); }
inline void Sh3SetCv1kIdleRead(UINT8 *ram, UINT32 addr, UINT32 pc,
	const INT32 *burn, pSh3ReadLongHandler handler) { if (!Official()) ::Sh3SetCv1kIdleRead(ram, addr, pc, burn, handler); }
inline void Sh3Cv1kNativeStats(UINT64 *instructions, UINT64 *spans, UINT64 *built) { if (!Official()) return ::Sh3Cv1kNativeStats(instructions, spans, built); if (instructions) *instructions=0; if (spans) *spans=0; if (built) *built=0;  }
inline void Sh3Cv1kCacheStats(UINT64 *misses, UINT64 *rejected, UINT64 *full) { if (!Official()) return ::Sh3Cv1kCacheStats(misses, rejected, full); if (misses) *misses=0; if (rejected) *rejected=0; if (full) *full=0;  }
inline void Sh3Cv1kLoopStats(UINT64 *attempts, UINT64 *hits, UINT64 *instructions) { if (!Official()) return ::Sh3Cv1kLoopStats(attempts, hits, instructions); if (attempts) *attempts=0; if (hits) *hits=0; if (instructions) *instructions=0;  }
inline void Sh3Cv1kInterpLoopStats(UINT64 *blocks,UINT64 *laps,UINT64 *ops,UINT64 *kinds) { if (!Official()) return ::Sh3Cv1kInterpLoopStats(blocks, laps, ops, kinds); if (blocks) *blocks=0; if (laps) *laps=0; if (ops) *ops=0; if (kinds) memset(kinds,0,3*sizeof(UINT64)); }
inline void Sh3Cv1kDmaPerfEnable(bool enabled) { if (!Official()) ::Sh3Cv1kDmaPerfEnable(enabled); }
inline void Sh3Cv1kDmaPerfReset() { if (!Official()) ::Sh3Cv1kDmaPerfReset(); }
inline void Sh3Cv1kDmaPerfGet(Sh3Cv1kDmaPerfStats *stats) { if (!Official()) return ::Sh3Cv1kDmaPerfGet(stats); if (stats) *stats={}; }
inline void Sh3SetCv1kPollRead(pSh3ReadLongHandler handler,pSh3Cv1kPollPeek peek) { if (!Official()) ::Sh3SetCv1kPollRead(handler, peek); }
inline void Sh3Cv1kGetPollStats(Sh3Cv1kPollStats *stats) { if (!Official()) return ::Sh3Cv1kGetPollStats(stats); if (stats) *stats={}; }
inline void Sh3Cv1kGetDataStats(Sh3Cv1kDataStats *stats) { if (!Official()) return ::Sh3Cv1kGetDataStats(stats); if (stats) *stats={}; }
inline void Sh3Cv1kGetDataFullStats(Sh3Cv1kDataFullStats *stats) { if (!Official()) return ::Sh3Cv1kGetDataFullStats(stats); if (stats) *stats={}; }
inline unsigned Sh3Cv1kPeekCode(UINT32 pc,UINT16 *ops,unsigned count) { return Official() ? 0 : ::Sh3Cv1kPeekCode(pc, ops, count); }
inline INT32 Sh3SetReadPortHandler(pSh3ReadLongHandler pHandler) { if (Official()) return Cv1kOfficial::Sh3SetReadPortHandler(pHandler); return ::Sh3SetReadPortHandler(pHandler); }
inline INT32 Sh3SetWritePortHandler(pSh3WriteLongHandler pHandler) { if (Official()) return Cv1kOfficial::Sh3SetWritePortHandler(pHandler); return ::Sh3SetWritePortHandler(pHandler); }
inline INT32 Sh3SetReadByteHandler(INT32 i, pSh3ReadByteHandler pHandler) { if (Official()) return Cv1kOfficial::Sh3SetReadByteHandler(i, pHandler); return ::Sh3SetReadByteHandler(i, pHandler); }
inline INT32 Sh3SetWriteByteHandler(INT32 i, pSh3WriteByteHandler pHandler) { if (Official()) return Cv1kOfficial::Sh3SetWriteByteHandler(i, pHandler); return ::Sh3SetWriteByteHandler(i, pHandler); }
inline INT32 Sh3SetReadWordHandler(INT32 i, pSh3ReadWordHandler pHandler) { if (Official()) return Cv1kOfficial::Sh3SetReadWordHandler(i, pHandler); return ::Sh3SetReadWordHandler(i, pHandler); }
inline INT32 Sh3SetWriteWordHandler(INT32 i, pSh3WriteWordHandler pHandler) { if (Official()) return Cv1kOfficial::Sh3SetWriteWordHandler(i, pHandler); return ::Sh3SetWriteWordHandler(i, pHandler); }
inline INT32 Sh3SetReadLongHandler(INT32 i, pSh3ReadLongHandler pHandler) { if (Official()) return Cv1kOfficial::Sh3SetReadLongHandler(i, pHandler); return ::Sh3SetReadLongHandler(i, pHandler); }
inline INT32 Sh3SetWriteLongHandler(INT32 i, pSh3WriteLongHandler pHandler) { if (Official()) return Cv1kOfficial::Sh3SetWriteLongHandler(i, pHandler); return ::Sh3SetWriteLongHandler(i, pHandler); }
inline UINT32 Sh3GetPC(INT32 n) { if (Official()) return Cv1kOfficial::Sh3GetPC(n); return ::Sh3GetPC(n); }
inline INT32 Sh3TotalCycles() { if (Official()) return Cv1kOfficial::Sh3TotalCycles(); return ::Sh3TotalCycles(); }
inline void Sh3NewFrame() { if (Official()) return Cv1kOfficial::Sh3NewFrame(); return ::Sh3NewFrame(); }
inline void Sh3BurnCycles(INT32 cycles) { if (Official()) return Cv1kOfficial::Sh3BurnCycles(cycles); return ::Sh3BurnCycles(cycles); }
inline INT32 Sh3Scan(INT32 nAction) { if (Official()) return Cv1kOfficial::Sh3Scan(nAction); return ::Sh3Scan(nAction); }
inline void Sh3SetCacheTiming() { if (Official()) Cv1kOfficial::Sh3SetCacheTiming(TimingEnabled()); }
inline void DeviceAccess(UINT32 a, INT32 write) { if (TimingEnabled()) Cv1kOfficial::Sh3UpdateAccessCycles(0xa0000000 | a,write); }
inline void BusStall(INT32 cycles) { if (TimingEnabled()) Cv1kOfficial::Sh3BusStall(cycles); }
} // namespace Cv1kCpu
