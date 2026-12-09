// Isolated driver-side DASP bypass and DIP wiring tests.
// Compile with the libretro d_konamigx.cpp flags, replacing that source
// with this fixture, using -ffunction-sections -fdata-sections -Wl,--gc-sections.
// TMS execution is stubbed to count calls; this is not a DSP accuracy test.
#include "../src/burn/drv/konami/d_konamigx.cpp"
#ifdef fprintf
#undef fprintf
#endif
#include <cstdio>
#include <cstdlib>
#include <cstring>

INT32 nBurnFPS = 6000;
static unsigned sampleCalls, executeCalls;
tms57002_device::tms57002_device() {}
void tms57002_device::sample(const s32 *, s32 *out) {
	++sampleCalls;
	for (int i=0;i<4;i++) out[i]=100<<16;
}
void tms57002_device::execute_run(int) { ++executeCalls; }
static void Check(bool pass,const char *reason) {
	if (!pass) { fprintf(stderr,"FAIL: %s\n",reason); exit(1); }
}

typedef INT32 (*InputInfo)(BurnInputInfo*,UINT32);
typedef INT32 (*DipInfo)(BurnDIPInfo*,UINT32);
static void CheckDip(InputInfo input,DipInfo dip) {
	BurnDIPInfo d;
	Check(!dip(&d,0) && d.nFlags==0xf0,"DIP offset");
	const int offset=d.nInput;
	int count=0,defaults=0;
	for (UINT32 i=1;!dip(&d,i);++i) {
		if (d.nFlags==0xff && d.nInput==2) {
			Check(d.nSetting==1 && d.nMask==0xff,"default enabled");
			++defaults;
		}
		if (d.nFlags==0xfe && d.szText && !strcmp(d.szText,"DASP (TMS57002) Reverb")) {
			Check(d.nSetting==2,"two choices");
			for (UINT32 k=0;k<2;k++) {
				BurnInputInfo in;
				Check(!dip(&d,++i),"DASP option exists");
				Check(d.nInput==2 && d.nMask==1 && d.nSetting==1-k,"DASP DIP value");
				Check(!input(&in,offset+d.nInput) && in.nType==BIT_DIPSWITCH && in.pVal==DrvDips+2,"DASP input offset");
			}
			++count;
		}
	}
	Check(defaults==1 && count==1,"one DASP group per table");
}
int main() {
	CheckDip(KonamigxInputInfo,GokuparoDIPInfo);
	CheckDip(DragoonjInputInfo,DragoonjDIPInfo);
	CheckDip(Konamigx4pInputInfo,Konamigx4pDIPInfo);
	CheckDip(Konamigx4pInputInfo,Type3DIPInfo);
	CheckDip(Konamigx4pInputInfo,OpengolfDIPInfo);
	CheckDip(Ggreats2InputInfo,Ggreats2DIPInfo);
	CheckDip(KonamigxInputInfo,PuzldamaDIPInfo);
	CheckDip(KonamigxInputInfo,TokkaeDIPInfo);
	CheckDip(Le2InputInfo,Le2DIPInfo);
	CheckDip(Le2InputInfo,Le2uDIPInfo);
	CheckDip(Le2InputInfo,Le2jDIPInfo);
	CheckDip(RacinfrcInputInfo,RacinfrcDIPInfo);
	puts("12 actual GX DIP tables PASS");
	static tms57002_device dsp;
	static GxFx fx;
	static INT16 in[DASP_FIFO*4],out[DASP_FIFO*2],pcm[2][8192];
	dasp=&dsp; gxfx=&fx; dasp_in=in; dasp_out=out;
	dasp_chip[0]=pcm[0]; dasp_chip[1]=pcm[1];
	gx_fx_init();
	DrvDips[2]=1;DrvDips[1]=0x80;dasp_select_mode();
	Check(dasp_hle && !dasp_off,"HLE default");
	dasp_in_len=32;dasp_run(1,1);
	Check(dasp_pos==32 && fx.er_pos==32 && sampleCalls==0,"HLE only");
	DrvDips[1]=0;dasp_select_mode();dasp_held=0;
	Check(!dasp_hle && !dasp_off,"LLE");
	dasp_pos=0;dasp_in_len=16;dasp_run(1,1);
	Check(sampleCalls==16 && executeCalls==16,"LLE executes");
	dsp.sa=17;dsp.update_counter_head=1;dsp.update_counter_tail=0;dsp.update[0]=0x123456;
	dsp.sti|=tms57002_device::S_UPDATE;
	DrvDips[2]=0;dasp_select_mode();
	Check(dasp_hle && dasp_off && dsp.update_counter_tail==1 && dsp.cmem[17]==0x123456,"OFF drains host coefficients");
	Check(!(dsp.sti&tms57002_device::S_UPDATE),"host update completion");
	Check(!dasp_pos && !dasp_in_len && !fx.er_pos,"OFF clears wet tail");
	INT16 dry[8]={-32768,32767,111,-222,0,1,-1,20000},before[8];
	memcpy(before,dry,sizeof(dry));
	for (int f=0;f<120;f++) {
		dasp_in_len=8;dasp_pos=0; // simulate a FIFO restored from a save
		dasp_run(1,1);dasp_frame_end(dry,4);
		Check(!memcmp(dry,before,sizeof(dry)),"dry PCM unchanged");
		Check(!dasp_pos && !dasp_in_len && !fx.er_pos,"no wet computation");
	}
	Check(sampleCalls==16 && executeCalls==16,"zero DSP calls while off");
	DrvDips[1]=0x80;dasp_select_mode();Check(dasp_off && dasp_hle,"HLE selection while off");
	DrvDips[2]=1;dasp_select_mode();Check(!dasp_off && dasp_hle,"restore HLE");
	dasp_frame_end(dry,4);Check(dasp_in_len>0 && !dasp_pos,"resume FIFO");
	dasp_run(1,1);Check(fx.er_pos>0,"resume effects");
	DrvDips[1]=0;dasp_select_mode();Check(!dasp_hle,"restore LLE");
	puts("HLE/LLE/OFF transitions, coefficient drain and dry PCM PASS");
}
