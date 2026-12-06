// Tests for token-types (npm token-types@6.2.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    UINT8,
    UINT16_LE,
    UINT16_BE,
    UINT24_LE,
    UINT24_BE,
    UINT32_LE,
    UINT32_BE,
    UINT64_LE,
    UINT64_BE,
    INT8,
    INT16_LE,
    INT16_BE,
    INT24_LE,
    INT24_BE,
    INT32_LE,
    INT32_BE,
    INT64_LE,
    INT64_BE,
    Float16_BE,
    Float16_LE,
    Float32_BE,
    Float32_LE,
    Float64_BE,
    Float64_LE,
    Float80_BE,
    Float80_LE,
    IgnoreType,
    Uint8ArrayType,
    StringEncoding,
    StringType,
    AnsiStringType,
} from "../../packages/token-types/src/index.cp";

test("1. token-types — unsigned & signed integers (8/16/24/32/64-bit LE & BE)", () => {
    let buf: [32]u8 = std.mem.zeroes([32]u8);

    expect(UINT8.put(&buf, 0, 0xAB)).toBe(1);
    expect(UINT8.get(&buf, 0)).toBe(0xAB);

    expect(UINT16_LE.put(&buf, 0, 0x1234)).toBe(2);
    expect(buf[0]).toBe(0x34);
    expect(buf[1]).toBe(0x12);
    expect(UINT16_LE.get(&buf, 0)).toBe(0x1234);

    expect(UINT16_BE.put(&buf, 0, 0x1234)).toBe(2);
    expect(buf[0]).toBe(0x12);
    expect(buf[1]).toBe(0x34);
    expect(UINT16_BE.get(&buf, 0)).toBe(0x1234);

    expect(UINT24_LE.put(&buf, 0, 0x123456)).toBe(3);
    expect(UINT24_LE.get(&buf, 0)).toBe(0x123456);
    expect(UINT24_BE.put(&buf, 0, 0x123456)).toBe(3);
    expect(UINT24_BE.get(&buf, 0)).toBe(0x123456);

    expect(UINT32_LE.put(&buf, 0, 0xDEADBEEF)).toBe(4);
    expect(UINT32_LE.get(&buf, 0)).toBe(0xDEADBEEF);
    expect(UINT32_BE.put(&buf, 0, 0xDEADBEEF)).toBe(4);
    expect(UINT32_BE.get(&buf, 0)).toBe(0xDEADBEEF);

    expect(UINT64_LE.put(&buf, 0, 0x0102030405060708)).toBe(8);
    expect(UINT64_LE.get(&buf, 0)).toBe(0x0102030405060708);
    expect(UINT64_BE.put(&buf, 0, 0x0102030405060708)).toBe(8);
    expect(UINT64_BE.get(&buf, 0)).toBe(0x0102030405060708);

    // Signed variants including negative values
    expect(INT8.put(&buf, 0, -42)).toBe(1);
    expect(INT8.get(&buf, 0)).toBe(-42);

    expect(INT16_LE.put(&buf, 0, -12345)).toBe(2);
    expect(INT16_LE.get(&buf, 0)).toBe(-12345);
    expect(INT16_BE.put(&buf, 0, -12345)).toBe(2);
    expect(INT16_BE.get(&buf, 0)).toBe(-12345);

    expect(INT24_LE.put(&buf, 0, -100000)).toBe(3);
    expect(INT24_LE.get(&buf, 0)).toBe(-100000);
    expect(INT24_BE.put(&buf, 0, -100000)).toBe(3);
    expect(INT24_BE.get(&buf, 0)).toBe(-100000);

    expect(INT32_LE.put(&buf, 0, -1000000000)).toBe(4);
    expect(INT32_LE.get(&buf, 0)).toBe(-1000000000);
    expect(INT32_BE.put(&buf, 0, -1000000000)).toBe(4);
    expect(INT32_BE.get(&buf, 0)).toBe(-1000000000);

    expect(INT64_LE.put(&buf, 0, -9000000000000)).toBe(8);
    expect(INT64_LE.get(&buf, 0)).toBe(-9000000000000);
    expect(INT64_BE.put(&buf, 0, -9000000000000)).toBe(8);
    expect(INT64_BE.get(&buf, 0)).toBe(-9000000000000);
});

test("2. token-types — IEEE 754 Float16/32/64/80 LE & BE", () => {
    let buf: [16]u8 = std.mem.zeroes([16]u8);

    expect(Float16_BE.put(&buf, 0, 1.5)).toBe(2);
    expect(Float16_BE.get(&buf, 0)).toBe(1.5);
    expect(Float16_LE.put(&buf, 0, -2.25)).toBe(2);
    expect(Float16_LE.get(&buf, 0)).toBe(-2.25);

    expect(Float32_BE.put(&buf, 0, 3.5)).toBe(4);
    expect(Float32_BE.get(&buf, 0)).toBe(3.5);
    expect(Float32_LE.put(&buf, 0, -12.75)).toBe(4);
    expect(Float32_LE.get(&buf, 0)).toBe(-12.75);

    expect(Float64_BE.put(&buf, 0, 3.141592653589793)).toBe(8);
    expect(Float64_BE.get(&buf, 0)).toBe(3.141592653589793);
    expect(Float64_LE.put(&buf, 0, -2.718281828459045)).toBe(8);
    expect(Float64_LE.get(&buf, 0)).toBe(-2.718281828459045);

    expect(Float80_BE.put(&buf, 0, 44100.0)).toBe(10);
    expect(Float80_BE.get(&buf, 0)).toBe(44100.0);
    expect(Float80_LE.put(&buf, 0, -48000.5)).toBe(10);
    expect(Float80_LE.get(&buf, 0)).toBe(-48000.5);
});

test("3. token-types — IgnoreType, Uint8ArrayType, StringType & AnsiStringType", () => {
    const alloc = std.testing.allocator;
    let buf: [32]u8 = std.mem.zeroes([32]u8);

    const ign = IgnoreType.init(4);
    expect(ign.len).toBe(4);
    ign.get(&buf, 0);

    const bin = Uint8ArrayType.init(4);
    const next_off = try bin.put(&buf, 2, "ABCD");
    expect(next_off).toBe(6);
    expect(std.mem.eql(u8, bin.get(&buf, 2), "ABCD")).toBe(true);

    // UTF-8 StringType
    const utf8_tok = StringType.init(5, StringEncoding.utf8);
    expect(try utf8_tok.put(&buf, 0, "hello")).toBe(5);
    const decoded = try utf8_tok.get(alloc, &buf, 0);
    defer alloc.free(decoded);
    expect(std.mem.eql(u8, decoded, "hello")).toBe(true);

    // Windows-1252 AnsiStringType: 0x80 -> Euro sign (€ = E2 82 AC)
    buf[0] = 0x80;
    buf[1] = '5';
    const ansi = AnsiStringType.init(2);
    const euro = try ansi.get(alloc, &buf, 0);
    defer alloc.free(euro);
    expect(std.mem.eql(u8, euro, "\xE2\x82\xAC5")).toBe(true);
});
