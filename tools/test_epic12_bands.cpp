#include "../src/burn/devices/epic12_bands.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
using namespace Epic12Bands;
static uint32_t rng=0xb1738269u;
static uint32_t Rand(){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static void Check(bool v,const char *what){if(!v){fprintf(stderr,"FAIL: %s\n",what);exit(1);}}
int main(){
	unsigned plans=0;
	for(unsigned c=0;c<4000;c++){
		Costs a;uint64_t ref[Bins]={},pixels=0,total=0;
		const unsigned n=1+Rand()%512;
		for(unsigned d=0;d<n;d++){
			unsigned y0=Rand()%Height,y1=std::min(Height-1,y0+Rand()%(c&1?64:Height));
			unsigned w=1+Rand()%8192,weight=1+Rand()%5;
			a.Add(y0,y1,w,weight);
			for(unsigned i=y0/8;i<=y1/8;i++){
				const unsigned px=w*(std::min(y1,i*8+7)-std::max(y0,i*8)+1);
				ref[i]+=uint64_t(px)*weight;
				pixels+=px;total+=uint64_t(px)*weight;
			}
		}
		uint32_t work[Bins];
		bool overflow=false;
		for(auto v:ref)overflow|=v>UINT32_MAX;
		Check(a.Expand(work)==!overflow,"old overflow semantics");
		Check(a.pixels==pixels && a.total==total,"exact total");
		if(overflow)continue;
		for(unsigned i=0;i<Bins;i++)Check(work[i]==ref[i],"old bin weights");
		for(unsigned b=3;b<=4;b++){
			Plan p;
			if(!Choose(work,total,pixels,b,p))continue;
			++plans;
			Check(p.count>=3 && p.count<=b && p.bound[0]==0 && p.bound[p.count]==Height,"band count and bounds");
			uint64_t sum=0;
			for(unsigned j=0;j<p.count;j++){
				Check(p.bound[j]<p.bound[j+1] && !(p.bound[j]%8),"ordered 8-row cut");
				uint64_t v=0;
				for(int i=p.bound[j]/8;i<p.bound[j+1]/8;i++)v+=work[i];
				Check(v*p.count*2>=total && v*p.count<=total*2,"bounded load");
				sum+=v;
			}
			Check(sum==total,"all work assigned");
		}
	}
	Costs wide;
	wide.Add(0,Height-1,8192,5);
	uint32_t work[Bins];Check(wide.Expand(work),"full VRAM");
	for(unsigned b=3;b<=4;b++){Plan p;Check(Choose(work,wide.total,wide.pixels,b,p)&&p.count==b,"uniform bands");}
	Costs thin;thin.Add(0,0,8192,5);
	for(unsigned i=0;i<100;i++)thin.Add(0,0,8192,5);
	Check(thin.Expand(work),"thin bin");
	Plan p;Check(!Choose(work,thin.total,thin.pixels,4,p),"no idle bands");
	Costs overflow;for(unsigned i=0;i<8192;i++)overflow.Add(0,7,8192,5);
	// 8192 * 8192 * 8 * 5 fits uint32; explicit over-limit synthetic case.
	for(unsigned i=0;i<8192;i++)overflow.Add(0,7,8192,5);
	Check(!overflow.Expand(work),"overflow rejected");
	printf("EPIC12 row difference array: 4000 random lists match old costs; %u multi-band plans conserve exact work PASS\n",plans);
}
