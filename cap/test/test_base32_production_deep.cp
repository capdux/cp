// Source: cp/cap/test/test_base32_production_deep.cp
const std = @import("std");
import { test, expect_eq } from "cap:test";
import cap from "cap";
import { Base32Error, Variant, encodedLen, encodeAlloc, decodeAlloc } from "cap:codec";

test("base32: RFC 4648 Section 10 official test vectors", () => {
    const alloc = std.heap.page_allocator;
    const inputs: [7][]const u8 = [ "", "f", "fo", "foo", "foob", "fooba", "foobar" ];
    const expected: [7][]const u8 = [
        "",
        "MY======",
        "MZXQ====",
        "MZXW6===",
        "MZXW6YQ=",
        "MZXW6YTB",
        "MZXW6YTBOI======",
    ];
    let i: usize = 0;
    while (i < inputs.len) : (i += 1) {
        const enc = encodeAlloc(alloc, inputs[i], .Standard, true) catch unreachable;
        defer alloc.free(enc);
        expect_eq(std.mem.eql(u8, enc, expected[i]), true);

        const orig = decodeAlloc(alloc, enc, .Standard) catch unreachable;
        defer alloc.free(orig);
        expect_eq(std.mem.eql(u8, orig, inputs[i]), true);
    }
});

test("base32: RFC 4648 Base32hex test vector & unpadded mode", () => {
    const alloc = std.heap.page_allocator;
    const enc = encodeAlloc(alloc, "foobar", .Hex, true) catch unreachable;
    defer alloc.free(enc);
    expect_eq(std.mem.eql(u8, enc, "CPNMUOJ1E8======"), true);

    const unpadded = encodeAlloc(alloc, "foo", .Standard, false) catch unreachable;
    defer alloc.free(unpadded);
    expect_eq(std.mem.eql(u8, unpadded, "MZXW6"), true);
    expect_eq(encodedLen(3, false), 5);
    expect_eq(encodedLen(3, true), 8);
});

test("base32: Crockford normalization (O->0, I/L->1, hyphens, lowercase)", () => {
    const alloc = std.heap.page_allocator;
    const enc = encodeAlloc(alloc, "Hi!", .Crockford, false) catch unreachable;
    defer alloc.free(enc);
    const orig = decodeAlloc(alloc, enc, .Crockford) catch unreachable;
    defer alloc.free(orig);
    expect_eq(std.mem.eql(u8, orig, "Hi!"), true);

    // 0/O and 1/I/L equivalence (O->0, I->1, L->1, o->0)
    const d1 = decodeAlloc(alloc, "0110-abcd", .Crockford) catch unreachable;
    defer alloc.free(d1);
    const d2 = decodeAlloc(alloc, "OILo-ABCD", .Crockford) catch unreachable;
    defer alloc.free(d2);
    expect_eq(std.mem.eql(u8, d1, d2), true);
});

test("base32: rejects invalid characters & mid-stream padding", () => {
    const alloc = std.heap.page_allocator;
    let bad_pad = false;
    const r1 = decodeAlloc(alloc, "MZXW6==A", .Standard) catch |e| blk: {
        bad_pad = (e == Base32Error.InvalidPadding);
        break :blk "";
    };
    if (r1.len > 0) alloc.free(r1);
    expect_eq(bad_pad, true);

    let bad_char = false;
    const r2 = decodeAlloc(alloc, "MZXW6!==", .Standard) catch |e| blk: {
        bad_char = (e == Base32Error.InvalidCharacter);
        break :blk "";
    };
    if (r2.len > 0) alloc.free(r2);
    expect_eq(bad_char, true);
});

test("base32: cap.base32 dynamic mount & zero leak", () => {
    const alloc = std.heap.page_allocator;
    const enc = cap.codec.encodeAlloc(alloc, "cp-lang", .Standard, true) catch unreachable;
    defer alloc.free(enc);
    const orig = cap.codec.decodeAlloc(alloc, enc, .Standard) catch unreachable;
    defer alloc.free(orig);
    expect_eq(std.mem.eql(u8, orig, "cp-lang"), true);
});
