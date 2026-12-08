import {
    readU16BE,
    readU16LE,
    readU32BE,
    readU32LE,
    readU64BE,
    readU64LE,
    writeU16BE,
    writeU16LE,
    writeU32BE,
    writeU32LE,
    writeU64BE,
    writeU64LE,
} from "cap:bin";
const std = @import("std");

pub const MAX_ARRAY_LENGTH: usize = 100000;

pub fn clampIsize(v: isize, minimum: isize, maximum: isize): isize {
    if (v < minimum) {
        return minimum;
    }
    if (v > maximum) {
        return maximum;
    }
    return v;
}

pub fn asSigned(value: u32, bits: u5): i32 {
    const shift: u5 = @intCast(32 - @as(u6, bits));
    const shifted: i32 = @bitCast(value << shift);
    return shifted >> shift;
}

pub fn asUnsigned(value: u32, bits: u5): u32 {
    const shift: u5 = @intCast(32 - @as(u6, bits));
    return (value << shift) >> shift;
}

pub fn clampUint8(v: f64): u8 {
    if (std.math.isNan(v) or v <= 0.0) {
        return 0;
    }
    if (v >= 255.0) {
        return 255;
    }
    // ES / WebIDL round-to-even (banker's rounding) for Uint8ClampedArray
    const fl = @floor(v);
    const diff = v - fl;
    if (diff < 0.5) {
        return @intFromFloat(fl);
    }
    if (diff > 0.5) {
        return @intFromFloat(fl + 1.0);
    }
    const base: u8 = @intFromFloat(fl);
    if ((base & 1) == 1) {
        return base + 1;
    }
    return base;
}

pub fn packI8(n: i8): [1]u8 {
    const b: u8 = @bitCast(n);
    let out: [1]u8 = [0];
    out[0] = b;
    return out;
}

pub fn unpackI8(bytes: []const u8): i8 {
    if (bytes.len < 1) {
        return 0;
    }
    return @bitCast(bytes[0]);
}

pub fn packU8(n: u8): [1]u8 {
    let out: [1]u8 = [0];
    out[0] = n;
    return out;
}

pub fn unpackU8(bytes: []const u8): u8 {
    if (bytes.len < 1) {
        return 0;
    }
    return bytes[0];
}

pub fn packU8Clamped(n: f64): [1]u8 {
    let out: [1]u8 = [0];
    out[0] = clampUint8(n);
    return out;
}

pub fn packI16(n: i16): [2]u8 {
    let out: [2]u8 = [0, 0];
    * = writeU16BE(&out, 0, @bitCast(n));
    return out;
}

pub fn unpackI16(bytes: []const u8): i16 {
    const raw = readU16BE(bytes, 0) ?? 0;
    return @bitCast(raw);
}

pub fn packU16(n: u16): [2]u8 {
    let out: [2]u8 = [0, 0];
    * = writeU16BE(&out, 0, n);
    return out;
}

pub fn unpackU16(bytes: []const u8): u16 {
    return readU16BE(bytes, 0) ?? 0;
}

pub fn packI32(n: i32): [4]u8 {
    let out: [4]u8 = [0, 0, 0, 0];
    * = writeU32BE(&out, 0, @bitCast(n));
    return out;
}

pub fn unpackI32(bytes: []const u8): i32 {
    const raw = readU32BE(bytes, 0) ?? 0;
    return @bitCast(raw);
}

pub fn packU32(n: u32): [4]u8 {
    let out: [4]u8 = [0, 0, 0, 0];
    * = writeU32BE(&out, 0, n);
    return out;
}

pub fn unpackU32(bytes: []const u8): u32 {
    return readU32BE(bytes, 0) ?? 0;
}

pub fn packF32(v: f32): [4]u8 {
    let out: [4]u8 = [0, 0, 0, 0];
    const bits: u32 = @bitCast(v);
    * = writeU32BE(&out, 0, bits);
    return out;
}

pub fn unpackF32(bytes: []const u8): f32 {
    const bits = readU32BE(bytes, 0) ?? 0;
    return @bitCast(bits);
}

pub fn packF64(v: f64): [8]u8 {
    let out: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    const bits: u64 = @bitCast(v);
    * = writeU64BE(&out, 0, bits);
    return out;
}

pub fn unpackF64(bytes: []const u8): f64 {
    const bits = readU64BE(bytes, 0) ?? 0;
    return @bitCast(bits);
}

pub fn readU16Endian(bytes: []const u8, off: usize, little_endian: bool): u16? {
    if (little_endian) {
        return readU16LE(bytes, off);
    }
    return readU16BE(bytes, off);
}

pub fn writeU16Endian(dst: []u8, off: usize, v: u16, little_endian: bool): bool {
    if (little_endian) {
        return writeU16LE(dst, off, v);
    }
    return writeU16BE(dst, off, v);
}

pub fn readU32Endian(bytes: []const u8, off: usize, little_endian: bool): u32? {
    if (little_endian) {
        return readU32LE(bytes, off);
    }
    return readU32BE(bytes, off);
}

pub fn writeU32Endian(dst: []u8, off: usize, v: u32, little_endian: bool): bool {
    if (little_endian) {
        return writeU32LE(dst, off, v);
    }
    return writeU32BE(dst, off, v);
}

pub fn readU64Endian(bytes: []const u8, off: usize, little_endian: bool): u64? {
    if (little_endian) {
        return readU64LE(bytes, off);
    }
    return readU64BE(bytes, off);
}

pub fn writeU64Endian(dst: []u8, off: usize, v: u64, little_endian: bool): bool {
    if (little_endian) {
        return writeU64LE(dst, off, v);
    }
    return writeU64BE(dst, off, v);
}
