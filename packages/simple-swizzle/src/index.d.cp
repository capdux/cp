// Type definitions for CP

export fn isArrayish(arg: SwizzleArg): bool;
export fn swizzle(allocator: std.mem.Allocator, args: &[]SwizzleArg): ![]SwizzleValue;
export fn Wrapped(comptime Ret: type): type;
export fn wrap(comptime Ret: type, handler: &(&[]SwizzleValue) => Ret): Wrapped(Ret);
