// Tests for bytestring (crates.io/bytestring@1.6.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { Bytes, BytesMut, Ordering } from "../../packages/bytes/src/index.cp";
import {
    ByteString,
    RangeBounds,
    validateUtf8,
    isCharBoundary,
} from "bytestring";

test("bytestring: constructors, len, isEmpty, asStr, equality, ordering", () => {
    const empty = ByteString.new();
    expect(empty.isEmpty()).toBe(true);
    expect(empty.len() == 0).toBe(true);
    expect(empty.eqlStr("")).toBe(true);

    const hello = ByteString.fromStatic("hello");
    expect(hello.len() == 5).toBe(true);
    expect(!hello.isEmpty()).toBe(true);
    expect(hello.eqlStr("hello")).toBe(true);
    expect(ByteString.startsWith(hello, "hel")).toBe(true);
    expect(ByteString.endsWith(hello, "llo")).toBe(true);
    expect(ByteString.contains(hello, "ell")).toBe(true);

    const world = try ByteString.fromStr("world");
    expect(hello.cmp(world) == Ordering.Less).toBe(true);
    expect(hello.hash() != world.hash()).toBe(true);

    const cloned = hello.clone();
    expect(hello.eql(cloned)).toBe(true);
    expect(hello.intoBytes().eqSlice("hello")).toBe(true);
});

test("bytestring: UTF-8 validation and FromUtf8Error retention", () => {
    // Valid multi-byte UTF-8 and >64-byte ASCII fast path
    const long_ascii = "abcdefghijklmnopqrstuvwxyz0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_extra";
    expect(validateUtf8(long_ascii) == null).toBe(true);

    const valid_res = ByteString.fromUtf8(Bytes.fromStatic("aµ🦀z"));
    expect(valid_res.isOk()).toBe(true);
    const s = try valid_res.unwrap();
    expect(s.eqlStr("aµ🦀z")).toBe(true);

    // Invalid UTF-8 retains original Bytes and exact valid_up_to / error_len
    const bad_bytes = Bytes.fromStatic("hello\xff");
    const err_res = ByteString.fromUtf8(bad_bytes);
    expect(err_res.isErr()).toBe(true);
    const err = try err_res.unwrapErr();
    expect(err.utf8Error().validUpTo() == 5).toBe(true);
    expect(err.utf8Error().errorLen().? == 1).toBe(true);
    expect(err.intoBytes().eqSlice("hello\xff")).toBe(true);

    // Incomplete trailing UTF-8 sequence (error_len == null)
    const trunc_err = validateUtf8("\xC3");
    expect(trunc_err != null).toBe(true);
    expect(trunc_err.?.validUpTo() == 0).toBe(true);
    expect(trunc_err.?.errorLen() == null).toBe(true);

    // BytesMut freeze conversion
    let bm = BytesMut.withCapacity(16);
    bm.putSlice("frozen");
    const bs_mut = try ByteString.tryFromBytesMut(bm);
    expect(bs_mut.eqlStr("frozen")).toBe(true);
});

test("bytestring: slice, sliceRange, sliceRef, splitOff, splitTo, splitAt, truncate, advance", () => {
    const mu = ByteString.fromStatic("aµz");
    expect(isCharBoundary(mu.asStr(), 0)).toBe(true);
    expect(isCharBoundary(mu.asStr(), 1)).toBe(true);
    expect(isCharBoundary(mu.asStr(), 2)).toBe(false);
    expect(isCharBoundary(mu.asStr(), 3)).toBe(true);

    const mid = try mu.slice(1, 3);
    expect(mid.eqlStr("µ")).toBe(true);

    const r = try mu.sliceRange(RangeBounds.rangeFrom(1));
    expect(r.eqlStr("µz")).toBe(true);

    const padded = ByteString.fromStatic("  foo  ");
    const sub = padded.trimSlice();
    const sliced_ref = try padded.sliceRef(sub);
    expect(sliced_ref.eqlStr("foo")).toBe(true);
    expect(padded.trim().eqlStr("foo")).toBe(true);

    // splitOff
    let t1 = ByteString.fromStatic("hello world");
    const suf = try t1.splitOff(5);
    expect(t1.eqlStr("hello")).toBe(true);
    expect(suf.eqlStr(" world")).toBe(true);

    // splitTo
    let t2 = ByteString.fromStatic("hello world");
    const pre = try t2.splitTo(5);
    expect(pre.eqlStr("hello")).toBe(true);
    expect(t2.eqlStr(" world")).toBe(true);

    // splitAt
    const t3 = ByteString.fromStatic("hello world");
    const pair = try t3.splitAt(5);
    expect(pair.first.eqlStr("hello")).toBe(true);
    expect(pair.second.eqlStr(" world")).toBe(true);
    expect(t3.eqlStr("hello world")).toBe(true);

    // truncate & advance
    let t4 = ByteString.fromStatic("hello world");
    try t4.truncate(5);
    expect(t4.eqlStr("hello")).toBe(true);

    let t5 = ByteString.fromStatic("µ: value");
    try t5.advance(4);
    expect(t5.eqlStr("value")).toBe(true);
});

test("bytestring: JSON serialize and deserialize roundtrip", () => {
    const alloc = std.testing.allocator;
    const orig = ByteString.fromStatic("hi \"cp\"\n\t\\ok");
    const json = try orig.serializeJson(alloc);
    defer alloc.free(json);
    expect(std.mem.eql(u8, json, "\"hi \\\"cp\\\"\\n\\t\\\\ok\"")).toBe(true);

    const decoded = try ByteString.deserializeJson(alloc, json);
    expect(decoded.eql(orig)).toBe(true);
});
