// Type definitions for CP

export class SizeHint {
    lower: usize,
    upper: usize?,
}

export class Iter {
    data: &[]u8,
    ends: &[]usize,
    fn clone(): Iter;
    fn next(_: auto): (&[]u8)?;
    fn nextBack(_: auto): (&[]u8)?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
    fn count(): usize;
    fn last(_: auto): (&[]u8)?;
}

export class Writer {
    stack: &mut StrStack,
    finished: bool,
    fn writeStr(_: auto, s: &[]u8): !void;
    fn writeChar(_: auto, c: u21): !void;
    fn writeByte(_: auto, b: u8): !void;
    fn writeFmt(_: auto, comptime fmt: &[]u8, args: auto): !void;
    fn finish(_: auto): !usize;
}

export class StrStack {
    alloc: std.mem.Allocator,
    data: std.ArrayList(u8),
    ends: std.ArrayList(usize),
    fn new(alloc: std.mem.Allocator): !StrStack;
    fn defaultInit(alloc: std.mem.Allocator): !StrStack;
    fn withCapacity(alloc: std.mem.Allocator, bytes: usize, strings: usize): !StrStack;
    fn deinit(_: auto);
    fn clone(alloc: std.mem.Allocator): !StrStack;
    fn push(_: auto, s: &[]u8): !usize;
    fn index(idx: usize): &[]u8;
    fn get(idx: usize): (&[]u8)?;
    fn getUnchecked(idx: usize): &[]u8;
    fn iter(): Iter;
    fn pop(_: auto): bool;
    fn clear(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn truncate(_: auto, new_len: usize);
    fn consume(_: auto, source: &[]u8): !usize;
    fn writer(_: auto): Writer;
    fn writeFmt(_: auto, comptime fmt: &[]u8, args: auto): !usize;
    fn extend(_: auto, items: &[]&[]u8): !void;
    fn fromSlice(alloc: std.mem.Allocator, items: &[]&[]u8): !StrStack;
    fn formatDebug(alloc: std.mem.Allocator): ![]u8;
}

