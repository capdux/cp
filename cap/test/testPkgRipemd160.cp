// Tests for ripemd160 (npm/ripemd160@2.0.3)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    RIPEMD160,
    InputEncoding,
    DigestEncoding,
    createHash,
    ripemd160,
    ripemd160Hex,
    ripemd160Base64,
    verifyHex,
    parseInputEncoding,
    parseDigestEncoding,
} from "ripemd160";

test("ripemd160: standard RIPEMD-160 test vectors", () => {
    let hex_buf: [40]u8 = undefined;

    const h_empty = try ripemd160Hex("", hex_buf[0..40]);
    expect(std.mem.eql(u8, h_empty, "9c1185a5c5e9fc54612808977ee8f548b2258d31")).toBe(true);

    const h_abc = try ripemd160Hex("abc", hex_buf[0..40]);
    expect(std.mem.eql(u8, h_abc, "8eb208f7e05d987a9b044a8e98c6b087f15a0bfc")).toBe(true);

    const h_msg = try ripemd160Hex("message digest", hex_buf[0..40]);
    expect(std.mem.eql(u8, h_msg, "5d0689ef49d2fae572b881b123a85ffa21595f36")).toBe(true);

    const raw_abc = ripemd160("abc");
    expect(raw_abc[0]).toBe(u8(0x8e));
    expect(raw_abc[1]).toBe(u8(0xb2));
    expect(raw_abc[19]).toBe(u8(0xfc));

    expect(verifyHex("abc", "8EB208F7E05D987A9B044A8E98C6B087F15A0BFC")).toBe(true);
    expect(verifyHex("abc", "0000000000000000000000000000000000000000")).toBe(false);
});

test("ripemd160: streaming update, clone, hex input, base64 output, and finalization guard", () => {
    const alloc = std.testing.allocator;
    let h = createHash();
    try h.update("The quick brown fox ");
    let snap = h.clone();
    try h.update("jumps over the lazy dog");
    expect(h.bytesProcessed()).toBe(u64(43));

    const hex_alloc = try h.digestAlloc(alloc, DigestEncoding.hex);
    defer alloc.free(hex_alloc);
    expect(std.mem.eql(u8, hex_alloc, "37f332f68db77bd9d7edd4969571ad671cf9dd3b")).toBe(true);
    expect(h.isFinalized()).toBe(true);

    // Updating after digest must fail
    let failed = false;
    h.update("more") catch { failed = true; };
    expect(failed).toBe(true);

    // Cloned state continues independently
    try snap.update("jumps over the lazy cog");
    let hex_buf: [40]u8 = undefined;
    const h2 = try snap.digestHex(hex_buf[0..40]);
    expect(std.mem.eql(u8, h2, "132072df690933835eb8b6ad0b77e7b6f14acad7")).toBe(true);

    // Hex-encoded input ("616263" == "abc") and base64 output
    let h3 = RIPEMD160.new();
    const enc_in = try parseInputEncoding("hex");
    try h3.updateEncoded("616263", enc_in);
    let b64_buf: [28]u8 = undefined;
    const b64 = try h3.digestBase64(b64_buf[0..28]);
    expect(b64.len).toBe(28);
    const b64_direct = try ripemd160Base64("abc", b64_buf[0..28]);
    expect(std.mem.eql(u8, b64, b64_direct)).toBe(true);

    const enc_out = try parseDigestEncoding("raw");
    expect(enc_out == DigestEncoding.raw).toBe(true);
});
