// V4A: prepare a packed raster pipeline once per clipped draw, not
// once per scanline or vector. Exact RGB555 and ordered VRAM semantics.
#ifndef FBNEO_EPIC12_PACKED_V4_H
#define FBNEO_EPIC12_PACKED_V4_H
#include "epic12_packed.h"
namespace Epic12V4 {
static bool enabled=true;
#if EPIC12_NEON
struct Prepared;
using Kernel=void(*)(uint16_t *,const uint16_t *,size_t,const Prepared &);
struct Prepared {
	Kernel run;
	unsigned sm,dm,sa,da,tr,tg,tb;
	bool tint,blend;
	// The original reciprocal is exact for all clamped products
	// needed by RGB555. Constant alpha can fold the multiply into
	// the reciprocal: floor(x*a*1058/32768). a=31 is identity.
	int16x8_t saMul,daMul;
	uint16x8_t trMul,tgMul,tbMul;
};
inline uint16x8_t Mask(uint16x8_t p){
	return vreinterpretq_u16_s16(vshrq_n_s16(vreinterpretq_s16_u16(p),15));
}
inline bool VectorSafe(uint16_t *dst,const uint16_t *src,size_t n,bool flip,size_t lanes){
	const uintptr_t d=(uintptr_t)dst,s=(uintptr_t)(flip?src-(n-1):src);
	const size_t bytes=n*2;
	const bool overlap=d>s?d-s<bytes:s-d<bytes;
	return !overlap||(!flip&&(d<=s||d-s>=lanes*2));
}
template<bool Flip> inline uint16x8_t Load(const uint16_t *s,size_t i){
	uint16x8_t p=vld1q_u16(Flip?s-i-7:s+i);
	return Flip?Epic12Packed::Reverse(p):p;
}
template<bool Flip,bool Trans>
static void Copy(uint16_t *dst,const uint16_t *src,size_t n,const Prepared &p){
	if(!n)return;
	if(!Trans&&!Flip){
		// For forward overlapping writes ahead of reads the old
		// scalar repetition is observable, so do not use memmove.
		const uintptr_t d=(uintptr_t)dst,s=(uintptr_t)src;
		if(d<=s||d-s>=n*2){if(d!=s)memmove(dst,src,n*2);return;}
	}
	size_t i=0;
	if(VectorSafe(dst,src,n,Flip,32)){
		for(;i+32<=n;i+=32){
			const auto a=Load<Flip>(src,i),b=Load<Flip>(src,i+8);
			const auto c=Load<Flip>(src,i+16),d=Load<Flip>(src,i+24);
			if(Trans){
				// One reduction for an entire all-transparent chunk,
				// and one for all-opaque. Avoid two per eight pixels.
				const auto any=vorrq_u16(vorrq_u16(a,b),vorrq_u16(c,d));
				if(vmaxvq_u16(any)<0x8000)continue;
				const auto all=vandq_u16(vandq_u16(a,b),vandq_u16(c,d));
				if(vminvq_u16(all)<0x8000){
					vst1q_u16(dst+i,vbslq_u16(Mask(a),a,vld1q_u16(dst+i)));
					vst1q_u16(dst+i+8,vbslq_u16(Mask(b),b,vld1q_u16(dst+i+8)));
					vst1q_u16(dst+i+16,vbslq_u16(Mask(c),c,vld1q_u16(dst+i+16)));
					vst1q_u16(dst+i+24,vbslq_u16(Mask(d),d,vld1q_u16(dst+i+24)));
					continue;
				}
			}
			vst1q_u16(dst+i,a);vst1q_u16(dst+i+8,b);
			vst1q_u16(dst+i+16,c);vst1q_u16(dst+i+24,d);
		}
	}
	if(i<n){
		// Use the existing overlap-checked 8-pixel/tail path.
		Epic12Packed::RowKernel<Flip,Trans,0,0,0,0>(
			dst+i,Flip?src-i:src+i,n-i,0,0,0,0,p.tr,p.tg,p.tb,false,false,true);
	}
}
inline uint16x8_t ConstMul(uint16x8_t x,int16x8_t coeff){
	return vreinterpretq_u16_s16(vqdmulhq_s16(vreinterpretq_s16_u16(x),coeff));
}
inline uint16x8_t TintMul(uint16x8_t x,uint16x8_t coeff){
	return Epic12Packed::Min31(Epic12Packed::MulV(x,coeff));
}
template<unsigned M,bool Source>
inline uint16x8_t Term(uint16x8_t a,uint16x8_t b,int16x8_t coeff){
	switch(M){
	case 0:return ConstMul(a,coeff);
	case 1:return Epic12Packed::MulV(a,Source?a:b);
	case 2:return Epic12Packed::MulV(a,Source?b:a);
	case 5:return Epic12Packed::MulV(a,Epic12Packed::Inv(Source?a:b));
	case 6:return Epic12Packed::MulV(a,Epic12Packed::Inv(Source?b:a));
	default:return a;
	}
}
template<bool Flip,bool Trans,unsigned SM,unsigned DM,bool Blend>
static void Color(uint16_t *dst,const uint16_t *src,size_t n,const Prepared &p){
	if(!n)return;
	size_t i=0;
	if(VectorSafe(dst,src,n,Flip,8)){
		const auto flag=vdupq_n_u16(0x8000),m=vdupq_n_u16(31);
		for(;i+8<=n;i+=8){
			const auto pen=Load<Flip>(src,i);
			if(Trans&&vmaxvq_u16(pen)<0x8000)continue;
			auto sr=vandq_u16(vshrq_n_u16(pen,10),m);
			auto sg=vandq_u16(vshrq_n_u16(pen,5),m);
			auto sb=vandq_u16(pen,m);
			if(p.tint){
				sr=TintMul(sr,p.trMul);sg=TintMul(sg,p.tgMul);sb=TintMul(sb,p.tbMul);
			}
			uint16x8_t old=vdupq_n_u16(0);
			if(Blend||Trans)old=vld1q_u16(dst+i);
			if(Blend){
				const auto dr=vandq_u16(vshrq_n_u16(old,10),m);
				const auto dg=vandq_u16(vshrq_n_u16(old,5),m);
				const auto db=vandq_u16(old,m);
				const auto r=Term<SM,true>(sr,dr,p.saMul);
				// Preserve the original red-base behavior for DM=2.
				const auto g=DM==2?r:Term<SM,true>(sg,dg,p.saMul);
				const auto b=DM==2?r:Term<SM,true>(sb,db,p.saMul);
				sr=Epic12Packed::Min31(vaddq_u16(r,Term<DM,false>(dr,sr,p.daMul)));
				sg=Epic12Packed::Min31(vaddq_u16(g,Term<DM,false>(dg,sg,p.daMul)));
				sb=Epic12Packed::Min31(vaddq_u16(b,Term<DM,false>(db,sb,p.daMul)));
			}
			auto result=vorrq_u16(vandq_u16(pen,flag),vorrq_u16(vshlq_n_u16(sr,10),vorrq_u16(vshlq_n_u16(sg,5),sb)));
			if(Trans)result=vbslq_u16(Mask(pen),result,old);
			vst1q_u16(dst+i,result);
		}
	}
	// Exact scalar reference for short/overlapping rows.
	for(;i<n;i++){
		const uint16_t pen=Flip?src[-(ptrdiff_t)i]:src[i];
		if(!Trans||(pen&0x8000))dst[i]=Epic12Packed::Pixel(pen,dst[i],p.sm,p.dm,p.sa,p.da,p.tr,p.tg,p.tb,p.tint,p.blend);
	}
}
template<bool Flip,bool Trans>
static void Tint(uint16_t *dst,const uint16_t *src,size_t n,const Prepared &p){
	Color<Flip,Trans,3,3,false>(dst,src,n,p);
}
inline unsigned Canonical(unsigned mode,unsigned &alpha){
	if(mode==4){alpha=31-alpha;mode=0;}
	if(mode==7||(mode==0&&alpha==31))mode=3;
	return mode;
}
template<bool Flip,bool Trans,unsigned SM>
inline Kernel Dest(unsigned mode){
	switch(mode){
	case 0:return Color<Flip,Trans,SM,0,true>;
	case 1:return Color<Flip,Trans,SM,1,true>;
	case 2:return Color<Flip,Trans,SM,2,true>;
	case 5:return Color<Flip,Trans,SM,5,true>;
	case 6:return Color<Flip,Trans,SM,6,true>;
	default:return Color<Flip,Trans,SM,3,true>;
	}
}
inline bool IdentityTint(unsigned tr,unsigned tg,unsigned tb){
	return (tr==31||tr==32)&&(tg==31||tg==32)&&(tb==31||tb==32);
}
// Admit only the classes that won on physical RK3566. Keep small
// sprites, genuine tint and reversed rows on the historical path.
// This also avoids a new preparation cost for simple opaque memmove.
template<bool Flip,bool Trans>
inline bool UsePrepared(size_t width,size_t height,unsigned tr,unsigned tg,unsigned tb,bool tint,bool blend){
	return !Flip && width>=32 && height>=2 &&
		(!tint||IdentityTint(tr,tg,tb)) && (blend||Trans);
}
template<bool Flip,bool Trans>
__attribute__((noinline)) inline Prepared Prepare(unsigned sm,unsigned dm,unsigned sa,unsigned da,
	unsigned tr,unsigned tg,unsigned tb,bool tint,bool blend){
	// factor 31 and 32 are exactly identity for clamped 5-bit values.
	tint=tint&&!IdentityTint(tr,tg,tb);
	sm=Canonical(sm,sa);dm=Canonical(dm,da);
	Prepared p={};
	p.sm=sm;p.dm=dm;p.sa=sa;p.da=da;p.tr=tr;p.tg=tg;p.tb=tb;
	p.tint=tint;p.blend=blend;
	// A normalized identity copy is the only exact blend->copy
	// rewrite. Preserve all nontrivial source/destination terms.
	if(blend&&sm==3&&dm==0&&da==0)p.blend=false;
	if(!p.blend){p.run=tint?Tint<Flip,Trans>:Copy<Flip,Trans>; }
	else{
		// All canonical source/destination combinations are
		// specialized outside the row loop. No per-vector mode switch.
		switch(sm){
		case 0:p.run=Dest<Flip,Trans,0>(dm);break;
		case 1:p.run=Dest<Flip,Trans,1>(dm);break;
		case 2:p.run=Dest<Flip,Trans,2>(dm);break;
		case 5:p.run=Dest<Flip,Trans,5>(dm);break;
		case 6:p.run=Dest<Flip,Trans,6>(dm);break;
		default:p.run=Dest<Flip,Trans,3>(dm);break;
		}
	}
	// Alpha 31 was canonicalized to identity, never a signed
	// overflowing coefficient. Other modes ignore these vectors.
	p.saMul=vdupq_n_s16(sa<31?sa*1058:0);p.daMul=vdupq_n_s16(da<31?da*1058:0);
	p.trMul=vdupq_n_u16(tr);p.tgMul=vdupq_n_u16(tg);p.tbMul=vdupq_n_u16(tb);
	return p;
}
#endif
}
#endif
