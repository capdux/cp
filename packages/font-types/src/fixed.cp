// Fixed-point numerical types used in OpenType/TrueType font files:
// `F2Dot14`, `F4Dot12`, `F6Dot10`, `Fixed` (16.16), `F26Dot6`, and `F48Dot16`.
//
// Ported 1:1 from `font_types::fixed` (crates.io/font-types@0.12.7).

const std = @import("std");
import { readBeI16, writeBeI16, readBeI32, writeBeI32, readBeI64, writeBeI64 } from "./raw.cp";

fn absDiffU128(a: u128, b: u128): u128 {
    if (a >= b) return a - b;
    return b - a;
}

fn pow10U128(exp: u32): u128 {
    let res: u128 = 1;
    let i: u32 = 0;
    while (i < exp) {
        res *= 10;
        i += 1;
    }
    return res;
}

/// Format a fixed-point raw signed integer with `fractBits` fractional bits as the
/// shortest decimal string that rounds back to the same value (matching `fontTools`).
pub fn formatFixedShortest(allocator: std.mem.Allocator, raw: i64, fractBits: u7): ([]const u8)! {
    const one: u128 = @as(u128, 1) << fractBits;
    const isNeg: bool = raw < 0;
    const magU64: u64 = if (isNeg) (0 -% @as(u64, @bitCast(raw))) else @as(u64, @bitCast(raw));
    const magnitude: u128 = @as(u128, magU64);

    let places: u32 = 0;
    while (places <= 5) {
        const pow = pow10U128(places);
        const digits = (2 * magnitude * pow + one) / (2 * one);
        if (absDiffU128(digits * one, magnitude * pow) * 2 < pow) {
            let buf: [40]u8 = std.mem.zeroes([40]u8);
            let pos: usize = buf.len;
            let d: u128 = digits;
            let written: u32 = 0;
            while (written <= places || d != 0) {
                if (written == places && places != 0) {
                    pos -= 1;
                    buf[pos] = '.';
                }
                pos -= 1;
                buf[pos] = '0' + @as(u8, @truncate(d % 10));
                d /= 10;
                written += 1;
            }
            if (isNeg) {
                pos -= 1;
                buf[pos] = '-';
            }
            return unsafe { allocator.dupe(u8, buf[pos..]) };
        }
        places += 1;
    }
    return unsafe { allocator.dupe(u8, "0") };
}

fn wrappingAbsI16(v: i16): i16 {
    if (v < 0) return 0 -% v;
    return v;
}

fn wrappingAbsI32(v: i32): i32 {
    if (v < 0) return 0 -% v;
    return v;
}

fn wrappingAbsI64(v: i64): i64 {
    if (v < 0) return 0 -% v;
    return v;
}

fn unsignedAbsI32(v: i32): u32 {
    if (v < 0) return 0 -% @as(u32, @bitCast(v));
    return @as(u32, @bitCast(v));
}

/// 16-bit signed fixed-point number with 14 bits of fraction (2.14).
pub struct F2Dot14 {
    pub bits: i16;
    pub const RAW_BYTE_LEN: usize = 2;
    pub const FRACT_BITS: usize = 14;
    const INT_MASK: i16 = -16384;
    const ROUND_VAL: i16 = 8192;

    pub const MIN: F2Dot14 = F2Dot14 { bits: -32768 };
    pub const MAX: F2Dot14 = F2Dot14 { bits: 32767 };
    pub const EPSILON: F2Dot14 = F2Dot14 { bits: 1 };
    pub const ZERO: F2Dot14 = F2Dot14 { bits: 0 };
    pub const ONE: F2Dot14 = F2Dot14 { bits: 16384 };
    pub const NEG_ONE: F2Dot14 = F2Dot14 { bits: -16384 };

    pub static fn fromBits(bits: i16): F2Dot14 {
        return F2Dot14 { bits: bits };
    }

    pub fn toBits(): i16 {
        return _.bits;
    }

    pub fn round(): F2Dot14 {
        return F2Dot14 { bits: (_.bits +% ROUND_VAL) & INT_MASK };
    }

    pub fn abs(): F2Dot14 {
        return F2Dot14 { bits: wrappingAbsI16(_.bits) };
    }

    pub fn floor(): F2Dot14 {
        return F2Dot14 { bits: _.bits & INT_MASK };
    }

    pub fn fract(): F2Dot14 {
        return F2Dot14 { bits: _.bits -% _.floor().bits };
    }

    pub fn wrappingAdd(other: F2Dot14): F2Dot14 {
        return F2Dot14 { bits: _.bits +% other.bits };
    }

    pub fn saturatingAdd(other: F2Dot14): F2Dot14 {
        return F2Dot14 { bits: _.bits +| other.bits };
    }

    pub fn checkedAdd(other: F2Dot14): F2Dot14? {
        const res = @addWithOverflow(_.bits, other.bits);
        if (res[1] != 0) return null;
        return F2Dot14 { bits: res[0] };
    }

    pub fn wrappingSub(other: F2Dot14): F2Dot14 {
        return F2Dot14 { bits: _.bits -% other.bits };
    }

    pub fn saturatingSub(other: F2Dot14): F2Dot14 {
        return F2Dot14 { bits: _.bits -| other.bits };
    }

    pub fn neg(): F2Dot14 {
        return F2Dot14 { bits: 0 -% _.bits };
    }

    pub static fn fromF32(x: f32): F2Dot14 {
        const frac: f32 = if (x >= 0.0) 0.5 else -0.5;
        return F2Dot14 { bits: @as(i16, @intFromFloat(x * 16384.0 + frac)) };
    }

    pub fn toF32(): f32 {
        const intPart: f32 = @as(f32, @floatFromInt((_.bits & INT_MASK) >> 14));
        const fractPart: f32 = @as(f32, @floatFromInt(_.bits & (~INT_MASK))) / 16384.0;
        return intPart + fractPart;
    }

    pub static fn fromF64(x: f64): F2Dot14 {
        const frac: f64 = if (x >= 0.0) 0.5 else -0.5;
        return F2Dot14 { bits: @as(i16, @intFromFloat(x * 16384.0 + frac)) };
    }

    pub fn toF64(): f64 {
        const intPart: f64 = @as(f64, @floatFromInt((_.bits & INT_MASK) >> 14));
        const fractPart: f64 = @as(f64, @floatFromInt(_.bits & (~INT_MASK))) / 16384.0;
        return intPart + fractPart;
    }

    /// Applies an item variation delta scaled by 1/16384.
    pub fn applyDelta(delta: F48Dot16): f32 {
        return _.toF32() + ((delta.toF64() / 16384.0) as f32);
    }

    /// Converts a 2.14 fixed point value to 16.16 `Fixed`.
    pub fn toFixed(): Fixed {
        return Fixed { bits: @as(i32, _.bits) * 4 };
    }

    pub fn toBeBytes(): [2]u8 {
        return writeBeI16(_.bits);
    }

    pub static fn fromBeBytes(bytes: [2]u8): F2Dot14 {
        return F2Dot14 { bits: readBeI16(bytes) };
    }

    pub static fn read(slice: []const u8): F2Dot14? {
        if (slice.len != 2) return null;
        return F2Dot14.fromBeBytes([slice[0], slice[1]]);
    }

    pub fn eql(other: F2Dot14): bool {
        return _.bits == other.bits;
    }
}

/// 16-bit signed fixed-point number with 12 bits of fraction (4.12).
pub struct F4Dot12 {
    pub bits: i16;
    pub const RAW_BYTE_LEN: usize = 2;
    pub const FRACT_BITS: usize = 12;
    const INT_MASK: i16 = -4096;
    const ROUND_VAL: i16 = 2048;

    pub const MIN: F4Dot12 = F4Dot12 { bits: -32768 };
    pub const MAX: F4Dot12 = F4Dot12 { bits: 32767 };
    pub const EPSILON: F4Dot12 = F4Dot12 { bits: 1 };
    pub const ZERO: F4Dot12 = F4Dot12 { bits: 0 };
    pub const ONE: F4Dot12 = F4Dot12 { bits: 4096 };
    pub const NEG_ONE: F4Dot12 = F4Dot12 { bits: -4096 };

    pub static fn fromBits(bits: i16): F4Dot12 {
        return F4Dot12 { bits: bits };
    }

    pub fn toBits(): i16 {
        return _.bits;
    }

    pub fn round(): F4Dot12 {
        return F4Dot12 { bits: (_.bits +% ROUND_VAL) & INT_MASK };
    }

    pub fn abs(): F4Dot12 {
        return F4Dot12 { bits: wrappingAbsI16(_.bits) };
    }

    pub fn floor(): F4Dot12 {
        return F4Dot12 { bits: _.bits & INT_MASK };
    }

    pub fn fract(): F4Dot12 {
        return F4Dot12 { bits: _.bits -% _.floor().bits };
    }

    pub fn wrappingAdd(other: F4Dot12): F4Dot12 {
        return F4Dot12 { bits: _.bits +% other.bits };
    }

    pub fn saturatingAdd(other: F4Dot12): F4Dot12 {
        return F4Dot12 { bits: _.bits +| other.bits };
    }

    pub fn wrappingSub(other: F4Dot12): F4Dot12 {
        return F4Dot12 { bits: _.bits -% other.bits };
    }

    pub fn saturatingSub(other: F4Dot12): F4Dot12 {
        return F4Dot12 { bits: _.bits -| other.bits };
    }

    pub fn neg(): F4Dot12 {
        return F4Dot12 { bits: 0 -% _.bits };
    }

    pub static fn fromF32(x: f32): F4Dot12 {
        const frac: f32 = if (x >= 0.0) 0.5 else -0.5;
        return F4Dot12 { bits: @as(i16, @intFromFloat(x * 4096.0 + frac)) };
    }

    pub fn toF32(): f32 {
        const intPart: f32 = @as(f32, @floatFromInt((_.bits & INT_MASK) >> 12));
        const fractPart: f32 = @as(f32, @floatFromInt(_.bits & (~INT_MASK))) / 4096.0;
        return intPart + fractPart;
    }

    pub static fn fromF64(x: f64): F4Dot12 {
        const frac: f64 = if (x >= 0.0) 0.5 else -0.5;
        return F4Dot12 { bits: @as(i16, @intFromFloat(x * 4096.0 + frac)) };
    }

    pub fn toF64(): f64 {
        const intPart: f64 = @as(f64, @floatFromInt((_.bits & INT_MASK) >> 12));
        const fractPart: f64 = @as(f64, @floatFromInt(_.bits & (~INT_MASK))) / 4096.0;
        return intPart + fractPart;
    }

    pub fn toBeBytes(): [2]u8 {
        return writeBeI16(_.bits);
    }

    pub static fn fromBeBytes(bytes: [2]u8): F4Dot12 {
        return F4Dot12 { bits: readBeI16(bytes) };
    }

    pub static fn read(slice: []const u8): F4Dot12? {
        if (slice.len != 2) return null;
        return F4Dot12.fromBeBytes([slice[0], slice[1]]);
    }

    pub fn eql(other: F4Dot12): bool {
        return _.bits == other.bits;
    }
}

/// 16-bit signed fixed-point number with 10 bits of fraction (6.10).
pub struct F6Dot10 {
    pub bits: i16;
    pub const RAW_BYTE_LEN: usize = 2;
    pub const FRACT_BITS: usize = 10;
    const INT_MASK: i16 = -1024;
    const ROUND_VAL: i16 = 512;

    pub const MIN: F6Dot10 = F6Dot10 { bits: -32768 };
    pub const MAX: F6Dot10 = F6Dot10 { bits: 32767 };
    pub const EPSILON: F6Dot10 = F6Dot10 { bits: 1 };
    pub const ZERO: F6Dot10 = F6Dot10 { bits: 0 };
    pub const ONE: F6Dot10 = F6Dot10 { bits: 1024 };
    pub const NEG_ONE: F6Dot10 = F6Dot10 { bits: -1024 };

    pub static fn fromBits(bits: i16): F6Dot10 {
        return F6Dot10 { bits: bits };
    }

    pub fn toBits(): i16 {
        return _.bits;
    }

    pub fn round(): F6Dot10 {
        return F6Dot10 { bits: (_.bits +% ROUND_VAL) & INT_MASK };
    }

    pub fn abs(): F6Dot10 {
        return F6Dot10 { bits: wrappingAbsI16(_.bits) };
    }

    pub fn floor(): F6Dot10 {
        return F6Dot10 { bits: _.bits & INT_MASK };
    }

    pub fn fract(): F6Dot10 {
        return F6Dot10 { bits: _.bits -% _.floor().bits };
    }

    pub fn wrappingAdd(other: F6Dot10): F6Dot10 {
        return F6Dot10 { bits: _.bits +% other.bits };
    }

    pub fn saturatingAdd(other: F6Dot10): F6Dot10 {
        return F6Dot10 { bits: _.bits +| other.bits };
    }

    pub fn wrappingSub(other: F6Dot10): F6Dot10 {
        return F6Dot10 { bits: _.bits -% other.bits };
    }

    pub fn saturatingSub(other: F6Dot10): F6Dot10 {
        return F6Dot10 { bits: _.bits -| other.bits };
    }

    pub fn neg(): F6Dot10 {
        return F6Dot10 { bits: 0 -% _.bits };
    }

    pub static fn fromF32(x: f32): F6Dot10 {
        const frac: f32 = if (x >= 0.0) 0.5 else -0.5;
        return F6Dot10 { bits: @as(i16, @intFromFloat(x * 1024.0 + frac)) };
    }

    pub fn toF32(): f32 {
        const intPart: f32 = @as(f32, @floatFromInt((_.bits & INT_MASK) >> 10));
        const fractPart: f32 = @as(f32, @floatFromInt(_.bits & (~INT_MASK))) / 1024.0;
        return intPart + fractPart;
    }

    pub static fn fromF64(x: f64): F6Dot10 {
        const frac: f64 = if (x >= 0.0) 0.5 else -0.5;
        return F6Dot10 { bits: @as(i16, @intFromFloat(x * 1024.0 + frac)) };
    }

    pub fn toF64(): f64 {
        const intPart: f64 = @as(f64, @floatFromInt((_.bits & INT_MASK) >> 10));
        const fractPart: f64 = @as(f64, @floatFromInt(_.bits & (~INT_MASK))) / 1024.0;
        return intPart + fractPart;
    }

    pub fn toBeBytes(): [2]u8 {
        return writeBeI16(_.bits);
    }

    pub static fn fromBeBytes(bytes: [2]u8): F6Dot10 {
        return F6Dot10 { bits: readBeI16(bytes) };
    }

    pub static fn read(slice: []const u8): F6Dot10? {
        if (slice.len != 2) return null;
        return F6Dot10.fromBeBytes([slice[0], slice[1]]);
    }

    pub fn eql(other: F6Dot10): bool {
        return _.bits == other.bits;
    }
}

/// 32-bit signed fixed-point number with 16 bits of fraction (16.16).
pub struct Fixed {
    pub bits: i32;
    pub const RAW_BYTE_LEN: usize = 4;
    pub const FRACT_BITS: usize = 16;
    const INT_MASK: i32 = -65536;
    const ROUND_VAL: i32 = 32768;

    pub const MIN: Fixed = Fixed { bits: -2147483648 };
    pub const MAX: Fixed = Fixed { bits: 2147483647 };
    pub const EPSILON: Fixed = Fixed { bits: 1 };
    pub const ZERO: Fixed = Fixed { bits: 0 };
    pub const ONE: Fixed = Fixed { bits: 65536 };
    pub const NEG_ONE: Fixed = Fixed { bits: -65536 };

    pub static fn fromBits(bits: i32): Fixed {
        return Fixed { bits: bits };
    }

    pub fn toBits(): i32 {
        return _.bits;
    }

    pub static fn fromI32(i: i32): Fixed {
        return Fixed { bits: i << 16 };
    }

    pub fn toI32(): i32 {
        return (_.bits +% 0x8000) >> 16;
    }

    pub fn round(): Fixed {
        return Fixed { bits: (_.bits +% ROUND_VAL) & INT_MASK };
    }

    pub fn abs(): Fixed {
        return Fixed { bits: wrappingAbsI32(_.bits) };
    }

    pub fn floor(): Fixed {
        return Fixed { bits: _.bits & INT_MASK };
    }

    pub fn fract(): Fixed {
        return Fixed { bits: _.bits -% _.floor().bits };
    }

    pub fn wrappingAdd(other: Fixed): Fixed {
        return Fixed { bits: _.bits +% other.bits };
    }

    pub fn saturatingAdd(other: Fixed): Fixed {
        return Fixed { bits: _.bits +| other.bits };
    }

    pub fn checkedAdd(other: Fixed): Fixed? {
        const res = @addWithOverflow(_.bits, other.bits);
        if (res[1] != 0) return null;
        return Fixed { bits: res[0] };
    }

    pub fn wrappingSub(other: Fixed): Fixed {
        return Fixed { bits: _.bits -% other.bits };
    }

    pub fn saturatingSub(other: Fixed): Fixed {
        return Fixed { bits: _.bits -| other.bits };
    }

    pub fn neg(): Fixed {
        return Fixed { bits: 0 -% _.bits };
    }

    /// Multiplies `self` by `a` and divides the product by `b` with rounding.
    pub fn mulDiv(a: Fixed, b: Fixed): Fixed {
        let sign: i32 = 1;
        let su: u64 = @as(u64, @bitCast(@as(i64, _.bits)));
        let au: u64 = @as(u64, @bitCast(@as(i64, a.bits)));
        let bu: u64 = @as(u64, @bitCast(@as(i64, b.bits)));
        if (_.bits < 0) {
            su = 0 -% su;
            sign = -1;
        }
        if (a.bits < 0) {
            au = 0 -% au;
            sign = -sign;
        }
        if (b.bits < 0) {
            bu = 0 -% bu;
            sign = -sign;
        }
        const res: u64 = if (bu > 0) ((su *% au) +% (bu >> 1)) / bu else 0x7FFFFFFF;
        const resI32: i32 = @as(i32, @bitCast(@as(u32, @truncate(res))));
        if (sign < 0) {
            return Fixed { bits: 0 -% resI32 };
        }
        return Fixed { bits: resI32 };
    }

    /// Fixed-point 16.16 multiplication with rounding.
    pub fn mul(other: Fixed): Fixed {
        const ab: i64 = @as(i64, _.bits) * @as(i64, other.bits);
        const adj: i64 = if (ab < 0) 1 else 0;
        const shifted: i64 = (ab + 0x8000 - adj) >> 16;
        return Fixed { bits: @as(i32, @truncate(shifted)) };
    }

    /// Fixed-point 16.16 division with rounding.
    pub fn div(other: Fixed): Fixed {
        const signNeg: bool = (_.bits < 0) != (other.bits < 0);
        const au: u64 = @as(u64, unsignedAbsI32(_.bits));
        const bu: u64 = @as(u64, unsignedAbsI32(other.bits));
        const q: u32 = if (bu == 0) 0x7FFFFFFF else @as(u32, @truncate(((au << 16) + (bu >> 1)) / bu));
        const qi: i32 = @as(i32, @bitCast(q));
        if (signNeg) return Fixed { bits: 0 -% qi };
        return Fixed { bits: qi };
    }

    pub static fn fromF64(x: f64): Fixed {
        const frac: f64 = if (x >= 0.0) 0.5 else -0.5;
        return Fixed { bits: @as(i32, @intFromFloat(x * 65536.0 + frac)) };
    }

    pub fn toF64(): f64 {
        const intPart: f64 = @as(f64, @floatFromInt((_.bits & INT_MASK) >> 16));
        const fractPart: f64 = @as(f64, @floatFromInt(_.bits & (~INT_MASK))) / 65536.0;
        return intPart + fractPart;
    }

    pub fn toF32(): f32 {
        return @as(f32, @floatFromInt(_.bits)) * (1.0 / 65536.0);
    }

    pub fn toF26Dot6(): F26Dot6 {
        return F26Dot6 { bits: (_.bits +% 0x200) >> 10 };
    }

    pub fn toF2Dot14(): F2Dot14 {
        return F2Dot14 { bits: @as(i16, @truncate((_.bits +% 2) >> 2)) };
    }

    pub fn toF48Dot16(): F48Dot16 {
        return F48Dot16 { bits: @as(i64, _.bits) };
    }

    pub fn applyDelta(delta: F48Dot16): f32 {
        return _.toF32() + ((delta.toF64() / 65536.0) as f32);
    }

    pub fn mulI32(value: i32): F48Dot16 {
        return F48Dot16 { bits: @as(i64, _.bits) *% @as(i64, value) };
    }

    pub fn toBeBytes(): [4]u8 {
        return writeBeI32(_.bits);
    }

    pub static fn fromBeBytes(bytes: [4]u8): Fixed {
        return Fixed { bits: readBeI32(bytes) };
    }

    pub static fn read(slice: []const u8): Fixed? {
        if (slice.len != 4) return null;
        return Fixed.fromBeBytes([slice[0], slice[1], slice[2], slice[3]]);
    }

    pub fn eql(other: Fixed): bool {
        return _.bits == other.bits;
    }
}

/// 32-bit signed fixed-point number with 6 bits of fraction (26.6).
pub struct F26Dot6 {
    pub bits: i32;
    pub const RAW_BYTE_LEN: usize = 4;
    pub const FRACT_BITS: usize = 6;
    const INT_MASK: i32 = -64;
    const ROUND_VAL: i32 = 32;

    pub const MIN: F26Dot6 = F26Dot6 { bits: -2147483648 };
    pub const MAX: F26Dot6 = F26Dot6 { bits: 2147483647 };
    pub const EPSILON: F26Dot6 = F26Dot6 { bits: 1 };
    pub const ZERO: F26Dot6 = F26Dot6 { bits: 0 };
    pub const ONE: F26Dot6 = F26Dot6 { bits: 64 };
    pub const NEG_ONE: F26Dot6 = F26Dot6 { bits: -64 };

    pub static fn fromBits(bits: i32): F26Dot6 {
        return F26Dot6 { bits: bits };
    }

    pub fn toBits(): i32 {
        return _.bits;
    }

    pub static fn fromI32(i: i32): F26Dot6 {
        return F26Dot6 { bits: i << 6 };
    }

    pub fn toI32(): i32 {
        return (_.bits +% 32) >> 6;
    }

    pub fn round(): F26Dot6 {
        return F26Dot6 { bits: (_.bits +% ROUND_VAL) & INT_MASK };
    }

    pub fn abs(): F26Dot6 {
        return F26Dot6 { bits: wrappingAbsI32(_.bits) };
    }

    pub fn floor(): F26Dot6 {
        return F26Dot6 { bits: _.bits & INT_MASK };
    }

    pub fn fract(): F26Dot6 {
        return F26Dot6 { bits: _.bits -% _.floor().bits };
    }

    pub fn wrappingAdd(other: F26Dot6): F26Dot6 {
        return F26Dot6 { bits: _.bits +% other.bits };
    }

    pub fn saturatingAdd(other: F26Dot6): F26Dot6 {
        return F26Dot6 { bits: _.bits +| other.bits };
    }

    pub fn wrappingSub(other: F26Dot6): F26Dot6 {
        return F26Dot6 { bits: _.bits -% other.bits };
    }

    pub fn saturatingSub(other: F26Dot6): F26Dot6 {
        return F26Dot6 { bits: _.bits -| other.bits };
    }

    pub fn neg(): F26Dot6 {
        return F26Dot6 { bits: 0 -% _.bits };
    }

    pub fn mul(other: F26Dot6): F26Dot6 {
        const ab: i64 = @as(i64, _.bits) * @as(i64, other.bits);
        const adj: i64 = if (ab < 0) 1 else 0;
        const shifted: i64 = (ab + 32 - adj) >> 6;
        return F26Dot6 { bits: @as(i32, @truncate(shifted)) };
    }

    pub fn div(other: F26Dot6): F26Dot6 {
        const signNeg: bool = (_.bits < 0) != (other.bits < 0);
        const au: u64 = @as(u64, unsignedAbsI32(_.bits));
        const bu: u64 = @as(u64, unsignedAbsI32(other.bits));
        const q: u32 = if (bu == 0) 0x7FFFFFFF else @as(u32, @truncate(((au << 6) + (bu >> 1)) / bu));
        const qi: i32 = @as(i32, @bitCast(q));
        if (signNeg) return F26Dot6 { bits: 0 -% qi };
        return F26Dot6 { bits: qi };
    }

    pub static fn fromF64(x: f64): F26Dot6 {
        const frac: f64 = if (x >= 0.0) 0.5 else -0.5;
        return F26Dot6 { bits: @as(i32, @intFromFloat(x * 64.0 + frac)) };
    }

    pub fn toF64(): f64 {
        const intPart: f64 = @as(f64, @floatFromInt((_.bits & INT_MASK) >> 6));
        const fractPart: f64 = @as(f64, @floatFromInt(_.bits & (~INT_MASK))) / 64.0;
        return intPart + fractPart;
    }

    pub fn toF32(): f32 {
        return @as(f32, @floatFromInt(_.bits)) * (1.0 / 64.0);
    }

    pub fn toBeBytes(): [4]u8 {
        return writeBeI32(_.bits);
    }

    pub static fn fromBeBytes(bytes: [4]u8): F26Dot6 {
        return F26Dot6 { bits: readBeI32(bytes) };
    }

    pub fn eql(other: F26Dot6): bool {
        return _.bits == other.bits;
    }
}

/// 64-bit signed fixed-point number with 16 bits of fraction (48.16).
pub struct F48Dot16 {
    pub bits: i64;
    pub const RAW_BYTE_LEN: usize = 8;
    pub const FRACT_BITS: usize = 16;
    const INT_MASK: i64 = -65536;
    const ROUND_VAL: i64 = 32768;

    pub const MIN: F48Dot16 = F48Dot16 { bits: -9223372036854775808 };
    pub const MAX: F48Dot16 = F48Dot16 { bits: 9223372036854775807 };
    pub const EPSILON: F48Dot16 = F48Dot16 { bits: 1 };
    pub const ZERO: F48Dot16 = F48Dot16 { bits: 0 };
    pub const ONE: F48Dot16 = F48Dot16 { bits: 65536 };
    pub const NEG_ONE: F48Dot16 = F48Dot16 { bits: -65536 };

    pub static fn fromBits(bits: i64): F48Dot16 {
        return F48Dot16 { bits: bits };
    }

    pub fn toBits(): i64 {
        return _.bits;
    }

    pub static fn fromI64(i: i64): F48Dot16 {
        return F48Dot16 { bits: i << 16 };
    }

    pub static fn fromI32(i: i32): F48Dot16 {
        return F48Dot16 { bits: @as(i64, i) << 16 };
    }

    pub fn toI64(): i64 {
        return (_.bits +% 0x8000) >> 16;
    }

    pub fn toI32(): i32 {
        return @as(i32, @truncate(_.toI64()));
    }

    pub fn round(): F48Dot16 {
        return F48Dot16 { bits: (_.bits +% ROUND_VAL) & INT_MASK };
    }

    pub fn abs(): F48Dot16 {
        return F48Dot16 { bits: wrappingAbsI64(_.bits) };
    }

    pub fn floor(): F48Dot16 {
        return F48Dot16 { bits: _.bits & INT_MASK };
    }

    pub fn fract(): F48Dot16 {
        return F48Dot16 { bits: _.bits -% _.floor().bits };
    }

    pub fn wrappingAdd(other: F48Dot16): F48Dot16 {
        return F48Dot16 { bits: _.bits +% other.bits };
    }

    pub fn saturatingAdd(other: F48Dot16): F48Dot16 {
        return F48Dot16 { bits: _.bits +| other.bits };
    }

    pub fn wrappingSub(other: F48Dot16): F48Dot16 {
        return F48Dot16 { bits: _.bits -% other.bits };
    }

    pub fn saturatingSub(other: F48Dot16): F48Dot16 {
        return F48Dot16 { bits: _.bits -| other.bits };
    }

    pub fn neg(): F48Dot16 {
        return F48Dot16 { bits: 0 -% _.bits };
    }

    pub static fn fromF64(x: f64): F48Dot16 {
        const frac: f64 = if (x >= 0.0) 0.5 else -0.5;
        return F48Dot16 { bits: @as(i64, @intFromFloat(x * 65536.0 + frac)) };
    }

    pub fn toF64(): f64 {
        const intPart: f64 = @as(f64, @floatFromInt((_.bits & INT_MASK) >> 16));
        const fractPart: f64 = @as(f64, @floatFromInt(_.bits & (~INT_MASK))) / 65536.0;
        return intPart + fractPart;
    }

    pub fn toF32(): f32 {
        return ((@as(f64, @floatFromInt(_.bits)) * (1.0 / 65536.0)) as f32);
    }

    pub fn toFixed(): Fixed {
        return Fixed { bits: @as(i32, @truncate(_.bits)) };
    }

    pub fn toBeBytes(): [8]u8 {
        return writeBeI64(_.bits);
    }

    pub static fn fromBeBytes(bytes: [8]u8): F48Dot16 {
        return F48Dot16 { bits: readBeI64(bytes) };
    }

    pub fn eql(other: F48Dot16): bool {
        return _.bits == other.bits;
    }
}
