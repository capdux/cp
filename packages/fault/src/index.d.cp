// Type definitions for CP

export class FaultError {
    name: &[]u8,
    message: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn appendArg(out: &mut std.ArrayList(u8), alloc: std.mem.Allocator, arg: FaultArg): !void;
export fn formatMessage(alloc: std.mem.Allocator, fmt: (&[]u8)?, values: &[]FaultArg): ![]u8;
export class FaultFactory {
    display_name: &[]u8,
    fn format(alloc: std.mem.Allocator, fmt: (&[]u8)?, values: &[]FaultArg): !FaultError;
}

export fn create(constructor_name: &[]u8): FaultFactory;
