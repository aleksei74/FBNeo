// Standalone packed renderer correctness and RK3566 microbenchmark.
// Real old/new packed kernels, no ROM or RetroArch needed.
#include "../src/burn/devices/epic12_packed_v4.h"
#if !EPIC12_NEON
#error AArch64 NEON required
#endif
#include <cstdio>
#include <cassert>
#include <vector>
#include <algorithm>
#include <chrono>
using namespace Epic12V4;
static uint32_t rng=0x3311a1u;
static uint32_t R(){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static void Coeff(){
	for(unsigned a=0;a<31;a++)for(unsigned x=0;x<32;x++){
		uint16_t y=vgetq_lane_u16(ConstMul(vdupq_n_u16(x),vdupq_n_s16(a*1058)),0);
		assert(y==x*a/31);
	}
	for(unsigned a=0;a<64;a++)for(unsigned x=0;x<32;x++){
		uint16_t y=vgetq_lane_u16(TintMul(vdupq_n_u16(x),vdupq_n_u16(a)),0);
		assert(y==std::min(31u,x*a/31));
	}
	puts("V4A constant-alpha reciprocal 992 pairs and tint 2048 pairs PASS");
}
template<bool Flip,bool Trans>
static void Alias(){
	unsigned cases=0;
	for(unsigned c=0;c<12000;c++){
		uint16_t old[384],now[384],ref[384];
		for(unsigned j=0;j<384;j++)old[j]=uint16_t(R());
		memcpy(now,old,sizeof(old));memcpy(ref,old,sizeof(old));
		const unsigned n=R()%161,s=R()%(385-n),d=R()%(385-n);
		const unsigned sm=R()%8,dm=R()%8,sa=R()%32,da=R()%32;
		const unsigned tr=R()%64,tg=R()%64,tb=R()%64;
		const bool tint=c&2,blend=c&1;
		const unsigned origin=s+(Flip&&n?n-1:0);
		for(unsigned i=0;i<n;i++){
			const uint16_t p=ref[s+(Flip?n-1-i:i)];
			if(!Trans||(p&0x8000))ref[d+i]=(tint||blend)?
				Epic12Packed::Pixel(p,ref[d+i],sm,dm,sa,da,tr,tg,tb,tint,blend):p;
		}
		Epic12Packed::Row<Flip,Trans>(old+d,old+origin,n,sm,dm,sa,da,tr,tg,tb,tint,blend,true);
		const auto plan=Prepare<Flip,Trans>(sm,dm,sa,da,tr,tg,tb,tint,blend);
		plan.run(now+d,now+origin,n,plan);
		assert(!memcmp(ref,old,sizeof(old))&&!memcmp(ref,now,sizeof(now)));
		cases++;
	}
	printf("V4A %u rows flip=%u trans=%u: exact old/new/reference, overlap/tails PASS\n",cases,Flip,Trans);
}
template<bool Trans>
static void Bench(const char *name,unsigned width,unsigned height,unsigned sm,unsigned dm,unsigned sa,unsigned da,
	unsigned tr,unsigned tg,unsigned tb,bool tint,bool blend,unsigned pattern){
	const unsigned pixels=width*height;
	std::vector<uint16_t> src(pixels),base(pixels),dst(pixels),expected(pixels);
	for(unsigned i=0;i<pixels;i++){
		uint16_t p=R()&0x7fff;
		bool show=pattern==0?(R()&1):pattern==1?(i/32%4!=0):pattern==2?(i/32%4==0):true;
		src[i]=p|(show?0x8000:0);base[i]=R();
	}
	double times[2][7]={};
	const unsigned repeats=std::max(32u,4800000u/pixels);
	// Model preparation once per sprite and the same row count on both paths.
	for(unsigned k=0;k<8;k++)for(unsigned j=0;j<2;j++){
		const unsigned mode=(k+j)&1;
		dst=base;
		auto begin=std::chrono::steady_clock::now();
		for(unsigned repeat=0;repeat<repeats;repeat++){
			if(mode&&UsePrepared<false,Trans>(width,height,tr,tg,tb,tint,blend)){
				const auto plan=Prepare<false,Trans>(sm,dm,sa,da,tr,tg,tb,tint,blend);
				for(unsigned y=0;y<height;y++)plan.run(dst.data()+y*width,src.data()+y*width,width,plan);
			}else{
				for(unsigned y=0;y<height;y++)Epic12Packed::Row<false,Trans>(dst.data()+y*width,src.data()+y*width,width,sm,dm,sa,da,tr,tg,tb,tint,blend,true);
			}
		}
		auto end=std::chrono::steady_clock::now();
		if(k)times[mode][k-1]=std::chrono::duration<double,std::milli>(end-begin).count();
		if(!k&&!mode)expected=dst;
		if(k||mode)assert(expected==dst);
	}
	for(auto &v:times)std::sort(v,v+7);
	printf("V4A bench %s %ux%u pixels %u: old %.3f new %.3f ms; reduction %.2f%% exact PASS\n",
		name,width,height,pixels*repeats,times[0][3],times[1][3],100*(1-times[1][3]/times[0][3]));
}
int main(int argc,char **argv){
	setvbuf(stdout,NULL,_IOLBF,0);
	assert((UsePrepared<false,true>(32,2,32,32,32,false,false)));
	assert((!UsePrepared<false,true>(16,16,32,32,32,false,false)));
	assert((!UsePrepared<false,false>(320,240,20,31,45,true,false)));
	assert((!UsePrepared<true,true>(64,48,32,32,32,false,true)));
	Coeff();Alias<false,false>();Alias<false,true>();Alias<true,false>();Alias<true,true>();
	if(argc<2)return 0;
	Bench<true>("copy-mixed",64,48,0,0,0,0,32,32,32,false,false,0);
	Bench<true>("copy-sparse",320,240,0,0,0,0,32,32,32,false,false,2);
	Bench<true>("copy-large",320,240,0,0,0,0,32,32,32,false,false,1);
	Bench<true>("copy-small",16,16,0,0,0,0,32,32,32,false,false,0);
	Bench<false>("tint",320,240,0,0,0,0,20,31,45,true,false,3);
	Bench<true>("tinted-alpha",64,48,0,0,16,15,20,31,45,true,true,0);
	Bench<true>("normal-alpha",64,48,0,0,16,15,32,32,32,false,true,0);
	Bench<true>("inverse-alpha",64,48,4,4,15,16,32,32,32,false,true,0);
	Bench<true>("cross-blend",64,48,2,5,16,15,32,32,32,false,true,0);
	Bench<true>("small-alpha",16,16,0,0,16,15,32,32,32,false,true,0);
}
