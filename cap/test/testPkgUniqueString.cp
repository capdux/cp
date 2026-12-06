// Tests for unique-string (npm unique-string@3.0.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    DEFAULT_LENGTH,
    uniqueString,
    uniqueStringBuf,
    uniqueStringInto,
    uniqueStringWithLength,
    uniqueStringFromBytes,
    isValidUniqueString,
} from "../../packages/unique-string/src/index.cp";

test("1. unique-string — generates 32-char lowercase hex strings", () => {
    let alloc = std.testing.allocator;
    const s1 = try uniqueString(alloc);
    defer alloc.free(s1);
    const s2 = try uniqueString(alloc);
    defer alloc.free(s2);

    expect(s1.len).toBe(DEFAULT_LENGTH);
    expect(s2.len).toBe(32);
    expect(isValidUniqueString(s1)).toBe(true);
    expect(isValidUniqueString(s2)).toBe(true);
    expect(std.mem.eql(u8, s1, s2)).toBe(false);
});

test("2. unique-string — stack buffer and custom length variants", () => {
    let alloc = std.testing.allocator;
    const buf = uniqueStringBuf();
    expect(buf.len).toBe(32);
    expect(isValidUniqueString(&buf)).toBe(true);

    const short_str = try uniqueStringWithLength(alloc, 15);
    defer alloc.free(short_str);
    expect(short_str.len).toBe(15);

    const empty_str = try uniqueStringWithLength(alloc, 0);
    defer alloc.free(empty_str);
    expect(empty_str.len).toBe(0);

    let custom_buf: [10]u8 = undefined;
    const filled = uniqueStringInto(&custom_buf);
    expect(filled.len).toBe(10);
});

test("3. unique-string — deterministic encoding and validation", () => {
    let alloc = std.testing.allocator;
    const raw: [16]u8 = [0xb4, 0xde, 0x2a, 0x49, 0xc8, 0xff, 0xa3, 0xfb, 0xee, 0x04, 0x44, 0x6f, 0x04, 0x54, 0x83, 0xb2];
    const encoded = try uniqueStringFromBytes(alloc, &raw, 32);
    defer alloc.free(encoded);

    expect(std.mem.eql(u8, encoded, "b4de2a49c8ffa3fbee04446f045483b2")).toBe(true);
    expect(isValidUniqueString(encoded)).toBe(true);
    expect(isValidUniqueString("B4DE2A49C8FFA3FBEE04446F045483B2")).toBe(false);
    expect(isValidUniqueString("too-short")).toBe(false);
});
