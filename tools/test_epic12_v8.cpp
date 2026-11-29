// Production EPIC12 packed renderer, padded layout, and state tests.
#define main PreviousBlendMain
#include "test_epic12_blend.cpp"
#undef main
#include <algorithm>
static bool TableTest(){
	Epic12V8::Init();
	for(unsigned t=0;t<64;t++)for(unsigned a=0;a<32;a++)for(unsigned x=0;x<32;x++){
		const unsigned tinted=std::min(31u,x*t/31);
		if(Epic12V8::terms[t][a][x]!=tinted*a/31)return false;
	}
	puts("V8 fused tables: all 65536 exact 5-bit tint/alpha entries PASS");
	return true;
}
template<bool Flip,bool Trans>
static bool Rows(){
	unsigned cases=0;
	for(unsigned c=0;c<24000;c++){
		UINT16 ref[512],old[512],now[512];
		for(unsigned j=0;j<512;j++){
			UINT16 v=Random();
			if(c%4==1)v&=0x7fff;
			if(c%4==2)v|=0x8000;
			ref[j]=v;
		}
		memcpy(old,ref,sizeof(ref));memcpy(now,ref,sizeof(ref));
		unsigned n=Random()%193,s=Random()%(513-n),d=Random()%(513-n);
		if(c%3==0)d=s;
		if(c%3==1&&s+1+n<=512)d=s+1;
		static const unsigned modes[]={0,3,4,7};
		const unsigned sm=modes[(c>>3)&3],dm=modes[(c>>5)&3];
		const unsigned sa=Random()%32,da=Random()%32,
			tr=Random()%64,tg=Random()%64,tb=Random()%64;
		const bool tint=c&2,blend=c&1;
		const unsigned origin=s+(Flip&&n?n-1:0);
		for(unsigned i=0;i<n;i++){
			const UINT16 pen=ref[s+(Flip?n-1-i:i)];
			if(!Trans||(pen&0x8000))ref[d+i]=(tint||blend)?
				Epic12Packed::Pixel(pen,ref[d+i],sm,dm,sa,da,tr,tg,tb,tint,blend):pen;
		}
		Epic12Packed::Row<Flip,Trans>(old+d,old+origin,n,sm,dm,sa,da,tr,tg,tb,tint,blend,true);
		const auto plan=Epic12V8::Prepare(sm,dm,sa,da,tr,tg,tb,tint,blend);
		Epic12V8::Row<Flip,Trans>(now+d,now+origin,n,plan);
		if(memcmp(ref,old,sizeof(ref))||memcmp(ref,now,sizeof(ref))){
			fprintf(stderr,"V8 row mismatch flip=%u trans=%u c=%u n=%u s=%u d=%u sm=%u dm=%u alpha=%u/%u tint=%u %u/%u/%u blend=%u\n",Flip,Trans,c,n,s,d,sm,dm,sa,da,tint,tr,tg,tb,blend);return false;
		}
		cases++;
	}
	printf("V8 fused rows: %u cases flip=%u trans=%u exact scalar/old/new, alias/tails PASS\n",cases,Flip,Trans);
	return true;
}
static void ToPadded(std::vector<UINT16> &dst,const std::vector<UINT16> &src){
	for(size_t i=0;i<src.size();i+=8192){
		const size_t n=MIN(8192u,src.size()-i);
		memcpy(dst.data()+(i>>13)*0x2020,src.data()+i,n*2);
	}
}
static bool SamePadded(const std::vector<UINT16> &flat,const std::vector<UINT16> &pad){
	for(size_t i=0;i<flat.size();i+=8192){
		const size_t n=MIN(8192u,flat.size()-i);
		if(memcmp(flat.data()+i,pad.data()+(i>>13)*0x2020,n*2))return false;
	}
	return true;
}
static bool RasterMatrix(){
	const unsigned h=6,n=8192*h;
	std::vector<UINT16> base(n),flat(n),color(n),pad(0x2020*h),both(0x2020*h);
	epic12_device_blitfunction *funcs[]={
		epic12_device_f0_ti0_tr0_blit_funcs,epic12_device_f0_ti0_tr1_blit_funcs,
		epic12_device_f0_ti1_tr0_blit_funcs,epic12_device_f0_ti1_tr1_blit_funcs,
		epic12_device_f1_ti0_tr0_blit_funcs,epic12_device_f1_ti0_tr1_blit_funcs,
		epic12_device_f1_ti1_tr0_blit_funcs,epic12_device_f1_ti1_tr1_blit_funcs};
	rectangle clip(0,8191,0,h-1);
	unsigned cases=0;
	m_gfx_size=n;m_bitmaps=nullptr;epic12_blend_neon=true;
	Epic12Packed::specialized=true;Epic12V4::enabled=false;
	for(unsigned g=0;g<8;g++)for(unsigned mode=0;mode<64;mode++)for(unsigned c=0;c<4;c++){
		for(auto &v:base)v=Random();
		flat=base;color=base;ToPadded(pad,base);ToPadded(both,base);
		const int sx=128+(c%2)*32,dx=c==0?512:c==1?sx+1:c==2?sx:sx-9,
			sy=1,dy=c==0?3:1,w=c==0?64:c==1?31:c==2?17:9;
		const clr_t tint={uint8_t(Random()%64),uint8_t(Random()%64),uint8_t(Random()%64),0};
		const UINT8 sa=Random()%32,da=Random()%32;
		UINT64 delay[4]={};
		for(unsigned k=0;k<4;k++){
			m_packedPitch=k&2?0x2020:0x2000;
			Epic12V8::enabled=k&1;
			m_bitmaps16=k==0?flat.data():k==1?color.data():k==2?pad.data():both.data();
			funcs[g][mode](&clip,nullptr,sx,sy,dx,dy,w,2,c==2,sa,da,&tint,&delay[k]);
		}
		if(flat!=color||!SamePadded(flat,pad)||!SamePadded(flat,both)||
			delay[0]!=delay[1]||delay[0]!=delay[2]||delay[0]!=delay[3]){
			fprintf(stderr,"V8 generated raster mismatch g=%u mode=%u c=%u\n",g,mode,c);return false;
		}
		cases++;
	}
	m_bitmaps16=nullptr;m_packedPitch=8192;Epic12V8::enabled=false;
	printf("V8 actual rasterizer: %u cases across all 512 blend variants, four independent color/layout modes PASS\n",cases);
	return true;
}
static bool LayoutLists(){
	const unsigned rows=128,n=rows*8192;
	std::vector<UINT16> base(n),flat(n),pad(rows*0x2020),commands(1<<17);
	for(auto &v:base)v=Random();
	m_gfx_size=n;m_main_ramsize=commands.size()*2;m_main_rammask=m_main_ramsize-1;
	m_ram16_copy=commands.data();m_gfx_addr_shadowcopy=0;
	m_gfx_clip_x_shadowcopy=0;m_gfx_clip_y_shadowcopy=32;m_clip_margin_shadowcopy=32;
	unsigned at=0;
	auto put=[&](UINT16 v){commands[at++]=v;};
	auto draw=[&](unsigned mode,int sx,int sy,int dx,int dy,int w,int h){
		put(0x1000|mode);put(0x8878);put(sx);put(sy);put(dx);put(dy);put(w-1);put(h-1);put(0x78);put(0x9480);
	};
	auto upload=[&](unsigned x,unsigned y,unsigned w,unsigned h){
		put(0x2000);put(0);put(0x9999);put(0x9999);put(x);put(y);put(w-1);put(h-1);
		for(unsigned j=0;j<w*h;j++)put(Random());
	};
	// Original flat VRAM spill from a right-edge upload and clipped
	// negative destination X at y>0. All addresses are in allocation.
	upload(8190,2,7,3);
	put(0xc000);put(1);
	draw(0x300,64,10,-12,20,32,12);
	draw(0xb44,80,12,-9,34,24,9);
	draw(0x700,256,30,4,34,40,12);
	put(0xc000);put(0);
	draw(0x300,8190,5,32,12,8,4); // existing source-wrap rejection
	draw(0x300,120,4,8190,30,9,3); // clipping at right edge
	draw(0x100,64,16,65,16,128,12); // forward overlap
	draw(0x900,64,16,65,16,128,12); // reversed overlap
	put(0);
	flat=base;ToPadded(pad,base);
	m_bitmaps16=flat.data();m_bitmaps=nullptr;m_packedPitch=8192;
	Epic12V8::enabled=false;epic12_device_blit_delay=0;gfx_exec();
	const UINT64 delay=epic12_device_blit_delay;
	m_bitmaps16=pad.data();m_packedPitch=0x2020;Epic12V8::enabled=true;
	epic12_device_blit_delay=0;gfx_exec();
	if(delay!=epic12_device_blit_delay||!SamePadded(flat,pad)){puts("V8 padded serial list mismatch");return false;}
	// All padding words must be untouched.
	for(unsigned y=0;y<rows;y++)for(unsigned x=8192;x<0x2020;x++)
		if(pad[y*0x2020+x]!=0){puts("V8 padding overwritten");return false;}
#if THREADY == THREADY_PTHREAD
	// Full tile scheduling with both worker threads, same logical
	// dependencies in the padded layout.
	at=0;put(0xc000);put(0);
	for(unsigned k=0;k<24;k++)draw(0x300,1024+(k&1)*1024,0,64+(k&1)*512,16,320,96);
	put(0);
	flat=base;ToPadded(pad,base);
	m_bitmaps16=flat.data();m_packedPitch=8192;Epic12V8::enabled=false;
	epic12_device_blit_delay=0;gfx_exec();
	const UINT64 expected=epic12_device_blit_delay;
	blitHelper.init(gfx_helper_cb);
	if(!blitHelper.is_threaded())return false;
	m_bitmaps16=pad.data();m_packedPitch=0x2020;Epic12V8::enabled=true;epic12_device_blit_delay=0;
	const bool ok=gfx_exec_tiles();blitHelper.exit();
	if(!ok||expected!=epic12_device_blit_delay||!SamePadded(flat,pad)){puts("V8 padded parallel list mismatch");return false;}
#endif
	// State is always logical expanded words, with no host gaps.
	stateStream.clear();stateLoading=false;
	epic12_scan_vram(ACB_READ);
	if(stateStream.size()!=size_t(n)*4)return false;
	for(unsigned i=0;i<n;i++){
		UINT32 v;memcpy(&v,stateStream.data()+i*4,4);
		if(v!=Epic12Fast::Expand(flat[i]))return false;
	}
	std::vector<UINT16> restored(rows*0x2020);
	m_bitmaps16=restored.data();statePos=0;stateLoading=true;
	epic12_scan_vram(ACB_WRITE);stateLoading=false;
	if(statePos!=size_t(n)*4||!SamePadded(flat,restored))return false;
	m_bitmaps16=nullptr;m_packedPitch=8192;Epic12V8::enabled=false;
	puts("V8 padded VRAM: ordered uploads/flat row spills, wrap/clip/flip/self-overlap, dual-worker list and state restore PASS");
	return true;
}
int main(){
	setvbuf(stdout,NULL,_IOLBF,0);Tables();
	if(!TableTest()||!Rows<false,false>()||!Rows<false,true>()||!Rows<true,false>()||!Rows<true,true>())return 1;
	if(!RasterMatrix()||!LayoutLists())return 2;
	puts("V8 production color and layout differential PASS");
	return 0;
}
