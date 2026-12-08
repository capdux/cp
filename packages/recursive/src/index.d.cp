// Type definitions for CP

export fn setMinimumStackSize(bytes: usize);
export fn getMinimumStackSize(): usize;
export fn setStackAllocationSize(bytes: usize);
export fn getStackAllocationSize(): usize;
export fn resetDefaults();
export fn setMaxRecursionDepth(depth: usize);
export fn getMaxRecursionDepth(): usize;
export class RecursionGuard {
    depth: usize,
    limit: usize,
    fn init(): RecursionGuard;
    fn withLimit(limit: usize): RecursionGuard;
    fn enter(_: auto): !void;
    fn leave(_: auto);
}

export fn maybeGrow(comptime R: type, ctx: auto, callback: &(@TypeOf(ctx)) => R): R;
