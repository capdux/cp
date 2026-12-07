// Tests for pvtsutils (npm/pvtsutils@1.3.6)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    BufferSource,
    BufferSourceConverter,
    Convert,
    PropEntry,
    assign,
    combine,
    isEqual,
} from "pvtsutils";

test("pvtsutils: BufferSourceConverter, combine & isEqual", () => {
    const alloc = std.testing.allocator;
    const raw: [6]u8 = [1, 2, 3, 4, 5, 6];
    const b1 = BufferSource.fromBuffer(&raw);
    const v1 = BufferSource.fromView(&raw, 1, 3);
    expect(BufferSourceConverter.isArrayBuffer(b1)).toBe(true);
    expect(BufferSourceConverter.isArrayBufferView(v1)).toBe(true);
    expect(BufferSourceConverter.toUint8Array(v1).len).toBe(3);

    const expected_slice: [3]u8 = [2, 3, 4];
    expect(isEqual(BufferSourceConverter.toUint8Array(v1), &expected_slice)).toBe(true);

    const srcs: [2]BufferSource = [v1, BufferSource.fromView(&raw, 4, 2)];
    const cat = try BufferSourceConverter.concat(alloc, &srcs);
    defer alloc.free(cat);
    const expected_cat: [5]u8 = [2, 3, 4, 5, 6];
    expect(isEqual(cat, &expected_cat)).toBe(true);

    const parts: [2][]const u8 = ["foo", "bar"];
    const comb = try combine(alloc, &parts);
    defer alloc.free(comb);
    expect(isEqual(comb, "foobar")).toBe(true);
});

test("pvtsutils: Convert hex, base64, base64url, utf8 & utf16", () => {
    const alloc = std.testing.allocator;

    expect(Convert.isHex("deadBEEF 01")).toBe(true);
    expect(Convert.isHex("xyz")).toBe(false);
    expect(Convert.isBase64("aGVsbG8=")).toBe(true);
    expect(Convert.isBase64Url("aGVsbG8-_")).toBe(true);

    const hex_bytes = try Convert.FromString(alloc, "0a ff", "hex");
    defer alloc.free(hex_bytes);
    expect(hex_bytes.len).toBe(2);
    expect(hex_bytes[0]).toBe(0x0A);
    expect(hex_bytes[1]).toBe(0xFF);
    const hex_str = try Convert.ToString(alloc, hex_bytes, "hex");
    defer alloc.free(hex_str);
    expect(isEqual(hex_str, "0aff")).toBe(true);

    const b64 = try Convert.ToString(alloc, "hello?", "base64");
    defer alloc.free(b64);
    expect(isEqual(b64, "aGVsbG8/")).toBe(true);
    const b64_dec = try Convert.FromString(alloc, b64, "base64");
    defer alloc.free(b64_dec);
    expect(isEqual(b64_dec, "hello?")).toBe(true);

    const b64u = try Convert.ToString(alloc, "hello?", "base64url");
    defer alloc.free(b64u);
    expect(isEqual(b64u, "aGVsbG8_")).toBe(true);
    const b64u_dec = try Convert.FromString(alloc, b64u, "base64url");
    defer alloc.free(b64u_dec);
    expect(isEqual(b64u_dec, "hello?")).toBe(true);

    const u16le = try Convert.FromString(alloc, "Hi!", "utf16le");
    defer alloc.free(u16le);
    expect(u16le.len).toBe(6);
    expect(u16le[0]).toBe('H');
    expect(u16le[1]).toBe(0);
    const u16_back = try Convert.ToString(alloc, u16le, "utf16le");
    defer alloc.free(u16_back);
    expect(isEqual(u16_back, "Hi!")).toBe(true);

    let target = std.ArrayList(PropEntry).empty;
    defer target.deinit(alloc);
    try target.append(alloc, PropEntry { key: "a", value: "1" });
    const src1: [2]PropEntry = [
        PropEntry { key: "a", value: "2" },
        PropEntry { key: "b", value: "3" },
    ];
    const srcs: [1][]const PropEntry = [&src1];
    try assign(alloc, &target, &srcs);
    expect(target.items.len).toBe(2);
    expect(isEqual(target.items[0].value, "2")).toBe(true);
    expect(isEqual(target.items[1].value, "3")).toBe(true);
});
