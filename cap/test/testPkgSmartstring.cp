// Tests for smartstring (crates.io/smartstring@2.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    MAX_INLINE,
    SmartStringMode,
    Marker,
    SmartString,
    CompactString,
    LazyCompactString,
    Drain,
    SmartStringError,
    StrOrder,
    strSplitOnce,
    strCountMatches,
    strReplaceAlloc,
} from "smartstring";

fn isNotVowel(cp: u21): bool {
    return cp != 'a' && cp != 'e' && cp != 'i' && cp != 'o' && cp != 'u';
}

test("smartstring: inline SSO up to MAX_INLINE (23) and promotion to boxed at 24", () => {
    const alloc = std.testing.allocator;
    expect(MAX_INLINE).toBe(23);

    let s = CompactString.new(alloc);
    defer s.deinit();
    expect(s.isInline()).toBe(true);
    expect(s.isEmpty()).toBe(true);
    expect(s.capacity()).toBe(23);

    // Exactly 23 bytes stays inline (zero heap allocation!)
    try s.pushStr("12345678901234567890123");
    expect(s.len()).toBe(23);
    expect(s.isInline()).toBe(true);
    expect(s.eqlStr("12345678901234567890123")).toBe(true);

    // Adding 1 more byte promotes to Boxed
    try s.push('4');
    expect(s.len()).toBe(24);
    expect(s.isBoxed()).toBe(true);
    expect(s.eqlStr("123456789012345678901234")).toBe(true);

    // Compact mode: popping 1 byte demotes back to Inline!
    const popped = s.pop();
    expect(popped.?).toBe('4');
    expect(s.len()).toBe(23);
    expect(s.isInline()).toBe(true);
});

test("smartstring: LazyCompact stays boxed on truncate/clear until shrinkToFit", () => {
    const alloc = std.testing.allocator;
    let lazy = try LazyCompactString.fromSlice(alloc, "this string is definitely longer than 23 bytes");
    defer lazy.deinit();
    expect(lazy.isBoxed()).toBe(true);

    // Truncating below 23 bytes keeps LazyCompact boxed
    try lazy.truncate(4);
    expect(lazy.eqlStr("this")).toBe(true);
    expect(lazy.isBoxed()).toBe(true);

    // Explicit shrinkToFit demotes back to inline
    lazy.shrinkToFit();
    expect(lazy.isInline()).toBe(true);
    expect(lazy.eqlStr("this")).toBe(true);

    // Inline vs boxed hashes are identical
    let inl = try CompactString.fromSlice(alloc, "this");
    defer inl.deinit();
    expect(lazy.hash()).toBe(inl.hash());
});

test("smartstring: insert, remove, replaceRange, splitOff, retain, Drain, UTF-8", () => {
    const alloc = std.testing.allocator;
    let s = try CompactString.fromSlice(alloc, "hello world");
    defer s.deinit();

    try s.insertStr(5, " smart");
    expect(s.eqlStr("hello smart world")).toBe(true);
    expect(s.isInline()).toBe(true);

    try s.replaceRange(6, 11, "compact-inline-optimized");
    expect(s.isBoxed()).toBe(true);
    expect(s.eqlStr("hello compact-inline-optimized world")).toBe(true);

    // Split off tail
    let tail = try s.splitOff(6);
    defer tail.deinit();
    expect(s.eqlStr("hello ")).toBe(true);
    expect(s.isInline()).toBe(true);
    expect(tail.eqlStr("compact-inline-optimized world")).toBe(true);

    // Drain range
    {
        let dr = try Drain(.Compact).init(&tail, 7, 24);
        defer dr.deinit();
        expect(dr.next().?).toBe('-');
    }
    expect(tail.eqlStr("compact world")).toBe(true);
    expect(tail.isInline()).toBe(true);

    // Retain
    tail.retain(isNotVowel);
    expect(tail.eqlStr("cmpct wrld")).toBe(true);

    // Multi-byte UTF-8
    let u = try CompactString.fromUtf8(alloc, "你好!");
    defer u.deinit();
    expect(u.isInline()).toBe(true);
    expect(u.charCount()).toBe(3);
    expect(u.pop().?).toBe('!');
    expect(u.pop().?).toBe(0x597D);
    expect(u.pop().?).toBe(0x4F60);
    expect(u.isEmpty()).toBe(true);
});

test("smartstring: search, trim, case, JSON serde, Marker bit encoding", () => {
    const alloc = std.testing.allocator;
    let s = try CompactString.fromSlice(alloc, "  Hello, SmartString!  ");
    defer s.deinit();
    expect(std.mem.eql(u8, s.trim(), "Hello, SmartString!")).toBe(true);
    expect(s.contains("Smart")).toBe(true);
    expect(s.find("Smart").?).toBe(9);
    s.makeAsciiLowercase();
    expect(s.contains("smartstring")).toBe(true);

    // JSON round-trip via cap:json JsonValue
    const jv = s.toJsonValue();
    let s2 = try CompactString.fromJsonValue(alloc, jv);
    defer s2.deinit();
    expect(s.eql(&s2)).toBe(true);
    expect(s.cmp(&s2) == .Equal).toBe(true);

    // Marker encoding check
    const m = Marker.newInline(17);
    expect(m.isInline()).toBe(true);
    expect(m.data()).toBe(17);

    // String ops helpers
    const pair = strSplitOnce("key=value=extra", "=").?;
    expect(std.mem.eql(u8, pair.before, "key")).toBe(true);
    expect(std.mem.eql(u8, pair.after, "value=extra")).toBe(true);
    expect(strCountMatches("ababa", "ab")).toBe(2);

    const replaced = try strReplaceAlloc(alloc, "foo bar foo", "foo", "baz");
    defer alloc.free(replaced);
    expect(std.mem.eql(u8, replaced, "baz bar baz")).toBe(true);
});
