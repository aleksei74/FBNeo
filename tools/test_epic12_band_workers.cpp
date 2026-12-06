// Real-device parallel differential. Build with AArch64 libretro flags
// and function/data sections plus --gc-sections. No game ROMs required.
#include "../src/burn/devices/epic12.cpp"
#if !EPIC12_NEON || THREADY != THREADY_PTHREAD
#error Requires AArch64 NEON and pthreads
#endif
#ifdef fprintf
#undef fprintf
#endif
#include <vector>
static INT32 TestLog(INT32,TCHAR*,...){return 0;}
INT32 (__cdecl *bprintf)(INT32,TCHAR*,...)=TestLog;
namespace Cv1kCpu { Backend backend=V13; }
namespace Cv1kOfficial { void Sh3BusStall(INT32){} }
static void Check(bool v,const char *what){if(!v){fprintf(stderr,"FAIL: %s\n",what);exit(1);}}
static uint32_t seed=0xf3727295;
static uint32_t Rand(){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
static void Tables(){
	for(unsigned y=0;y<64;y++)for(unsigned x=0;x<32;x++){
		unsigned v=x*y/31;
		epic12_device_colrtable[x][y]=epic12_device_colrtable_rev[x^31][y]=v>31?31:v;
	}
	for(unsigned y=0;y<32;y++)for(unsigned x=0;x<32;x++)epic12_device_colrtable_add[x][y]=x+y>31?31:x+y;
}
int main(){
	Tables();
	Epic12V8::Init();
	Epic12Packed::specialized=true;Epic12V8::enabled=true;
	blitHelper.init(gfx_helper_cb);
	blitExtra[0].init(gfx_band2_cb);blitExtra[1].init(gfx_band3_cb);
	Check(blitHelper.is_threaded()&&blitExtra[0].is_threaded()&&blitExtra[1].is_threaded(),"worker creation");
	blitTilesEnabled=false;blitSegmentsEnabled=false;blitPreciseEnabled=true;
	epic12_set_perf_enabled(true);
	UINT16 commands[128]={};
	m_ram16_copy=commands;m_main_ramsize=sizeof(commands);m_main_rammask=sizeof(commands)-1;
	m_gfx_addr_shadowcopy=0;
	m_gfx_clip_x_shadowcopy=m_gfx_clip_y_shadowcopy=0;m_clip_margin_shadowcopy=0;
	const size_t pixels=0x2000*256;
	std::vector<UINT16> base(pixels),serial16(pixels),multi16(pixels);
	std::vector<UINT32> serial32(pixels),multi32(pixels);
	for(auto &p:base)p=Rand();
	unsigned checked=0;
	for(unsigned c=0;c<12;c++){
		unsigned n=0;
		auto put=[&](UINT16 x){commands[n++]=x;};
		put(0xc000);put(0); // full VRAM clip
		for(unsigned i=0;i<4;i++){
			put(0x1000|((i+c)&1?0x100:0)|((i+c)&2?0x200:0)|((i+c)&4?0x400:0)|((i+c)&8?0x800:0));
			put(0x9878);put(4096+(i&1)*1024);put(0);put(0);put(0);put(1023);put(255);
			put((c&1)?0x70:0x80);put((c&2)?0x9078:0x8080);
		}
		put(0);
		for(unsigned packed=0;packed<2;packed++){
			m_packedPitch=0x2000;
			if(packed){serial16=base;m_bitmaps16=serial16.data();m_bitmaps=nullptr;}
			else {for(size_t i=0;i<pixels;i++)serial32[i]=Epic12Fast::Expand(base[i]);m_bitmaps=serial32.data();m_bitmaps16=nullptr;}
			epic12_device_blit_delay=0;gfx_exec();
			const UINT64 delay=epic12_device_blit_delay;
			for(unsigned b=2;b<=4;b++){
				blitBandCount=b;
				if(packed){multi16=base;m_bitmaps16=multi16.data();}
				else {for(size_t i=0;i<pixels;i++)multi32[i]=Epic12Fast::Expand(base[i]);m_bitmaps=multi32.data();}
				Epic12Bands::Plan plan;int split=0;
				Check(gfx_split_plan(split,nullptr,nullptr,&plan),"split accepted");
				Check(plan.count==(b==2?0:b),"selected requested band count");
				epic12_device_blit_delay=0;
				Check(gfx_exec_parallel(),"parallel execution");
				Check(epic12_device_blit_delay==delay,"identical emulated delay");
				Check(packed?serial16==multi16:serial32==multi32,"identical VRAM");
				Check(blitBandPlan.count==0&&!blitHelper.ok_to_wait&&!blitExtra[0].ok_to_wait&&!blitExtra[1].ok_to_wait,"joined workers");
				checked++;
			}
		}
		// A cross-list source/write collision excludes all >2 band plans.
		const UINT16 saved=commands[4];commands[4]=0;
		Epic12Bands::Plan plan;int split=0;
		gfx_split_plan(split,nullptr,nullptr,&plan);
		Check(plan.count==0,"hazard rejects multi-band");
		commands[4]=saved;
	}
	Epic12PerfStats stats;epic12_get_perf_stats(&stats);
	Check(stats.weightedBand3==24&&stats.weightedBand4==24,"multi-band counters");
	blitHelper.exit();blitExtra[0].exit();blitExtra[1].exit();
	fprintf(stderr,"EPIC12 real renderer: %u serial vs 2/3/4-band packed/expanded cases, delay and hazard checks PASS\n",checked);
}
