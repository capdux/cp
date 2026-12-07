// Tests for truncate-utf8-bytes (npm truncate-utf8-bytes@1.0.2 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import { isValidUtf8 } from "cap:utf8";
import {
    truncate,
    truncateFast,
    truncateAlloc,
    truncatedByteLen,
    isTruncated,
} from "../../packages/truncate-utf8-bytes/src/index.cp";

test("1. truncate-utf8-bytes — ASCII and multi-byte UTF-8 boundaries", () => {
    // "a☃" -> 'a' (1 byte) + '☃' (3 bytes: E2 98 83) = 4 bytes total
    const snowman = "a\xE2\x98\x83";
    expect(std.mem.eql(u8, truncate(snowman, 0), "")).toBe(true);
    expect(std.mem.eql(u8, truncate(snowman, 1), "a")).toBe(true);
    expect(std.mem.eql(u8, truncate(snowman, 2), "a")).toBe(true);
    expect(std.mem.eql(u8, truncate(snowman, 3), "a")).toBe(true);
    expect(std.mem.eql(u8, truncate(snowman, 4), snowman)).toBe(true);
    expect(std.mem.eql(u8, truncate(snowman, 10), snowman)).toBe(true);

    // 4-byte emoji "🦄" (F0 9F A6 84) + "hi"
    const emoji = "\xF0\x9F\xA6\x84hi";
    expect(std.mem.eql(u8, truncate(emoji, 1), "")).toBe(true);
    expect(std.mem.eql(u8, truncate(emoji, 2), "")).toBe(true);
    expect(std.mem.eql(u8, truncate(emoji, 3), "")).toBe(true);
    expect(std.mem.eql(u8, truncate(emoji, 4), "\xF0\x9F\xA6\x84")).toBe(true);
    expect(std.mem.eql(u8, truncate(emoji, 5), "\xF0\x9F\xA6\x84h")).toBe(true);
    expect(std.mem.eql(u8, truncate(emoji, 6), emoji)).toBe(true);

    // 2-byte UTF-8 "é" (C3 A9)
    const accented = "caf\xC3\xA9";
    expect(std.mem.eql(u8, truncate(accented, 4), "caf")).toBe(true);
    expect(std.mem.eql(u8, truncate(accented, 5), accented)).toBe(true);
});

test("2. truncate-utf8-bytes — fast, alloc, byteLen, and invariant across all lengths", () => {
    const alloc = std.testing.allocator;
    const sample = "hello \xE4\xB8\x96\xE7\x95\x8C \xF0\x9F\x9A\x80!";

    for (i of 0..sample.len + 2) {
        const t = truncate(sample, i);
        const f = truncateFast(sample, i);
        expect(t.len <= i).toBe(true);
        expect(isValidUtf8(t)).toBe(true);
        expect(std.mem.eql(u8, t, f)).toBe(true);
        expect(truncatedByteLen(sample, i) == t.len).toBe(true);
    }

    expect(isTruncated(sample, 8)).toBe(true);
    expect(isTruncated(sample, sample.len)).toBe(false);

    const owned = try truncateAlloc(alloc, sample, 10);
    defer alloc.free(owned);
    expect(std.mem.eql(u8, owned, "hello \xE4\xB8\x96")).toBe(true);
});
