// Type definitions for CP

export enum BorrowMode {
    Borrowed,
    Shared
}

export fn Ref(comptime T: type): type;
export class OwnedString {
    alloc: std.mem.Allocator,
    buf: []u8,
    fn init(alloc: std.mem.Allocator, s: &[]u8): !OwnedString;
    fn deinit();
    fn asStr(): &[]u8;
    fn borrowOrShare(): Ref(u8);
}

export class CStringBuf {
    alloc: std.mem.Allocator,
    buf: [:0]u8,
    fn init(alloc: std.mem.Allocator, s: &[]u8): !CStringBuf;
    fn deinit();
    fn asCStr(): [:0:const]u8;
    fn borrowOrShare(): Ref(u8);
}

export class PathBuf {
    alloc: std.mem.Allocator,
    buf: []u8,
    fn init(alloc: std.mem.Allocator, path: &[]u8): !PathBuf;
    fn deinit();
    fn asPath(): &[]u8;
    fn borrowOrShare(): Ref(u8);
}

export fn CowSlice(comptime T: type): type;
export fn BoxedSlice(comptime T: type): type;
export fn RcSlice(comptime T: type): type;
export fn ArcSlice(comptime T: type): type;
export fn bos(comptime T: type, value: auto): Ref(T);
export fn borrowOrShare(comptime T: type, value: auto): &[]T;
export fn borrowOrShareStr(value: auto): &[]u8;
export fn Text(comptime T: type): type;
