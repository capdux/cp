// Type definitions for CP

export fn withAlloca(comptime R: type, size: usize, ctx: auto, callback: &(@TypeOf(ctx), []u8) => R): R;
export fn withAllocaZeroed(comptime R: type, size: usize, ctx: auto, callback: &(@TypeOf(ctx), []u8) => R): R;
export fn alloca(comptime T: type, comptime R: type, ctx: auto, callback: &(@TypeOf(ctx), &mut T) => R): R;
export fn allocaZeroed(comptime T: type, comptime R: type, ctx: auto, callback: &(@TypeOf(ctx), &mut T) => R): R;
