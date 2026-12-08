// Type definitions for CP

export fn stackBlockIsa(): &anyopaque;
export fn globalBlockIsa(): &anyopaque;
export fn mallocBlockIsa(): &anyopaque;
export fn ConcreteBlock(comptime Ctx: type, comptime Arg: type, comptime Ret: type): type;
export fn RcBlock(comptime Ctx: type, comptime Arg: type, comptime Ret: type): type;
export fn ZeroArgBlock(comptime Ctx: type, comptime Ret: type): type;
export fn TwoArgBlock(comptime Ctx: type, comptime A: type, comptime B: type, comptime Ret: type): type;
export fn ThreeArgBlock(comptime Ctx: type, comptime A: type, comptime B: type, comptime C: type, comptime Ret: type): type;
export fn isMallocBlock(hdr: &BlockHeader): bool;
export fn isStackBlock(hdr: &BlockHeader): bool;
