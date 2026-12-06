// Synthetic public-interface smoke test. No proprietary game data required.
#include "burnint.h"
#include "sh4_intf.h"
#include "cv1k_cpu.h"
#include "serflash.h"
#ifdef fprintf
#undef fprintf
#endif
static INT32 __cdecl NoScan(BurnArea *) { return 0; }
INT32 (__cdecl *BurnAcb)(BurnArea *) = NoScan;
void CpuCheatRegister(INT32, cpu_core_config *) {}
#ifndef bprintf
static INT32 __cdecl NoLog(INT32, TCHAR *, ...) { return 0; }
INT32 (__cdecl *bprintf)(INT32, TCHAR *, ...) = NoLog;
#endif
UINT8 *_BurnMalloc(INT32 size, char *, INT32) { return (UINT8*)calloc(1,size); }
void _BurnFree(void *ptr) { free(ptr); }
static void Check(bool v,const char *what) {
    if(!v) { fprintf(stderr,"FAIL: %s (backend %d)\n",what,(int)Cv1kCpu::backend); exit(1); }
}
static UINT16 rom[0x8000], ram[0x8000];
static INT32 fired;
static void Timer(int) { ++fired; }
static void Run(const char *mode) {
    setenv("FBNEO_CV1K_CPU",mode,1);
    Cv1kCpu::Select();
    memset(rom,0,sizeof(rom)); memset(ram,0,sizeof(ram));
    // mov.l @(3,pc),r1; mov #42,r0; mov.l r0,@r1; bra .; mov r0,r0
    rom[0]=0xd103; rom[1]=0xe02a; rom[2]=0x2102; rom[3]=0xaffe; rom[4]=0x6003;
    rom[8]=0x0c00; rom[9]=0x0000;
    Cv1kCpu::Sh3Init(0,102400000,0,0,0,0,0,1,0,1,0);
    Cv1kCpu::Sh3Open(0);
    Cv1kCpu::Sh3MapMemory((UINT8*)rom,0,0xffff,MAP_ROM);
    Cv1kCpu::Sh3MapMemory((UINT8*)ram,0xc000000,0xc00ffff,MAP_RAM);
    Cv1kCpu::Sh3SetCv1kNative(1);
    Cv1kCpu::Sh3SetTimerGranularity(2);
    Cv1kCpu::Sh3SetCacheTiming();
    Cv1kCpu::Sh3Reset();
    fired=0;
    Cv1kCpu::sh4_set_cave_blitter_delay_func(Timer);
    Cv1kCpu::sh4_set_cave_blitter_delay_timer(100);
    Cv1kCpu::Sh3NewFrame();
    const INT32 cycles=Cv1kCpu::Sh3Run(1000);
    Check(ram[0]==0 && ram[1]==42,"guest RAM write");
    Check(cycles>=1000 && Cv1kCpu::Sh3TotalCycles()==cycles,"cycle accounting");
    Check(fired==1,"active backend timer callback");
    Check(Cv1kCpu::Sh3Scan(ACB_DRIVER_DATA|ACB_READ)==0,"scan");
    Cv1kCpu::Sh3Close(); Cv1kCpu::Sh3Exit();
    fprintf(stderr,"%s: RAM=42, cycles=%d, timer=%d PASS\n",mode,cycles,fired);
}
static INT64 now;
static INT64 Clock() { return now; }
static void Flash() {
    UINT8 flash[2112*2];
    for(unsigned i=0;i<sizeof(flash);++i) flash[i]=UINT8(i);
    serflash_init(flash,sizeof(flash)); serflash_reset(); serflash_enab_write(1);
    now=100; serflash_set_read_timing(Clock,25);
    serflash_cmd_write(0); for(int i=0;i<3;i++) serflash_addr_write(0); serflash_cmd_write(0x30);
    Check(!serflash_ready_read(),"flash busy");
    now=124; Check(!serflash_ready_read(),"flash before deadline");
    now=125; Check(serflash_ready_read(),"flash ready at deadline");
    UINT8 data[4]={}; serflash_io_read_words(data,4);
#ifdef LSB_FIRST
    Check(data[0]==1 && data[1]==0 && data[2]==3 && data[3]==2,"bulk NAND endian");
#else
    Check(data[0]==0 && data[1]==1 && data[2]==2 && data[3]==3,"bulk NAND");
#endif
    serflash_set_read_timing(NULL,0); Check(serflash_ready_read(),"timing off");
    serflash_exit(); fprintf(stderr,"NAND timing + bulk read PASS\n");
}
int main(){Run("v13");Run("cached");Run("timing");Run("v13");Flash();}
