// cap/test/testPkgDissimilar.cp — Comprehensive tests for dissimilar package
import { test, expect } from "cap:test";
import { CpVec } from "cap:collections";
import {
    Chunk,
    ChunkKind,
    Range,
    RangeBounds,
    diff,
    find,
    commonPrefix,
    commonSuffix,
    commonOverlap,
    decodeUtf8Chars,
} from "dissimilar";

const std = @import("std");

test("dissimilar: equal, empty, insert, delete basics", () => {
    let d0 = diff("", "");
    defer d0.deinit();
    expect(d0.len == 0).toBe(true);

    let d1 = diff("hello world", "hello world");
    defer d1.deinit();
    expect(d1.len == 1).toBe(true);
    expect(d1.asSlice()[0].eql(Chunk.equal("hello world"))).toBe(true);

    let d2 = diff("", "inserted");
    defer d2.deinit();
    expect(d2.len == 1).toBe(true);
    expect(d2.asSlice()[0].eql(Chunk.insert("inserted"))).toBe(true);

    let d3 = diff("deleted", "");
    defer d3.deinit();
    expect(d3.len == 1).toBe(true);
    expect(d3.asSlice()[0].eql(Chunk.delete("deleted"))).toBe(true);
});

test("dissimilar: semantic diff and lossless cleanup", () => {
    let d = diff("The cat came.", "The dog came.");
    defer d.deinit();
    expect(d.len == 4).toBe(true);
    expect(d.asSlice()[0].eql(Chunk.equal("The "))).toBe(true);
    expect(d.asSlice()[1].eql(Chunk.delete("cat"))).toBe(true);
    expect(d.asSlice()[2].eql(Chunk.insert("dog"))).toBe(true);
    expect(d.asSlice()[3].eql(Chunk.equal(" came."))).toBe(true);

    // Format debug check
    let buf: CpVec<u8> = CpVec<u8>.new();
    defer buf.deinit();
    d.asSlice()[1].formatDebug(&buf);
    expect(std.mem.eql(u8, buf.asSlice(), "Delete(\"cat\")")).toBe(true);
});

test("dissimilar: Two-Way find and UTF-8 diff", () => {
    let hay = decodeUtf8Chars("abracadabra");
    defer hay.deinit();
    let needle = decodeUtf8Chars("cada");
    defer needle.deinit();
    const pos = find(hay.asSlice(), needle.asSlice());
    expect(pos != null && pos.? == 4).toBe(true);

    // Multi-byte UTF-8 roundtrip
    let u = diff("你好世界", "你好CP世界");
    defer u.deinit();
    expect(u.len == 3).toBe(true);
    expect(u.asSlice()[0].eql(Chunk.equal("你好"))).toBe(true);
    expect(u.asSlice()[1].eql(Chunk.insert("CP"))).toBe(true);
    expect(u.asSlice()[2].eql(Chunk.equal("世界"))).toBe(true);
});

test("dissimilar: Range helpers and commonPrefix/Suffix/Overlap", () => {
    let c1 = decodeUtf8Chars("abcdef");
    defer c1.deinit();
    let c2 = decodeUtf8Chars("defghi");
    defer c2.deinit();
    const r1 = Range.new(c1.asSlice());
    const r2 = Range.new(c2.asSlice());
    expect(commonOverlap(r1, r2) == 3).toBe(true);
    expect(commonPrefix(r1, r1.substringFrom(0)) == 6).toBe(true);
    expect(commonSuffix(r1, r2) == 0).toBe(true);
    expect(r1.get(RangeBounds.range(1, 4)) != null).toBe(true);
});
