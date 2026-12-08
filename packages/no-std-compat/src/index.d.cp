// Type definitions for CP

export fn Vec(comptime T: type): type;
export class String {
    allocator: std.mem.Allocator,
    bytes: std.ArrayListUnmanaged(u8),
    fn init(allocator: std.mem.Allocator): String;
    fn from(allocator: std.mem.Allocator, s: &[]u8): !String;
    fn deinit(_: auto);
    fn push(_: auto, ch: u8): !void;
    fn pushStr(_: auto, s: &[]u8): !void;
    fn asStr(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
    fn truncate(_: auto, new_len: usize);
}

export fn Box(comptime T: type): type;
export fn Arc(comptime T: type): type;
export fn noopPrint(msg: &[]u8);
export fn dbgValue(comptime T: type, val: T): T;
