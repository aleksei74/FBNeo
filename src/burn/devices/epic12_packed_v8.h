// V8: exact byte-domain fused color tables, 16 pixels per vector group.
#ifndef FBNEO_EPIC12_PACKED_V8_H
#define FBNEO_EPIC12_PACKED_V8_H
#include "epic12_packed_v4.h"
namespace Epic12V8 {
static bool enabled=false;
#if EPIC12_NEON
// Immutable once initialized, shared by both raster workers. A tint
// and fixed alpha are composed before rasterization: the intermediate
// clamp/truncation is essential, not a single approximating multiply.
alignas(16) static uint8_t terms[64][32][32];
static void Init(){
	for(unsigned tint=0;tint<64;tint++)
		for(unsigned alpha=0;alpha<32;alpha++)
			for(unsigned c=0;c<32;c++)
				terms[tint][alpha][c]=Epic12Packed::Mul(Epic12Packed::Mul(c,tint),alpha);
}
inline bool ConstantMode(unsigned mode){return mode==0||mode==4||mode==3||mode==7;}
inline unsigned Factor(unsigned mode,unsigned alpha){
	return mode==0?alpha:mode==4?31-alpha:31;
}
inline uint8x16x2_t Table(unsigned tint,unsigned alpha){
	uint8x16x2_t t;
	t.val[0]=vld1q_u8(terms[tint][alpha]);t.val[1]=vld1q_u8(terms[tint][alpha]+16);
	return t;
}
struct Plan {
	uint8x16x2_t r,g,b,d;
	unsigned sm,dm,sa,da,tr,tg,tb;
	bool tint,blend,readsDest,copy;
};
inline bool Eligible(unsigned sm,unsigned dm,bool tint,bool blend,bool trans,
		size_t width,size_t height){
	// An opaque ordinary copy already uses tuned libc memmove.
	// Cross/square modes retain the exact established renderer.
	return width>=8 && height>=2 && (tint||blend||trans) &&
		(!blend||(ConstantMode(sm)&&ConstantMode(dm)));
}
inline Plan Prepare(unsigned sm,unsigned dm,unsigned sa,unsigned da,
		unsigned tr,unsigned tg,unsigned tb,bool tint,bool blend){
	const unsigned s=blend?Factor(sm,sa):31,d=blend?Factor(dm,da):0;
	const unsigned r=tint?tr:32,g=tint?tg:32,b=tint?tb:32;
	Plan p={};
	p.r=Table(r,s);p.g=Table(g,s);p.b=Table(b,s);p.d=Table(32,d);
	p.sm=sm;p.dm=dm;p.sa=sa;p.da=da;p.tr=tr;p.tg=tg;p.tb=tb;
	p.tint=tint;p.blend=blend;p.readsDest=d!=0;
	p.copy=!p.readsDest&&s==31&&Epic12V4::IdentityTint(r,g,b);
	return p;
}
struct RGB {uint8x16_t r,g,b;};
inline RGB Unpack(uint16x8_t a,uint16x8_t b){
	const auto mask=vdupq_n_u16(31);
	return {
		vmovn_high_u16(vmovn_u16(vandq_u16(vshrq_n_u16(a,10),mask)),vandq_u16(vshrq_n_u16(b,10),mask)),
		vmovn_high_u16(vmovn_u16(vandq_u16(vshrq_n_u16(a,5),mask)),vandq_u16(vshrq_n_u16(b,5),mask)),
		vmovn_high_u16(vmovn_u16(vandq_u16(a,mask)),vandq_u16(b,mask))};
}
inline uint16x8_t PackLo(const RGB &c,uint16x8_t pen){
	const auto flag=vandq_u16(pen,vdupq_n_u16(0x8000));
	return vorrq_u16(flag,vorrq_u16(vshlq_n_u16(vmovl_u8(vget_low_u8(c.r)),10),vorrq_u16(vshll_n_u8(vget_low_u8(c.g),5),vmovl_u8(vget_low_u8(c.b)))));
}
inline uint16x8_t PackHi(const RGB &c,uint16x8_t pen){
	const auto flag=vandq_u16(pen,vdupq_n_u16(0x8000));
	return vorrq_u16(flag,vorrq_u16(vshlq_n_u16(vmovl_high_u8(c.r),10),vorrq_u16(vshll_high_n_u8(c.g,5),vmovl_high_u8(c.b))));
}
template<bool Flip,bool Trans>
__attribute__((noinline)) static void Row(uint16_t *dst,const uint16_t *src,size_t n,const Plan &p){
	if(!n)return;
	// Preserve the original forward read/write behavior for horizontal
	// self-overlap. Never batch two dependent eight-pixel groups.
	if(!Epic12V4::VectorSafe(dst,src,n,Flip,16)){
		Epic12Packed::Row<Flip,Trans>(dst,src,n,p.sm,p.dm,p.sa,p.da,p.tr,p.tg,p.tb,p.tint,p.blend,true);return;
	}
	size_t i=0;
	const auto zero=vdupq_n_u16(0);const auto max5=vdupq_n_u8(31);
	for(;i+8<=n;){
		const bool wide=i+16<=n;
		const auto a=Epic12V4::Load<Flip>(src,i);
		const auto b=wide?Epic12V4::Load<Flip>(src,i+8):zero;
		const auto any=vorrq_u16(a,b);
		if(Trans&&vmaxvq_u16(any)<0x8000){i+=wide?16:8;continue;}
		// In fixed-destination-zero modes, never fetch destination for
		// a fully opaque group. Transparent lanes still preserve old VRAM.
		const bool mixed=Trans&&(vminvq_u16(wide?vandq_u16(a,b):a)<0x8000);
		uint16x8_t oldA=zero,oldB=zero;
		if(p.readsDest||mixed){
			oldA=vld1q_u16(dst+i);
			if(wide)oldB=vld1q_u16(dst+i+8);
		}
		uint16x8_t outA=a,outB=b;
		if(!p.copy){
			auto c=Unpack(a,b);
			c.r=vqtbl2q_u8(p.r,c.r);c.g=vqtbl2q_u8(p.g,c.g);c.b=vqtbl2q_u8(p.b,c.b);
			if(p.readsDest){
				const auto d=Unpack(oldA,oldB);
				c.r=vminq_u8(vaddq_u8(c.r,vqtbl2q_u8(p.d,d.r)),max5);
				c.g=vminq_u8(vaddq_u8(c.g,vqtbl2q_u8(p.d,d.g)),max5);
				c.b=vminq_u8(vaddq_u8(c.b,vqtbl2q_u8(p.d,d.b)),max5);
			}
			outA=PackLo(c,a);if(wide)outB=PackHi(c,b);
		}
		if(mixed){outA=vbslq_u16(Epic12V4::Mask(a),outA,oldA);
			if(wide)outB=vbslq_u16(Epic12V4::Mask(b),outB,oldB);}
		vst1q_u16(dst+i,outA);
		if(wide)vst1q_u16(dst+i+8,outB);
		i+=wide?16:8;
	}
	// The final <8 pixels use the canonical scalar reference, with
	// the same original tint/alpha flags and byte-accurate overlap.
	for(;i<n;i++){
		const uint16_t pen=Flip?src[-(ptrdiff_t)i]:src[i];
		if(!Trans||(pen&0x8000))dst[i]=(p.tint||p.blend)?
			Epic12Packed::Pixel(pen,dst[i],p.sm,p.dm,p.sa,p.da,p.tr,p.tg,p.tb,p.tint,p.blend):pen;
	}
}
#endif
}
#endif
