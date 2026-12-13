// Type definitions for CP

export error UnescapeError { FailedRfc8259Unescape, OutOfMemory }

export fn unescapeErrorMessage(): &[]u8;
export class CowStr {
    data: &[]u8,
    owned: bool,
    fn borrowed(s: &[]u8): CowStr;
    fn fromOwned(s: &[]u8): CowStr;
    fn asStr(): &[]u8;
    fn isOwned(): bool;
    fn deinit(allocator: std.mem.Allocator);
}

export fn isSafeChar(cp: u21): bool;
export fn isSafeByte(b: u8): bool;
export fn findFirstUnsafe(s: &[]u8): usize?;
export fn appendCodepoint(out: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, cp: u21): !void;
export class UnescapeState {
    out: std.ArrayListUnmanaged(u8),
    stash: u16,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): UnescapeState;
    fn fromSlice(allocator: std.mem.Allocator, prefix: &[]u8): !UnescapeState;
    fn deinit(_: auto);
    fn pushChar(_: auto, cp: u21): !void;
    fn pushByte(_: auto, b: u8): !void;
    fn pushU16(_: auto, x: u16): !void;
    fn finalize(_: auto): ![]u8;
}

export fn hexDigitValue(b: u8): u16?;
export fn parseU16(s: &[]u8, pos: &mut usize): !u16;
export fn nextUtf8Scalar(s: &[]u8, pos: &mut usize): !u21;
export fn unescapeInner(state: &mut UnescapeState, s: &[]u8): ![]u8;
export fn unescape(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn unescapeStr(allocator: std.mem.Allocator, s: &[]u8): !CowStr;
export fn unescapeString(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn forceEscapeByte(b: u8, out: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): !void;
export fn escape(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn escapeStr(allocator: std.mem.Allocator, s: &[]u8): !CowStr;
export fn escapeString(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
