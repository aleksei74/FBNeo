// V2 stage B-2: compact blocks, live literals, DT and terminal branches.
// Guest arithmetic encodings follow the existing audited SH3 emitter.
// No generated code calls C, executes devices, or links to another block.
// Leaf blocks use the normal C ABI; wide blocks use a shared trampoline.
#ifndef FBNEO_SH3_ARM64_V2_EMIT_H
#define FBNEO_SH3_ARM64_V2_EMIT_H
#if SH3_NATIVE_V2
extern "C" unsigned fbneo_sh3_v2_enter(const void *,uint32_t *,uint32_t *,
	uint32_t *,const Sh3Native::Memory *);

// x19=GPR base, x20=SR address, x21=EA address, x22=memory context.
// Guest bindings use w9..w15 and w23..w28. Save all ABI-preserved registers
// once per invocation; no per-memory-op or per-guard prologue.
asm(
".pushsection .text.fbneo_sh3_v2_enter,\"ax\",%progbits\n"
".p2align 4\n"
".global fbneo_sh3_v2_enter\n"
".hidden fbneo_sh3_v2_enter\n"
".type fbneo_sh3_v2_enter,%function\n"
"fbneo_sh3_v2_enter:\n"
".cfi_startproc\n"
".inst 0xd503245f\n" // BTI c
"stp x19,x20,[sp,#-96]!\n"
".cfi_def_cfa_offset 96\n"
".cfi_offset x19,-96\n"
".cfi_offset x20,-88\n"
"stp x21,x22,[sp,#16]\n"
".cfi_offset x21,-80\n"
".cfi_offset x22,-72\n"
"stp x23,x24,[sp,#32]\n"
".cfi_offset x23,-64\n"
".cfi_offset x24,-56\n"
"stp x25,x26,[sp,#48]\n"
".cfi_offset x25,-48\n"
".cfi_offset x26,-40\n"
"stp x27,x28,[sp,#64]\n"
".cfi_offset x27,-32\n"
".cfi_offset x28,-24\n"
"str x30,[sp,#80]\n"
".cfi_offset x30,-16\n"
"str x29,[sp,#88]\n"
".cfi_offset x29,-8\n"
"mov x16,x0\n"
"mov x19,x1\n"
"mov x20,x2\n"
"mov x21,x3\n"
"mov x22,x4\n"
"blr x16\n"
"ldr x29,[sp,#88]\n"
".cfi_restore x29\n"
"ldr x30,[sp,#80]\n"
".cfi_restore x30\n"
"ldp x27,x28,[sp,#64]\n"
".cfi_restore x27\n"
".cfi_restore x28\n"
"ldp x25,x26,[sp,#48]\n"
".cfi_restore x25\n"
".cfi_restore x26\n"
"ldp x23,x24,[sp,#32]\n"
".cfi_restore x23\n"
".cfi_restore x24\n"
"ldp x21,x22,[sp,#16]\n"
".cfi_restore x21\n"
".cfi_restore x22\n"
"ldp x19,x20,[sp],#96\n"
".cfi_restore x19\n"
".cfi_restore x20\n"
".cfi_def_cfa_offset 0\n"
"ret\n"
".cfi_endproc\n"
".size fbneo_sh3_v2_enter,.-fbneo_sh3_v2_enter\n"
".popsection\n");

namespace Sh3V2 {
static constexpr unsigned CompactMaxOps=64,CompactMaxWords=64*CompactMaxOps+96;
inline bool Candidate(uint16_t op) {
	const unsigned top=op>>12, f=op&15, imm=op&255;
	if(top==1)return true;
	if(top==2)return f<=2||(f>=4 && f<=6)||(f>=8 && f<=11)||f==13;
	if(top==3)return f==0||f==2||f==3||f==6||f==7||f==8||f==12;
	if(top==4)return imm==0||imm==1||imm==8||imm==9||imm==0x11||imm==0x15||imm==0x18||imm==0x19||imm==0x20||imm==0x21||imm==0x28||imm==0x29;
	if(top==5||top==7||top==14)return true;
	if(top==6)return f!=10;
	return op==0x0009||op==0x0008||op==0x0018||(op&0xf0ff)==0x0029||
		(op&0xff00)==0x8800||(op&0xff00)==0xc800||(op&0xff00)==0xc900||(op&0xff00)==0xca00;
}
inline bool MemoryOp(uint16_t op) {
	unsigned t=op>>12, f=op&15;
	return t==1 || t==5 || ((t==2 || t==6) && (f<=2 || (f>=4 && f<=6)));
}

// Keep Candidate/MemoryOp unchanged for the B-1 and legacy control.
inline bool PcRelative(uint16_t op){return (op>>12)==9 || (op>>12)==13 || (op>>8)==0xc7;}
inline bool IsDT(uint16_t op){return (op&0xf0ff)==0x4010;}
inline bool ExtendedCandidate(uint16_t op){return Candidate(op)||PcRelative(op)||IsDT(op);}
inline bool Conditional(uint16_t op){
	const unsigned hi=op>>8;return hi==0x89||hi==0x8b||hi==0x8d||hi==0x8f;
}
inline bool Dynamic(uint16_t op){
	return (op&0xf0ff)==0x402b || (op&0xf0ff)==0x400b || op==0x000b;
}
inline bool RelativeBranch(uint16_t op){
	const unsigned key=op&0xf0ff;return key==0x0023||key==0x0003;
}
inline bool GlobalDynamic(uint16_t op,bool relative){
	return Dynamic(op)||(relative&&RelativeBranch(op));
}
inline bool Terminal(uint16_t op){
	return Conditional(op)||(op>>12)==10||(op>>12)==11||Dynamic(op);
}
inline bool GlobalTerminal(uint16_t op,bool relative){
	return Terminal(op)||(relative&&RelativeBranch(op));
}
inline bool Delayed(uint16_t op){return !Conditional(op)||bool(op&0x0400);}
inline bool SafeSlot(uint16_t op){
	return Candidate(op)&&!MemoryOp(op)&&(op&0xf0ff)!=0x4011;
}
inline uint32_t StaticTarget(uint16_t op,uint32_t pc){
	const int disp=Conditional(op)?int(int8_t(op)):int(op&0xfff)-((op&0x800)?4096:0);
	return pc+4+disp*2;
}
inline bool Call(uint16_t op){return (op>>12)==11||(op&0xf0ff)==0x400b;}
inline bool GlobalCall(uint16_t op,bool relative){
	return Call(op)||(relative&&(op&0xf0ff)==0x0003);
}
inline unsigned ExtraCycles(uint16_t op){
	return !Delayed(op)?2:(op&0xf0ff)==0x402b?0:1;
}
static constexpr unsigned ExitTaken=0x100,ExitNotTaken=0x200;
// C4-only additions. Keep C2/C3 decoding and self-repeat controls unchanged.
inline bool Tier2Memory(uint16_t op){
	const unsigned hi=op>>8, top=op>>12, f=op&15, key=op&0xf0ff;
	return hi==0x80||hi==0x81||hi==0x84||hi==0x85||
		(top==0 && ((f>=4&&f<=6)||(f>=12&&f<=14)))||
		(hi>=0xc0&&hi<=0xc2)||(hi>=0xc4&&hi<=0xc6)||
		key==0x4022||key==0x4026;
}
inline bool Tier2Candidate(uint16_t op){
	const unsigned key=op&0xf0ff, k=op&0xf00f;
	return Tier2Memory(op)||key==0x002a||key==0x402a||
		key==0x001a||key==0x401a||k==0x400c||k==0x400d||
		k==0x0007||k==0x200e||k==0x200f;
}
// C42 adds only callback-free instructions. Keep old C4/C41 coverage
// selectable and leave privileged control flow and memory RMW to SH3.
inline bool Tier3Candidate(uint16_t op){
	const unsigned k=op&0xf00f,key=op&0xf0ff;
	return k==0x300e||k==0x300a||k==0x300f||k==0x300b||
		k==0x600a||k==0x200c||k==0x2007||k==0x3004||
		k==0x3005||k==0x300d||key==0x4004||key==0x4005||
		key==0x4024||key==0x4025||key==0x000a||key==0x400a||
		key==0x0012||key==0x401e||key==0x0002||
		op==0x0019||op==0x0028||(op>>8)==0xcb;
}
// V4B: an SR write can stay in a native region only when the
// authoritative recompute would early-return and the bank is stable.
// Never admit this operation in a delayed slot.
static constexpr uint32_t V4BSRMask=0x700083f3u;
inline bool V4BStatus(uint16_t op){return (op&0xf0ff)==0x400e;}
// V11 admits callback-free arithmetic slots and non-SR stack
// restores. No new memory/PR/SR/PC-relative operation is admitted
// in a delayed slot. All privileged IRQ/bank transitions stay slow.
inline bool V11Slot(uint16_t op){
	const unsigned k=op&0xf00f,key=op&0xf0ff;
	return k==0x0007||k==0x200e||k==0x200f||
		k==0x400c||k==0x400d||key==0x001a||key==0x000a||key==0x4011;
}
inline bool V11Stack(uint16_t op){
	const unsigned key=op&0xf0ff;
	return key==0x4017||key==0x4027||key==0x4016||key==0x4006;
}
inline bool V11ControlRestore(uint16_t op){
	return (op&0xf0ff)==0x4017||(op&0xf0ff)==0x4027;
}
inline unsigned V11RestoreBase(uint16_t op){
	const unsigned n=(op>>8)&15,m=(op>>4)&15,key=op&0xf0ff;
	if((op&0xf00f)==0x6006 && n!=m)return m;
	if(V11Stack(op)||key==0x4026)return n;
	return 16;
}
inline bool GlobalCandidate(uint16_t op,bool c42=false,bool v4b=false,bool v11Stack=false){
	return ExtendedCandidate(op)||Tier2Candidate(op)||(c42&&Tier3Candidate(op))||
		(v4b&&V4BStatus(op))||(v11Stack&&V11Stack(op));
}
inline unsigned GlobalExtra(uint16_t op,bool c42=false,bool v11Stack=false){
	if(v11Stack&&V11ControlRestore(op))return 2;
	const unsigned k=op&0xf00f;
	return k==0x0007||(c42&&(k==0x3005||k==0x300d))?1:
		c42&&(op>>8)==0xcb?2:0;
}
inline bool GlobalSafeSlot(uint16_t op,bool c42=false,bool v11Slots=false){
	// The memory slot is preflighted before committing any branch effect.
	// PR access slots remain on the authoritative interpreter (call order).
	return (v11Slots&&V11Slot(op))||SafeSlot(op)||MemoryOp(op)||
		(Tier2Memory(op)&&(op&0xf0ff)!=0x4022&&(op&0xf0ff)!=0x4026)||
		(c42&&Tier3Candidate(op)&&!GlobalExtra(op,true));
}
inline bool SlotWritesEA(uint16_t op){
	return Tier2Memory(op)||!((op>>12)==2&&(op&15)>=4)&&
		!((op>>12)==6&&(op&15)>=4);
}
struct GlobalStamp {uint64_t token,generation;const uint64_t *liveGeneration;};
// A V13 region is a single-entry, read-only static cycle. Every
// member is an existing coherent C4 block with its own pinned stamp.
struct V13Member {
	const uint16_t *ops; const GlobalStamp *stamp;
	uint32_t pc,next;
	unsigned count,body;
	bool fastDT[64];
};
struct V13Build {
	uint32_t *fallback[2];unsigned fallbackCount;
	unsigned bindings,lapOps,lapCycles,lapBlocks;
};
// Optional per-edge diagnostics. Only the emulation thread writes
// mode and counters, and code cache reset discards the pinned entries.
struct V4CEdgeProfile {uint64_t count[3];uint32_t mode;};
static_assert(offsetof(V4CEdgeProfile,mode)==24,"V4C profile ABI");
struct GlobalBuild {
	const GlobalStamp *stamp;
	uint32_t *patch[3];uint32_t target[3];unsigned count;
	bool fastDT[64],trusted,paged,c42,fineWatch,c44,frameToken,c46,exactWatch,c47,c47Compact,c47IO,c47Scratch,c48DMA,c48Port,c48InlineIdle,v4bSR;
	unsigned sequentialReason;
	bool v4cReuse,v4cStitch,v4cSafeEdge[3];
	uint16_t v4cReloadMask,v4cDirtyMask;
	uint32_t *v4cNormalPatch[3];
	uint32_t *v4cReuseEntry;
	V4CEdgeProfile *v4cProfile[3];
	const uint8_t *v4dLiteral[64];
	bool v8Fusion,v10Literal,v11Slots,v11Stack;
	unsigned v8Pairs,v8Branches,v11SlotCount,v11StackRuns,v11StackWords;
};
static_assert(sizeof(GlobalStamp)==24,"C4 stamp ABI");
enum GuardKind {GuardOther,GuardP4,GuardAlign,GuardHandler,GuardWatch,GuardDT,GuardOdd,GuardSR,GuardKinds};

// Fixed bindings allow a single union-of-writes epilogue, even when a
// guard exits before an instruction that would otherwise overwrite a
// register: every used register is initialized at entry.
struct ResidentFixup {
	uint32_t *at;
	uint32_t target;
	bool adr;
};
class CompactEmitter {
	uint32_t *p_;
	uint8_t reg_[16];
	uint16_t used_,dirty_;
	bool sr_,writeSR_,extended_,audit_,repeat_,resident_,fineAudit_;
	uint32_t pc_;
	GlobalBuild *global_;
	unsigned maps_;
	uint8_t mapReg_[3],codeReg_,sizeReg_;
	unsigned RegBase()const{return Wide()?19:0;}
	unsigned SRBase()const{return Wide()?20:1;}
	unsigned EABase()const{return Wide()?21:2;}
	unsigned MemBase()const{return Wide()?22:3;}
	void LdrX(unsigned d,unsigned base,unsigned off){
		*p_++=0xf9400000u|((off/8)<<10)|(base<<5)|d;
	}
	struct Fixup {uint32_t *at;uint8_t cond,done,kind;};
	Fixup fix_[CompactMaxOps*8];
	struct IdleFixup {uint32_t *at,*resume;uint8_t done,mode;};
	IdleFixup idle_[CompactMaxOps];
	struct P4Fixup {uint32_t *at,*resume;uint8_t done,size;};
	P4Fixup p4_[CompactMaxOps];
	struct WatchFixup {uint32_t *at,*resume;};
	WatchFixup watch_[CompactMaxOps];
	struct ExactFixup {uint32_t *at,*resume;uint8_t done,size;};
	ExactFixup exact_[CompactMaxOps];
	unsigned fixCount_,idleCount_,watchCount_,exactCount_,p4Count_;
	struct LiteralFixup {uint32_t *at;const uint8_t *ptr;};
	LiteralFixup literal_[CompactMaxOps];unsigned literalCount_=0;
	uint32_t *entrySR_;
	bool failed_;
	bool v13Region_=false;
	static uint32_t Mov(unsigned d,unsigned s){return 0x2a0003e0u|(s<<16)|d;}
	unsigned R(unsigned g){return reg_[g];}
	unsigned W(unsigned g){dirty_|=1u<<g;return reg_[g];}
	void Imm(unsigned d,int v){
		*p_++=(v<0?0x12800000u:0x52800000u)|(uint32_t(v<0?~v:v)<<5)|d;
	}
	void Imm32(unsigned d,uint32_t v){
		*p_++=0x52800000u|((v&65535u)<<5)|d;
		if(v>>16)*p_++=0x72a00000u|((v>>16)<<5)|d;
	}
	void LdrW(unsigned d,unsigned base,unsigned off){
		*p_++=0xb9400000u|((off/4)<<10)|(base<<5)|d;
	}
	void SR(){sr_=true;writeSR_=true;}
	void SetT(unsigned cond){*p_++=0x1a9f07e6u|((cond^1u)<<12);*p_++=0x330000c5u;}
	// cond is the FAILURE condition. All guards for an op share a stub.
	void Guard(unsigned cond,unsigned done,unsigned kind=GuardOther){
		if(fixCount_>=sizeof(fix_)/sizeof(fix_[0])){failed_=true;return;}
		fix_[fixCount_++]={p_,uint8_t(cond),uint8_t(done),uint8_t(kind)};*p_++=0;
	}
	static void B(uint32_t *at,uint32_t *dest){
		*at=0x14000000u|(uint32_t(dest-at)&0x03ffffffu);
	}
	static void BC(uint32_t *at,uint32_t *dest,unsigned cond){
		*at=0x54000000u|((uint32_t(dest-at)&0x7ffffu)<<5)|cond;
	}
	static unsigned Footprint(uint16_t op){
		const unsigned top=op>>12,n=(op>>8)&15,m=(op>>4)&15;
		if(Tier3Candidate(op)){
			if(op==0x0019||op==0x0028)return 0;
			if((op>>8)==0xcb)return 1;
			if(top==2||top==3||top==6)return (1u<<n)|(1u<<m);
			return 1u<<n;
		}
		if(Tier2Candidate(op)){
			const unsigned hi=op>>8;
			if(hi==0x80||hi==0x81||hi==0x84||hi==0x85)return 1u|(1u<<m);
			if(top==12)return 1;
			if(top==0 && Tier2Memory(op))return 1u|(1u<<n)|(1u<<m);
			if((op&0xf00f)==0x400c||(op&0xf00f)==0x400d||
				(op&0xf00f)==0x0007||(op&0xf00e)==0x200e)return (1u<<n)|(1u<<m);
			return 1u<<n;
		}
		if(top==9||top==13)return 1u<<n;
		if(top>=1 && top<=6 && top!=4)return (1u<<n)|(1u<<m);
		if(top==4||top==7||top==14||(op&0xf0ff)==0x0029)return 1u<<n;
		if((op&0xff00)==0x8800||top==12)return 1;
		return 0;
	}
	void ResolveAddress(unsigned size,bool store,unsigned done){
		// P4 is never masked to ordinary RAM. C47 may rescue an exact
		// registered scratch access; otherwise use the original handler.
		*p_++=0x531d7e08u; // lsr w8,w16,#29
		*p_++=0x71001d1fu;
		P4Fixup *scratch=NULL;
		if(global_ && global_->c47Scratch){
			if(p4Count_>=CompactMaxOps){failed_=true;return;}
			uint32_t *at=p_++;*at=0;
			scratch=&p4_[p4Count_++];*scratch={at,NULL,uint8_t(done),uint8_t(size)};
		}else Guard(0,done,GuardP4);
		*p_++=0x12007207u; // and w7,w16,#AM
		if(size){*p_++=size==1?0x720000ffu:0x720004ffu;Guard(1,done,GuardAlign);}
		*p_++=0x53107ce8u; // lsr w8,w7,#16
		const unsigned map=store?2:size==2?1:0;
		unsigned mapBase=mapReg_[map];
		if(mapBase==31){LdrX(17,MemBase(),8*map);mapBase=17;}
		*p_++=0xf8687800u|(mapBase<<5)|17; // ldr x17,[xMap,x8,lsl #3]
		*p_++=0xf100223fu; // handler < 8
		if(!v13Region_ && ((extended_ && !store && size==2) ||
			(global_ && global_->c48Port && store && !size))){
			// Only long reads and explicitly registered internal byte
			// stores can take the out-of-line handler rescue.
			if(idleCount_>=CompactMaxOps){failed_=true;return;}
			uint32_t *at=p_++;*at=0;
			idle_[idleCount_++]={at,p_,uint8_t(done),uint8_t(store?4:2)};
		}else Guard(3,done,GuardHandler);
		if(scratch)scratch->resume=p_;
		*p_++=0x12003ce7u; // page offset
		if(!size)*p_++=0x520000e7u; // byte lane swap
	}
	bool EmitExtended(uint16_t op,unsigned done){
		const unsigned top=op>>12,n=(op>>8)&15;
		const uint32_t opPC=pc_+2*done;
		if(PcRelative(op)){
			const bool word=top==9;
			const uint32_t ea=(word?opPC+4:(opPC+4)&~3u)+(op&255)*(word?2:4);
			Imm32(16,ea);
			if(top==12){
				*p_++=0xb9000010u|(EABase()<<5);
				*p_++=Mov(W(0),16);return true;
			}
			if(global_ && global_->v4dLiteral[done]){
				// Mapping proved for this constant guest address; the
				// ordinary block token/map-version contract fences remaps.
				// Read the live backing bytes, never a folded guest value.
				if(literalCount_>=CompactMaxOps)return false;
				literal_[literalCount_++]={p_,global_->v4dLiteral[done]};
				*p_++=0; // ldr x17, embedded host address
				*p_++=0xb9000010u|(EABase()<<5);
				const unsigned d=W(n);
				*p_++=(word?0x79c00220u:0xb9400220u)|d;
				if(!word)*p_++=0x13804000u|(d<<16)|(d<<5)|d;
				return true;
			}
			ResolveAddress(word?1:2,false,done);
			*p_++=0xb9000010u|(EABase()<<5);
			const unsigned d=W(n);
			*p_++=(word?0x78e76a20u:0xb8676a20u)|d;
			if(!word)*p_++=0x13804000u|(d<<16)|(d<<5)|d;
			return true;
		}
		if(IsDT(op)){
			// Check the live DATA word before decrementing. This preserves
			// both MMIO lookahead and the original DT/BF busy-loop burn.
			if(!global_ || !global_->fastDT[done]){
			Imm32(16,(opPC+2)&0x1fffffffu);
			ResolveAddress(1,false,done);
			*p_++=0x78676a28u; // ldrh w8,[x17,x7]
			Imm(6,0x8bfd);
			*p_++=0x6b06011fu;Guard(0,done,GuardDT);
			}
			const unsigned d=R(n);W(n);SR();
			*p_++=0x71000400u|(d<<5)|d;SetT(0);return true;
		}
		return false;
	}
	uint32_t *EmitTerminal(uint16_t op,const uint16_t *ops,unsigned body,unsigned count,int knownT=-1){
		uint32_t *notTaken=NULL;
		if(Conditional(op)){
			sr_=true;
			if(knownT<0)*p_++=0x720000bfu; // tst w5,#1
			notTaken=p_++;
		}
		const bool relative=global_ && global_->c44 && RelativeBranch(op);
		if(GlobalDynamic(op,relative)){
			if(op==0x000b){if(resident_)*p_++=Mov(16,2);else LdrW(16,MemBase(),60);}
			else if(relative){
				const unsigned src=R((op>>8)&15);
				Imm32(6,pc_+body*2+4);
				*p_++=0x0b060010u|(src<<5); // add w16,wRn,w6
			}else *p_++=Mov(16,R((op>>8)&15));
			*p_++=0x7200021fu;Guard(1,body,GuardOdd); // odd target: original handler
		}else Imm32(16,StaticTarget(op,pc_+body*2));
		// Capture the target BEFORE the delay slot changes its source.
		// All accepted slots are register-only and do not access EA/PR.
		if(global_ && Delayed(op) && (MemoryOp(ops[body+1])||Tier2Memory(ops[body+1]))){
			// Resolve the slot before committing the branch. On a guard
			// exit the original branch+slot can be executed exactly.
			*p_++=0xb90106d0u; // str w16,[x22,#260]
			if(!Emit(ops[body+1],body))failed_=true;
			LdrW(16,MemBase(),260);
			if(!relative && !SlotWritesEA(ops[body+1]))*p_++=0xb9000010u|(EABase()<<5);
		}else{
			if(!relative)*p_++=0xb9000010u|(EABase()<<5);
			if(Delayed(op) && !Emit(ops[body+1],body+1))failed_=true;
		}
		return notTaken;
	}
	bool EmitMemory(uint16_t op,unsigned done){
		const unsigned top=op>>12,n=(op>>8)&15,m=(op>>4)&15,f=op&15;
		const bool store=top==1||top==2,pre=store&&top==2&&f>=4,
			post=!store&&top==6&&f>=4;
		const unsigned size=(top==1||top==5)?2:f&3,bytes=1u<<size;
		const unsigned a=R(store?n:m),b=store?R(m):0;
		if(top==1||top==5)*p_++=0x11000010u|(f*4<<10)|(a<<5);
		else if(pre)*p_++=0x51000010u|(bytes<<10)|(a<<5);
		else *p_++=Mov(16,a);
		ResolveAddress(size,store,done);
		if(store){
			if(resident_){
				// A resident region may contain any watched code span.
				// Exit BEFORE a write to a watched/ambiguous backing page.
				if(!global_){*p_++=0x12007208u;*p_++=0x53107d08u;}
				ResidentStoreGuard(done,size);
				*p_++=0x8b070231u;
			}else{
			*p_++=0x8b070231u; // add x17,x17,x7
			unsigned code=codeReg_;
			if(code==31){LdrX(4,MemBase(),24);code=4;}
			*p_++=0xcb000228u|(code<<16); // sub x8,x17,xCode
			*p_++=0x91000108u|((bytes-1)<<10);
			unsigned length=sizeReg_;
			if(length==31){LdrX(4,MemBase(),32);length=4;}
			*p_++=0x91000006u|(length<<5)|((bytes-1)<<10);
			*p_++=0xeb06011fu;Guard(3,done);
			}
			unsigned value=b;
			if(size==2){*p_++=0x13804006u|(b<<16)|(b<<5);value=6;}
			*p_++=(size==0?0x39000220u:size==1?0x79000220u:0xb9000220u)|value;
			if(audit_ && !resident_){
				// Map-normalized address, including aliases. No C calls.
				*p_++=0x12007208u; // and w8,w16,#AM
				*p_++=0x53107d08u; // lsr w8,w8,#16
				LdrX(6,MemBase(),64);
				*p_++=0x386868c8u; // ldrb w8,[x6,x8]
				if(watchCount_>=CompactMaxOps)return false;
				uint32_t *at=p_++;*at=0;watch_[watchCount_++]={at,p_};
			}
			if(pre){W(n);*p_++=Mov(a,16);}
			else *p_++=0xb9000010u|(EABase()<<5); // EA
		}else{
			if(!post)*p_++=0xb9000010u|(EABase()<<5);
			const unsigned d=W(n);
			*p_++=(size==0?0x38e76a20u:size==1?0x78e76a20u:0xb8676a20u)|d;
			if(size==2)*p_++=0x13804000u|(d<<16)|(d<<5)|d;
			if(post&&n!=m){W(m);*p_++=0x11000000u|(bytes<<10)|(a<<5)|a;}
		}
		return true;
	}
	void ResidentStoreGuard(unsigned done,unsigned size){
		// ResolveAddress left w8 as normalized page index and w7 as
		// aligned in-page offset (byte lane xor stays within a cell).
		LdrX(6,MemBase(),64);
		*p_++=0x386868c8u; // ldrb w8,[x6,x8]
		if(global_ && global_->fineWatch){
			uint32_t *clear=p_++;
			*p_++=0x53185d08u; // lsl w8,w8,#8
			*p_++=0x33083ce8u; // bfxil w8,w7,#8,#8
			LdrX(6,MemBase(),280);
			if(global_->c47Compact && global_->exactWatch){
				*p_++=0x386868c6u; // preserve the physical cell index w8
				*p_++=0x710000dfu; // cmp w6,#0
			}else{
				*p_++=0x386868c8u;
				*p_++=0x7100011fu;
			}
			if(global_->exactWatch){
				if(exactCount_>=CompactMaxOps){failed_=true;return;}
				uint32_t *at=p_++;*at=0;
				exact_[exactCount_++]={at,p_,uint8_t(done),uint8_t(size)};
			}else Guard(1,done,GuardWatch);
			*clear=0x34000008u|((uint32_t(p_-clear)&0x7ffffu)<<5);
		}else{*p_++=0x7100011fu;Guard(1,done,GuardWatch);}
	}
	void GlobalStore(unsigned size,unsigned value,unsigned done){
		ResidentStoreGuard(done,size);
		*p_++=0x8b070231u;
		if(size==2){*p_++=0x13804006u|(value<<16)|(value<<5);value=6;}
		*p_++=(size==0?0x39000220u:size==1?0x79000220u:0xb9000220u)|value;
	}
	bool EmitTier2(uint16_t op,unsigned done){
		const unsigned top=op>>12,hi=op>>8,n=(op>>8)&15,m=(op>>4)&15,f=op&15,k=op&0xf0ff;
		if(Tier2Memory(op)){
			bool store=false,stack=false;unsigned size=0,value=0,dest=0;
			if(k==0x4022||k==0x4026){
				stack=true;store=k==0x4022;size=2;value=2;dest=2;
				if(store)*p_++=0x51001010u|(R(n)<<5);
				else *p_++=Mov(16,R(n));
			}else if(top==8){
				store=hi==0x80||hi==0x81;size=hi&1;value=R(0);
				if(!store)dest=W(0);
				*p_++=0x11000010u|((f<<size)<<10)|(R(m)<<5);
			}else if(top==0){
				store=f<8;size=f&3;value=store?R(m):0;
				if(!store)dest=W(n);
				*p_++=0x0b000010u|(R(0)<<16)|(R(store?n:m)<<5);
			}else{
				store=hi<0xc4;size=hi&3;value=R(0);
				if(!store)dest=W(0);
				LdrW(16,MemBase(),252);
				*p_++=0x11000210u|(((op&255)<<size)<<10);
			}
			ResolveAddress(size,store,done);
			if(store)GlobalStore(size,value,done);
			else{
				*p_++=(size==0?0x38e76a20u:size==1?0x78e76a20u:0xb8676a20u)|dest;
				if(size==2)*p_++=0x13804000u|(dest<<16)|(dest<<5)|dest;
			}
			*p_++=0xb9000010u|(EABase()<<5);
			if(stack){W(n);if(store)*p_++=Mov(R(n),16);
				else *p_++=0x11001000u|(R(n)<<5)|R(n);}
			return true;
		}
		if(k==0x002a){*p_++=Mov(W(n),2);return true;}
		if(k==0x402a){*p_++=Mov(2,R(n));return true;}
		if(k==0x001a){LdrW(W(n),MemBase(),256);return true;}
		if(k==0x401a){*p_++=0xb90102c0u|R(n);return true;}
		if(top==4 && (f==12||f==13)){
			const unsigned a=R(n),b=R(m);W(n);
			*p_++=0x7100001fu|(b<<5); // cmp wB,#0
			uint32_t *negative=p_++;
			*p_++=0x1ac02000u|(b<<16)|(a<<5)|a; // lslv
			uint32_t *end=p_++;
			BC(negative,p_,11); // lt
			*p_++=0x4b0003e6u|(b<<16); // neg w6,wB
			*p_++=0x720010dfu; // tst w6,#31
			uint32_t *zero=p_++;
			*p_++=(f==12?0x1ac02800u:0x1ac02400u)|(6<<16)|(a<<5)|a;
			uint32_t *end2=p_++;
			BC(zero,p_,0);
			if(f==12)*p_++=0x131f7c00u|(a<<5)|a; // asr #31
			else *p_++=Mov(a,31);
			B(end,p_);B(end2,p_);return true;
		}
		if((top==0&&f==7)||(top==2&&(f==14||f==15))){
			unsigned a=R(n),b=R(m);
			if(top==2){
				const uint32_t ext=f==15?0x13003c00u:0x53003c00u;
				*p_++=ext|(a<<5)|6;*p_++=ext|(b<<5)|7;a=6;b=7;
			}
			*p_++=0x1b007c06u|(b<<16)|(a<<5); // mul w6,wA,wB
			*p_++=0xb90102c6u; // str w6,[x22,#256]
			return true;
		}
		return false;
	}
	bool EmitTier3(uint16_t op){
		const unsigned n=(op>>8)&15,m=(op>>4)&15,k=op&0xf00f,key=op&0xf0ff;
		if(k==0x300e||k==0x300a||k==0x600a){
			const unsigned a=k==0x600a?31:R(n),b=R(m),d=W(n);
			SR();*p_++=0x120000a6u; // and w6,w5,#1
			*p_++=k==0x300e?0x710004dfu:0x6b0603ffu;
			*p_++=(k==0x300e?0x3a000000u:0x7a000000u)|(b<<16)|(a<<5)|d;
			SetT(k==0x300e?2:3);return true;
		}
		if(k==0x300f||k==0x300b){
			const unsigned a=R(n),b=R(m),d=W(n);
			SR();*p_++=(k==0x300f?0x2b000000u:0x6b000000u)|(b<<16)|(a<<5)|d;
			SetT(6);return true;
		}
		if(k==0x200c){
			SR();*p_++=0x4a000006u|(R(m)<<16)|(R(n)<<5);
			*p_++=0x3200c3e7u; // has-zero-byte test, matches CMP/STR
			*p_++=0x4b0700c7u;*p_++=0x0a2600e7u;*p_++=0x7201c0ffu;
			SetT(1);return true;
		}
		if(key==0x4004||key==0x4005||key==0x4024||key==0x4025){
			const unsigned d=W(n);const bool left=!(op&1),through=bool(op&0x20);
			SR();*p_++=(left?0x531f7c06u:0x53000006u)|(d<<5);
			if(through){
				*p_++=0x530000a7u;
				*p_++=(left?0x531f7800u:0x53017c00u)|(d<<5)|d;
				*p_++=(left?0x2a070000u:0x2a077c00u)|(d<<5)|d;
			}else *p_++=(left?0x13807c00u:0x13800400u)|(d<<16)|(d<<5)|d;
			*p_++=0x330000c5u;return true;
		}
		if(k==0x2007){ // DIV0S
			SR();*p_++=0x531f7c06u|(R(n)<<5);*p_++=0x531f7c07u|(R(m)<<5);
			*p_++=0x331800c5u;*p_++=0x331700e5u;
			*p_++=0x4a0700c6u;*p_++=0x330000c5u;return true;
		}
		if(op==0x0019){SR();*p_++=0x331807e5u;*p_++=0x330003e5u;return true;}
		if(k==0x3004){ // DIV1: old Q xor M chooses add/sub; new Q = sign xor carry/borrow xor M
			const unsigned a=R(n),b=R(m),d=W(n);SR();
			*p_++=0x531f7c06u|(a<<5); // old Rn sign
			*p_++=0x530000a7u;
			*p_++=0x531f7800u|(a<<5)|d;*p_++=0x2a070000u|(d<<5)|d;
			// Rm==Rn reads the already shifted Rn, as in the interpreter.
			*p_++=0x530924a8u;*p_++=0x530820a7u;*p_++=0x4a0800e7u;
			*p_++=0x720000ffu;uint32_t *add=p_++;
			*p_++=0x6b000000u|(b<<16)|(d<<5)|d;*p_++=0x1a9f27e7u;
			uint32_t *end=p_++;BC(add,p_,1);
			*p_++=0x2b000000u|(b<<16)|(d<<5)|d;*p_++=0x1a9f37e7u;
			B(end,p_);*p_++=0x4a0700c6u;*p_++=0x4a0800c6u;
			*p_++=0x331800c5u;*p_++=0x4a0800c6u;*p_++=0x520000c6u;
			*p_++=0x330000c5u;return true;
		}
		if(k==0x3005||k==0x300d){
			*p_++=(k==0x300d?0x9b207c06u:0x9ba07c06u)|(R(m)<<16)|(R(n)<<5);
			*p_++=0xd360fcc7u;*p_++=0xb90102c6u;*p_++=0xb90112c7u;return true;
		}
		if(key==0x000a){LdrW(W(n),MemBase(),272);return true;}
		if(key==0x400a){*p_++=0xb90112c0u|R(n);return true;}
		if(op==0x0028){*p_++=0xb90102dfu;*p_++=0xb90112dfu;return true;}
		if(key==0x0012){LdrW(W(n),MemBase(),252);return true;}
		if(key==0x401e){*p_++=0xb900fec0u|R(n);return true;}
		if(key==0x0002){*p_++=Mov(W(n),5);return true;}
		if((op>>8)==0xcb){const unsigned a=R(0);W(0);Imm(6,op&255);
			*p_++=0x2a060000u|(a<<5)|a;return true;}
		return false;
	}
public:
	explicit CompactEmitter(uint32_t *p):p_(p),reg_{},used_(0),dirty_(0),
		sr_(false),writeSR_(false),extended_(false),audit_(false),repeat_(false),resident_(false),fineAudit_(false),pc_(0),global_(NULL),maps_(0),mapReg_{31,31,31},codeReg_(31),sizeReg_(31),
		fix_{},idle_{},p4_{},watch_{},exact_{},fixCount_(0),idleCount_(0),watchCount_(0),exactCount_(0),p4Count_(0),entrySR_(NULL),failed_(false){}
	uint32_t *End()const{return p_;}
	bool Wide()const{return resident_||repeat_||__builtin_popcount(unsigned(used_))>7;}
	bool Build(const uint16_t *ops,unsigned count,uint32_t pc=0,unsigned terminal=~0u,bool extended=false,bool audit=false,bool repeat=false,bool fineAudit=false){
		if(!count||count>CompactMaxOps)return false;
		extended_=extended;pc_=pc;audit_=audit;repeat_=repeat;fineAudit_=fineAudit;
		const bool branch=terminal<count;
		const unsigned body=branch?terminal:count;
		if(repeat_ && (!branch || Dynamic(ops[body]) || Call(ops[body]) ||
			StaticTarget(ops[body],pc+body*2)!=pc))return false;
		if(branch){
			if(!extended || !Terminal(ops[body]) ||
				count!=body+1+unsigned(Delayed(ops[body])))return false;
			if(Delayed(ops[body]) && (!SafeSlot(ops[body+1]) || !(pc+body*2+2)))return false;
			if((ops[body]>>12)==10 && (ops[body]&0xfff)==0xffe)return false;
			if(Dynamic(ops[body])&&ops[body]!=0x000b)used_|=1u<<((ops[body]>>8)&15);
		}
		for(unsigned i=0;i<count;i++){
			if(branch && i==body)continue;
			const uint16_t op=ops[i];
			if(!(extended?ExtendedCandidate(op):Candidate(op)))return false;
			used_|=Footprint(op);
			if(MemoryOp(op)){
				unsigned t=op>>12,f=op&15;
				// Stores keep the existing host-span overlap guard on every
				// lap. A write to this block exits before modifying it.
				maps_|=(t==1||t==2)?4:(t==5||(f&3)==2)?2:1;
			}
			if((op>>12)==9 || IsDT(op))maps_|=1;
			if((op>>12)==13)maps_|=2;
		}
		static const unsigned host[]={9,10,11,12,13,14,15,23,24,25,26,27,28};
		if(__builtin_popcount(unsigned(used_))>sizeof(host)/sizeof(host[0]))return false;
		unsigned h=0;
		*p_++=0xd503245fu;
		for(unsigned g=0;g<16;g++)if(used_&(1u<<g)){
			reg_[g]=host[h++];*p_++=0xb9400000u|(RegBase()<<5)|(g<<10)|reg_[g];
		}
		// Leaf blocks use the normal x0-x3 ABI and unused caller-saved
		// bindings as map constants. Only large footprints need the
		// callee-saved wide trampoline. A missing map constant is
		// loaded from the context in the corresponding memory op.
		for(unsigned i=0;i<3;i++)if(maps_&(1u<<i)){
			mapReg_[i]=Wide()?i:h<7?host[h++]:31;
			if(mapReg_[i]!=31)LdrX(mapReg_[i],MemBase(),8*i);
		}
		if(maps_&4){
			codeReg_=Wide()?3:h<7?host[h++]:31;
			sizeReg_=Wide()?4:h<7?host[h++]:31;
			if(codeReg_!=31)LdrX(codeReg_,MemBase(),24);
			if(sizeReg_!=31)LdrX(sizeReg_,MemBase(),32);
		}
		// Reserved prologue instruction patched iff SR is used.
		entrySR_=p_++;*entrySR_=0xd503201fu;
		if(repeat_)LdrW(29,MemBase(),40);
		uint32_t *loopHead=p_;
		for(unsigned i=0;i<body;i++)if(!Emit(ops[i],i))return false;
		uint32_t *notTaken=branch?EmitTerminal(ops[body],ops,body,count):NULL;
		if(failed_)return false;
		if(sr_)*entrySR_=0xb9400005u|(SRBase()<<5);
		// The normal exit falls through to the common epilogue.
		// Failure and not-taken stubs are after RET, off the hot path.
		const unsigned result=Wide()?0:6;
		if(repeat_){
			// Completed taken lap: stay native with live GPR/SR bindings.
			// Last lap returns normally; guards retain earlier completed laps.
			*p_++=0x710007bdu; // subs w29,w29,#1
			uint32_t *back=p_++;BC(back,loopHead,1);
			*p_++=0x110007bdu; // add w29,w29,#1 (exclude final lap)
		}
		Imm(result,branch?ExitTaken|count:count);
		uint32_t *epilogue=p_;
		for(unsigned g=0;g<16;g++)if(dirty_&(1u<<g))
			*p_++=0xb9000000u|(RegBase()<<5)|(g<<10)|reg_[g];
		if(writeSR_)*p_++=0xb9000005u|(SRBase()<<5);
		if(repeat_){
			LdrW(8,MemBase(),40);
			*p_++=0x4b1d0108u; // sub w8,w8,w29
			*p_++=0x2a082800u; // orr w0,w0,w8,lsl #10
		}
		if(!Wide())*p_++=Mov(0,result);
		*p_++=0xd65f03c0u;
		if(notTaken){
			BC(notTaken,p_,(ops[body]&0x0200)?1:0);
			Imm(result,ExitNotTaken|(body+1));uint32_t *jump=p_++;B(jump,epilogue);
		}
		// Resume ordinary reads with the live validated idle page
		// pointer in x17. Do not rescue the exact idle address.
		for(unsigned i=0;i<idleCount_;i++){
			const auto &r=idle_[i];
			BC(r.at,p_,3); // b.lo handler
			*p_++=0x7130011fu;Guard(1,r.done); // cmp w8,#0xc00
			LdrX(17,MemBase(),48);
			*p_++=0xf100023fu;Guard(0,r.done);
			LdrW(8,MemBase(),56);
			*p_++=0x6b0800ffu;Guard(0,r.done);
			uint32_t *jump=p_++;B(jump,r.resume);
		}
		if(failed_)return false;
		uint32_t *stub[CompactMaxOps]={};
		for(unsigned i=0;i<fixCount_;i++){
			const unsigned d=fix_[i].done;
			if(!stub[d]){stub[d]=p_;Imm(result,d);uint32_t *jump=p_++;B(jump,epilogue);}
			BC(fix_[i].at,stub[d],fix_[i].cond);
		}
		for(unsigned i=0;i<watchCount_;i++){
			const auto &r=watch_[i];
			*r.at=0x35000008u|((uint32_t(p_-r.at)&0x7ffffu)<<5); // cbnz w8
			LdrX(6,MemBase(),72);
			*p_++=0xf86878d1u; // ldr x17,[x6,x8,lsl #3]
			*p_++=0x91000631u; // add x17,x17,#1
			*p_++=0xf82878d1u; // str x17,[x6,x8,lsl #3]
			if(fineAudit_){
				// Compact self-repeat stores may touch another body's
				// code. Maintain its fine generation as well as coarse.
				*p_++=0x53185d08u; // lsl w8,w8,#8
				*p_++=0x33083e08u; // bfxil w8,w16,#8,#8
				*p_++=0x11040108u; // add w8,w8,#256
				*p_++=0xf86878d1u;
				*p_++=0x91000631u;
				*p_++=0xf82878d1u;
			}
			uint32_t *jump=p_++;B(jump,r.resume);
		}
		return true;
	}
	// Resident C-3 regions share the same audited arithmetic/memory
	// emitter, but no helper calls or per-block hot GPR/SR round trip.
	static constexpr unsigned ResidentHotMask=0x801f,ResidentMaxWords=128*CompactMaxOps+512;
	static bool ResidentEligible(const uint16_t *ops,unsigned count,unsigned body,bool relative=false){
		unsigned mask=0;
		for(unsigned i=0;i<count;i++){
			if(i==body && body<count){
				if(GlobalDynamic(ops[i],relative) && ops[i]!=0x000b)mask|=1u<<((ops[i]>>8)&15);
			}else mask|=Footprint(ops[i]);
		}
		return __builtin_popcount(mask&~ResidentHotMask)<=7;
	}
	// Only operations with no callbacks or code mutations. The
	// first tier deliberately excludes stores, stack/system restore,
	// memory RMW, SR bank changes, and device rescue calls. The live
	// read-map/alignment/P4 guards are retained for every load.
	static bool V13Op(uint16_t op,bool slot=false){
		const unsigned top=op>>12,hi=op>>8,f=op&15,key=op&0xf0ff;
		if(slot)return (SafeSlot(op)||V11Slot(op)||Tier3Candidate(op)) &&
			!MemoryOp(op)&&!Tier2Memory(op)&&!IsDT(op)&&!PcRelative(op)&&
			!V4BStatus(op)&&GlobalSafeSlot(op,true,true);
		if(MemoryOp(op))return top==5||top==6;
		if(Tier2Memory(op))return hi==0x84||hi==0x85||
			(top==0&&f>=12&&f<=14)||(hi>=0xc4&&hi<=0xc6);
		if(V4BStatus(op)||V11Stack(op)||key==0x401e)return false;
		return GlobalCandidate(op,true,false,false);
	}
	static bool V13Mask(const uint16_t *ops,unsigned count,unsigned body,unsigned &mask){
		if(!count||count>16||body>count)return false;
		if(body<count){
			const auto op=ops[body];
			if(!Conditional(op)&&(op>>12)!=10)return false;
			if(count!=body+1+unsigned(Delayed(op)) ||
				(Delayed(op)&&!V13Op(ops[body+1],true)))return false;
		}
		for(unsigned i=0;i<count;i++){
			if(i==body)continue;
			if(!V13Op(ops[i],i>body))return false;
			mask|=Footprint(ops[i]);
		}
		// w15 is reserved for completed lap count. All other ABI
		// registers keep their resident assignments.
		return __builtin_popcount(mask&~ResidentHotMask)<=6;
	}
	// Build one layout across 2..4 distinct blocks, at most 48 ops.
	// No guest write/callback can change a validated stamp within
	// this invocation. A full lap needs one budget gate; exits
	// commit exactly the executed prefix and the union of bindings.
	bool BuildV13Loop(const V13Member *m,unsigned n,V13Build &out,bool compactRegion=false){
		if(n<2||n>4)return false;
		unsigned mask=0,total=0,worst=0,lapOps=0,lapCost=0;
		unsigned prefix[4][17]={},opBefore[4]={},costBefore[4]={};
		bool hotTaken[4]={};uint32_t hotPpc[4]={};
		for(unsigned k=0;k<n;k++){
			const auto &b=m[k];
			if(!b.stamp||b.pc&1||b.next!=m[(k+1)%n].pc||!V13Mask(b.ops,b.count,b.body,mask))return false;
			for(unsigned j=0;j<k;j++)if(m[j].pc==b.pc)return false;
			total+=b.count;if(total>48)return false;
			for(unsigned i=0;i<b.body;i++)prefix[k][i+1]=prefix[k][i]+GlobalExtra(b.ops[i],true);
			const bool term=b.body<b.count;
			const auto op=term?b.ops[b.body]:0;
			const uint32_t next=b.pc+2*(b.body+1),target=term?StaticTarget(op,next-2):b.pc+2*b.count;
			const unsigned takenCost=b.count+prefix[k][b.body]+(term?ExtraCycles(op):0)+
				(term&&Delayed(op)?GlobalExtra(b.ops[b.body+1],true):0);
			const unsigned fallCost=b.body+1+prefix[k][b.body];
			hotTaken[k]=b.next==target;
			if(!hotTaken[k]&&(!term||!Conditional(op)||b.next!=next))return false;
			hotPpc[k]=!term?b.next:(hotTaken[k]&&Delayed(op)?target:next);
			opBefore[k]=lapOps;costBefore[k]=lapCost;
			lapOps+=hotTaken[k]?b.count:b.body+1;
			lapCost+=hotTaken[k]?takenCost:fallCost;
			// Prefix uses the actual selected path, and must also
			// cover any alternate (longer) terminal outcome.
			const unsigned pathMax=costBefore[k]+(term&&Conditional(op)?(takenCost>fallCost?takenCost:fallCost):takenCost);
			if(pathMax>worst)worst=pathMax;
		}
		if(!lapCost||worst>255||!mask)return false;
		resident_=extended_=v13Region_=true;used_=mask;
		GlobalBuild g={};g.c42=true;g.paged=true;global_=&g;
		out={};out.bindings=__builtin_popcount(mask&~ResidentHotMask);
		out.lapOps=lapOps;out.lapCycles=lapCost;out.lapBlocks=n;
		auto store=[&](unsigned r,unsigned base,unsigned off){*p_++=0xb9000000u|((off/4)<<10)|(base<<5)|r;};
		auto flush=[&](){
			// Even not-yet-written members have initialized bindings.
			// On side/guard exits, writing these unchanged values is safe.
			const unsigned spill=used_&~ResidentHotMask;
			for(unsigned i=0;i<16;i++)if(spill&(1u<<i)){
				// STP Wt,Wt2,[x19,#i*4] for adjacent non-hot guest
				// registers. Both values were loaded at region entry.
				if(compactRegion && i+1<16 && (spill&(1u<<(i+1)))){
					*p_++=0x29000000u|(i<<15)|(R(i+1)<<10)|(19<<5)|R(i);
					++i;
				}else store(R(i),19,i*4);
			}
		};
		auto debit=[&](unsigned ops,unsigned cycles,unsigned blocks){
			if(ops)*p_++=0x11000063u|(ops<<10);
			if(cycles)*p_++=0x510003bdu|(cycles<<10);
			if(blocks)*p_++=0x11000084u|(blocks<<10);
		};
		auto increment=[&](unsigned off){
			LdrW(6,22,off);*p_++=0x110004c6u;store(6,22,off);
		};
		auto tally=[&](){
			LdrW(6,22,424);*p_++=0x0b0f00c6u;store(6,22,424);
		};
		auto cold=[&](uint32_t target,unsigned reason){
			Imm32(16,target);Imm(6,reason);store(6,22,248);*p_++=0xd65f03c0u;
		};
		auto fallback=[&](){
			out.fallback[out.fallbackCount++]=p_;*p_++=0x14000001u;
		};
		auto sideEdge=[&](uint32_t target){
			// Reuse the exact dynamic directory instead of manufacturing
			// new persistent side links. Ordinary target entry checks
			// its own token/generation and budget. No C++ trip on hit.
			Imm32(16,target);
			*p_++=0x53107e08u;LdrX(17,22,240);
			*p_++=0x8b080e31u;LdrX(17,17,0);
			auto *noPage=p_++;
			*p_++=0x53013e08u;*p_++=0x8b080e31u;LdrX(17,17,0);
			auto *noEntry=p_++;*p_++=0xd61f0220u;
			for(auto *b:{noPage,noEntry})*b=0xb4000011u|((uint32_t(p_-b)&0x7ffffu)<<5);
			cold(target,5);
		};
		*p_++=0xd50324dfu;
		uint32_t *stamps[4],*miss[8];
		for(unsigned k=0;k<n;k++){
			stamps[k]=p_++;*p_++=0xa9401e26u; // pinned token and generation
			*p_++=0xeb1400dfu;miss[k*2]=p_++; // cmp x6,x20 (coherent token)
			LdrX(17,17,16);LdrX(17,17,0);*p_++=0xeb1100ffu;miss[k*2+1]=p_++;
		}
		increment(420);Imm(15,0);
		for(unsigned i=0,h=9;i<16;i++){
			if(i<5)reg_[i]=23+i;
			else if(i==15)reg_[i]=28;
			else if(used_&(1u<<i))reg_[i]=h++;
		}
		const unsigned spill=used_&~ResidentHotMask;
		for(unsigned i=0;i<16;i++)if(spill&(1u<<i)){
			if(compactRegion && i+1<16 && (spill&(1u<<(i+1)))){
				// LDP Wt,Wt2,[x19,#i*4]
				*p_++=0x29400000u|(i<<15)|(R(i+1)<<10)|(19<<5)|R(i);
				++i;
			}else LdrW(R(i),19,i*4);
		}
		uint32_t *loop=p_;
		*p_++=0x710003bfu|(worst<<10);auto *budget=p_++;
		struct Exit {uint32_t *at;unsigned cond,k,ops,cycles;uint32_t pc,ppc;bool takenAlt;};
		Exit sides[4]={};unsigned ns=0,firstFix[5]={};
		for(unsigned k=0;k<n;k++){
			const auto &b=m[k];pc_=b.pc;firstFix[k]=fixCount_;
			memcpy(g.fastDT,b.fastDT,sizeof(g.fastDT));
			for(unsigned i=0;i<b.body;i++)if(!Emit(b.ops[i],i))return false;
			if(b.body==b.count){if(!compactRegion || k+1==n)Imm32(1,hotPpc[k]);continue;}
			const uint16_t op=b.ops[b.body];const uint32_t next=b.pc+2*(b.body+1),target=StaticTarget(op,next-2);
			const unsigned takenCost=b.count+prefix[k][b.body]+ExtraCycles(op)+
				(Delayed(op)?GlobalExtra(b.ops[b.body+1],true):0);
			const unsigned fallCost=b.body+1+prefix[k][b.body];
			if(Conditional(op)){
				*p_++=0x720000bfu; // decide T before the slot
				const unsigned cond=(op&0x0200)?1:0;
				auto *branch=p_++;
				if(hotTaken[k])sides[ns++]={branch,cond,k,b.body+1,fallCost,next,next,false};
				else{
					sides[ns++]={branch,cond^1u,k,b.count,takenCost,target,Delayed(op)?target:next,true};
					if(!compactRegion || k+1==n)Imm32(1,hotPpc[k]);
					continue;
				}
			}
			Imm32(16,target);store(16,21,0);
			if(Delayed(op)&&!Emit(b.ops[b.body+1],b.body+1))return false;
			// w1 is the resident PPC publication register. The read-only
			// body never consumes it. Keep the closing member's PPC on
			// the hot path (budget/next lap), reconstruct intermediate
			// member boundaries only if a guard exits there.
			if(!compactRegion || k+1==n)Imm32(1,hotPpc[k]);
		}
		firstFix[n]=fixCount_;
		debit(lapOps,lapCost,n);
		*p_++=0x110005efu; // add w15,w15,#1
		B(p_,loop);++p_;
		BC(budget,p_,3);flush();tally();increment(436);fallback();
		// Every side has exactly the incoming layout and completed
		// prefix. Emit the alternate taken slot only on that path.
		for(unsigned j=0;j<ns;j++){
			const auto &e=sides[j];const auto &b=m[e.k];
			BC(e.at,p_,e.cond);pc_=b.pc;
			if(e.takenAlt){
				Imm32(16,e.pc);store(16,21,0);
				if(Delayed(b.ops[b.body])&&!Emit(b.ops[b.body+1],b.body+1))return false;
			}
			Imm32(1,e.ppc);
			debit(opBefore[e.k]+e.ops,costBefore[e.k]+e.cycles,e.k+1);
			flush();tally();increment(428);sideEdge(e.pc);
		}
		// Slots are pure; all guarded instructions belong to a member
		// body, and guards occur before that operation mutates state.
		if(fixCount_!=firstFix[n]||idleCount_||p4Count_||watchCount_||exactCount_||literalCount_||failed_)return false;
		for(unsigned k=0;k<n;k++){
			const auto &b=m[k];
			uint32_t *stub[17][GuardKinds]={};
			for(unsigned i=firstFix[k];i<firstFix[k+1];i++){
				const auto &f=fix_[i];const unsigned d=f.done,kind=f.kind;
				if(d>b.body)return false;
				if(!stub[d][kind]){
					stub[d][kind]=p_;
					store(16,22,308);
					debit(opBefore[k]+d,costBefore[k]+d+prefix[k][d],k);
					if(d)Imm32(1,b.pc+2*d);
					else if(compactRegion && k)Imm32(1,hotPpc[k-1]);
					flush();tally();increment(432);cold(b.pc+2*d,20+kind);
				}
				BC(f.at,stub[d][kind],f.cond);
			}
		}
		for(unsigned k=0;k<n*2;k++)BC(miss[k],p_,1);
		increment(440);fallback(); // no guest state changed before entry gate
		if((p_-stamps[0])&1)*p_++=0xd503201fu;
		for(unsigned k=0;k<n;k++){
			*stamps[k]=0x58000011u|((uint32_t(p_-stamps[k])&0x7ffffu)<<5);
			const uint64_t ptr=(uintptr_t)m[k].stamp;*p_++=uint32_t(ptr);*p_++=uint32_t(ptr>>32);
		}
		return !failed_;
	}
	// V9: a resident multi-exit literal decompressor. The caller has
	// decoded the complete twelve-word live shape, proved R==F for
	// DT lookahead and registered its code with the ordinary fences.
	// No C calls, guest-PC special cases, or speculative memory writes.
	bool BuildV9Literal(const uint16_t *ops,uint32_t pc,const uint8_t *regs,GlobalBuild &g){
		if(!g.trusted || g.v4cReuse || g.v4cStitch)return false;
		resident_=extended_=true;pc_=pc;global_=&g;
		for(unsigned i=0;i<7;i++){
			if(regs[i]>=16 || (used_&(1u<<regs[i])))return false;
			used_|=1u<<regs[i];
		}
		dirty_=used_;
		auto add=[&](unsigned d,unsigned a,unsigned b,unsigned shift=0){*p_++=0x0b000000u|(b<<16)|(shift<<10)|(a<<5)|d;};
		auto sub=[&](unsigned d,unsigned a,unsigned b){*p_++=0x4b000000u|(b<<16)|(a<<5)|d;};
		auto addi=[&](unsigned d,unsigned a,unsigned n){*p_++=0x11000000u|(n<<10)|(a<<5)|d;};
		auto subi=[&](unsigned d,unsigned a,unsigned n){*p_++=0x51000000u|(n<<10)|(a<<5)|d;};
		auto cmp=[&](unsigned a,unsigned b){*p_++=0x6b00001fu|(b<<16)|(a<<5);};
		auto cmpi=[&](unsigned a,unsigned n){*p_++=0x7100001fu|(n<<10)|(a<<5);};
		auto ubfx=[&](unsigned d,unsigned a,unsigned lo,unsigned n){*p_++=0x53000000u|(lo<<16)|((lo+n-1)<<10)|(a<<5)|d;};
		auto csel=[&](unsigned d,unsigned a,unsigned b,unsigned cond){*p_++=0x1a800000u|(b<<16)|(cond<<12)|(a<<5)|d;};
		auto shift=[&](unsigned d,unsigned a,unsigned b){*p_++=0x1ac02000u|(b<<16)|(a<<5)|d;};
		auto store=[&](unsigned r,unsigned base,unsigned off){*p_++=0xb9000000u|((off/4)<<10)|(base<<5)|r;};
		auto ea=[&](unsigned a){store(a,21,0);};
		auto setT=[&](unsigned t){Imm(7,t);*p_++=0x330000e5u;};
		auto flush=[&](){for(unsigned i=0;i<16;i++)if((dirty_&~ResidentHotMask)&(1u<<i))store(R(i),19,4*i);};
		auto cold=[&](uint32_t dest,unsigned why){Imm32(16,dest);Imm(6,why);store(6,22,248);*p_++=0xd65f03c0u;};
		auto edge=[&](uint32_t dest){
			flush();unsigned i=g.count++;
			g.v4cSafeEdge[i]=false;g.patch[i]=p_;g.target[i]=dest;
			*p_++=0x14000001u;cold(dest,g.paged?5:2);
		};
		auto record=[&](unsigned calls){
			// w6=rounds, w7=guest ops, w8=cycles. Preserve both
			// normal native accounting and separate literal coverage.
			add(3,3,7);sub(29,29,8);addi(4,4,calls);
			LdrW(16,22,392);addi(16,16,calls);store(16,22,392);
			LdrW(16,22,396);add(16,16,6);store(16,22,396);
			LdrW(16,22,400);add(16,16,7);store(16,22,400);
		};
		auto lapCosts=[&](unsigned opDiscount,unsigned cycleDiscount){
			add(7,6,6,1);add(8,6,7,2); // 13 * laps
			*p_++=0x531e7400u|(7<<5)|7; // lsl w7,w7,#2 = 12*laps
			if(opDiscount)subi(7,7,opDiscount);
			if(cycleDiscount)subi(8,8,cycleDiscount);
		};
		auto debitLaps=[&](unsigned opDiscount,unsigned cycleDiscount){lapCosts(opDiscount,cycleDiscount);record(1);};
		uint32_t *fails[24];unsigned failCond[24],nf=0;
		auto fail=[&](unsigned cond){fails[nf]=p_++;failCond[nf++]=cond;};
		*p_++=0xd50324dfu; // BTI jc
		uint32_t *stamp=p_++;
		*p_++=0xa9401e26u;
		if(g.frameToken){LdrX(8,22,288);*p_++=0xeb0800dfu;}
		else *p_++=0xeb1400dfu;
		uint32_t *epochMiss=p_++;
		LdrX(17,17,16);LdrX(17,17,0);*p_++=0xeb1100ffu;
		uint32_t *genMiss=p_++;
		for(unsigned i=0,h=9;i<16;i++){
			if(i<5)reg_[i]=23+i;
			else if(i==15)reg_[i]=28;
			else if(used_&(1u<<i)){reg_[i]=h++;LdrW(R(i),19,i*4);}
		}
		const unsigned flag=R(regs[0]),src=R(regs[1]),dst=R(regs[2]),
			value=R(regs[3]),count=R(regs[4]),bits=R(regs[5]),temp=R(regs[6]);
		const uint32_t flagExit=pc+6+int32_t(int8_t(ops[1]))*2,
			countExit=pc+16+int32_t(int8_t(ops[6]))*2,bitExit=pc+24;
		// Negative flags perform the original read-only two-op exit.
		cmpi(flag,0);uint32_t *negative=p_++;
		cmpi(flag,127);fail(8);cmpi(count,0);fail(0);
		// The usual flag byte contains at most eight live bits. Long
		// zero-flag runs and unusual counters remain in the C++ kernel.
		cmpi(bits,0);fail(0);cmpi(bits,8);fail(8);
		cmp(count,bits);csel(6,count,bits,9);
		*p_++=0x5ac01007u|(flag<<5); // clz w7,wFlag
		subi(7,7,24);cmp(6,7);csel(6,6,7,9);
		add(7,6,6,1);add(7,6,7,2);
		cmp(29,7);fail(3); // exact short tail falls back before writes
		auto map=[&](unsigned a,unsigned host,bool write){
			ubfx(7,a,29,3);cmpi(7,7);fail(0); // P4
			ubfx(7,a,24,5);cmpi(7,12);fail(1); // only CV1000 RAM
			ubfx(7,a,0,16);Imm(8,65528);cmp(7,8);fail(8); // max 8 bytes
			ubfx(8,a,16,13);
			if(write){
				LdrX(7,22,64);*p_++=0xf10000ffu;fail(0); // watch required
				*p_++=0x386868e7u; // ldrb w7,[x7,x8]
				cmpi(7,0);fail(1); // any watched/opaque alias uses C++
			}
			LdrX(host,22,write?16:0);
			*p_++=0xf8687800u|(host<<5)|host; // ldr xHost,[xHost,x8,lsl #3]
			*p_++=0xf100201fu|(host<<5);fail(3); // handler index < 8
		};
		map(src,16,false);map(dst,17,true);
		*p_++=Mov(8,6); // remaining copy bytes
		auto *loop=p_;
		ubfx(7,src,0,16);*p_++=0x520000e7u; // eor w7,w7,#1
		*p_++=0x38e76a00u|value; // ldrsb wValue,[x16,x7]
		ubfx(7,dst,0,16);*p_++=0x520000e7u;
		*p_++=0x38276a20u|value; // strb wValue,[x17,x7]
		addi(src,src,1);addi(dst,dst,1);
		*p_++=0x71000508u; // subs w8,w8,#1
		auto *again=p_++;BC(again,loop,1);
		sub(count,count,6);cmpi(count,0);uint32_t *countDone=p_++;
		shift(temp,flag,6);*p_++=0x13001c00u|(temp<<5)|flag;
		sub(bits,bits,6);cmpi(bits,0);uint32_t *bitDone=p_++;
		// The only other admitted stop is a negative shifted flag.
		setT(0);Imm32(1,pc);ea(1);
		uint32_t *shortTail,*combined=NULL;
		if(g.v10Literal){
			// A positive run ending on a negative flag used to update
			// six resident counters twice. Fold both exits into one
			// debit, retaining the original two-entry statistics.
			lapCosts(0,0);sub(16,29,8);cmpi(16,4);shortTail=p_++;
			addi(7,7,2);addi(8,8,4);record(2);
			Imm32(1,pc+4);Imm32(7,flagExit);ea(7);combined=p_++;
		}else{
			debitLaps(0,0);cmpi(29,4);shortTail=p_++;
		}
		uint32_t *negativePath=p_;
		BC(negative,negativePath,11);
		cmpi(29,4);fail(3);
		setT(0);Imm32(1,pc+4);Imm32(7,flagExit);ea(7);
		Imm(6,0);Imm(7,2);Imm(8,4);record(1);
		if(combined)B(combined,p_);
		edge(flagExit);
		BC(countDone,p_,0);
		subi(7,6,1);shift(temp,flag,7);
		*p_++=0x13001c00u|(temp<<5)|flag;sub(bits,bits,7);
		setT(1);Imm32(1,countExit);ea(1);
		debitLaps(4,4);edge(countExit);
		BC(bitDone,p_,0);
		setT(1);Imm32(1,bitExit);subi(7,dst,1);ea(7);
		debitLaps(0,1);edge(bitExit);
		BC(shortTail,p_,3);if(g.v10Literal)debitLaps(0,0);flush();cold(pc,3);
		// All positive guards precede the first load/store and all
		// guest mutations. A failed negative budget likewise leaves
		// state unchanged (the post-copy path already checked it).
		for(unsigned i=0;i<nf;i++)BC(fails[i],p_,failCond[i]);
		cold(pc,28);
		BC(epochMiss,p_,1);BC(genMiss,p_,1);cold(pc,1);
		if((p_-stamp)&1)*p_++=0xd503201fu;
		*stamp=0x58000011u|((uint32_t(p_-stamp)&0x7ffffu)<<5);
		const uint64_t ptr=(uintptr_t)g.stamp;*p_++=uint32_t(ptr);*p_++=uint32_t(ptr>>32);
		g.v4cReloadMask=used_&~ResidentHotMask;g.v4cDirtyMask=dirty_&~ResidentHotMask;
		return g.count==3;
	}
	// V10: five-op counted copy, including forward-overlapping LZ
	// copies. Full runs only; short budget, uncertain maps, watched
	// destinations and page crossings retain the original kernel.
	// Delayed BF/S falls through to the *unexecuted* slot on its
	// terminal lap. Never speculatively execute that instruction.
	bool BuildV10Copy(uint32_t pc,const uint8_t *regs,unsigned width,bool delayed,GlobalBuild &g){
		if(!g.trusted || g.v4cReuse || g.v4cStitch ||
			(width!=1 && width!=2 && width!=4))return false;
		resident_=extended_=true;pc_=pc;global_=&g;
		for(unsigned i=0;i<4;i++){
			if(regs[i]>=16 || (used_&(1u<<regs[i])))return false;
			used_|=1u<<regs[i];
		}
		dirty_=used_;
		auto add=[&](unsigned d,unsigned a,unsigned b,unsigned shift=0){*p_++=0x0b000000u|(b<<16)|(shift<<10)|(a<<5)|d;};
		auto addi=[&](unsigned d,unsigned a,unsigned n){*p_++=0x11000000u|(n<<10)|(a<<5)|d;};
		auto subi=[&](unsigned d,unsigned a,unsigned n){*p_++=0x51000000u|(n<<10)|(a<<5)|d;};
		auto cmp=[&](unsigned a,unsigned b){*p_++=0x6b00001fu|(b<<16)|(a<<5);};
		auto cmpi=[&](unsigned a,unsigned n){*p_++=0x7100001fu|(n<<10)|(a<<5);};
		auto ubfx=[&](unsigned d,unsigned a,unsigned lo,unsigned n){*p_++=0x53000000u|(lo<<16)|((lo+n-1)<<10)|(a<<5)|d;};
		auto store=[&](unsigned r,unsigned base,unsigned off){*p_++=0xb9000000u|((off/4)<<10)|(base<<5)|r;};
		auto cold=[&](uint32_t dest,unsigned why){Imm32(16,dest);Imm(6,why);store(6,22,248);*p_++=0xd65f03c0u;};
		uint32_t *fails[24];unsigned conds[24],nf=0;
		auto fail=[&](unsigned cond){fails[nf]=p_++;conds[nf++]=cond;};
		*p_++=0xd50324dfu;
		uint32_t *stamp=p_++;
		*p_++=0xa9401e26u;
		if(g.frameToken){LdrX(8,22,288);*p_++=0xeb0800dfu;}
		else *p_++=0xeb1400dfu;
		uint32_t *epochMiss=p_++;
		LdrX(17,17,16);LdrX(17,17,0);*p_++=0xeb1100ffu;
		uint32_t *genMiss=p_++;
		for(unsigned i=0,h=9;i<16;i++){
			if(i<5)reg_[i]=23+i;
			else if(i==15)reg_[i]=28;
			else if(used_&(1u<<i)){reg_[i]=h++;LdrW(R(i),19,i*4);}
		}
		const unsigned src=R(regs[0]),dst=R(regs[1]),value=R(regs[2]),count=R(regs[3]);
		const unsigned shift=width==1?0:width==2?1:2;
		cmpi(count,0);fail(0);Imm(6,4096);cmp(count,6);fail(8);
		// cost = 6*n-2 (delayed) or 7*n-2 (ordinary).
		add(7,count,count,1);add(7,delayed?31:count,7,1);subi(7,7,2);
		cmp(29,7);fail(3);
		add(6,31,count,shift); // bytes, unchanged until both maps resolve
		auto map=[&](unsigned a,unsigned host,bool write){
			ubfx(7,a,29,3);cmpi(7,7);fail(0);
			ubfx(7,a,24,5);cmpi(7,12);fail(1);
			if(shift){ubfx(7,a,0,shift);cmpi(7,0);fail(1);}
			ubfx(7,a,0,16);add(7,7,6);Imm32(8,65536);cmp(7,8);fail(8);
			ubfx(8,a,16,13);
			if(write){
				LdrX(7,22,64);*p_++=0xf10000ffu;fail(0);
				*p_++=0x386868e7u;cmpi(7,0);fail(1);
			}
			LdrX(host,22,write?16:width==4?8:0);
			*p_++=0xf8687800u|(host<<5)|host;
			*p_++=0xf100201fu|(host<<5);fail(3);
		};
		map(src,16,false);map(dst,17,true);
		*p_++=Mov(8,count);
		auto *loop=p_;
		ubfx(7,src,0,16);
		if(width==1)*p_++=0x520000e7u;
		// Byte/word loads sign extend; long copies keep host word order
		// until the final register value. Each load precedes its store.
		*p_++=(width==1?0x38e76a00u:width==2?0x78e76a00u:0xb8676a00u)|value;
		ubfx(7,dst,0,16);
		if(width==1)*p_++=0x520000e7u;
		*p_++=(width==1?0x38276a20u:width==2?0x78276a20u:0xb8276a20u)|value;
		addi(src,src,width);addi(dst,dst,width);
		*p_++=0x71000508u;auto *again=p_++;BC(again,loop,1);
		if(width==4)*p_++=0x13804000u|(value<<16)|(value<<5)|value;
		subi(7,dst,width);store(7,21,0); // final store EA
		if(delayed)subi(dst,dst,width); // terminal slot still pending as normal op
		add(7,count,count,2); // 5*n
		if(delayed)subi(7,7,1);
		add(8,count,count,1);add(8,delayed?31:count,8,1);subi(8,8,2);
		add(3,3,7);*p_++=0x4b0803bdu;addi(4,4,1);
		LdrW(16,22,404);addi(16,16,1);store(16,22,404);
		LdrW(16,22,408);add(16,16,count);store(16,22,408);
		LdrW(16,22,412);add(16,16,7);store(16,22,412);
		Imm(count,0);Imm(7,1);*p_++=0x330000e5u;
		for(unsigned i=0;i<16;i++)if((dirty_&~ResidentHotMask)&(1u<<i))store(R(i),19,i*4);
		const uint32_t next=pc+(delayed?8:10);Imm32(1,next);
		g.count=1;g.v4cSafeEdge[0]=false;g.patch[0]=p_;g.target[0]=next;
		*p_++=0x14000001u;cold(next,g.paged?5:2);
		for(unsigned i=0;i<nf;i++)BC(fails[i],p_,conds[i]);
		cold(pc,29);BC(epochMiss,p_,1);BC(genMiss,p_,1);cold(pc,1);
		if((p_-stamp)&1)*p_++=0xd503201fu;
		*stamp=0x58000011u|((uint32_t(p_-stamp)&0x7ffffu)<<5);
		const uint64_t ptr=(uintptr_t)g.stamp;*p_++=uint32_t(ptr);*p_++=uint32_t(ptr>>32);
		g.v4cReloadMask=used_&~ResidentHotMask;g.v4cDirtyMask=dirty_&~ResidentHotMask;
		return true;
	}
	bool BuildResident(const uint16_t *ops,unsigned count,uint32_t pc,unsigned body,
			const uint32_t *pcs,unsigned nPC,ResidentFixup *edges,unsigned &nEdge,
			bool hasPrediction=false,uint32_t prediction=0,GlobalBuild *global=NULL){
		const bool relative=global&&global->c44;
		if(!count||count>CompactMaxOps||!ResidentEligible(ops,count,body,relative))return false;
		resident_=extended_=true;pc_=pc;global_=global;
		const bool terminal=body<count;
		if(terminal && (!GlobalTerminal(ops[body],relative) ||
			count!=body+1+unsigned(Delayed(ops[body])) ||
			(Delayed(ops[body])&&!(global?GlobalSafeSlot(ops[body+1],global->c42,global->v11Slots):SafeSlot(ops[body+1])))))return false;
		for(unsigned i=0;i<count;i++){
			if(terminal && i==body){
				if(GlobalDynamic(ops[i],relative) && ops[i]!=0x000b)used_|=1u<<((ops[i]>>8)&15);
			}else{
				if(!(global?GlobalCandidate(ops[i],global->c42,global->v4bSR,global->v11Stack):ExtendedCandidate(ops[i])))return false;
				used_|=Footprint(ops[i]);
			}
		}
		auto member=[&](uint32_t target){
			for(unsigned i=0;i<nPC;i++)if(pcs[i]==target)return true;
			return false;
		};
		auto reason=[&](unsigned why){
			if(global){Imm(6,why);*p_++=0xb900fac6u;} // str w6,[x22,#248]
		};
		auto cold=[&](uint32_t target,unsigned why=2){Imm32(16,target);reason(why);*p_++=0xd65f03c0u;};
		auto flush=[&](){
			for(unsigned g=0;g<16;g++)if((dirty_&~ResidentHotMask)&(1u<<g))
				*p_++=0xb9000000u|(19<<5)|(g<<10)|reg_[g];
		};
		auto edge=[&](uint32_t target,unsigned why=5,bool reuseSafe=true){
			if(global){
				if(global->count>=3){failed_=true;return;}
				const unsigned e=global->count;
				global->v4cSafeEdge[e]=reuseSafe;
				if(auto *profile=global->v4cProfile[e]){
					// Diagnostic only: count actual transfers, classified by
					// the current patch mode. No guest register/flags touched.
					const uint64_t a=(uintptr_t)profile;
					for(unsigned i=0;i<4;i++)
						*p_++=(i?0xf2800000u:0xd2800000u)|(i<<21)|
							(uint32_t((a>>(16*i))&65535)<<5)|6;
					LdrW(7,6,24);
					*p_++=0x8b070cc6u; // add x6,x6,x7,lsl #3
					LdrX(7,6,0);
					*p_++=0x910004e7u; // add x7,x7,#1
					*p_++=0xf90000c7u; // str x7,[x6]
				}
				global->patch[e]=p_;global->target[global->count++]=target;
				*p_++=0x14000001u; // initially branch to its own cold tail
				if(global->v4cStitch && reuseSafe){
					// Safe default path: complete the writeback before
					// the ordinary target entry or the original cold exit.
					flush();
					global->v4cNormalPatch[e]=p_;
					*p_++=0x14000001u;
				}
				cold(target,global->paged?why:2);
			}else if(member(target)){edges[nEdge++]={p_,target,false};*p_++=0x14000000u;}
			else cold(target);
		};
		// Dynamic PC -> guarded global entry. Collisions/misses are safe.
		auto dynamicEdge=[&](unsigned why=6){
			if(global->paged){
				// Exact virtual page and halfword index, no alias or hash
				// collision. Odd PCs and absent entries exit to C++.
				uint32_t *odd=p_++;
				*p_++=0x53107e08u; // lsr w8,w16,#16
				LdrX(17,MemBase(),240);
				*p_++=0x8b080e31u; // add x17,x17,x8,lsl #3
				LdrX(17,17,0);
				uint32_t *missingPage=p_++;
				*p_++=0x53013e08u; // ubfx w8,w16,#1,#15
				*p_++=0x8b080e31u;
				LdrX(17,17,0);
				uint32_t *missingEntry=p_++;
				*p_++=0xd61f0220u;
				*odd=0x37000010u|((uint32_t(p_-odd)&0x3fffu)<<5); // tbnz w16,#0
				for(auto *miss:{missingPage,missingEntry})*miss=0xb4000011u|((uint32_t(p_-miss)&0x7ffffu)<<5);
				reason(why);*p_++=0xd65f03c0u;return;
			}
			*p_++=0x53017e08u; // lsr w8,w16,#1
			*p_++=0x12003108u; // and w8,w8,#8191
			LdrX(17,MemBase(),240);
			*p_++=0x8b081231u; // add x17,x17,x8,lsl #4
			*p_++=0xb9400226u;
			*p_++=0x6b1000dfu; // cmp w6,w16
			uint32_t *miss=p_++;
			LdrX(17,17,8);
			uint32_t *empty=p_++;
			*p_++=0xd61f0220u; // br x17
			BC(miss,p_,1);
			*empty=0xb4000011u|((uint32_t(p_-empty)&0x7ffffu)<<5);
			reason(2);*p_++=0xd65f03c0u;
		};
		auto debit=[&](unsigned opsDone,unsigned cost,bool complete){
			if(opsDone)*p_++=0x11000063u|(opsDone<<10); // add w3,w3,#ops
			if(cost)*p_++=0x510003bdu|(cost<<10); // sub w29,w29,#cost
			if(complete)*p_++=0x11000484u; // add w4,w4,#1
		};
		uint32_t *rasAdr=NULL;uint32_t rasGuest=0;
		auto rasPush=[&](uint32_t ret){
			if(!global && !member(ret))return;
			*p_++=0x7100201fu; // cmp w0,#8
			uint32_t *full=p_++;
			*p_++=0x910182d1u; // add x17,x22,#96
			*p_++=0x8b001231u; // add x17,x17,x0,lsl #4
			*p_++=0xb9000222u; // str w2,[x17]
			if(global){rasAdr=p_;rasGuest=ret;}
			else edges[nEdge++]={p_,ret,true};
			*p_++=0x10000010u; // ADR x16, continuation
			*p_++=0xf9000630u; // str x16,[x17,#8]
			*p_++=0x11000400u; // add w0,w0,#1
			BC(full,p_,2);
		};
		auto rasReturn=[&](){
			uint32_t *empty=p_++;
			*p_++=0x51000400u; // sub w0,w0,#1
			*p_++=0x910182d1u;
			*p_++=0x8b001231u;
			*p_++=0xb9400226u; // ldr w6,[x17]
			*p_++=0x6b1000dfu; // cmp w6,w16
			uint32_t *miss=p_++;
			*p_++=0xf9400631u; // ldr x17,[x17,#8]
			*p_++=0xd61f0220u; // br x17
			*empty=0x34000000u|((uint32_t(p_-empty)&0x7ffffu)<<5);
			BC(miss,p_,1);
			if(global)dynamicEdge(8);else *p_++=0xd65f03c0u;
		};
		// All incoming B/BR/RAS edges hit the same validity and cycle gate.
		// V4C may reuse matching scratch GPR bindings on a direct static
		// edge. The source has already flushed; the target still checks
		// its own stamp, live generation and cycle budget before any op.
		auto loadBindings=[&](){
			for(unsigned g=0,h=9;g<16;g++){
				if(g<5)reg_[g]=23+g;
				else if(g==15)reg_[g]=28;
				else if(used_&(1u<<g)){
					reg_[g]=h++;
					LdrW(reg_[g],19,g*4);
				}
			}
		};
		*p_++=0xd50324dfu;
		if(global){
			global->v4cReloadMask=used_&~ResidentHotMask;
			if(global->v4cReuse){
				loadBindings();
				if(global->v4cReloadMask || global->v4cStitch)global->v4cReuseEntry=p_;
			}
		}
		uint32_t *stampLoad=NULL,*epochMiss=NULL,*genMiss=NULL;
		if(global){
			stampLoad=p_++; // ldr x17, literal address of pinned stamp
			*p_++=0xa9401e26u; // ldp x6,x7,[x17]
			if(global->frameToken){LdrX(8,MemBase(),288);*p_++=0xeb0800dfu;}
			else if(global->trusted)*p_++=0xeb1400dfu; // cmp x6,x20 (trusted fence)
			else{LdrX(8,MemBase(),264);*p_++=0xeb0800dfu;} // invocation-local unknown backing
			epochMiss=p_++;
			LdrX(17,17,16);LdrX(17,17,0);
			*p_++=0xeb1100ffu; // cmp x7,x17 (live generation)
			genMiss=p_++;
		}
		unsigned prefix[CompactMaxOps+1]={};
		for(unsigned i=0;i<body;i++)prefix[i+1]=prefix[i]+(global?GlobalExtra(ops[i],global->c42,global->v11Stack):0);
		const unsigned slotExtra=global && terminal && Delayed(ops[body])?
			GlobalExtra(ops[body+1],global->c42,global->v11Stack):0;
		const unsigned worst=count+prefix[body]+(terminal?ExtraCycles(ops[body]):0)+slotExtra;
		if(global && global->v11Slots && terminal && Delayed(ops[body]) &&
			V11Slot(ops[body+1])&&!GlobalSafeSlot(ops[body+1],global->c42))
			++global->v11SlotCount;
		*p_++=0x710003bfu|(worst<<10); // cmp w29,#maxCost
		uint32_t *budget=p_++;
		if(!global || !global->v4cReuse)loadBindings();
		const bool fusion=global && global->v8Fusion;
		for(unsigned i=0;i<body;i++){
			if(global && global->v11Stack){
				const unsigned base=V11RestoreBase(ops[i]);
				if(base<16){
					unsigned n=1;
					while(n<8 && i+n<body && V11RestoreBase(ops[i+n])==base)++n;
					if(n>1||V11Stack(ops[i])){
						EmitV11Restore(ops+i,n,i,base);
						global->v11StackWords+=n;
						if(n>1)++global->v11StackRuns;
						i+=n-1;continue;
					}
				}
			}
			if(fusion && i+1<body && EmitV8Pair(ops[i],ops[i+1])){
				++global->v8Pairs;++i;continue;
			}
			if(!Emit(ops[i],i))return false;
		}
		const int knownT=fusion && terminal && body && Conditional(ops[body])?
			V8CompareCondition(ops[body-1]):-1;
		if(knownT>=0)++global->v8Branches;
		uint32_t *notTaken=terminal?EmitTerminal(ops[body],ops,body,count,knownT):NULL;
		if(failed_)return false;
		if(global)global->v4cDirtyMask=dirty_&~ResidentHotMask;
		// In stitch mode static edges own writeback. Dynamic transfers
		// and legacy mode still commit all non-hot registers here.
		if(!global || !global->v4cStitch ||
			(terminal && GlobalDynamic(ops[body],relative)))flush();
		debit(count,worst,true);
		if(!terminal){
			Imm32(1,pc+count*2);edge(pc+count*2,global&&global->c42?global->sequentialReason:7);
		}else{
			const uint16_t op=ops[body];
			const uint32_t next=pc+(body+1)*2;
			if(GlobalDynamic(op,relative)){
				// Dynamic target is captured before the slot modifies Rn.
				*p_++=Mov(1,16);
				if(GlobalCall(op,relative))Imm32(2,next+2);
				if(op==0x000b)rasReturn();
				else if(global){
					if(GlobalCall(op,relative)){*p_++=Mov(8,16);rasPush(next+2);*p_++=Mov(16,8);}
					dynamicEdge();
				}else{
					if(hasPrediction && member(prediction)){
						Imm32(6,prediction);
						*p_++=0x6b06021fu; // cmp w16,w6, actual captured target
						uint32_t *miss=p_++;
						if(Call(op))rasPush(next+2);
						edge(prediction);
						BC(miss,p_,1);
					}
					// Misses train a bounded monomorphic prediction on exit.
					// Actual guest target and PR have already been committed.
					Imm32(6,(pc+body*2)|1u);
					*p_++=0xb900e2c6u; // str w6,[x22,#224]
					*p_++=0xb900e6d0u; // str w16,[x22,#228]
					*p_++=0xd65f03c0u;
				}
			}else{
				const uint32_t target=StaticTarget(op,pc+body*2);
				Imm32(1,Delayed(op)?target:next);
				if(Call(op)){Imm32(2,next+2);if(global||member(target))rasPush(next+2);}
				edge(target);
			}
			if(notTaken){
				BC(notTaken,p_,knownT>=0?unsigned(knownT^((op&0x0200)?0:1)):((op&0x0200)?1:0));
				if(!global || !global->v4cStitch)flush();
				debit(body+1,body+1+prefix[body],true);Imm32(1,next);edge(next);
			}
		}
		BC(budget,p_,3);
		if(global && global->v4cStitch)flush(); // incoming carried dirty values
		cold(pc,3);
		auto ioCall=[&](unsigned mode,unsigned done,unsigned kind,uint32_t *resume){
			*p_++=0xf900aadeu; // save resident link
			Imm(8,mode);LdrX(6,MemBase(),328);
			*p_++=0xd63f00c0u; // blr x6, shared cold resolver
			*p_++=0xf940aadeu; // restore resident link before any exit
			*p_++=0xf100023fu;Guard(0,done,kind);
			uint32_t *jump=p_++;B(jump,resume);
		};
		for(unsigned i=0;i<p4Count_;i++){
			const auto &r=p4_[i];BC(r.at,p_,0);
			ioCall(8|r.size,r.done,GuardP4,r.resume);
		}
		for(unsigned i=0;i<idleCount_;i++){
			const auto &r=idle_[i];
			BC(r.at,p_,3);
			if(r.mode==4){ioCall(4,r.done,GuardHandler,r.resume);continue;}
			auto idleRead=[&](){
				LdrX(17,MemBase(),48);
				*p_++=0xf100023fu;Guard(0,r.done,GuardHandler);
				LdrW(8,MemBase(),56);
				*p_++=0x6b0800ffu;Guard(0,r.done,GuardHandler);
				uint32_t *jump=p_++;B(jump,r.resume);
			};
			if(global && global->c48InlineIdle){
				// Restore the high-traffic C46 inline idle-page rescue.
				// The per-entry pointer proves handler identity/backing.
				*p_++=0x7130011fu;uint32_t *notIdle=p_++;
				idleRead();BC(notIdle,p_,1);
			}
			if(global && (global->c47IO || global->c48DMA)){
				ioCall(2,r.done,GuardHandler,r.resume);continue;
			}
			if(global && global->c48InlineIdle)Guard(14,r.done,GuardHandler);
			else{
				*p_++=0x7130011fu;Guard(1,r.done,GuardHandler);
				idleRead();
			}
		}
		// Only a store into an occupied cell takes this cold path.
		// Preserve guest address w16, aligned offset w7 and host base
		// x17. For long stores both aligned halfwords fit one byte.
		for(unsigned i=0;i<exactCount_;i++){
			const auto &r=exact_[i];
			BC(r.at,p_,1);
			if(global && global->c47Compact){
				*p_++=0x531c6d08u; // lsl w8,w8,#4; physical cell -> bitmap byte
			}else{
				*p_++=0x12007208u; // and w8,w16,#AM
				*p_++=0x53107d08u; // lsr w8,w8,#16
				LdrX(6,MemBase(),64);
				*p_++=0x386868c8u; // watch ID
				*p_++=0x53144d08u; // lsl w8,w8,#12
			}
			*p_++=0x33043ce8u; // bfxil w8,w7,#4,#12
			LdrX(6,MemBase(),296);
			*p_++=0x386868c8u; // exact occupancy byte
			*p_++=0x53010ce6u; // ubfx w6,w7,#1,#3
			*p_++=0x1ac62508u; // lsr w8,w8,w6
			*p_++=r.size==2?0x7200051fu:0x7200011fu;
			Guard(1,r.done,GuardWatch);
			LdrW(6,MemBase(),304);
			*p_++=0x110004c6u;*p_++=0xb90132c6u; // precise store count
			uint32_t *jump=p_++;B(jump,r.resume);
		}
		if(failed_)return false;
		uint32_t *stub[CompactMaxOps][GuardKinds]={};
		uint32_t *shared[CompactMaxOps*GuardKinds];unsigned nShared=0;
		for(unsigned i=0;i<fixCount_;i++){
			const unsigned d=fix_[i].done;
			const unsigned k=global && global->c46?fix_[i].kind:0;
			if(!stub[d][k]){
				stub[d][k]=p_;
				if(global && global->c47Compact){
					// All partial exits share the same flush/PC/cycle tail.
					// Encoded cost fits 8 bits for <=64 guest operations.
					if(d+prefix[d]>255)return false;
					Imm32(6,(20+k)|(d<<8)|((d+prefix[d])<<16));
					shared[nShared++]=p_;*p_++=0;
				}else{
					if(global && global->c47)*p_++=0xb90136d0u; // original effective address
					flush();debit(d,d+prefix[d],false);
					if(d)Imm32(1,pc+d*2);
					cold(pc+d*2,global && global->c46?20+k:4);
				}
			}
			BC(fix_[i].at,stub[d][k],fix_[i].cond);
		}
		if(nShared){
			for(unsigned i=0;i<nShared;i++)B(shared[i],p_);
			*p_++=0xb90136d0u; // guardAddress
			*p_++=0x12001cc7u;*p_++=0xb900fac7u; // reason
			*p_++=0x53083cc7u;*p_++=0x53105cc8u; // completed ops, cost
			*p_++=0x0b070063u;*p_++=0x4b0803bdu;
			Imm32(16,pc);*p_++=0x0b070610u; // exact failed instruction PC
			*p_++=0x710000ffu;*p_++=0x1a811201u; // preserve ppc on zero-op exit
			flush();*p_++=0xd65f03c0u;
		}
		if(global){
			if(rasAdr){
				const int32_t bytes=int32_t(p_-rasAdr)*4;
				*rasAdr=0x10000010u|((uint32_t(bytes)&3)<<29)|(((uint32_t(bytes)>>2)&0x7ffffu)<<5);
				*p_++=0xd50324dfu; // RAS indirect branch target
				edge(rasGuest,8,false); // caller bindings do not survive the callee
			}
			BC(epochMiss,p_,1);BC(genMiss,p_,1);
			if(global->v4cStitch)flush(); // even zero-op exits commit incoming values
			cold(pc,1);
			if((p_-stampLoad)&1)*p_++=0xd503201fu;
			*stampLoad=0x58000011u|((uint32_t(p_-stampLoad)&0x7ffffu)<<5);
			const uint64_t ptr=(uintptr_t)global->stamp;
			*p_++=uint32_t(ptr);*p_++=uint32_t(ptr>>32);
			for(unsigned i=0;i<literalCount_;i++){
				const auto &f=literal_[i];
				*f.at=0x58000011u|((uint32_t(p_-f.at)&0x7ffffu)<<5);
				const uint64_t addr=(uintptr_t)f.ptr;
				*p_++=uint32_t(addr);*p_++=uint32_t(addr>>32);
			}
		}
		return !failed_;
	}
private:
	// Direct mapped postincrement restores. Prove the complete span
	// before any guest mutation; do not call the MMIO/idle resolver.
	// Aligned long reads use the authoritative long map, not fetch or
	// word mappings. A failed span guard returns at the first op.
	// Sequentially restore the values, preserving EA only for those
	// instructions that update it, then advance the original base.
	void EmitV11Restore(const uint16_t *ops,unsigned count,unsigned done,unsigned base){
		const unsigned ptr=R(base);W(base);
		*p_++=Mov(16,ptr);
		*p_++=0x531d7e08u;*p_++=0x71001d1fu;Guard(0,done,GuardP4);
		*p_++=0x12007207u;
		*p_++=0x720004ffu;Guard(1,done,GuardAlign);
		*p_++=0x53107ce8u;
		LdrX(17,MemBase(),8);
		*p_++=0xf8687a31u; // ldr x17,[x17,x8,lsl #3]
		*p_++=0xf100223fu;Guard(3,done,GuardHandler);
		*p_++=0x12003ce7u;
		if(count>1){
			Imm32(6,65536-count*4);
			*p_++=0x6b0600ffu;Guard(8,done,GuardOther);
		}
		*p_++=0x8b070231u; // add x17,x17,x7
		int lastEA=-1;
		for(unsigned i=0;i<count;i++){
			const uint16_t op=ops[i];
			const bool gpr=(op&0xf00f)==0x6006;
			const unsigned key=op&0xf0ff;
			const unsigned dest=gpr?W((op>>8)&15):key==0x4026?2:6;
			LdrW(dest,17,i*4);
			*p_++=0x13804000u|(dest<<16)|(dest<<5)|dest;
			if(!gpr){
				lastEA=int(i);
				if(key!=0x4026){
					const unsigned off=key==0x4017?252:key==0x4027?416:
						key==0x4006?272:256;
					*p_++=0xb9000000u|((off/4)<<10)|(MemBase()<<5)|dest;
				}
			}
		}
		if(lastEA>=0){
			*p_++=0x11000207u|(unsigned(lastEA)*4<<10); // add w7,w16,#offset
			*p_++=0xb9000007u|(EABase()<<5); // str w7,[x21]
		}
		*p_++=0x11000000u|((count*4)<<10)|(ptr<<5)|ptr;
	}
	// Only compare encodings whose emitted CMP/TST sets NZCV and whose
	// following CSET/BFI materialization of guest T does not alter it.
	// T is still architecturally committed, including both branch exits.
	static int V8CompareCondition(uint16_t op){
		if((op&0xf00f)==0x2008 || (op>>8)==0xc8 || (op>>8)==0x88)return 0;
		if((op>>12)==3)switch(op&15){
			case 0:return 0;case 2:return 2;case 3:return 10;
			case 6:return 8;case 7:return 12;
		}
		if((op&0xf0ff)==0x4011)return 10;
		if((op&0xf0ff)==0x4015)return 12;
		return -1;
	}
	static unsigned V8Shift(uint16_t op){
		if((op>>12)!=4)return 0;
		switch(op&255){
			case 8:case 9:return 2;
			case 0x18:case 0x19:return 8;
			case 0x28:case 0x29:return 16;
		}
		return 0;
	}
	// Pure, callback-free adjacent operations only. No memory, status,
	// timer, branch or delay-slot fusion. Budget and prefix accounting
	// continue to count BOTH original guest instructions.
	bool EmitV8Pair(uint16_t a,uint16_t b){
		const unsigned n=(a>>8)&15,m=(a>>4)&15,bn=(b>>8)&15,bm=(b>>4)&15;
		const bool mov=(a&0xf00f)==0x6003;
		const bool add=(a>>12)==7,add2=(b>>12)==7;
		const unsigned shift=V8Shift(a),shift2=V8Shift(b);
		if(n==bn && add2 && (mov||add)){
			const int imm=int8_t(b)+(add?int(int8_t(a)):0);
			const unsigned src=R(mov?m:n),dst=W(n);
			*p_++=(imm<0?0x51000000u:0x11000000u)|
				(unsigned(imm<0?-imm:imm)<<10)|(src<<5)|dst;
			return true;
		}
		if(mov && n==bn && bm==n && (b>>12)==6 && (b&15)>=12){
			const unsigned src=R(m),dst=W(n),f=b&15;
			*p_++=(f>=14?0x13000000u:0x53000000u)|((f&1?15u:7u)<<10)|(src<<5)|dst;
			return true;
		}
		if(n==bn && shift2 && (mov||(shift && ((a^b)&1)==0))){
			const unsigned src=R(mov?m:n),dst=W(n),s=shift+shift2;
			if(s>=32)*p_++=Mov(dst,31);
			else *p_++=0x53000000u|((b&1?s:32-s)<<16)|((b&1?31:31-s)<<10)|(src<<5)|dst;
			return true;
		}
		if((a&0xf00f)==0x0007 && (b&0xf0ff)==0x001a){
			// MUL.L -> STS MACL,Rd. MACL remains live and observable;
			// avoid a scratch-register store followed by a reload.
			const unsigned src=R(n),other=R(m),dst=W(bn);
			*p_++=0x1b007c00u|(other<<16)|(src<<5)|dst;
			*p_++=0xb90102c0u|dst;
			return true;
		}
		return false;
	}
	bool Emit(uint16_t op,unsigned done){
		const unsigned top=op>>12,n=(op>>8)&15,m=(op>>4)&15,f=op&15,imm=op&255;
		unsigned a,b,d;uint32_t base=0;unsigned cond=0;bool test=false;
		if(global_ && global_->v4bSR && V4BStatus(op)){
			const unsigned src=R(n);
			// Bank switches have observable R0..R7 effects; fail before
			// committing any part of LDC. The interpreter does the swap.
			*p_++=0x4a0000a6u|(src<<16); // eor w6,w5,wRn
			*p_++=0x720300dfu;Guard(1,done,GuardSR); // tst w6,#RB
			LdrW(7,MemBase(),384);
			*p_++=0x710000ffu;uint32_t *empty=p_++; // no IRQ pending
			// If requests are present, accept ONLY the other exact
			// early-return condition of sh4_exception_recompute:
			// new BL set and no NMI. Do not trust an old m_test_irq
			// with a possibly changed IPR/priority.
			*p_++=0x7204001fu|(src<<5);Guard(0,done,GuardSR);
			*p_++=0x710004ffu;Guard(1,done,GuardSR);
			BC(empty,p_,0);
			Imm32(7,V4BSRMask);
			*p_++=0x0a070005u|(src<<5); // and w5,wRn,w7
			SR();
			LdrW(6,MemBase(),388);
			*p_++=0x110004c6u;*p_++=0xb90186c6u;
			return true;
		}
		if(global_ && global_->c42 && Tier3Candidate(op))return EmitTier3(op);
		if(global_ && Tier2Candidate(op))return EmitTier2(op,done);
		if(extended_ && (PcRelative(op)||IsDT(op)))return EmitExtended(op,done);
		if(op==0x0009)return true;
		if(op==0x0008 || op==0x0018){
			SR();Imm(6,op==0x0018);*p_++=0x330000c5u;return true;
		}
		if((op&0xf0ff)==0x0029){
			sr_=true;d=W(n);*p_++=0x53000000u|(5<<5)|d;return true; // MOVT
		}
		if(top==0xe){d=W(n);Imm(d,int8_t(imm));return true;}
		if(top==7){d=R(n);W(n);int v=int8_t(imm);
			*p_++=(v<0?0x51000000u:0x11000000u)|(unsigned(v<0?-v:v)<<10)|(d<<5)|d;return true;}
		if(top==2 && f>=8 && f<=11){
			a=R(n);b=R(m);
			if(f==8){SR();*p_++=0x6a00001fu|(b<<16)|(a<<5);SetT(0);return true;}
			base=f==9?0x0a000000u:f==10?0x4a000000u:0x2a000000u;
			d=W(n);*p_++=base|(b<<16)|(a<<5)|d;return true;
		}
		if(top==2 && f==13){
			a=R(n);b=R(m);d=W(n);
			*p_++=0x13804000u|(a<<16)|(b<<5)|d;return true; // XTRCT
		}
		if(top==3){
			switch(f){
				case 0:cond=0;test=true;break;case 2:cond=2;test=true;break;
				case 3:cond=10;test=true;break;case 6:cond=8;test=true;break;
				case 7:cond=12;test=true;break;case 8:base=0x4b000000u;break;
				case 12:base=0x0b000000u;break;default:return false;
			}
			a=R(n);b=R(m);
			if(test){SR();*p_++=0x6b00001fu|(b<<16)|(a<<5);SetT(cond);}
			else{d=W(n);*p_++=base|(b<<16)|(a<<5)|d;}
			return true;
		}
		if(MemoryOp(op))return EmitMemory(op,done);
		if(top==6 && (f==3||f==7||f==8||f==9||f==11||f>=12)){
			a=R(m);d=W(n);
			switch(f){
				case 3:*p_++=Mov(d,a);break;
				case 7:*p_++=0x2a2003e0u|(a<<16)|d;break;
				case 8: // SWAP.B: preserve the high 16 bits.
					*p_++=0x5ac00406u|(a<<5); // REV16 w6,wA
					if(d!=a)*p_++=Mov(d,a);
					*p_++=0x33003cc0u|d;break; // BFI wD,w6,#0,#16
				case 9:*p_++=0x13804000u|(a<<16)|(a<<5)|d;break;
				case 11:*p_++=0x4b0003e0u|(a<<16)|d;break;
				default:*p_++=(f>=14?0x13000000u:0x53000000u)|((f&1?15u:7u)<<10)|(a<<5)|d;break;
			}
			return true;
		}
		if(top==4 && (imm==0x11||imm==0x15)){
			a=R(n);SR();*p_++=0x7100001fu|(a<<5);
			SetT(imm==0x11?10:12);return true; // CMP/PZ, CMP/PL
		}
		if(top==4 && (imm==0||imm==1||imm==0x20||imm==0x21)){
			d=R(n);W(n);SR();
			const bool left=(imm&1)==0;
			const unsigned bit=left?31:0;
			*p_++=0x53000006u|(bit<<16)|(bit<<10)|(d<<5);
			*p_++=0x330000c5u; // insert outgoing bit into T
			*p_++=(imm==0x21?0x13000000u:0x53000000u)|
				((left?31u:1u)<<16)|((left?30u:31u)<<10)|(d<<5)|d;
			return true;
		}
		if(top==4 && (imm==8||imm==9||imm==0x18||imm==0x19||imm==0x28||imm==0x29)){
			unsigned sh=imm<0x10?2:imm<0x20?8:16;
			d=R(n);W(n);
			*p_++=0x53000000u|((imm&1?sh:32-sh)<<16)|((imm&1?31:31-sh)<<10)|(d<<5)|d;
			return true;
		}
		if((op&0xff00)==0x8800 || (op&0xff00)==0xc800 ||
			(op&0xff00)==0xc900 || (op&0xff00)==0xca00){
			a=R(0);Imm(6,(op&0xff00)==0x8800?int8_t(imm):int(imm));
			if((op&0xff00)==0x8800 || (op&0xff00)==0xc800){
				SR();*p_++=((op&0xff00)==0x8800?0x6b06001fu:0x6a06001fu)|(a<<5);SetT(0);
			}else{W(0);*p_++=((op&0xff00)==0xc900?0x0a060000u:0x4a060000u)|(a<<5)|a;}
			return true;
		}
		return false;
	}
};
}
#endif
#endif
