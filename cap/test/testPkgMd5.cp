// Tests for md5 (npm/md5@2.3.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Encoding,
    Md5Options,
    Md5Hasher,
    bytesToHex,
    hexToBytes,
    md5,
    md5Bytes,
    md5Hex,
    md5WithOptions,
    md5Chunks,
    verify,
} from "md5";

test("md5: standard RFC 1321 test vectors", () => {
    const alloc = std.testing.allocator;

    const hEmpty = try md5(alloc, "");
    defer alloc.free(hEmpty);
    expect(std.mem.eql(u8, hEmpty, "d41d8cd98f00b204e9800998ecf8427e")).toBe(true);

    const hMsg = try md5(alloc, "message");
    defer alloc.free(hMsg);
    expect(std.mem.eql(u8, hMsg, "78e731027d8fd50ed642340b7c9a63b3")).toBe(true);

    const hFixed = md5Hex("hello world");
    expect(std.mem.eql(u8, hFixed[0..], "5eb63bbbe01eeed093cb22bb8f5acdc3")).toBe(true);
    expect(verify("hello world", "5EB63BBBE01EEED093CB22BB8F5ACDC3")).toBe(true);
    expect(verify("hello world", "00000000000000000000000000000000")).toBe(false);
});

test("md5: asBytes, hexToBytes roundtrip, and streaming chunks", () => {
    const alloc = std.testing.allocator;

    const raw = try md5WithOptions(alloc, "abc", Md5Options { asBytes: true });
    defer alloc.free(raw);
    expect(raw.len).toBe(16);

    const direct = md5Bytes("abc");
    expect(std.mem.eql(u8, raw, direct[0..])).toBe(true);

    const hex = bytesToHex(direct);
    expect(std.mem.eql(u8, hex[0..], "900150983cd24fb0d6963f7d28e17f72")).toBe(true);

    const parsed = try hexToBytes(hex[0..]);
    expect(std.mem.eql(u8, parsed[0..], direct[0..])).toBe(true);

    const parts: [2][]const u8 = ["hello ", "world"];
    const streamed = try md5Chunks(alloc, &parts);
    defer alloc.free(streamed);
    expect(std.mem.eql(u8, streamed, "5eb63bbbe01eeed093cb22bb8f5acdc3")).toBe(true);
});

test("md5: binary encoding option", () => {
    const alloc = std.testing.allocator;
    const hBin = try md5WithOptions(alloc, "abc", Md5Options { encoding: Encoding.Binary });
    defer alloc.free(hBin);
    expect(std.mem.eql(u8, hBin, "900150983cd24fb0d6963f7d28e17f72")).toBe(true);
});
