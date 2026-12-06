// Weighted row cost, adapted from the upstream EPIC12 difference-array
// planner (finalburnneo/FBNeo f3727295d97b1caef7b69c9d5bea5b4b874d39d3).
// Keep V13's 8-row bins and blend/tint weights, but update in O(1) per draw.
#ifndef FBNEO_EPIC12_BANDS_H
#define FBNEO_EPIC12_BANDS_H
#include <stdint.h>
namespace Epic12Bands {
static const unsigned Bins=512, RowsPerBin=8, Height=Bins*RowsPerBin, MaxBands=4;
struct Costs {
	int64_t delta[Bins+1]={};
	uint64_t total=0,pixels=0;
	void Add(unsigned y0,unsigned y1,unsigned width,unsigned weight) {
		const unsigned a=y0/RowsPerBin,b=y1/RowsPerBin;
		const int64_t row=int64_t(width)*weight;
		auto range=[&](unsigned l,unsigned r,int64_t cost) {
			delta[l]+=cost;delta[r+1]-=cost;
		};
		if(a==b)range(a,a,row*(y1-y0+1));
		else {
			range(a,a,row*(RowsPerBin-y0%RowsPerBin));
			if(a+1<b)range(a+1,b-1,row*RowsPerBin);
			range(b,b,row*(y1%RowsPerBin+1));
		}
		pixels+=uint64_t(width)*(y1-y0+1);
		total+=uint64_t(row)*(y1-y0+1);
	}
	// Preserve the original planner's overflow rejection.
	bool Expand(uint32_t (&work)[Bins]) const {
		int64_t sum=0;
		for(unsigned i=0;i<Bins;i++) {
			sum+=delta[i];
			if(sum<0 || uint64_t(sum)>UINT32_MAX)return false;
			work[i]=uint32_t(sum);
		}
		return true;
	}
};
struct Plan {
	unsigned count=0;
	int bound[MaxBands+1]={}; // half-open intervals, [0,4096)
};
// Only for lists already proven to have no source/destination collision.
// Quantile cuts, with a minimum load per band and sufficient overall work.
// Reject thin/skewed lists rather than dispatching idle workers.
inline bool Choose(const uint32_t (&work)[Bins],uint64_t total,uint64_t pixels,
	unsigned available,Plan &out) {
	out.count=0;
	if(available>MaxBands)available=MaxBands;
	for(unsigned bands=available;bands>=3;--bands) {
		// Worker submission and repeated command traversal must be amortized.
		if(pixels<uint64_t(bands)*180000 || !total)continue;
		uint64_t cum=0,last=0;
		unsigned next=1;
		Plan p;p.count=bands;p.bound[0]=0;p.bound[bands]=Height;
		bool ok=true;
		for(unsigned i=0;i<Bins-1 && next<bands;i++) {
			cum+=work[i];
			if(cum*bands<total*next)continue;
			// A single bin can hold several quantiles. Do not split it
			// or create empty bands; retain the established two-lane path.
			if((cum-last)*bands*2<total || (cum-last)*bands>total*2) {ok=false;break;}
			p.bound[next++]=(i+1)*RowsPerBin;
			last=cum;
		}
		const uint64_t tail=total-last;
		if(ok && next==bands && tail*bands*2>=total && tail*bands<=total*2) {
			out=p;return true;
		}
	}
	return false;
}
}
#endif
