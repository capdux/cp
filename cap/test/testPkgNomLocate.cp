// Tests for nom-locate (crates.io/nom_locate@5.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    LocatedSpan,
    Span,
    newSpan,
    position,
    tag,
    tagNoCase,
    takeUntil,
    take,
    takeWhile1,
    takeTill,
    rest,
    recognize,
    CompareResult,
} from "nom-locate";

fn isDigit(b: u8): bool {
    return b >= '0' && b <= '9';
}

fn isEqSign(b: u8): bool {
    return b == '=';
}

fn strLen(s: []const u8): usize {
    return s.len;
}

test("nom-locate: foobar multiline offset, line, column, and position", () => {
    const input = newSpan("Lorem ipsum \n foobar");

    const r1 = takeUntil(void, input, "foo").?;
    const pos = position(void, r1.remaining);
    const r2 = tag(void, pos.remaining, "foo").?;
    const r3 = tag(void, r2.remaining, "bar").?;

    expect(pos.taken.locationOffset()).toBe(14);
    expect(pos.taken.locationLine()).toBe(2);
    expect(pos.taken.getColumn()).toBe(2);
    expect(std.mem.eql(u8, pos.taken.fragmentSlice(), "")).toBe(true);
    expect(std.mem.eql(u8, r2.taken.fragmentSlice(), "foo")).toBe(true);
    expect(std.mem.eql(u8, r3.taken.fragmentSlice(), "bar")).toBe(true);
    expect(r3.remaining.isEmpty()).toBe(true);
});

test("nom-locate: UTF-8 column and naive UTF-8 column", () => {
    const span = newSpan("メカジキ");
    const idx = span.findSubstring("ジ").?;
    const sub = span.takeFrom(idx);

    expect(sub.getColumn()).toBe(7);
    expect(sub.getUtf8Column()).toBe(3);
    expect(sub.naiveGetUtf8Column()).toBe(3);
});

test("nom-locate: getLineBeginning recovers full line", () => {
    const program = newSpan("Hello World!\nThis is a multi-line input\nthat ends after this line.\n");
    const multi_idx = program.findSubstring("multi").?;
    const at_multi = program.takeFrom(multi_idx);

    expect(at_multi.locationLine()).toBe(2);
    expect(std.mem.eql(u8, at_multi.getLineBeginning(), "This is a multi-line input")).toBe(true);
});

test("nom-locate: extra metadata, mapExtra, equality, and hashing", () => {
    const ExtraSpan = LocatedSpan([]const u8);
    const s1 = ExtraSpan.newExtra("hello\nworld", "file_a.txt");
    const s2 = ExtraSpan.newExtra("hello\nworld", "file_b.txt");

    // Equality ignores extra metadata
    expect(s1.eql(s2)).toBe(true);
    expect(std.mem.eql(u8, s1.extra, "file_a.txt")).toBe(true);

    // Hashing ignores extra metadata
    let h1 = std.hash.Wyhash.init(0);
    let h2 = std.hash.Wyhash.init(0);
    s1.hash(&h1);
    s2.hash(&h2);
    expect(h1.final() == h2.final()).toBe(true);

    // mapExtra transforms extra while preserving location
    const s1_world = s1.takeFrom(6);
    const mapped = s1_world.mapExtra(usize, strLen);
    expect(mapped.extra).toBe(10);
    expect(mapped.locationLine()).toBe(2);
    expect(mapped.locationOffset()).toBe(6);
    expect(std.mem.eql(u8, mapped.fragmentSlice(), "world")).toBe(true);
});

test("nom-locate: compare, compareNoCase, findToken, parseToInt, combinators", () => {
    const s = newSpan("key=12345");
    const k = takeTill(void, s, isEqSign);
    expect(std.mem.eql(u8, k.taken.fragmentSlice(), "key")).toBe(true);

    const eq = tag(void, k.remaining, "=").?;
    const digits = takeWhile1(void, eq.remaining, isDigit).?;
    expect(digits.taken.parseToInt(u32, 10).?).toBe(12345);

    const whole = recognize(void, s, digits.remaining);
    expect(std.mem.eql(u8, whole.fragmentSlice(), "key=12345")).toBe(true);

    expect(s.compareNoCase("KEY=") == CompareResult.ok).toBe(true);
    expect(s.compare("key=123456") == CompareResult.incomplete).toBe(true);
    expect(s.compare("xyz") == CompareResult.err).toBe(true);
    expect(s.findToken('=')).toBe(true);
    expect(s.findToken('z')).toBe(false);

    const t = take(void, s, 3).?;
    expect(std.mem.eql(u8, t.taken.fragmentSlice(), "key")).toBe(true);
    const r = rest(void, t.remaining);
    expect(std.mem.eql(u8, r.taken.fragmentSlice(), "=12345")).toBe(true);
    expect(r.remaining.isEmpty()).toBe(true);
});
