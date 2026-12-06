// cap/test/testPkgLebe.cp — Comprehensive tests for lebe package
import { test, expect } from "cap:test";
import {
    EndianError,
    Endianness,
    isLittleEndian,
    isBigEndian,
    nativeEndianness,
    swapBytesU8,
    swapBytesI8,
    swapBytesU16,
    swapBytesI16,
    swapBytesU32,
    swapBytesI32,
    swapBytesU64,
    swapBytesI64,
    swapBytesU128,
    swapBytesI128,
    swapBytesF32,
    swapBytesF64,
    swapBytesSliceU16,
    swapBytesSliceU32,
    swapBytesSliceU64,
    swapBytesSliceF32,
    swapBytesSliceF64,
    u16ToLeBytes,
    u16ToBeBytes,
    u16FromLeBytes,
    u16FromBeBytes,
    u32ToLeBytes,
    u32ToBeBytes,
    u32FromLeBytes,
    u32FromBeBytes,
    u64ToLeBytes,
    u64ToBeBytes,
    u64FromLeBytes,
    u64FromBeBytes,
    u128ToLeBytes,
    u128ToBeBytes,
    u128FromLeBytes,
    u128FromBeBytes,
    EndianReader,
    EndianWriter,
} from "lebe";

test("lebe: primitive byte swaps", () => {
    expect(swapBytesU8(0xAB) == 0xAB).toBe(true);
    expect(swapBytesI8(-42) == -42).toBe(true);
    expect(swapBytesU16(0x1234) == 0x3412).toBe(true);
    expect(swapBytesU32(0x12345678) == 0x78563412).toBe(true);
    expect(swapBytesU64(0x0102030405060708) == 0x0807060504030201).toBe(true);
    expect(swapBytesI32(swapBytesI32(-123456)) == -123456).toBe(true);
    expect(swapBytesI64(swapBytesI64(-9876543210)) == -9876543210).toBe(true);

    const v128: u128 = 0x0102030405060708090A0B0C0D0E0F10;
    const s128 = swapBytesU128(v128);
    expect(swapBytesU128(s128) == v128).toBe(true);

    const f32v: f32 = 3.1415926;
    expect(swapBytesF32(swapBytesF32(f32v)) == f32v).toBe(true);
    const f64v: f64 = 2.718281828459045;
    expect(swapBytesF64(swapBytesF64(f64v)) == f64v).toBe(true);
    expect(isLittleEndian() != isBigEndian()).toBe(true);
});

test("lebe: slice in-place swaps", () => {
    let s16: [3]u16 = [0x0102, 0x0304, 0x0506];
    swapBytesSliceU16(s16[0..3]);
    expect(s16[0] == 0x0201).toBe(true);
    expect(s16[1] == 0x0403).toBe(true);
    expect(s16[2] == 0x0605).toBe(true);

    let s32: [2]u32 = [0x11223344, 0xAABBCCDD];
    swapBytesSliceU32(s32[0..2]);
    expect(s32[0] == 0x44332211).toBe(true);
    expect(s32[1] == 0xDDCCBBAA).toBe(true);

    let sf: [2]f32 = [1.5, -2.25];
    swapBytesSliceF32(sf[0..2]);
    swapBytesSliceF32(sf[0..2]);
    expect(sf[0] == 1.5).toBe(true);
    expect(sf[1] == -2.25).toBe(true);
});

test("lebe: EndianWriter and EndianReader roundtrip", () => {
    let buf: [128]u8 = [0; 128];
    let w = EndianWriter.init(buf[0..128]);
    w.writeU8(0x42) catch unreachable;
    w.writeI8(-7) catch unreachable;
    w.writeU16Le(0x1234) catch unreachable;
    w.writeU16Be(0x1234) catch unreachable;
    w.writeU32Le(0xDEADBEEF) catch unreachable;
    w.writeU32Be(0xCAFEBABE) catch unreachable;
    w.writeU64Le(0x0102030405060708) catch unreachable;
    w.writeU64Be(0x0102030405060708) catch unreachable;
    w.writeF32Le(1.25) catch unreachable;
    w.writeF64Be(-3.5) catch unreachable;

    let r = EndianReader.init(w.written());
    expect((r.readU8() catch unreachable) == 0x42).toBe(true);
    expect((r.readI8() catch unreachable) == -7).toBe(true);
    expect((r.readU16Le() catch unreachable) == 0x1234).toBe(true);
    expect((r.readU16Be() catch unreachable) == 0x1234).toBe(true);
    expect((r.readU32Le() catch unreachable) == 0xDEADBEEF).toBe(true);
    expect((r.readU32Be() catch unreachable) == 0xCAFEBABE).toBe(true);
    expect((r.readU64Le() catch unreachable) == 0x0102030405060708).toBe(true);
    expect((r.readU64Be() catch unreachable) == 0x0102030405060708).toBe(true);
    expect((r.readF32Le() catch unreachable) == 1.25).toBe(true);
    expect((r.readF64Be() catch unreachable) == -3.5).toBe(true);
    expect(r.remaining() == 0).toBe(true);
});

test("lebe: slice stream read/write and EOF handling", () => {
    let buf: [64]u8 = [0; 64];
    let w = EndianWriter.init(buf[0..64]);
    const nums: [4]u32 = [10, 20, 30, 40];
    w.writeSliceU32Be(nums[0..4]) catch unreachable;

    let r = EndianReader.init(w.written());
    let out: [4]u32 = [0; 4];
    r.readSliceU32Be(out[0..4]) catch unreachable;
    expect(out[0] == 10).toBe(true);
    expect(out[1] == 20).toBe(true);
    expect(out[2] == 30).toBe(true);
    expect(out[3] == 40).toBe(true);

    // Extra read hits UnexpectedEof
    let got_eof = false;
    * = r.readU8() catch { got_eof = true; };
    expect(got_eof).toBe(true);
});
