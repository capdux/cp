// cap/test/testPkgBaseX.cp — Tests for base-x package
const std = @import("std");
import { test, expect } from "cap:test";
import { encode, decode, encodeBytes, decodeBytes, BigUint, DecodeError, BaseXError } from "base-x";

test("base-x: binary and base58 roundtrip", () => {
    const alloc = std.testing.allocator;

    const decoded = try decode(alloc, "01", "11111111000000001111111100000000");
    defer alloc.free(decoded);
    const expected_bytes: [4]u8 = [0xFF, 0x00, 0xFF, 0x00];
    expect(std.mem.eql(u8, decoded, &expected_bytes)).toBe(true);

    const encoded = try encode(alloc, "01", decoded);
    defer alloc.free(encoded);
    expect(std.mem.eql(u8, encoded, "11111111000000001111111100000000")).toBe(true);

    const base58 = "123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz";
    const msg = "Hello World!";
    const enc58 = try encode(alloc, base58, msg);
    defer alloc.free(enc58);
    expect(std.mem.eql(u8, enc58, "2NEpo7TZRRrLZSi2U")).toBe(true);

    const dec58 = try decode(alloc, base58, enc58);
    defer alloc.free(dec58);
    expect(std.mem.eql(u8, dec58, msg)).toBe(true);
});

test("base-x: unicode alphabet roundtrip", () => {
    const alloc = std.testing.allocator;
    const alphabet = "😐😀";
    const input: [4]u8 = [0xFF, 0x00, 0xFF, 0x00];

    const encoded = try encode(alloc, alphabet, &input);
    defer alloc.free(encoded);
    expect(std.mem.eql(u8, encoded, "😀😀😀😀😀😀😀😀😐😐😐😐😐😐😐😐😀😀😀😀😀😀😀😀😐😐😐😐😐😐😐😐")).toBe(true);

    const decoded = try decode(alloc, alphabet, encoded);
    defer alloc.free(decoded);
    expect(std.mem.eql(u8, decoded, &input)).toBe(true);
});

test("base-x: leading zeros, bytes API, and BigUint math", () => {
    const alloc = std.testing.allocator;
    const hex_alpha = "0123456789abcdef";
    const data: [4]u8 = [0x00, 0x00, 0x01, 0x0F];
    const enc = try encodeBytes(alloc, hex_alpha, &data);
    defer alloc.free(enc);
    const dec_out = try decodeBytes(alloc, hex_alpha, enc);
    defer alloc.free(dec_out);
    expect(std.mem.eql(u8, dec_out, &data)).toBe(true);

    let big = try BigUint.fromBytesBe(alloc, &data);
    defer big.deinit();
    expect(big.isZero()).toBe(false);
    const rem = big.divMod(16);
    expect(rem).toBe(15);

    expect(std.mem.eql(u8, DecodeError.message(), "Failed to decode the given data")).toBe(true);
});
