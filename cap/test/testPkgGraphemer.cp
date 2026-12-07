// Tests for graphemer (npm/graphemer@1.4.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { Graphemer, GraphemerHelper, ClusterBreak, EXTENDED_PICTOGRAPHIC } from "graphemer";

test("graphemer: ASCII, CRLF, combining marks, flags, and ZWJ emoji", () => {
    const alloc = std.testing.allocator;
    const g = Graphemer.init();

    // Basic ASCII
    expect(g.countGraphemes("hello") == 5).toBe(true);
    expect(g.countGraphemes("") == 0).toBe(true);

    // CRLF stays together (GB3)
    const crlf = try g.splitGraphemes(alloc, "a\r\nb");
    defer alloc.free(crlf);
    expect(crlf.len == 3).toBe(true);
    expect(std.mem.eql(u8, crlf[0], "a")).toBe(true);
    expect(std.mem.eql(u8, crlf[1], "\r\n")).toBe(true);
    expect(std.mem.eql(u8, crlf[2], "b")).toBe(true);

    // Combining acute accent e + U+0301
    const accent = "e\u{0301}x";
    const acc_parts = try g.splitGraphemes(alloc, accent);
    defer alloc.free(acc_parts);
    expect(acc_parts.len == 2).toBe(true);
    expect(std.mem.eql(u8, acc_parts[0], "e\u{0301}")).toBe(true);
    expect(std.mem.eql(u8, acc_parts[1], "x")).toBe(true);

    // Regional Indicator flags: US + JP = 2 graphemes
    const flags = "🇺🇸🇯🇵";
    expect(g.countGraphemes(flags) == 2).toBe(true);

    // ZWJ family emoji: single grapheme cluster (GB11)
    const family = "👨‍👩‍👧‍👦";
    expect(g.countGraphemes(family) == 1).toBe(true);
});

test("graphemer: iterator and properties", () => {
    const g = Graphemer.init();
    let it = g.iterateGraphemes("a👨‍👩‍👧‍👦b");
    let count: usize = 0;
    while (cluster := it.next()) {
        if (count == 0) expect(std.mem.eql(u8, cluster, "a")).toBe(true);
        if (count == 1) expect(std.mem.eql(u8, cluster, "👨‍👩‍👧‍👦")).toBe(true);
        if (count == 2) expect(std.mem.eql(u8, cluster, "b")).toBe(true);
        count += 1;
    }
    expect(count == 3).toBe(true);

    expect(Graphemer.getGraphemeBreakProperty(0x0D) == .CR).toBe(true);
    expect(Graphemer.getGraphemeBreakProperty(0x0A) == .LF).toBe(true);
    expect(Graphemer.getGraphemeBreakProperty(0x200D) == .ZWJ).toBe(true);
    expect(Graphemer.getEmojiProperty(0x1F600) == EXTENDED_PICTOGRAPHIC).toBe(true);

    // UTF-16 surrogate pair helper
    const units: [2]u16 = [ 0xD83D, 0xDE00 ];
    expect(GraphemerHelper.isSurrogate(units[0..], 0)).toBe(true);
    expect(GraphemerHelper.codePointAtUtf16(units[0..], 0) == 0x1F600).toBe(true);
});
