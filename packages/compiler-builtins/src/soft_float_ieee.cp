// packages/compiler-builtins/src/soft_float_ieee.cp — IEEE-754 SoftFloat (f16, f32, f64, f128), RoundingMode & HexFloat

const std = @import("std");

pub enum RoundingMode {
    TiesToEven,
    TowardZero,
    TowardPositive,
    TowardNegative,
    TiesToAway,
}

pub enum FpCategory {
    Zero,
    Subnormal,
    Normal,
    Infinite,
    Nan,
}

pub struct FpExceptionFlags {
    pub invalid: bool;
    pub div_by_zero: bool;
    pub overflow: bool;
    pub underflow: bool;
    pub inexact: bool;

    pub static fn clear(): FpExceptionFlags { return std.mem.zeroes(FpExceptionFlags); }
    pub fn anyRaised(): bool {
        return _.invalid || _.div_by_zero || _.overflow || _.underflow || _.inexact;
    }
}

pub struct SoftF16 {
    pub bits: u16;

    pub static fn fromBits(b: u16): SoftF16 { return SoftF16 { bits: b }; }
    pub fn signBit(): u16 { return (_.bits >> 15) & 1; }
    pub fn expBits(): u16 { return (_.bits >> 10) & 0x1F; }
    pub fn fracBits(): u16 { return _.bits & 0x3FF; }

    pub fn classify(): FpCategory {
        let e = _.expBits();
        let f = _.fracBits();
        if (e == 0) { return if (f == 0) FpCategory.Zero else FpCategory.Subnormal; }
        if (e == 0x1F) { return if (f == 0) FpCategory.Infinite else FpCategory.Nan; }
        return FpCategory.Normal;
    }

    pub fn toF32(): f32 {
        let s: u32 = @as(u32, _.signBit()) << 31;
        let e: u32 = @as(u32, _.expBits());
        let f: u32 = @as(u32, _.fracBits());
        if (e == 0) {
            if (f == 0) { return @bitCast(s); }
            let m = f;
            let shift: i32 = -14;
            while ((m & 0x400) == 0) { m <<= 1; shift -= 1; }
            m &= 0x3FF;
            let exp32: u32 = @as(u32, @intCast(shift + 127));
            return @bitCast(s | (exp32 << 23) | (m << 13));
        }
        if (e == 0x1F) {
            return @bitCast(s | (0xFF << 23) | (f << 13));
        }
        let exp32: u32 = e + (127 - 15);
        return @bitCast(s | (exp32 << 23) | (f << 13));
    }

    pub static fn fromF32(x: f32): SoftF16 {
        let b: u32 = @bitCast(x);
        let s: u16 = @as(u16, @truncate((b >> 16) & 0x8000));
        let e: i32 = @as(i32, @intCast((b >> 23) & 0xFF)) - 127 + 15;
        let f: u32 = b & 0x7FFFFF;
        if (e >= 31) {
            let inf_or_nan: u16 = if (((b >> 23) & 0xFF) == 0xFF && f != 0) 0x7E00 else 0x7C00;
            return SoftF16 { bits: s | inf_or_nan };
        }
        if (e <= 0) {
            if (e < -10) { return SoftF16 { bits: s }; }
            let m = (f | 0x800000) >> @as(u5, @intCast(14 - e));
            return SoftF16 { bits: s | @as(u16, @truncate(m)) };
        }
        let exp16: u16 = @as(u16, @truncate(@as(u32, @intCast(e))));
        let frac16: u16 = @as(u16, @truncate(f >> 13));
        return SoftF16 { bits: s | (exp16 << 10) | frac16 };
    }
}

pub struct SoftF128 {
    pub hi: u64;
    pub lo: u64;

    pub static fn fromParts(hi: u64, lo: u64): SoftF128 { return SoftF128 { hi: hi, lo: lo }; }
    pub static fn zero(): SoftF128 { return SoftF128 { hi: 0, lo: 0 }; }
    pub static fn one(): SoftF128 { return SoftF128 { hi: 0x3FFF000000000000, lo: 0 }; }
    pub fn signBit(): u64 { return (_.hi >> 63) & 1; }
    pub fn expBits(): u64 { return (_.hi >> 48) & 0x7FFF; }
    pub fn isZero(): bool { return ((_.hi & 0x7FFFFFFFFFFFFFFF) == 0) && (_.lo == 0); }
    pub fn isInf(): bool { return _.expBits() == 0x7FFF && (_.hi & 0x0000FFFFFFFFFFFF) == 0 && _.lo == 0; }
    pub fn isNan(): bool { return _.expBits() == 0x7FFF && (((_.hi & 0x0000FFFFFFFFFFFF) != 0) || _.lo != 0); }
    pub fn negate(): SoftF128 { return SoftF128 { hi: _.hi ^ 0x8000000000000000, lo: _.lo }; }
    pub fn absVal(): SoftF128 { return SoftF128 { hi: _.hi & 0x7FFFFFFFFFFFFFFF, lo: _.lo }; }

    pub static fn fromF64(x: f64): SoftF128 {
        let b: u64 = @bitCast(x);
        let s: u64 = b & 0x8000000000000000;
        let e: u64 = (b >> 52) & 0x7FF;
        let f: u64 = b & 0x000FFFFFFFFFFFFF;
        if (e == 0 && f == 0) { return SoftF128 { hi: s, lo: 0 }; }
        if (e == 0x7FF) {
            return SoftF128 { hi: s | (0x7FFF << 48) | (f >> 4), lo: f << 60 };
        }
        let exp128 = e + (16383 - 1023);
        return SoftF128 { hi: s | (exp128 << 48) | (f >> 4), lo: f << 60 };
    }

    pub fn toF64(): f64 {
        let s: u64 = _.hi & 0x8000000000000000;
        let e: u64 = _.expBits();
        let f_hi: u64 = _.hi & 0x0000FFFFFFFFFFFF;
        if (e == 0 && f_hi == 0 && _.lo == 0) { return @bitCast(s); }
        if (e == 0x7FFF) {
            let f64_frac = (f_hi << 4) | (_.lo >> 60);
            return @bitCast(s | (0x7FF << 52) | f64_frac);
        }
        let biased: i64 = @as(i64, @intCast(e)) - 16383 + 1023;
        if (biased >= 2047) { return @bitCast(s | (0x7FF << 52)); }
        if (biased <= 0) { return @bitCast(s); }
        let exp64: u64 = @as(u64, @intCast(biased));
        let f64_frac = (f_hi << 4) | (_.lo >> 60);
        return @bitCast(s | (exp64 << 52) | f64_frac);
    }
}

pub fn nextafterF64(x: f64, y: f64): f64 {
    if (std.math.isNan(x) || std.math.isNan(y)) { return std.math.nan(f64); }
    if (x == y) { return y; }
    let bx: u64 = @bitCast(x);
    if (x == 0.0) {
        let min_sub: u64 = 1;
        return if (y > 0.0) @bitCast(min_sub) else @bitCast(min_sub | 0x8000000000000000);
    }
    if ((x > 0.0) == (y > x)) {
        return @bitCast(bx + 1);
    }
    return @bitCast(bx - 1);
}

pub fn nextafterF32(x: f32, y: f32): f32 {
    if (std.math.isNan(x) || std.math.isNan(y)) { return std.math.nan(f32); }
    if (x == y) { return y; }
    let bx: u32 = @bitCast(x);
    if (x == 0.0) {
        let min_sub: u32 = 1;
        return if (y > 0.0) @bitCast(min_sub) else @bitCast(min_sub | 0x80000000);
    }
    if ((x > 0.0) == (y > x)) {
        return @bitCast(bx + 1);
    }
    return @bitCast(bx - 1);
}

pub fn ulpDistanceF64(a: f64, b: f64): u64 {
    let ba: u64 = @bitCast(a);
    let bb: u64 = @bitCast(b);
    return if (ba >= bb) (ba - bb) else (bb - ba);
}

pub fn ulpDistanceF32(a: f32, b: f32): u32 {
    let ba: u32 = @bitCast(a);
    let bb: u32 = @bitCast(b);
    return if (ba >= bb) (ba - bb) else (bb - ba);
}

pub fn classifyF64(x: f64): FpCategory {
    let b: u64 = @bitCast(x);
    let e = (b >> 52) & 0x7FF;
    let f = b & 0x000FFFFFFFFFFFFF;
    if (e == 0) { return if (f == 0) FpCategory.Zero else FpCategory.Subnormal; }
    if (e == 0x7FF) { return if (f == 0) FpCategory.Infinite else FpCategory.Nan; }
    return FpCategory.Normal;
}

pub fn classifyF32(x: f32): FpCategory {
    let b: u32 = @bitCast(x);
    let e = (b >> 23) & 0xFF;
    let f = b & 0x7FFFFF;
    if (e == 0) { return if (f == 0) FpCategory.Zero else FpCategory.Subnormal; }
    if (e == 0xFF) { return if (f == 0) FpCategory.Infinite else FpCategory.Nan; }
    return FpCategory.Normal;
}
