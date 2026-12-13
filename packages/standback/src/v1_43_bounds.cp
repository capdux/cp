// standback::v1_43_bounds — Rust 1.43 primitive associated constants & RangeBounds backports
const std = @import("std");

/// Rust `core::ops::Bound<T>` for `i64` range endpoints.
pub enum BoundI64 {
    included: i64,
    excluded: i64,
    unbounded,
}

/// Rust `core::ops::Bound<usize>` for slice indexing ranges.
pub enum BoundUsize {
    included: usize,
    excluded: usize,
    unbounded,
}

/// Inclusive/exclusive/unbounded `i64` range representation.
pub struct RangeI64 {
    pub start: BoundI64,
    pub end: BoundI64,

    pub static fn full(): RangeI64 {
        return RangeI64{ start: .unbounded, end: .unbounded };
    }

    pub static fn from(start: i64): RangeI64 {
        return RangeI64{ start: .{ .included = start }, end: .unbounded };
    }

    pub static fn to(end: i64): RangeI64 {
        return RangeI64{ start: .unbounded, end: .{ .excluded = end } };
    }

    pub static fn toInclusive(end: i64): RangeI64 {
        return RangeI64{ start: .unbounded, end: .{ .included = end } };
    }

    pub static fn halfOpen(start: i64, end: i64): RangeI64 {
        return RangeI64{ start: .{ .included = start }, end: .{ .excluded = end } };
    }

    pub static fn inclusive(start: i64, end: i64): RangeI64 {
        return RangeI64{ start: .{ .included = start }, end: .{ .included = end } };
    }

    pub fn contains(value: i64): bool {
        let lo_ok = switch (_.start) {
            .included => |s| value >= s,
            .excluded => |s| value > s,
            .unbounded => true,
        };
        if (!lo_ok) return false;
        return switch (_.end) {
            .included => |e| value <= e,
            .excluded => |e| value < e,
            .unbounded => true,
        };
    }

    pub fn isEmpty(): bool {
        let lo: i64 = switch (_.start) {
            .included => |s| s,
            .excluded => |s| if (s == std.math.maxInt(i64)) return true else s + 1,
            .unbounded => return false,
        };
        let hi: i64 = switch (_.end) {
            .included => |e| e,
            .excluded => |e| if (e == std.math.minInt(i64)) return true else e - 1,
            .unbounded => return false,
        };
        return lo > hi;
    }

    pub fn clamp(value: i64): i64 {
        let v = value;
        switch (_.start) {
            .included => |s| {
                if (v < s) v = s;
            },
            .excluded => |s| {
                if (s < std.math.maxInt(i64) and v <= s) v = s + 1;
            },
            .unbounded => {},
        }
        switch (_.end) {
            .included => |e| {
                if (v > e) v = e;
            },
            .excluded => |e| {
                if (e > std.math.minInt(i64) and v >= e) v = e - 1;
            },
            .unbounded => {},
        }
        return v;
    }

    pub fn overlaps(other: RangeI64): bool {
        if (_.isEmpty() or other.isEmpty()) return false;
        let lo_a: i64 = switch (_.start) {
            .included => |s| s,
            .excluded => |s| s + 1,
            .unbounded => std.math.minInt(i64),
        };
        let hi_a: i64 = switch (_.end) {
            .included => |e| e,
            .excluded => |e| e - 1,
            .unbounded => std.math.maxInt(i64),
        };
        let lo_b: i64 = switch (other.start) {
            .included => |s| s,
            .excluded => |s| s + 1,
            .unbounded => std.math.minInt(i64),
        };
        let hi_b: i64 = switch (other.end) {
            .included => |e| e,
            .excluded => |e| e - 1,
            .unbounded => std.math.maxInt(i64),
        };
        return lo_a <= hi_b and lo_b <= hi_a;
    }
}

/// Resolved `[start, end)` bounds for a slice of length `len`.
pub struct ResolvedRange {
    pub start: usize,
    pub end: usize,

    pub fn len(): usize {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }

    pub fn isEmpty(): bool {
        return _.start >= _.end;
    }
}

/// Resolve a `BoundUsize` pair against a slice length `len` (Rust `slice::range`).
pub fn resolveRangeBounds(start_b: BoundUsize, end_b: BoundUsize, len: usize): ResolvedRange? {
    let start: usize = switch (start_b) {
        .included => |s| s,
        .excluded => |s| blk: {
            if (s == std.math.maxInt(usize)) return null;
            break :blk s + 1;
        },
        .unbounded => 0,
    };
    let end: usize = switch (end_b) {
        .included => |e| blk: {
            if (e == std.math.maxInt(usize)) return null;
            break :blk e + 1;
        },
        .excluded => |e| e,
        .unbounded => len,
    };
    if (start > end or end > len) return null;
    return ResolvedRange{ start: start, end: end };
}

/// Rust 1.43 associated integer constants (`i8::MIN`, `u64::MAX`, etc.).
pub const I8_MIN: i8 = std.math.minInt(i8);
pub const I8_MAX: i8 = std.math.maxInt(i8);
pub const I8_BITS: u32 = 8;

pub const I16_MIN: i16 = std.math.minInt(i16);
pub const I16_MAX: i16 = std.math.maxInt(i16);
pub const I16_BITS: u32 = 16;

pub const I32_MIN: i32 = std.math.minInt(i32);
pub const I32_MAX: i32 = std.math.maxInt(i32);
pub const I32_BITS: u32 = 32;

pub const I64_MIN: i64 = std.math.minInt(i64);
pub const I64_MAX: i64 = std.math.maxInt(i64);
pub const I64_BITS: u32 = 64;

pub const I128_MIN: i128 = std.math.minInt(i128);
pub const I128_MAX: i128 = std.math.maxInt(i128);
pub const I128_BITS: u32 = 128;

pub const U8_MIN: u8 = 0;
pub const U8_MAX: u8 = std.math.maxInt(u8);
pub const U8_BITS: u32 = 8;

pub const U16_MIN: u16 = 0;
pub const U16_MAX: u16 = std.math.maxInt(u16);
pub const U16_BITS: u32 = 16;

pub const U32_MIN: u32 = 0;
pub const U32_MAX: u32 = std.math.maxInt(u32);
pub const U32_BITS: u32 = 32;

pub const U64_MIN: u64 = 0;
pub const U64_MAX: u64 = std.math.maxInt(u64);
pub const U64_BITS: u32 = 64;

pub const U128_MIN: u128 = 0;
pub const U128_MAX: u128 = std.math.maxInt(u128);
pub const U128_BITS: u32 = 128;

pub const USIZE_MIN: usize = 0;
pub const USIZE_MAX: usize = std.math.maxInt(usize);
pub const USIZE_BITS: u32 = @bitSizeOf(usize);

pub const ISIZE_MIN: isize = std.math.minInt(isize);
pub const ISIZE_MAX: isize = std.math.maxInt(isize);
pub const ISIZE_BITS: u32 = @bitSizeOf(isize);

/// Rust 1.43 associated float constants (`f32::*`, `f64::*`).
pub const F32_RADIX: u32 = 2;
pub const F32_MANTISSA_DIGITS: u32 = 24;
pub const F32_DIGITS: u32 = 6;
pub const F32_EPSILON: f32 = std.math.floatEps(f32);
pub const F32_MIN: f32 = -std.math.floatMax(f32);
pub const F32_MIN_POSITIVE: f32 = std.math.floatMin(f32);
pub const F32_MAX: f32 = std.math.floatMax(f32);
pub const F32_MIN_EXP: i32 = -125;
pub const F32_MAX_EXP: i32 = 128;
pub const F32_MIN_10_EXP: i32 = -37;
pub const F32_MAX_10_EXP: i32 = 38;
pub const F32_INFINITY: f32 = std.math.inf(f32);
pub const F32_NEG_INFINITY: f32 = -std.math.inf(f32);
pub const F32_NAN: f32 = std.math.nan(f32);

pub const F64_RADIX: u32 = 2;
pub const F64_MANTISSA_DIGITS: u32 = 53;
pub const F64_DIGITS: u32 = 15;
pub const F64_EPSILON: f64 = std.math.floatEps(f64);
pub const F64_MIN: f64 = -std.math.floatMax(f64);
pub const F64_MIN_POSITIVE: f64 = std.math.floatMin(f64);
pub const F64_MAX: f64 = std.math.floatMax(f64);
pub const F64_MIN_EXP: i32 = -1021;
pub const F64_MAX_EXP: i32 = 1024;
pub const F64_MIN_10_EXP: i32 = -307;
pub const F64_MAX_10_EXP: i32 = 308;
pub const F64_INFINITY: f64 = std.math.inf(f64);
pub const F64_NEG_INFINITY: f64 = -std.math.inf(f64);
pub const F64_NAN: f64 = std.math.nan(f64);

/// Endian byte conversions (`to_be_bytes` / `from_be_bytes` / `to_le_bytes` / `from_le_bytes`, Rust 1.32).
pub fn u16ToBeBytes(v: u16): [2]u8 {
    let out: [2]u8 = std.mem.zeroes([2]u8);
    std.mem.writeInt(u16, &out, v, .big);
    return out;
}

pub fn u16FromBeBytes(b: [2]u8): u16 {
    return std.mem.readInt(u16, &b, .big);
}

pub fn u16ToLeBytes(v: u16): [2]u8 {
    let out: [2]u8 = std.mem.zeroes([2]u8);
    std.mem.writeInt(u16, &out, v, .little);
    return out;
}

pub fn u16FromLeBytes(b: [2]u8): u16 {
    return std.mem.readInt(u16, &b, .little);
}

pub fn u32ToBeBytes(v: u32): [4]u8 {
    let out: [4]u8 = std.mem.zeroes([4]u8);
    std.mem.writeInt(u32, &out, v, .big);
    return out;
}

pub fn u32FromBeBytes(b: [4]u8): u32 {
    return std.mem.readInt(u32, &b, .big);
}

pub fn u32ToLeBytes(v: u32): [4]u8 {
    let out: [4]u8 = std.mem.zeroes([4]u8);
    std.mem.writeInt(u32, &out, v, .little);
    return out;
}

pub fn u32FromLeBytes(b: [4]u8): u32 {
    return std.mem.readInt(u32, &b, .little);
}

pub fn u64ToBeBytes(v: u64): [8]u8 {
    let out: [8]u8 = std.mem.zeroes([8]u8);
    std.mem.writeInt(u64, &out, v, .big);
    return out;
}

pub fn u64FromBeBytes(b: [8]u8): u64 {
    return std.mem.readInt(u64, &b, .big);
}

pub fn u64ToLeBytes(v: u64): [8]u8 {
    let out: [8]u8 = std.mem.zeroes([8]u8);
    std.mem.writeInt(u64, &out, v, .little);
    return out;
}

pub fn u64FromLeBytes(b: [8]u8): u64 {
    return std.mem.readInt(u64, &b, .little);
}

pub fn i64ToBeBytes(v: i64): [8]u8 {
    let out: [8]u8 = std.mem.zeroes([8]u8);
    std.mem.writeInt(i64, &out, v, .big);
    return out;
}

pub fn i64FromBeBytes(b: [8]u8): i64 {
    return std.mem.readInt(i64, &b, .big);
}

pub fn f32ToBeBytes(v: f32): [4]u8 {
    return u32ToBeBytes(@bitCast(v));
}

pub fn f32FromBeBytes(b: [4]u8): f32 {
    return @bitCast(u32FromBeBytes(b));
}

pub fn f64ToBeBytes(v: f64): [8]u8 {
    return u64ToBeBytes(@bitCast(v));
}

pub fn f64FromBeBytes(b: [8]u8): f64 {
    return @bitCast(u64FromBeBytes(b));
}
