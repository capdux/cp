// cap/test/testPkgCharenc.cp — Tests for charenc package
const std = @import("std");
import { test, expect } from "cap:test";
import { utf8, bin, Utf8Codec, BinCodec } from "charenc";

test("charenc: utf8 stringToBytes and bytesToString roundtrip", () => {
    const alloc = std.testing.allocator;
    const text = "Hello, 世界! 🚀";
    const bytes = utf8.stringToBytes(alloc, text) catch unreachable;
    defer alloc.free(bytes);
    expect(std.mem.eql(u8, bytes, text)).toBe(true);

    const decoded = utf8.bytesToString(alloc, bytes) catch unreachable;
    defer alloc.free(decoded);
    expect(std.mem.eql(u8, decoded, text)).toBe(true);

    // Invalid UTF-8 rejected
    const bad: [2]u8 = [0xFF, 0xFE];
    let failed = false;
    * = Utf8Codec.bytesToString(alloc, bad[0..2]) catch {
        failed = true;
        return;
    };
    expect(failed).toBe(true);
});

test("charenc: bin Latin-1 stringToBytes and bytesToString roundtrip", () => {
    const alloc = std.testing.allocator;
    // Latin-1 bytes including high bytes 0x80..0xFF
    const raw: [5]u8 = [0x41, 0x7A, 0x80, 0xC3, 0xFF];
    const latinStr = bin.bytesToString(alloc, raw[0..5]) catch unreachable;
    defer alloc.free(latinStr);
    // 0x41='A'(1B), 0x7A='z'(1B), 0x80(2B), 0xC3(2B), 0xFF(2B) => 8 UTF-8 bytes
    expect(latinStr.len == 8).toBe(true);

    const back = BinCodec.stringToBytes(alloc, latinStr) catch unreachable;
    defer alloc.free(back);
    expect(std.mem.eql(u8, back, raw[0..5])).toBe(true);
});
