// Pure PCM sample conversion functions for dasp_sample (crates.io/dasp_sample@0.11.0)
// Mirrors upstream `src/conv.rs` across i8, i16, I24, i32, I48, i64, u8, u16, U24, u32, U48, u64, f32, f64.

const std = @import("std");
import { I24, U24, I48, U48 } from "./types.cp";

// ---------------------------------------------------------------------------
// Precision-safe bit-conversion helpers (avoiding signed-min overflow)
// ---------------------------------------------------------------------------

fn i8ToU8Bits(s: i8): u8 {
    const raw: u8 = @bitCast(s);
    return raw ^ 0x80;
}

fn u8ToI8Bits(s: u8): i8 {
    return @bitCast(s ^ 0x80);
}

fn i16ToU16Bits(s: i16): u16 {
    const raw: u16 = @bitCast(s);
    return raw ^ 0x8000;
}

fn u16ToI16Bits(s: u16): i16 {
    return @bitCast(s ^ 0x8000);
}

fn i32ToU32Bits(s: i32): u32 {
    const raw: u32 = @bitCast(s);
    return raw ^ 0x80000000;
}

fn u32ToI32Bits(s: u32): i32 {
    return @bitCast(s ^ 0x80000000);
}

fn i64ToU64Bits(s: i64): u64 {
    const raw: u64 = @bitCast(s);
    return raw ^ (@as(u64, 1) << 63);
}

fn u64ToI64Bits(s: u64): i64 {
    return @bitCast(s ^ (@as(u64, 1) << 63));
}

// ---------------------------------------------------------------------------
// From i8
// ---------------------------------------------------------------------------

pub fn i8ToI16(s: i8): i16 { return @as(i16, s) << 8; }
pub fn i8ToI24(s: i8): I24 { return I24.newUnchecked(@as(i32, s) << 16); }
pub fn i8ToI32(s: i8): i32 { return @as(i32, s) << 24; }
pub fn i8ToI48(s: i8): I48 { return I48.newUnchecked(@as(i64, s) << 40); }
pub fn i8ToI64(s: i8): i64 { return @as(i64, s) << 56; }
pub fn i8ToU8(s: i8): u8 { return i8ToU8Bits(s); }
pub fn i8ToU16(s: i8): u16 { return @as(u16, i8ToU8Bits(s)) << 8; }
pub fn i8ToU24(s: i8): U24 { return U24.newUnchecked(@as(u32, i8ToU8Bits(s)) << 16); }
pub fn i8ToU32(s: i8): u32 { return @as(u32, i8ToU8Bits(s)) << 24; }
pub fn i8ToU48(s: i8): U48 { return U48.newUnchecked(@as(u64, i8ToU8Bits(s)) << 40); }
pub fn i8ToU64(s: i8): u64 { return @as(u64, i8ToU8Bits(s)) << 56; }
pub fn i8ToF32(s: i8): f32 { return @as(f32, @floatFromInt(s)) / 128.0; }
pub fn i8ToF64(s: i8): f64 { return @as(f64, @floatFromInt(s)) / 128.0; }

// ---------------------------------------------------------------------------
// From i16
// ---------------------------------------------------------------------------

pub fn i16ToI8(s: i16): i8 { return @intCast(s >> 8); }
pub fn i16ToI24(s: i16): I24 { return I24.newUnchecked(@as(i32, s) << 8); }
pub fn i16ToI32(s: i16): i32 { return @as(i32, s) << 16; }
pub fn i16ToI48(s: i16): I48 { return I48.newUnchecked(@as(i64, s) << 32); }
pub fn i16ToI64(s: i16): i64 { return @as(i64, s) << 48; }
pub fn i16ToU8(s: i16): u8 { return @intCast(i16ToU16Bits(s) >> 8); }
pub fn i16ToU16(s: i16): u16 { return i16ToU16Bits(s); }
pub fn i16ToU24(s: i16): U24 { return U24.newUnchecked(@as(u32, i16ToU16Bits(s)) << 8); }
pub fn i16ToU32(s: i16): u32 { return @as(u32, i16ToU16Bits(s)) << 16; }
pub fn i16ToU48(s: i16): U48 { return U48.newUnchecked(@as(u64, i16ToU16Bits(s)) << 32); }
pub fn i16ToU64(s: i16): u64 { return @as(u64, i16ToU16Bits(s)) << 48; }
pub fn i16ToF32(s: i16): f32 { return @as(f32, @floatFromInt(s)) / 32768.0; }
pub fn i16ToF64(s: i16): f64 { return @as(f64, @floatFromInt(s)) / 32768.0; }

// ---------------------------------------------------------------------------
// From I24
// ---------------------------------------------------------------------------

pub fn i24ToI8(s: I24): i8 { return @intCast(s.inner() >> 16); }
pub fn i24ToI16(s: I24): i16 { return @intCast(s.inner() >> 8); }
pub fn i24ToI32(s: I24): i32 { return s.inner() << 8; }
pub fn i24ToI48(s: I24): I48 { return I48.newUnchecked(@as(i64, s.inner()) << 24); }
pub fn i24ToI64(s: I24): i64 { return @as(i64, s.inner()) << 40; }
pub fn i24ToU8(s: I24): u8 { return @intCast(@as(u32, @intCast(s.inner() + 8388608)) >> 16); }
pub fn i24ToU16(s: I24): u16 { return @intCast(@as(u32, @intCast(s.inner() + 8388608)) >> 8); }
pub fn i24ToU24(s: I24): U24 { return U24.newUnchecked(@intCast(s.inner() + 8388608)); }
pub fn i24ToU32(s: I24): u32 { return @as(u32, @intCast(s.inner() + 8388608)) << 8; }
pub fn i24ToU48(s: I24): U48 { return U48.newUnchecked(@as(u64, @intCast(s.inner() + 8388608)) << 24); }
pub fn i24ToU64(s: I24): u64 { return @as(u64, @intCast(s.inner() + 8388608)) << 40; }
pub fn i24ToF32(s: I24): f32 { return @as(f32, @floatFromInt(s.inner())) / 8388608.0; }
pub fn i24ToF64(s: I24): f64 { return @as(f64, @floatFromInt(s.inner())) / 8388608.0; }

// ---------------------------------------------------------------------------
// From i32
// ---------------------------------------------------------------------------

pub fn i32ToI8(s: i32): i8 { return @intCast(s >> 24); }
pub fn i32ToI16(s: i32): i16 { return @intCast(s >> 16); }
pub fn i32ToI24(s: i32): I24 { return I24.newUnchecked(s >> 8); }
pub fn i32ToI48(s: i32): I48 { return I48.newUnchecked(@as(i64, s) << 16); }
pub fn i32ToI64(s: i32): i64 { return @as(i64, s) << 32; }
pub fn i32ToU8(s: i32): u8 { return @intCast(i32ToU32Bits(s) >> 24); }
pub fn i32ToU16(s: i32): u16 { return @intCast(i32ToU32Bits(s) >> 16); }
pub fn i32ToU24(s: i32): U24 { return U24.newUnchecked(i32ToU32Bits(s) >> 8); }
pub fn i32ToU32(s: i32): u32 { return i32ToU32Bits(s); }
pub fn i32ToU48(s: i32): U48 { return U48.newUnchecked(@as(u64, i32ToU32Bits(s)) << 16); }
pub fn i32ToU64(s: i32): u64 { return @as(u64, i32ToU32Bits(s)) << 32; }
pub fn i32ToF32(s: i32): f32 { return @as(f32, @floatFromInt(s)) / 2147483648.0; }
pub fn i32ToF64(s: i32): f64 { return @as(f64, @floatFromInt(s)) / 2147483648.0; }

// ---------------------------------------------------------------------------
// From I48
// ---------------------------------------------------------------------------

pub fn i48ToI8(s: I48): i8 { return @intCast(s.inner() >> 40); }
pub fn i48ToI16(s: I48): i16 { return @intCast(s.inner() >> 32); }
pub fn i48ToI24(s: I48): I24 { return I24.newUnchecked(@intCast(s.inner() >> 24)); }
pub fn i48ToI32(s: I48): i32 { return @intCast(s.inner() >> 16); }
pub fn i48ToI64(s: I48): i64 { return s.inner() << 16; }
pub fn i48ToU8(s: I48): u8 { return @intCast(@as(u64, @intCast(s.inner() + 140737488355328)) >> 40); }
pub fn i48ToU16(s: I48): u16 { return @intCast(@as(u64, @intCast(s.inner() + 140737488355328)) >> 32); }
pub fn i48ToU24(s: I48): U24 { return U24.newUnchecked(@intCast(@as(u64, @intCast(s.inner() + 140737488355328)) >> 24)); }
pub fn i48ToU32(s: I48): u32 { return @intCast(@as(u64, @intCast(s.inner() + 140737488355328)) >> 16); }
pub fn i48ToU48(s: I48): U48 { return U48.newUnchecked(@intCast(s.inner() + 140737488355328)); }
pub fn i48ToU64(s: I48): u64 { return @as(u64, @intCast(s.inner() + 140737488355328)) << 16; }
pub fn i48ToF32(s: I48): f32 { return @floatCast(@as(f64, @floatFromInt(s.inner())) / 140737488355328.0); }
pub fn i48ToF64(s: I48): f64 { return @as(f64, @floatFromInt(s.inner())) / 140737488355328.0; }

// ---------------------------------------------------------------------------
// From i64
// ---------------------------------------------------------------------------

pub fn i64ToI8(s: i64): i8 { return @intCast(s >> 56); }
pub fn i64ToI16(s: i64): i16 { return @intCast(s >> 48); }
pub fn i64ToI24(s: i64): I24 { return I24.newUnchecked(@intCast(s >> 40)); }
pub fn i64ToI32(s: i64): i32 { return @intCast(s >> 32); }
pub fn i64ToI48(s: i64): I48 { return I48.newUnchecked(s >> 16); }
pub fn i64ToU8(s: i64): u8 { return @intCast(i64ToU64Bits(s) >> 56); }
pub fn i64ToU16(s: i64): u16 { return @intCast(i64ToU64Bits(s) >> 48); }
pub fn i64ToU24(s: i64): U24 { return U24.newUnchecked(@intCast(i64ToU64Bits(s) >> 40)); }
pub fn i64ToU32(s: i64): u32 { return @intCast(i64ToU64Bits(s) >> 32); }
pub fn i64ToU48(s: i64): U48 { return U48.newUnchecked(i64ToU64Bits(s) >> 16); }
pub fn i64ToU64(s: i64): u64 { return i64ToU64Bits(s); }
pub fn i64ToF32(s: i64): f32 { return @floatCast(@as(f64, @floatFromInt(s)) / 9223372036854775808.0); }
pub fn i64ToF64(s: i64): f64 { return @as(f64, @floatFromInt(s)) / 9223372036854775808.0; }

// ---------------------------------------------------------------------------
// From u8
// ---------------------------------------------------------------------------

pub fn u8ToI8(s: u8): i8 { return u8ToI8Bits(s); }
pub fn u8ToI16(s: u8): i16 { return @as(i16, u8ToI8Bits(s)) << 8; }
pub fn u8ToI24(s: u8): I24 { return I24.newUnchecked(@as(i32, u8ToI8Bits(s)) << 16); }
pub fn u8ToI32(s: u8): i32 { return @as(i32, u8ToI8Bits(s)) << 24; }
pub fn u8ToI48(s: u8): I48 { return I48.newUnchecked(@as(i64, u8ToI8Bits(s)) << 40); }
pub fn u8ToI64(s: u8): i64 { return @as(i64, u8ToI8Bits(s)) << 56; }
pub fn u8ToU16(s: u8): u16 { return @as(u16, s) << 8; }
pub fn u8ToU24(s: u8): U24 { return U24.newUnchecked(@as(u32, s) << 16); }
pub fn u8ToU32(s: u8): u32 { return @as(u32, s) << 24; }
pub fn u8ToU48(s: u8): U48 { return U48.newUnchecked(@as(u64, s) << 40); }
pub fn u8ToU64(s: u8): u64 { return @as(u64, s) << 56; }
pub fn u8ToF32(s: u8): f32 { return (@as(f32, @floatFromInt(s)) / 128.0) - 1.0; }
pub fn u8ToF64(s: u8): f64 { return (@as(f64, @floatFromInt(s)) / 128.0) - 1.0; }

// ---------------------------------------------------------------------------
// From u16
// ---------------------------------------------------------------------------

pub fn u16ToI8(s: u16): i8 { return @intCast(u16ToI16Bits(s) >> 8); }
pub fn u16ToI16(s: u16): i16 { return u16ToI16Bits(s); }
pub fn u16ToI24(s: u16): I24 { return I24.newUnchecked(@as(i32, u16ToI16Bits(s)) << 8); }
pub fn u16ToI32(s: u16): i32 { return @as(i32, u16ToI16Bits(s)) << 16; }
pub fn u16ToI48(s: u16): I48 { return I48.newUnchecked(@as(i64, u16ToI16Bits(s)) << 32); }
pub fn u16ToI64(s: u16): i64 { return @as(i64, u16ToI16Bits(s)) << 48; }
pub fn u16ToU8(s: u16): u8 { return @intCast(s >> 8); }
pub fn u16ToU24(s: u16): U24 { return U24.newUnchecked(@as(u32, s) << 8); }
pub fn u16ToU32(s: u16): u32 { return @as(u32, s) << 16; }
pub fn u16ToU48(s: u16): U48 { return U48.newUnchecked(@as(u64, s) << 32); }
pub fn u16ToU64(s: u16): u64 { return @as(u64, s) << 48; }
pub fn u16ToF32(s: u16): f32 { return (@as(f32, @floatFromInt(s)) / 32768.0) - 1.0; }
pub fn u16ToF64(s: u16): f64 { return (@as(f64, @floatFromInt(s)) / 32768.0) - 1.0; }

// ---------------------------------------------------------------------------
// From U24
// ---------------------------------------------------------------------------

pub fn u24ToI8(s: U24): i8 { return @intCast((@as(i32, @intCast(s.inner())) - 8388608) >> 16); }
pub fn u24ToI16(s: U24): i16 { return @intCast((@as(i32, @intCast(s.inner())) - 8388608) >> 8); }
pub fn u24ToI24(s: U24): I24 { return I24.newUnchecked(@as(i32, @intCast(s.inner())) - 8388608); }
pub fn u24ToI32(s: U24): i32 { return (@as(i32, @intCast(s.inner())) - 8388608) << 8; }
pub fn u24ToI48(s: U24): I48 { return I48.newUnchecked(@as(i64, @as(i32, @intCast(s.inner())) - 8388608) << 24); }
pub fn u24ToI64(s: U24): i64 { return @as(i64, @as(i32, @intCast(s.inner())) - 8388608) << 40; }
pub fn u24ToU8(s: U24): u8 { return @intCast(s.inner() >> 16); }
pub fn u24ToU16(s: U24): u16 { return @intCast(s.inner() >> 8); }
pub fn u24ToU32(s: U24): u32 { return s.inner() << 8; }
pub fn u24ToU48(s: U24): U48 { return U48.newUnchecked(@as(u64, s.inner()) << 24); }
pub fn u24ToU64(s: U24): u64 { return @as(u64, s.inner()) << 40; }
pub fn u24ToF32(s: U24): f32 { return (@as(f32, @floatFromInt(s.inner())) / 8388608.0) - 1.0; }
pub fn u24ToF64(s: U24): f64 { return (@as(f64, @floatFromInt(s.inner())) / 8388608.0) - 1.0; }

// ---------------------------------------------------------------------------
// From u32
// ---------------------------------------------------------------------------

pub fn u32ToI8(s: u32): i8 { return @intCast(u32ToI32Bits(s) >> 24); }
pub fn u32ToI16(s: u32): i16 { return @intCast(u32ToI32Bits(s) >> 16); }
pub fn u32ToI24(s: u32): I24 { return I24.newUnchecked(u32ToI32Bits(s) >> 8); }
pub fn u32ToI32(s: u32): i32 { return u32ToI32Bits(s); }
pub fn u32ToI48(s: u32): I48 { return I48.newUnchecked(@as(i64, u32ToI32Bits(s)) << 16); }
pub fn u32ToI64(s: u32): i64 { return @as(i64, u32ToI32Bits(s)) << 32; }
pub fn u32ToU8(s: u32): u8 { return @intCast(s >> 24); }
pub fn u32ToU16(s: u32): u16 { return @intCast(s >> 16); }
pub fn u32ToU24(s: u32): U24 { return U24.newUnchecked(s >> 8); }
pub fn u32ToU48(s: u32): U48 { return U48.newUnchecked(@as(u64, s) << 16); }
pub fn u32ToU64(s: u32): u64 { return @as(u64, s) << 32; }
pub fn u32ToF32(s: u32): f32 { return @floatCast((@as(f64, @floatFromInt(s)) / 2147483648.0) - 1.0); }
pub fn u32ToF64(s: u32): f64 { return (@as(f64, @floatFromInt(s)) / 2147483648.0) - 1.0; }

// ---------------------------------------------------------------------------
// From U48
// ---------------------------------------------------------------------------

pub fn u48ToI8(s: U48): i8 { return @intCast((@as(i64, @intCast(s.inner())) - 140737488355328) >> 40); }
pub fn u48ToI16(s: U48): i16 { return @intCast((@as(i64, @intCast(s.inner())) - 140737488355328) >> 32); }
pub fn u48ToI24(s: U48): I24 { return I24.newUnchecked(@intCast((@as(i64, @intCast(s.inner())) - 140737488355328) >> 24)); }
pub fn u48ToI32(s: U48): i32 { return @intCast((@as(i64, @intCast(s.inner())) - 140737488355328) >> 16); }
pub fn u48ToI48(s: U48): I48 { return I48.newUnchecked(@as(i64, @intCast(s.inner())) - 140737488355328); }
pub fn u48ToI64(s: U48): i64 { return (@as(i64, @intCast(s.inner())) - 140737488355328) << 16; }
pub fn u48ToU8(s: U48): u8 { return @intCast(s.inner() >> 40); }
pub fn u48ToU16(s: U48): u16 { return @intCast(s.inner() >> 32); }
pub fn u48ToU24(s: U48): U24 { return U24.newUnchecked(@intCast(s.inner() >> 24)); }
pub fn u48ToU32(s: U48): u32 { return @intCast(s.inner() >> 16); }
pub fn u48ToU64(s: U48): u64 { return s.inner() << 16; }
pub fn u48ToF32(s: U48): f32 { return @floatCast((@as(f64, @floatFromInt(s.inner())) / 140737488355328.0) - 1.0); }
pub fn u48ToF64(s: U48): f64 { return (@as(f64, @floatFromInt(s.inner())) / 140737488355328.0) - 1.0; }

// ---------------------------------------------------------------------------
// From u64
// ---------------------------------------------------------------------------

pub fn u64ToI8(s: u64): i8 { return @intCast(u64ToI64Bits(s) >> 56); }
pub fn u64ToI16(s: u64): i16 { return @intCast(u64ToI64Bits(s) >> 48); }
pub fn u64ToI24(s: u64): I24 { return I24.newUnchecked(@intCast(u64ToI64Bits(s) >> 40)); }
pub fn u64ToI32(s: u64): i32 { return @intCast(u64ToI64Bits(s) >> 32); }
pub fn u64ToI48(s: u64): I48 { return I48.newUnchecked(u64ToI64Bits(s) >> 16); }
pub fn u64ToI64(s: u64): i64 { return u64ToI64Bits(s); }
pub fn u64ToU8(s: u64): u8 { return @intCast(s >> 56); }
pub fn u64ToU16(s: u64): u16 { return @intCast(s >> 48); }
pub fn u64ToU24(s: u64): U24 { return U24.newUnchecked(@intCast(s >> 40)); }
pub fn u64ToU32(s: u64): u32 { return @intCast(s >> 32); }
pub fn u64ToU48(s: u64): U48 { return U48.newUnchecked(s >> 16); }
pub fn u64ToF32(s: u64): f32 { return @floatCast((@as(f64, @floatFromInt(s)) / 9223372036854775808.0) - 1.0); }
pub fn u64ToF64(s: u64): f64 { return (@as(f64, @floatFromInt(s)) / 9223372036854775808.0) - 1.0; }

// ---------------------------------------------------------------------------
// From f32 (clamped to representable PCM integer bounds to prevent UB)
// ---------------------------------------------------------------------------

fn clampF32(x: f32, lo: f32, hi: f32): f32 {
    if (x < lo) return lo;
    if (x > hi) return hi;
    return x;
}

fn clampF64(x: f64, lo: f64, hi: f64): f64 {
    if (x < lo) return lo;
    if (x > hi) return hi;
    return x;
}

pub fn f32ToI8(s: f32): i8 {
    return @intFromFloat(clampF32(s * 128.0, -128.0, 127.0));
}

pub fn f32ToI16(s: f32): i16 {
    return @intFromFloat(clampF32(s * 32768.0, -32768.0, 32767.0));
}

pub fn f32ToI24(s: f32): I24 {
    const v: i32 = @intFromFloat(clampF64(@as(f64, s) * 8388608.0, -8388608.0, 8388607.0));
    return I24.newUnchecked(v);
}

pub fn f32ToI32(s: f32): i32 {
    return @intFromFloat(clampF64(@as(f64, s) * 2147483648.0, -2147483648.0, 2147483647.0));
}

pub fn f32ToI48(s: f32): I48 {
    const v: i64 = @intFromFloat(clampF64(@as(f64, s) * 140737488355328.0, -140737488355328.0, 140737488355327.0));
    return I48.newUnchecked(v);
}

pub fn f32ToI64(s: f32): i64 {
    if (s >= 1.0) return std.math.maxInt(i64);
    if (s <= -1.0) return std.math.minInt(i64);
    return @intFromFloat(@as(f64, s) * 9223372036854775808.0);
}

pub fn f32ToU8(s: f32): u8 {
    return @intFromFloat(clampF32((s + 1.0) * 128.0, 0.0, 255.0));
}

pub fn f32ToU16(s: f32): u16 {
    return @intFromFloat(clampF32((s + 1.0) * 32768.0, 0.0, 65535.0));
}

pub fn f32ToU24(s: f32): U24 {
    const v: u32 = @intFromFloat(clampF64((@as(f64, s) + 1.0) * 8388608.0, 0.0, 16777215.0));
    return U24.newUnchecked(v);
}

pub fn f32ToU32(s: f32): u32 {
    return @intFromFloat(clampF64((@as(f64, s) + 1.0) * 2147483648.0, 0.0, 4294967295.0));
}

pub fn f32ToU48(s: f32): U48 {
    const v: u64 = @intFromFloat(clampF64((@as(f64, s) + 1.0) * 140737488355328.0, 0.0, 281474976710655.0));
    return U48.newUnchecked(v);
}

pub fn f32ToU64(s: f32): u64 {
    if (s >= 1.0) return std.math.maxInt(u64);
    if (s <= -1.0) return 0;
    return @intFromFloat((@as(f64, s) + 1.0) * 9223372036854775808.0);
}

pub fn f32ToF64(s: f32): f64 { return @as(f64, s); }

// ---------------------------------------------------------------------------
// From f64
// ---------------------------------------------------------------------------

pub fn f64ToI8(s: f64): i8 {
    return @intFromFloat(clampF64(s * 128.0, -128.0, 127.0));
}

pub fn f64ToI16(s: f64): i16 {
    return @intFromFloat(clampF64(s * 32768.0, -32768.0, 32767.0));
}

pub fn f64ToI24(s: f64): I24 {
    const v: i32 = @intFromFloat(clampF64(s * 8388608.0, -8388608.0, 8388607.0));
    return I24.newUnchecked(v);
}

pub fn f64ToI32(s: f64): i32 {
    return @intFromFloat(clampF64(s * 2147483648.0, -2147483648.0, 2147483647.0));
}

pub fn f64ToI48(s: f64): I48 {
    const v: i64 = @intFromFloat(clampF64(s * 140737488355328.0, -140737488355328.0, 140737488355327.0));
    return I48.newUnchecked(v);
}

pub fn f64ToI64(s: f64): i64 {
    if (s >= 1.0) return std.math.maxInt(i64);
    if (s <= -1.0) return std.math.minInt(i64);
    return @intFromFloat(s * 9223372036854775808.0);
}

pub fn f64ToU8(s: f64): u8 {
    return @intFromFloat(clampF64((s + 1.0) * 128.0, 0.0, 255.0));
}

pub fn f64ToU16(s: f64): u16 {
    return @intFromFloat(clampF64((s + 1.0) * 32768.0, 0.0, 65535.0));
}

pub fn f64ToU24(s: f64): U24 {
    const v: u32 = @intFromFloat(clampF64((s + 1.0) * 8388608.0, 0.0, 16777215.0));
    return U24.newUnchecked(v);
}

pub fn f64ToU32(s: f64): u32 {
    return @intFromFloat(clampF64((s + 1.0) * 2147483648.0, 0.0, 4294967295.0));
}

pub fn f64ToU48(s: f64): U48 {
    const v: u64 = @intFromFloat(clampF64((s + 1.0) * 140737488355328.0, 0.0, 281474976710655.0));
    return U48.newUnchecked(v);
}

pub fn f64ToU64(s: f64): u64 {
    if (s >= 1.0) return std.math.maxInt(u64);
    if (s <= -1.0) return 0;
    return @intFromFloat((s + 1.0) * 9223372036854775808.0);
}

pub fn f64ToF32(s: f64): f32 { return @floatCast(s); }
