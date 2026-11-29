// C-3 resident region ABI. No C/C++ calls inside a published region.
// C47 cold A64 resolver preserves the resident register/link ABI.
#ifndef FBNEO_SH3_ARM64_V3_RESIDENT_H
#define FBNEO_SH3_ARM64_V3_RESIDENT_H
namespace Sh3V2 {
struct ResidentReturn {uint64_t guest,host;};
struct ResidentContext {
	Sh3Native::Memory memory;
	uint32_t remaining,ppc,ops,blocks;
	ResidentReturn ras[8];
	uint32_t dynamicSite,dynamicTarget;
	uint64_t token;
	const void *dynamicMap;
	uint32_t reason,gbr,macl,savedTarget;
	uint64_t unknownToken;
	uint32_t mach;
	const uint8_t *fineWatch;
	uint64_t frameToken;
	const uint8_t *exactWatch;
	uint32_t preciseStores,guardAddress;
	const uint8_t *scratch;
	const int32_t *blitterBusy;
	const void *ioHelper;
	uint64_t savedLink;
	uint32_t directIO,directScratch,directIdle,directDMA;
	const uint32_t *dmaChcr0;
	uint32_t *portJ;
	uint32_t directPort,dmaSwapped;
	// V4B snapshot: 0=no pending IRQ, 1=pending without NMI,
	// 2=pending with NMI. Native groups cannot change requests.
	uint32_t irqState,srDirect;
	uint32_t v9Calls,v9Rounds,v9Ops,v10CopyCalls,v10CopyRounds,v10CopyOps;
	uint32_t vbr;
	uint32_t v13Entries,v13Laps,v13Sides,v13Guards,v13Budget,v13Gate;

};
static_assert(offsetof(ResidentContext,remaining)==80 &&
	offsetof(ResidentContext,ras)==96 && offsetof(ResidentContext,dynamicSite)==224 &&
	offsetof(ResidentContext,token)==232 && offsetof(ResidentContext,dynamicMap)==240 &&
	offsetof(ResidentContext,reason)==248 && offsetof(ResidentContext,savedTarget)==260 && offsetof(ResidentContext,unknownToken)==264 && offsetof(ResidentContext,mach)==272 && offsetof(ResidentContext,fineWatch)==280 && offsetof(ResidentContext,frameToken)==288 && offsetof(ResidentContext,exactWatch)==296 && offsetof(ResidentContext,preciseStores)==304 && offsetof(ResidentContext,guardAddress)==308 && offsetof(ResidentContext,scratch)==312 && offsetof(ResidentContext,blitterBusy)==320 && offsetof(ResidentContext,ioHelper)==328 && offsetof(ResidentContext,savedLink)==336 && offsetof(ResidentContext,directIO)==344 && offsetof(ResidentContext,directScratch)==348 && offsetof(ResidentContext,directIdle)==352 && offsetof(ResidentContext,directDMA)==356 && offsetof(ResidentContext,dmaChcr0)==360 && offsetof(ResidentContext,portJ)==368 && offsetof(ResidentContext,directPort)==376 && offsetof(ResidentContext,dmaSwapped)==380 && offsetof(ResidentContext,irqState)==384 && offsetof(ResidentContext,srDirect)==388 &&
	offsetof(ResidentContext,v9Calls)==392 && offsetof(ResidentContext,v9Rounds)==396 && offsetof(ResidentContext,v9Ops)==400 &&
	offsetof(ResidentContext,v10CopyCalls)==404 && offsetof(ResidentContext,v10CopyRounds)==408 && offsetof(ResidentContext,v10CopyOps)==412 && offsetof(ResidentContext,vbr)==416 &&
	offsetof(ResidentContext,v13Entries)==420 && offsetof(ResidentContext,v13Laps)==424 &&
	offsetof(ResidentContext,v13Sides)==428 && offsetof(ResidentContext,v13Guards)==432 &&
	offsetof(ResidentContext,v13Budget)==436 && offsetof(ResidentContext,v13Gate)==440,
	"resident context ABI");
}
extern "C" void fbneo_sh3_v3_enter(const void *,uint32_t *,uint32_t *,
	uint32_t *,Sh3V2::ResidentContext *);
asm(R"ASM(
.pushsection .text.fbneo_sh3_v3_enter,"ax",%progbits
.p2align 4
.global fbneo_sh3_v3_enter
.hidden fbneo_sh3_v3_enter
.type fbneo_sh3_v3_enter,%function
fbneo_sh3_v3_enter:
.cfi_startproc
.inst 0xd503245f
stp x19,x20,[sp,#-112]!
.cfi_def_cfa_offset 112
.cfi_offset x19,-112
.cfi_offset x20,-104
stp x21,x22,[sp,#16]
.cfi_offset x21,-96
.cfi_offset x22,-88
stp x23,x24,[sp,#32]
.cfi_offset x23,-80
.cfi_offset x24,-72
stp x25,x26,[sp,#48]
.cfi_offset x25,-64
.cfi_offset x26,-56
stp x27,x28,[sp,#64]
.cfi_offset x27,-48
.cfi_offset x28,-40
stp x29,x30,[sp,#80]
.cfi_offset x29,-32
.cfi_offset x30,-24
mov x16,x0
mov x19,x1
mov x20,x2
mov x21,x3
mov x22,x4
ldp w23,w24,[x19]
ldp w25,w26,[x19,#8]
ldr w27,[x19,#16]
ldr w28,[x19,#60]
ldr w5,[x20]
str x20,[sp,#96]
ldr x20,[x22,#232]
ldp w29,w1,[x22,#80]
ldr w2,[x22,#60]
mov w0,wzr
mov w3,wzr
mov w4,wzr
blr x16
str w16,[x22,#44]
str w2,[x22,#60]
stp w29,w1,[x22,#80]
stp w3,w4,[x22,#88]
stp w23,w24,[x19]
stp w25,w26,[x19,#8]
str w27,[x19,#16]
str w28,[x19,#60]
ldr x20,[sp,#96]
str w5,[x20]
ldp x29,x30,[sp,#80]
.cfi_restore x29
.cfi_restore x30
ldp x27,x28,[sp,#64]
.cfi_restore x27
.cfi_restore x28
ldp x25,x26,[sp,#48]
.cfi_restore x25
.cfi_restore x26
ldp x23,x24,[sp,#32]
.cfi_restore x23
.cfi_restore x24
ldp x21,x22,[sp,#16]
.cfi_restore x21
.cfi_restore x22
ldp x19,x20,[sp],#112
.cfi_restore x19
.cfi_restore x20
.cfi_def_cfa_offset 0
ret
.cfi_endproc
.size fbneo_sh3_v3_enter,.-fbneo_sh3_v3_enter
.popsection
)ASM");
// Shared cold resolver, not a C call. Only scratch registers x6-x8,
// x17 and LR are touched. x16 retains the original effective address.
// Caller saves/restores its native trampoline link in the context.
// Mode w8 bit 3 denotes P4, low two bits are access width.
// Successful returns rejoin the ordinary endian/EA/store path.
extern "C" void fbneo_sh3_c47_io();
asm(R"ASM(
.pushsection .text.fbneo_sh3_c47_io,"ax",%progbits
.p2align 4
.global fbneo_sh3_c47_io
.hidden fbneo_sh3_c47_io
.type fbneo_sh3_c47_io,%function
fbneo_sh3_c47_io:
.inst 0xd503245f
tbnz w8,#3,.Lc47_scratch
// Only long handler reads are routed here. No guest state changes.
cmp x17,#1
b.eq .Lc47_idle
cbnz x17,.Lc47_fail
ldr x6,[x22,#320]
cbz x6,.Lc47_fail
mov w8,#0x18000000
sub w8,w7,w8
cmp w8,#16
b.eq .Lc47_ready
cmp w8,#0x24
b.eq .Lc47_ones
cmp w8,#0x28
b.ne .Lc47_fail
.Lc47_ones:
adr x17,.Lc47_allones
sub x17,x17,x8
b .Lc47_countio
.Lc47_ready:
ldr w6,[x6]
cbnz w6,.Lc47_fail // busy read may burn cycles
adr x17,.Lc47_readyword
sub x17,x17,#16
.Lc47_countio:
ldr w6,[x22,#344]
add w6,w6,#1
str w6,[x22,#344]
ret
.Lc47_idle:
lsr w8,w7,#16
cmp w8,#0xc00
b.ne .Lc47_fail
ldr x17,[x22,#48]
cbz x17,.Lc47_fail
ldr w6,[x22,#56]
cmp w7,w6
b.eq .Lc47_fail // preserve the original PC-dependent cycle burn
ldr w6,[x22,#352]
add w6,w6,#1
str w6,[x22,#352]
ret
.Lc47_scratch:
mov w6,#0xf0000000
sub w7,w16,w6
cmp w7,#0x4000
b.hs .Lc47_fail
and w8,w8,#3
mov w6,#1
lsl w6,w6,w8
sub w6,w6,#1
tst w7,w6
b.ne .Lc47_fail
ldr x17,[x22,#312]
cbz x17,.Lc47_fail
// Registered, unaliased 16 KiB backing. Natural alignment and
// range imply the complete 1/2/4 byte access lies within it.
mov w8,#8192 // permanent unwatched sentinel in the native watch map
ldr w6,[x22,#348]
add w6,w6,#1
str w6,[x22,#348]
ret
.Lc47_fail:
mov x17,xzr
ret
.p2align 2
.Lc47_readyword: .word 0x00100000
.Lc47_allones: .word 0xffffffff
.size fbneo_sh3_c47_io,.-fbneo_sh3_c47_io
.popsection
)ASM");

// C48 extends the same cold resolver ABI. The DMA register is in
// host-native order, so copy its CURRENT value into a word-swapped
// context scratch word and rejoin the original long load. PJDR uses
// the ordinary byte store, including its exact byte lane and all
// post/preincrement effects. No helper may change emulated time.
extern "C" void fbneo_sh3_c48_io();
asm(R"ASM(
.pushsection .text.fbneo_sh3_c48_io,"ax",%progbits
.p2align 4
.global fbneo_sh3_c48_io
.hidden fbneo_sh3_c48_io
.type fbneo_sh3_c48_io,%function
fbneo_sh3_c48_io:
.inst 0xd503245f
tbnz w8,#3,.Lc48_old
tbnz w8,#2,.Lc48_port
cmp x17,#7
b.ne .Lc48_old
mov w6,#0x04000000
add w6,w6,#0x2c
cmp w7,w6
b.ne .Lc48_fail
ldr x17,[x22,#360]
cbz x17,.Lc48_fail
ldr w6,[x17]
ror w6,w6,#16
str w6,[x22,#380]
add x17,x22,#380
mov w7,#0
ldr w6,[x22,#356]
add w6,w6,#1
str w6,[x22,#356]
ret
.Lc48_port:
cmp x17,#7
b.ne .Lc48_fail
mov w6,#0x04000000
add w6,w6,#0x130
cmp w7,w6
b.ne .Lc48_fail
ldr x17,[x22,#368]
cbz x17,.Lc48_fail
// PJDR is the high byte of a host UINT32. The normal byte-lane
// XOR below the resume point adds 1 to offset zero, selecting +3.
add x17,x17,#2
mov w7,#0
mov w8,#8192
ldr w6,[x22,#376]
add w6,w6,#1
str w6,[x22,#376]
ret
.Lc48_old:
b fbneo_sh3_c47_io
.Lc48_fail:
mov x17,xzr
ret
.size fbneo_sh3_c48_io,.-fbneo_sh3_c48_io
.popsection
)ASM");
#endif
