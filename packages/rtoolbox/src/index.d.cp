// Type definitions for CP

export enum Stream {
    Stdout,
    Stderr,
    Stdin
}

export fn streamFd(stream: Stream): c_int;
export fn isMsysPtyName(name: &[]u8): bool;
export fn is(stream: Stream): bool;
export fn isnt(stream: Stream): bool;
export fn isAny(streams: &[]Stream): bool;
export fn fixLineIssuesSlice(line: &[]u8): &[]u8 ! FixLineError;
export fn fixLineIssues(allocator: std.mem.Allocator, line: &[]u8): []u8 ! FixLineError;
export class BufferWriter {
    allocator: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(allocator: std.mem.Allocator): BufferWriter;
    fn deinit(_: auto);
    fn writeAll(_: auto, data: &[]u8): void ! PrintTtyError;
    fn flush(_: auto): void ! PrintTtyError;
    fn asSlice(): &[]u8;
}

export fn printWriter(writer: &mut BufferWriter, prompt: &[]u8): void ! PrintTtyError;
export fn printTty(prompt: &[]u8): void ! PrintTtyError;
export class SafeString {
    allocator: std.mem.Allocator,
    inner: std.ArrayListUnmanaged(u8),
    fn init(allocator: std.mem.Allocator): SafeString;
    fn fromSlice(allocator: std.mem.Allocator, s: &[]u8): !SafeString;
    fn fromOwned(allocator: std.mem.Allocator, owned: std.ArrayListUnmanaged(u8)): SafeString;
    fn intoInner(_: auto): std.ArrayListUnmanaged(u8);
    fn asSlice(): &[]u8;
    fn asMutSlice(_: auto): []u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn pushSlice(_: auto, s: &[]u8): !void;
    fn eql(other: &[]u8): bool;
    fn clone(): !SafeString;
    fn zeroize(_: auto);
    fn deinit(_: auto);
}

export fn serializeSafeString(allocator: std.mem.Allocator, s: SafeString): []u8 ! SerdeError;
export fn deserializeSafeString(allocator: std.mem.Allocator, raw: &[]u8): SafeString ! SerdeError;
export class SafeVec {
    allocator: std.mem.Allocator,
    inner: std.ArrayListUnmanaged(u8),
    fn init(allocator: std.mem.Allocator): SafeVec;
    fn fromSlice(allocator: std.mem.Allocator, bytes: &[]u8): !SafeVec;
    fn fromOwned(allocator: std.mem.Allocator, owned: std.ArrayListUnmanaged(u8)): SafeVec;
    fn innerMut(_: auto): &mut std.ArrayListUnmanaged(u8);
    fn asSlice(): &[]u8;
    fn asMutSlice(_: auto): []u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn append(_: auto, b: u8): !void;
    fn appendSlice(_: auto, bytes: &[]u8): !void;
    fn eql(other: &[]u8): bool;
    fn clone(): !SafeVec;
    fn zeroize(_: auto);
    fn deinit(_: auto);
}

