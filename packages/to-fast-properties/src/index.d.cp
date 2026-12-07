// Type definitions for CP

export class FastObjectState {
    primedCount: usize,
    isFast: bool,
    fn init(): FastObjectState;
}

export fn toFastProperties(comptime T: type, value: T): T;
export fn toFastMap(comptime V: type, map: &mut std.StringArrayHashMap(V), allocator: std.mem.Allocator): !void;
