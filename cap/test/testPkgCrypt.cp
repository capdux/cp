// cap/test/testPkgCrypt.cp — Tests for crypt package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    rotl,
    rotr,
    endian,
    endianWords,
    randomBytes,
    bytesToWords,
    wordsToBytes,
    bytesToHex,
    hexToBytes,
    bytesToBase64,
    base64ToBytes,
} from "crypt";

test("crypt: rotl, rotr, endian, endianWords", () => {
    expect(rotl(0x12345678, 8) == 0x34567812).toBe(true);
    expect(rotr(0x12345678, 8) == 0x78123456).toBe(true);
    expect(endian(0x12345678) == 0x78563412).toBe(true);

    let ws: [2]u32 = [0x01020304, 0xAABBCCDD];
    endianWords(ws[0..2]);
    expect(ws[0] == 0x04030201).toBe(true);
    expect(ws[1] == 0xDDCCBBAA).toBe(true);
});

test("crypt: bytesToWords, wordsToBytes, randomBytes", () => {
    const alloc = std.testing.allocator;
    const raw: [6]u8 = [0x12, 0x34, 0x56, 0x78, 0xAB, 0xCD];
    const words = bytesToWords(alloc, raw[0..6]) catch unreachable;
    defer alloc.free(words);
    expect(words.len == 2).toBe(true);
    expect(words[0] == 0x12345678).toBe(true);
    expect(words[1] == 0xABCD0000).toBe(true);

    const bytes = wordsToBytes(alloc, words) catch unreachable;
    defer alloc.free(bytes);
    expect(bytes.len == 8).toBe(true);
    expect(bytes[0] == 0x12 && bytes[3] == 0x78 && bytes[4] == 0xAB && bytes[5] == 0xCD).toBe(true);

    const rnd = randomBytes(alloc, 16) catch unreachable;
    defer alloc.free(rnd);
    expect(rnd.len == 16).toBe(true);
});

test("crypt: bytesToHex, hexToBytes, bytesToBase64, base64ToBytes", () => {
    const alloc = std.testing.allocator;
    const msg = "Hello, Crypt!";
    const hex = bytesToHex(alloc, msg) catch unreachable;
    defer alloc.free(hex);
    expect(std.mem.eql(u8, hex, "48656c6c6f2c20437279707421")).toBe(true);

    const from_hex = hexToBytes(alloc, hex) catch unreachable;
    defer alloc.free(from_hex);
    expect(std.mem.eql(u8, from_hex, msg)).toBe(true);

    const b64 = bytesToBase64(alloc, msg) catch unreachable;
    defer alloc.free(b64);
    expect(std.mem.eql(u8, b64, "SGVsbG8sIENyeXB0IQ==")).toBe(true);

    // Strip whitespace / non-base64 chars just like upstream npm/crypt
    const from_b64 = base64ToBytes(alloc, "SGVs bG8s\nIENyeXB0IQ==") catch unreachable;
    defer alloc.free(from_b64);
    expect(std.mem.eql(u8, from_b64, msg)).toBe(true);
});
