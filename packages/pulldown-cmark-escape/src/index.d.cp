// Type definitions for CP

export fn createHtmlEscapeTable(body: bool): [256]u8;
export class StringWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayList(u8),
    fn init(alloc: std.mem.Allocator): StringWriter;
    fn initCapacity(alloc: std.mem.Allocator, cap: usize): !StringWriter;
    fn deinit(_: auto);
    fn writeStr(_: auto, s: &[]u8): !void;
    fn writeFmt(_: auto, comptime fmt_str: &[]u8, args: auto): !void;
    fn asStr(): &[]u8;
    fn clear(_: auto);
    fn toOwnedSlice(_: auto): ![]u8;
}

export class IoWriter {
    inner: W,
    fn new(w: W): IoWriter<W>;
    fn writeStr(_: auto, s: &[]u8): !void;
    fn writeFmt(_: auto, comptime fmt_str: &[]u8, args: auto): !void;
}

export class FmtWriter {
    inner: W,
    fn new(w: W): FmtWriter<W>;
    fn writeStr(_: auto, s: &[]u8): !void;
    fn writeFmt(_: auto, comptime fmt_str: &[]u8, args: auto): !void;
}

export fn escapeHref(w: auto, s: &[]u8): !void;
export fn escapeHtml(w: auto, s: &[]u8): !void;
export fn escapeHtmlBodyText(w: auto, s: &[]u8): !void;
export fn escapeHtmlScalar(w: auto, s: &[]u8, table: &[256]u8): !void;
export fn createSimdLookup(): [16]u8;
export fn computeSpecialMask(bytes: &[]u8, offset: usize): u16;
export fn escapeHtmlSimd(w: auto, s: &[]u8, table: &[256]u8): !void;
export fn escapeHrefToString(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn escapeHtmlToString(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn escapeHtmlBodyTextToString(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
