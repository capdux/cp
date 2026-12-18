// Tests for arcstr (crates.io/arcstr@1.2.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    ArcStr,
    Substr,
    ArcStrError,
    Range,
    Ordering,
    PackedFlagUint,
    ArcStrBuilder,
    ArcStrPool,
    literal,
    literalSubstr,
    format,
    join as joinArcStr,
    serializeArcStr,
    deserializeArcStr,
    serializeSubstr,
    deserializeSubstr,
    trimSlice,
} from "arcstr";

test("arcstr: zero-cost static literals and PackedFlagUint", () => {
    const empty = ArcStr.new();
    expect(empty.isEmpty()).toBe(true);
    expect(empty.isStatic()).toBe(true);
    expect(empty.strongCount()).toBe(@as(usize?, null));
    expect(std.mem.eql(u8, empty.asStr(), "")).toBe(true);

    let lit = literal("amazing constant");
    defer lit.deinit();
    expect(lit.isStatic()).toBe(true);
    expect(lit.isUnique()).toBe(false);
    expect(std.mem.eql(u8, lit.asStatic() ?? "", "amazing constant")).toBe(true);

    let lit2 = lit.clone();
    defer lit2.deinit();
    expect(ArcStr.ptrEq(&lit, &lit2)).toBe(true);
    expect(lit.eql(lit2)).toBe(true);
    expect(lit.cmp(lit2)).toBe(Ordering.Equal);

    const pf = PackedFlagUint.new(true, 42) ?? PackedFlagUint.FALSE_ONE;
    expect(pf.flagPart()).toBe(true);
    expect(pf.uintPart()).toBe(@as(usize, 42));
});

test("arcstr: dynamic allocation, refcounting, repeat, and leak-free drop", () => {
    const alloc: std.mem.Allocator = std.testing.allocator;

    let a = try ArcStr.fromSlice(alloc, "hello world");
    expect(a.isStatic()).toBe(false);
    expect(a.asStatic()).toBe(@as(([]const u8)?, null));
    expect(a.strongCount()).toBe(@as(usize?, 1));
    expect(a.isUnique()).toBe(true);

    let b = a.clone();
    expect(a.strongCount()).toBe(@as(usize?, 2));
    expect(a.isUnique()).toBe(false);
    expect(ArcStr.ptrEq(&a, &b)).toBe(true);

    b.deinit();
    expect(a.strongCount()).toBe(@as(usize?, 1));
    expect(a.isUnique()).toBe(true);
    a.deinit();

    let rep = try ArcStr.tryRepeat(alloc, "ab", 5);
    defer rep.deinit();
    expect(std.mem.eql(u8, rep.asStr(), "ababababab")).toBe(true);

    let empty_rep = try ArcStr.tryRepeat(alloc, "ab", 0);
    expect(empty_rep.isStatic()).toBe(true);
    expect(std.mem.eql(u8, empty_rep.asStr(), "")).toBe(true);
});

test("arcstr: Substr slicing, nested substr, substrFrom, substrUsing, trim & split", () => {
    const alloc: std.mem.Allocator = std.testing.allocator;

    let parent = try ArcStr.fromSlice(alloc, "  hello:world  ");
    defer parent.deinit();

    let trimmed = parent.trim();
    defer trimmed.deinit();
    expect(std.mem.eql(u8, trimmed.asStr(), "hello:world")).toBe(true);
    expect(trimmed.range().eql(Range.new(2, 13))).toBe(true);
    expect(parent.strongCount()).toBe(@as(usize?, 2));

    let sub1 = try trimmed.substr(0, 5);
    defer sub1.deinit();
    expect(std.mem.eql(u8, sub1.asStr(), "hello")).toBe(true);

    let sub2 = try parent.substrUsing(trimSlice);
    defer sub2.deinit();
    expect(Substr.shallowEq(&trimmed, &sub2)).toBe(true);

    let pair = trimmed.splitOnce(":") ?? return error.UnexpectedNull;
    defer pair.deinit();
    expect(std.mem.eql(u8, pair.left.asStr(), "hello")).toBe(true);
    expect(std.mem.eql(u8, pair.right.asStr(), "world")).toBe(true);

    // Non-subslice should fail substrFrom
    const bad_sub = parent.substrFrom("unrelated");
    expect(bad_sub == ArcStrError.NotASubstring).toBe(true);

    // Static literalSubstr
    let ls = literalSubstr("static-sub");
    defer ls.deinit();
    expect(ls.isStatic()).toBe(true);
    expect(std.mem.eql(u8, ls.asStatic() ?? "", "static-sub")).toBe(true);
});

test("arcstr: format, join, builder, pool, and JSON serde roundtrip", () => {
    const alloc: std.mem.Allocator = std.testing.allocator;

    let f = try format(alloc, "val={d}", .{42});
    defer f.deinit();
    expect(std.mem.eql(u8, f.asStr(), "val=42")).toBe(true);

    const parts: [3][]const u8 = ["a", "b", "c"];
    let j = try joinArcStr(alloc, &parts, "-");
    defer j.deinit();
    expect(std.mem.eql(u8, j.asStr(), "a-b-c")).toBe(true);

    let builder = ArcStrBuilder.init(alloc);
    defer builder.deinit();
    try builder.pushStr("hi");
    try builder.pushByte(' ');
    try builder.pushRepeat("!", 3);
    let built = try builder.finish();
    defer built.deinit();
    expect(std.mem.eql(u8, built.asStr(), "hi !!!")).toBe(true);

    let pool = ArcStrPool.init(alloc);
    defer pool.deinit();
    let i1 = try pool.intern("shared-key");
    defer i1.deinit();
    let i2 = try pool.intern("shared-key");
    defer i2.deinit();
    expect(ArcStr.ptrEq(&i1, &i2)).toBe(true);

    let orig = try ArcStr.fromSlice(alloc, "line1\n\"quoted\"\\ok");
    defer orig.deinit();
    const json = try serializeArcStr(alloc, &orig);
    defer alloc.free(json);
    let decoded = try deserializeArcStr(alloc, json);
    defer decoded.deinit();
    expect(orig.eql(decoded)).toBe(true);

    let sub = try orig.substr(0, 5);
    defer sub.deinit();
    const sjson = try serializeSubstr(alloc, &sub);
    defer alloc.free(sjson);
    let sdec = try deserializeSubstr(alloc, sjson);
    defer sdec.deinit();
    expect(std.mem.eql(u8, sdec.asStr(), "line1")).toBe(true);
});
