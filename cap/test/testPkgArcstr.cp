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
    join,
    serializeArcStr,
    deserializeArcStr,
    serializeSubstr,
    deserializeSubstr,
    trimSlice,
} from "arcstr";

test("arcstr: zero-cost static literals and PackedFlagUint", () => {
    const empty = ArcStr.new();
    try expect.eq(empty.isEmpty(), true);
    try expect.eq(empty.isStatic(), true);
    try expect.eq(empty.strongCount(), @as(usize?, null));
    try expect.strEq(empty.asStr(), "");

    let lit = literal("amazing constant");
    defer lit.deinit();
    try expect.eq(lit.isStatic(), true);
    try expect.eq(lit.isUnique(), false);
    try expect.strEq(lit.asStatic() ?? "", "amazing constant");

    let lit2 = lit.clone();
    defer lit2.deinit();
    try expect.eq(ArcStr.ptrEq(&lit, &lit2), true);
    try expect.eq(lit.eql(lit2), true);
    try expect.eq(lit.cmp(lit2), Ordering.Equal);

    const pf = PackedFlagUint.new(true, 42) ?? PackedFlagUint.FALSE_ONE;
    try expect.eq(pf.flagPart(), true);
    try expect.eq(pf.uintPart(), @as(usize, 42));
});

test("arcstr: dynamic allocation, refcounting, repeat, and leak-free drop", () => {
    const alloc = std.testing.allocator;

    let a = try ArcStr.fromSlice(alloc, "hello world");
    try expect.eq(a.isStatic(), false);
    try expect.eq(a.asStatic(), @as(([]const u8)?, null));
    try expect.eq(a.strongCount(), @as(usize?, 1));
    try expect.eq(a.isUnique(), true);

    let b = a.clone();
    try expect.eq(a.strongCount(), @as(usize?, 2));
    try expect.eq(a.isUnique(), false);
    try expect.eq(ArcStr.ptrEq(&a, &b), true);

    b.deinit();
    try expect.eq(a.strongCount(), @as(usize?, 1));
    try expect.eq(a.isUnique(), true);
    a.deinit();

    let rep = try ArcStr.tryRepeat(alloc, "ab", 5);
    defer rep.deinit();
    try expect.strEq(rep.asStr(), "ababababab");

    let empty_rep = try ArcStr.tryRepeat(alloc, "ab", 0);
    try expect.eq(empty_rep.isStatic(), true);
    try expect.strEq(empty_rep.asStr(), "");
});

test("arcstr: Substr slicing, nested substr, substrFrom, substrUsing, trim & split", () => {
    const alloc = std.testing.allocator;

    let parent = try ArcStr.fromSlice(alloc, "  hello:world  ");
    defer parent.deinit();

    let trimmed = parent.trim();
    defer trimmed.deinit();
    try expect.strEq(trimmed.asStr(), "hello:world");
    try expect.eq(trimmed.range().eql(Range.new(2, 13)), true);
    try expect.eq(parent.strongCount(), @as(usize?, 2));

    let sub1 = try trimmed.substr(0, 5);
    defer sub1.deinit();
    try expect.strEq(sub1.asStr(), "hello");

    let sub2 = try parent.substrUsing(trimSlice);
    defer sub2.deinit();
    try expect.eq(Substr.shallowEq(&trimmed, &sub2), true);

    let pair = trimmed.splitOnce(":") ?? return error.UnexpectedNull;
    defer pair.deinit();
    try expect.strEq(pair.left.asStr(), "hello");
    try expect.strEq(pair.right.asStr(), "world");

    // Non-subslice should fail substrFrom
    try expect.error(ArcStrError.NotASubstring, parent.substrFrom("unrelated"));

    // Static literalSubstr
    let ls = literalSubstr("static-sub");
    defer ls.deinit();
    try expect.eq(ls.isStatic(), true);
    try expect.strEq(ls.asStatic() ?? "", "static-sub");
});

test("arcstr: format, join, builder, pool, and JSON serde roundtrip", () => {
    const alloc = std.testing.allocator;

    let f = try format(alloc, "val={d}", .{42});
    defer f.deinit();
    try expect.strEq(f.asStr(), "val=42");

    const parts: [3][]const u8 = ["a", "b", "c"];
    let j = try join(alloc, &parts, "-");
    defer j.deinit();
    try expect.strEq(j.asStr(), "a-b-c");

    let builder = ArcStrBuilder.init(alloc);
    defer builder.deinit();
    try builder.pushStr("hi");
    try builder.pushByte(' ');
    try builder.pushRepeat("!", 3);
    let built = try builder.finish();
    defer built.deinit();
    try expect.strEq(built.asStr(), "hi !!!");

    let pool = ArcStrPool.init(alloc);
    defer pool.deinit();
    let i1 = try pool.intern("shared-key");
    defer i1.deinit();
    let i2 = try pool.intern("shared-key");
    defer i2.deinit();
    try expect.eq(ArcStr.ptrEq(&i1, &i2), true);

    let orig = try ArcStr.fromSlice(alloc, "line1\n\"quoted\"\\ok");
    defer orig.deinit();
    const json = try serializeArcStr(alloc, &orig);
    defer alloc.free(json);
    let decoded = try deserializeArcStr(alloc, json);
    defer decoded.deinit();
    try expect.eq(orig.eql(decoded), true);

    let sub = try orig.substr(0, 5);
    defer sub.deinit();
    const sjson = try serializeSubstr(alloc, &sub);
    defer alloc.free(sjson);
    let sdec = try deserializeSubstr(alloc, sjson);
    defer sdec.deinit();
    try expect.strEq(sdec.asStr(), "line1");
});
