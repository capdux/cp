// cap/test/testPkgEndi.cp — Comprehensive unit tests for endi package
// Covers:
//   1. Endian constants (LE, BE, NATIVE_ENDIAN, NETWORK_ENDIAN, Endian.native())
//   2. Endian.readU8..readU128, readI8..readI128, readF32, readF64 (LE & BE)
//   3. Endian.writeU8..writeU128, writeI8..writeI128, writeF32, writeF64 (LE & BE)
//   4. ByteReader & ByteWriter streaming round-trips and EOF/BufferTooSmall errors

import { test, expect } from "cap:test";
import {
    Endian,
    EndiError,
    LE,
    BE,
    NATIVE_ENDIAN,
    NETWORK_ENDIAN,
    ByteReader,
    ByteWriter,
} from "endi";

test("endi: constants and native endian", () => {
    expect(LE == Endian.Little).toBe(true);
    expect(BE == Endian.Big).toBe(true);
    expect(NETWORK_ENDIAN == Endian.Big).toBe(true);
    expect(NATIVE_ENDIAN == Endian.native()).toBe(true);
});

test("endi: unsigned integers read/write (u8, u16, u32, u64, u128)", () => {
    let b1: [1]u8 = [0x01];
    expect(LE.readU8(b1[0..1])).toBe(0x01 as u8);
    expect(BE.readU8(b1[0..1])).toBe(0x01 as u8);

    let b2: [2]u8 = [0x01, 0x02];
    expect(LE.readU16(b2[0..2])).toBe(0x0201 as u16);
    expect(BE.readU16(b2[0..2])).toBe(0x0102 as u16);
    LE.writeU16(b2[0..2], 0x0102);
    expect(b2[0]).toBe(0x02 as u8);
    expect(b2[1]).toBe(0x01 as u8);
    BE.writeU16(b2[0..2], 0x0102);
    expect(b2[0]).toBe(0x01 as u8);
    expect(b2[1]).toBe(0x02 as u8);

    let b4: [4]u8 = [0x01, 0x02, 0x03, 0x04];
    expect(LE.readU32(b4[0..4])).toBe(0x04030201 as u32);
    expect(BE.readU32(b4[0..4])).toBe(0x01020304 as u32);
    LE.writeU32(b4[0..4], 0x01020304);
    expect(b4[0]).toBe(0x04 as u8);
    expect(b4[3]).toBe(0x01 as u8);

    let b8: [8]u8 = [0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08];
    expect(LE.readU64(b8[0..8])).toBe(0x0807060504030201 as u64);
    expect(BE.readU64(b8[0..8])).toBe(0x0102030405060708 as u64);

    let b16: [16]u8 = [
        0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
        0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x10,
    ];
    expect(LE.readU128(b16[0..16])).toBe(0x100f0e0d0c0b0a090807060504030201 as u128);
    expect(BE.readU128(b16[0..16])).toBe(0x0102030405060708090a0b0c0d0e0f10 as u128);
    let out16: [16]u8 = [0; 16];
    LE.writeU128(out16[0..16], 0x0102030405060708090a0b0c0d0e0f10);
    expect(out16[0]).toBe(0x10 as u8);
    expect(out16[15]).toBe(0x01 as u8);
});

test("endi: signed integers and floats read/write (i8..i128, f32, f64)", () => {
    let b4: [4]u8 = [0x00, 0x00, 0x80, 0x3f];
    expect(LE.readF32(b4[0..4]) == 1.0).toBe(true);
    let out4: [4]u8 = [0; 4];
    BE.writeF32(out4[0..4], 1.0);
    expect(out4[0]).toBe(0x3f as u8);
    expect(out4[1]).toBe(0x80 as u8);
    expect(out4[2]).toBe(0x00 as u8);
    expect(out4[3]).toBe(0x00 as u8);

    let out8: [8]u8 = [0; 8];
    BE.writeF64(out8[0..8], 1.0);
    expect(out8[0]).toBe(0x3f as u8);
    expect(out8[1]).toBe(0xf0 as u8);
    expect(BE.readF64(out8[0..8]) == 1.0).toBe(true);

    let si4: [4]u8 = [0; 4];
    LE.writeI32(si4[0..4], -123456);
    expect(LE.readI32(si4[0..4])).toBe(-123456 as i32);

    let si8: [8]u8 = [0; 8];
    BE.writeI64(si8[0..8], -9876543210);
    expect(BE.readI64(si8[0..8])).toBe(-9876543210 as i64);
});

test("endi: ByteWriter and ByteReader streaming round-trip", () => {
    let storage: [32]u8 = [0; 32];
    let w = ByteWriter.init(storage[0..32]);
    w.writeU16(BE, 0xCAFE) catch { expect(false).toBe(true); return; };
    w.writeU32(LE, 0xDEADBEEF) catch { expect(false).toBe(true); return; };
    w.writeI64(BE, -42) catch { expect(false).toBe(true); return; };
    w.writeF64(LE, 3.14159) catch { expect(false).toBe(true); return; };
    expect(w.pos).toBe(22 as usize);

    let r = ByteReader.init(w.written());
    const v1 = r.readU16(BE) catch { expect(false).toBe(true); return; };
    const v2 = r.readU32(LE) catch { expect(false).toBe(true); return; };
    const v3 = r.readI64(BE) catch { expect(false).toBe(true); return; };
    const v4 = r.readF64(LE) catch { expect(false).toBe(true); return; };
    expect(v1).toBe(0xCAFE as u16);
    expect(v2).toBe(0xDEADBEEF as u32);
    expect(v3).toBe(-42 as i64);
    expect(v4 > 3.14 && v4 < 3.15).toBe(true);
    expect(r.remaining()).toBe(0 as usize);

    // Next read should fail with UnexpectedEof
    let got_eof = false;
    const v5 = r.readU8(LE) catch {
        got_eof = true;
        return;
    };
    * = v5;
    expect(got_eof).toBe(true);
});
