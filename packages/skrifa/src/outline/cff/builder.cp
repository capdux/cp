// Minimal CFF v1 binary table & Type 2 CharString encoder for constructing
// valid in-memory OpenType/CFF fonts (`buildMinimalCffTable`, `encodeCffIndex`,
// `encodeCharStringInt`, `buildCffRectCharString`).

const std = @import("std");

// ============================================================================
// CFF INDEX & Number Encoders
// ============================================================================

/// Encodes a CFF DICT integer into `buf` (1, 2, 3, or 5 bytes per CFF spec).
pub fn encodeCffDictInt(allocator: std.mem.Allocator, buf: *std.ArrayListUnmanaged(u8), v: i32): void! {
    if (v >= -107 and v <= 107) {
        try buf.append(allocator, @intCast(v + 139));
    } else if (v >= 108 and v <= 1131) {
        const adj = v - 108;
        try buf.append(allocator, @intCast(247 + @divTrunc(adj, 256)));
        try buf.append(allocator, @intCast(@rem(adj, 256)));
    } else if (v >= -1131 and v <= -108) {
        const adj = -v - 108;
        try buf.append(allocator, @intCast(251 + @divTrunc(adj, 256)));
        try buf.append(allocator, @intCast(@rem(adj, 256)));
    } else if (v >= -32768 and v <= 32767) {
        try buf.append(allocator, 28);
        const w: i16 = @intCast(v);
        let tmp: [2]u8 = undefined;
        std.mem.writeInt(i16, &tmp, w, .big);
        try buf.appendSlice(allocator, &tmp);
    } else {
        try buf.append(allocator, 29);
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(i32, &tmp, v, .big);
        try buf.appendSlice(allocator, &tmp);
    }
}

/// Encodes a Type 2 CharString integer into `buf`.
pub fn encodeCharStringInt(allocator: std.mem.Allocator, buf: *std.ArrayListUnmanaged(u8), v: i32): void! {
    if (v >= -107 and v <= 107) {
        try buf.append(allocator, @intCast(v + 139));
    } else if (v >= 108 and v <= 1131) {
        const adj = v - 108;
        try buf.append(allocator, @intCast(247 + @divTrunc(adj, 256)));
        try buf.append(allocator, @intCast(@rem(adj, 256)));
    } else if (v >= -1131 and v <= -108) {
        const adj = -v - 108;
        try buf.append(allocator, @intCast(251 + @divTrunc(adj, 256)));
        try buf.append(allocator, @intCast(@rem(adj, 256)));
    } else {
        try buf.append(allocator, 28);
        const w: i16 = @intCast(std.math.clamp(v, -32768, 32767));
        let tmp: [2]u8 = undefined;
        std.mem.writeInt(i16, &tmp, w, .big);
        try buf.appendSlice(allocator, &tmp);
    }
}

/// Encodes a CFF v1 `INDEX` structure containing `items` with 2-byte offsets.
pub fn encodeCffIndex(
    allocator: std.mem.Allocator,
    buf: *std.ArrayListUnmanaged(u8),
    items: []const ([]const u8),
): void! {
    let countTmp: [2]u8 = undefined;
    std.mem.writeInt(u16, &countTmp, @intCast(items.len), .big);
    try buf.appendSlice(allocator, &countTmp);
    if (items.len == 0) return;

    // offSize = 2 (16-bit big-endian offsets, 1-based)
    try buf.append(allocator, 2);
    let offset: u16 = 1;
    let offTmp: [2]u8 = undefined;
    std.mem.writeInt(u16, &offTmp, offset, .big);
    try buf.appendSlice(allocator, &offTmp);
    for (it of items) {
        const itLen: u16 = @intCast(it.len);
        offset +%= itLen;
        std.mem.writeInt(u16, &offTmp, offset, .big);
        try buf.appendSlice(allocator, &offTmp);
    }
    for (it of items) {
        try buf.appendSlice(allocator, it);
    }
}

// ============================================================================
// Type 2 CharString Rectangular Glyph & CFF Table Builder
// ============================================================================

/// Builds a Type 2 CharString for a rectangle `(x0, y0) .. (x1, y1)` with
/// optional horizontal stem hint `(y0, y1 - y0)` and `endchar`.
pub fn buildCffRectCharString(
    allocator: std.mem.Allocator,
    x0: i32,
    y0: i32,
    x1: i32,
    y1: i32,
    includeHStem: bool,
): ([]u8)! {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);

    const w = x1 - x0;
    const h = y1 - y0;

    if (includeHStem) {
        try encodeCharStringInt(allocator, &buf, y0);
        try encodeCharStringInt(allocator, &buf, h);
        try buf.append(allocator, 1); // hstem
    }

    // rmoveto(x0, y0)
    try encodeCharStringInt(allocator, &buf, x0);
    try encodeCharStringInt(allocator, &buf, y0);
    try buf.append(allocator, 21);

    // hlineto(w), vlineto(h), hlineto(-w)
    try encodeCharStringInt(allocator, &buf, w);
    try encodeCharStringInt(allocator, &buf, h);
    try encodeCharStringInt(allocator, &buf, -w);
    try buf.append(allocator, 6); // hlineto alternating

    // endchar
    try buf.append(allocator, 14);
    return buf.toOwnedSlice(allocator);
}

/// Builds a complete minimal CFF v1 table containing the given `charstrings`
/// (glyph 0 = `.notdef`, glyph 1..N = user glyphs) and a basic `PrivateDict`
/// with `BlueValues` and `StdHW`/`StdVW`.
pub fn buildMinimalCffTable(
    allocator: std.mem.Allocator,
    fontName: []const u8,
    charstrings: []const ([]const u8),
    defaultWidthX: i32,
    nominalWidthX: i32,
): ([]u8)! {
    // 1. Build Private DICT: defaultWidthX (op 20), nominalWidthX (op 21), BlueValues (op 6)
    let privDict = std.ArrayListUnmanaged(u8).empty;
    defer privDict.deinit(allocator);
    try encodeCffDictInt(allocator, &privDict, -10);
    try encodeCffDictInt(allocator, &privDict, 10);
    try encodeCffDictInt(allocator, &privDict, 690);
    try encodeCffDictInt(allocator, &privDict, 20);
    try privDict.append(allocator, 6); // BlueValues: [-10, 0, 700, 720]
    try encodeCffDictInt(allocator, &privDict, defaultWidthX);
    try privDict.append(allocator, 20); // defaultWidthX
    try encodeCffDictInt(allocator, &privDict, nominalWidthX);
    try privDict.append(allocator, 21); // nominalWidthX

    // 2. Encode CharStrings INDEX
    let csIndex = std.ArrayListUnmanaged(u8).empty;
    defer csIndex.deinit(allocator);
    try encodeCffIndex(allocator, &csIndex, charstrings);

    // 3. Encode Name INDEX, String INDEX (empty), Global Subr INDEX (empty)
    let nameIndex = std.ArrayListUnmanaged(u8).empty;
    defer nameIndex.deinit(allocator);
    let nameArr: [1]([]const u8) = .{ fontName };
    try encodeCffIndex(allocator, &nameIndex, &nameArr);

    let emptyIdx: [2]u8 = std.mem.zeroes([2]u8); // count = 0

    // 4. Two-pass Top DICT encoding to resolve exact CharStrings & Private offsets
    let csOffset: i32 = 0;
    let privOffset: i32 = 0;
    let topDictBuf = std.ArrayListUnmanaged(u8).empty;
    defer topDictBuf.deinit(allocator);
    let topDictIndex = std.ArrayListUnmanaged(u8).empty;
    defer topDictIndex.deinit(allocator);

    let pass: usize = 0;
    while (pass < 3) : (pass += 1) {
        topDictBuf.clearRetainingCapacity();
        // CharStrings offset (op 17)
        try encodeCffDictInt(allocator, &topDictBuf, csOffset);
        try topDictBuf.append(allocator, 17);
        // Private size & offset (op 18)
        try encodeCffDictInt(allocator, &topDictBuf, @intCast(privDict.items.len));
        try encodeCffDictInt(allocator, &topDictBuf, privOffset);
        try topDictBuf.append(allocator, 18);

        topDictIndex.clearRetainingCapacity();
        let tdArr: [1]([]const u8) = .{ topDictBuf.items };
        try encodeCffIndex(allocator, &topDictIndex, &tdArr);

        // Layout: Header(4) + NameIndex + TopDictIndex + StringIndex(2) + GSubrIndex(2) + CharStringsIndex + PrivateDict
        const base = @as(i32, @intCast(4 + nameIndex.items.len + topDictIndex.items.len + 2 + 2));
        csOffset = base;
        privOffset = base + @as(i32, @intCast(csIndex.items.len));
    }

    // 5. Assemble final CFF v1 table
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    // CFF Header: major=1, minor=0, hdrSize=4, offSize=2
    try out.appendSlice(allocator, &.{ 1, 0, 4, 2 });
    try out.appendSlice(allocator, nameIndex.items);
    try out.appendSlice(allocator, topDictIndex.items);
    try out.appendSlice(allocator, &emptyIdx); // String INDEX
    try out.appendSlice(allocator, &emptyIdx); // Global Subr INDEX
    try out.appendSlice(allocator, csIndex.items);
    try out.appendSlice(allocator, privDict.items);

    return out.toOwnedSlice(allocator);
}
