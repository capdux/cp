// Source: cp/cap/test/test_base64url_production_deep.cp
const std = @import("std");
import { test, expect_eq } from "cap:test";
import cap from "cap";
import {
    Base64UrlError,
    encodeStandard,
    decodeStandard,
    encodeUrlNoPad,
    decodeUrlNoPad,
    encodeUrlPadded,
    decodeUrlAuto,
} from "cap:codec";

test("base64url: RFC 4648 Section 10 official standard vectors", () => {
    const alloc = std.heap.page_allocator;
    const inputs: [7][]const u8 = [ "", "f", "fo", "foo", "foob", "fooba", "foobar" ];
    const expected: [7][]const u8 = [ "", "Zg==", "Zm8=", "Zm9v", "Zm9vYg==", "Zm9vYmE=", "Zm9vYmFy" ];

    let i: usize = 0;
    while (i < inputs.len) : (i += 1) {
        const enc = encodeStandard(alloc, inputs[i]) catch unreachable;
        defer alloc.free(enc);
        expect_eq(std.mem.eql(u8, enc, expected[i]), true);

        const orig = decodeStandard(alloc, enc) catch unreachable;
        defer alloc.free(orig);
        expect_eq(std.mem.eql(u8, orig, inputs[i]), true);
    }
});

test("base64url: URL-safe alphabet (- and _) without padding for JWT/JWK", () => {
    const alloc = std.heap.page_allocator;
    const binary: [4]u8 = [ 0xFB, 0xFF, 0xBF, 0x3E ];
    const url_enc = encodeUrlNoPad(alloc, &binary) catch unreachable;
    defer alloc.free(url_enc);
    expect_eq(std.mem.indexOfScalar(u8, url_enc, '+') == null, true);
    expect_eq(std.mem.indexOfScalar(u8, url_enc, '/') == null, true);
    expect_eq(std.mem.indexOfScalar(u8, url_enc, '=') == null, true);

    const orig = decodeUrlNoPad(alloc, url_enc) catch unreachable;
    defer alloc.free(orig);
    expect_eq(std.mem.eql(u8, orig, &binary), true);
});

test("base64url: encodeUrlPadded & decodeUrlAuto handles both padded and unpadded", () => {
    const alloc = std.heap.page_allocator;
    const padded = encodeUrlPadded(alloc, "hi!") catch unreachable;
    defer alloc.free(padded);
    const d1 = decodeUrlAuto(alloc, padded) catch unreachable;
    defer alloc.free(d1);
    expect_eq(std.mem.eql(u8, d1, "hi!"), true);

    const unpadded = encodeUrlNoPad(alloc, "hi") catch unreachable;
    defer alloc.free(unpadded);
    const d2 = decodeUrlAuto(alloc, unpadded) catch unreachable;
    defer alloc.free(d2);
    expect_eq(std.mem.eql(u8, d2, "hi"), true);
});

test("base64url: rejects invalid chars & bad padding", () => {
    const alloc = std.heap.page_allocator;
    let bad_char = false;
    const r1 = decodeUrlNoPad(alloc, "abc+def") catch |e| blk: {
        bad_char = (e == Base64UrlError.InvalidCharacter);
        break :blk "";
    };
    if (r1.len > 0) alloc.free(r1);
    expect_eq(bad_char, true);

    let bad_pad = false;
    const r2 = decodeStandard(alloc, "Zg=") catch |e| blk: {
        bad_pad = (e == Base64UrlError.InvalidPadding);
        break :blk "";
    };
    if (r2.len > 0) alloc.free(r2);
    expect_eq(bad_pad, true);
});

test("base64url: cap.base64url dynamic mount & zero leak", () => {
    const alloc = std.heap.page_allocator;
    const enc = cap.codec.encodeUrlNoPad(alloc, "cp-stdlib") catch unreachable;
    defer alloc.free(enc);
    const orig = cap.codec.decodeUrlAuto(alloc, enc) catch unreachable;
    defer alloc.free(orig);
    expect_eq(std.mem.eql(u8, orig, "cp-stdlib"), true);
});
