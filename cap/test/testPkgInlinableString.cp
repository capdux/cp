// Tests for inlinable-string (crates.io/inlinable_string@0.1.15)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    INLINE_STRING_CAPACITY,
    InlineString,
    InlineStringError,
    OwnedString,
    InlinableString,
    StringExtError,
} from "inlinable-string";

fn isAsciiAlpha(cp: u21): bool {
    return (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z');
}

test("inlinable-string: InlineString push, insert, remove, pop, truncate", () => {
    let s = InlineString.new();
    expect(s.isEmpty()).toBe(true);
    expect(s.capacity()).toBe(INLINE_STRING_CAPACITY);

    try s.pushStr("hello");
    try s.push(' ');
    try s.pushStr("world");
    expect(s.eqlStr("hello world")).toBe(true);
    expect(s.len()).toBe(11);

    try s.insert(5, ',');
    expect(s.eqlStr("hello, world")).toBe(true);

    const removed = try s.remove(5);
    expect(removed).toBe(',');
    expect(s.eqlStr("hello world")).toBe(true);

    expect(s.pop().?).toBe('d');
    expect(s.eqlStr("hello worl")).toBe(true);

    try s.truncate(5);
    expect(s.eqlStr("hello")).toBe(true);

    // Overflow returns NotEnoughSpace
    const err_res = s.pushStr("0123456789012345678901234567890");
    expect(err_res == InlineStringError.NotEnoughSpace).toBe(true);
});

test("inlinable-string: InlinableString transparent inline-to-heap promotion and shrinkToFit demotion", () => {
    const alloc = std.testing.allocator;
    let s = try InlinableString.fromStr(alloc, "short");
    defer s.deinit();

    expect(s.isInline()).toBe(true);
    expect(s.eqlStr("short")).toBe(true);

    // Spill past 30 bytes to heap
    try s.pushStr(" — this string is definitely longer than thirty bytes!");
    expect(s.isHeap()).toBe(true);
    expect(InlinableString.startsWith(s, "short")).toBe(true);
    expect(InlinableString.endsWith(s, "bytes!")).toBe(true);
    expect(s.contains("thirty")).toBe(true);

    // Truncate back down and shrinkToFit -> demotes back to inline
    try s.truncate(5);
    s.shrinkToFit();
    expect(s.isInline()).toBe(true);
    expect(s.eqlStr("short")).toBe(true);
});

test("inlinable-string: UTF-8 multibyte, UTF-16 strict/lossy, and JSON serde", () => {
    const alloc = std.testing.allocator;

    // UTF-16 with surrogate pair (😀 = U+1F600 = 0xD83D, 0xDE00)
    const u16_valid: [4]u16 = ['H', 'i', 0xD83D, 0xDE00];
    let s16 = try InlinableString.fromUtf16(alloc, &u16_valid);
    defer s16.deinit();
    expect(s16.isInline()).toBe(true);
    expect(s16.eqlStr("Hi😀")).toBe(true);
    expect(s16.pop().?).toBe(0x1F600);
    expect(s16.eqlStr("Hi")).toBe(true);

    // Unpaired surrogate fails strict, succeeds lossy
    const u16_bad: [2]u16 = ['A', 0xD800];
    expect(InlinableString.fromUtf16(alloc, &u16_bad) == StringExtError.InvalidUtf16).toBe(true);
    let lossy = try InlinableString.fromUtf16Lossy(alloc, &u16_bad);
    defer lossy.deinit();
    expect(InlinableString.startsWith(lossy, "A")).toBe(true);

    // JSON round-trip
    let orig = try InlinableString.fromStr(alloc, "line1\n\"quoted\"");
    defer orig.deinit();
    const json = try orig.toJson(alloc);
    defer alloc.free(json);
    let parsed = try InlinableString.fromJson(alloc, json);
    defer parsed.deinit();
    expect(parsed.eql(orig)).toBe(true);
});

test("inlinable-string: OwnedString retain, insertStr, hash, and order", () => {
    const alloc = std.testing.allocator;
    let o = try OwnedString.fromStr(alloc, "a1b2c3");
    defer o.deinit();
    o.retain(isAsciiAlpha);
    expect(o.eqlStr("abc")).toBe(true);

    try o.insertStr(1, "XYZ");
    expect(o.eqlStr("aXYZbc")).toBe(true);

    let s1 = try InlinableString.fromStr(alloc, "alpha");
    defer s1.deinit();
    let s2 = try InlinableString.fromStr(alloc, "beta");
    defer s2.deinit();
    expect(s1.order(s2) == .lt).toBe(true);
    expect(s1.hash() != s2.hash()).toBe(true);
});
