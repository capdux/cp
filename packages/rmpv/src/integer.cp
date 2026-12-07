// Represents a MessagePack integer, whether signed or unsigned (`rmpv::Integer`).
// Positive values are stored canonically in `PosInt(u64)`, and strictly negative
// values are stored in `NegInt(i64)` (always < 0).

const std = @import("std");

/// Internal storage representation of `Integer`.
pub enum IntReprTag {
    PosInt,
    NegInt,
}

/// Discriminated union holding either a non-negative `u64` or a negative `i64`.
pub union(IntReprTag) IntRepr {
    /// Always non-negative (`0 <= v <= u64::MAX`).
    PosInt: u64,
    /// Always strictly negative (`i64::MIN <= v < 0`).
    NegInt: i64,
}

/// Ordering result for comparing two `Integer` values.
pub enum Ordering {
    Less,
    Equal,
    Greater,
}

/// Represents a MessagePack integer, whether signed or unsigned.
///
/// A `Value` or `ValueRef` that contains an integer can be constructed using
/// `Integer.fromU64`, `Integer.fromI64`, or the narrower typed constructors.
pub struct Integer {
    n: IntRepr,

    /// Construct an `Integer` from a `u64`.
    pub static fn fromU64(v: u64): Integer {
        return Integer{ .n = IntRepr{ .PosInt = v } };
    }

    /// Construct an `Integer` from an `i64`.
    /// Non-negative values are normalized to `PosInt` so equality and hashing are canonical.
    pub static fn fromI64(v: i64): Integer {
        if (v < 0) {
            return Integer{ .n = IntRepr{ .NegInt = v } };
        }
        return Integer{ .n = IntRepr{ .PosInt = @intCast(v) } };
    }

    /// Construct an `Integer` from a `u8`.
    pub static fn fromU8(v: u8): Integer {
        return Integer.fromU64(v as u64);
    }

    /// Construct an `Integer` from a `u16`.
    pub static fn fromU16(v: u16): Integer {
        return Integer.fromU64(v as u64);
    }

    /// Construct an `Integer` from a `u32`.
    pub static fn fromU32(v: u32): Integer {
        return Integer.fromU64(v as u64);
    }

    /// Construct an `Integer` from a `usize`.
    pub static fn fromUsize(v: usize): Integer {
        return Integer.fromU64(v as u64);
    }

    /// Construct an `Integer` from an `i8`.
    pub static fn fromI8(v: i8): Integer {
        return Integer.fromI64(v as i64);
    }

    /// Construct an `Integer` from an `i16`.
    pub static fn fromI16(v: i16): Integer {
        return Integer.fromI64(v as i64);
    }

    /// Construct an `Integer` from an `i32`.
    pub static fn fromI32(v: i32): Integer {
        return Integer.fromI64(v as i64);
    }

    /// Construct an `Integer` from an `isize`.
    pub static fn fromIsize(v: isize): Integer {
        return Integer.fromI64(v as i64);
    }

    /// Returns `true` if the integer can be represented as an `i64`.
    pub fn isI64(): bool {
        switch (_.n) {
            .PosInt => |n| return n <= @as(u64, @intCast(std.math.maxInt(i64))),
            .NegInt => return true,
        }
    }

    /// Returns `true` if the integer can be represented as a `u64`.
    pub fn isU64(): bool {
        switch (_.n) {
            .PosInt => return true,
            .NegInt => return false,
        }
    }

    /// Returns `true` if the integer is strictly negative.
    pub fn isNeg(): bool {
        switch (_.n) {
            .PosInt => return false,
            .NegInt => return true,
        }
    }

    /// Returns `true` if the integer is zero.
    pub fn isZero(): bool {
        switch (_.n) {
            .PosInt => |n| return n == 0,
            .NegInt => return false,
        }
    }

    /// If the integer is representable as `i64`, returns it; otherwise `null`.
    pub fn asI64(): i64? {
        switch (_.n) {
            .PosInt => |n| {
                if (n <= @as(u64, @intCast(std.math.maxInt(i64)))) {
                    return @intCast(n);
                }
                return null;
            },
            .NegInt => |n| return n,
        }
    }

    /// If the integer is representable as `u64`, returns it; otherwise `null`.
    pub fn asU64(): u64? {
        switch (_.n) {
            .PosInt => |n| return n,
            .NegInt => return null,
        }
    }

    /// If the integer is representable as `i32`, returns it; otherwise `null`.
    pub fn asI32(): i32? {
        const v = _.asI64() ?? return null;
        if (v < std.math.minInt(i32) || v > std.math.maxInt(i32)) {
            return null;
        }
        return @intCast(v);
    }

    /// If the integer is representable as `u32`, returns it; otherwise `null`.
    pub fn asU32(): u32? {
        const v = _.asU64() ?? return null;
        if (v > std.math.maxInt(u32)) {
            return null;
        }
        return @intCast(v);
    }

    /// If the integer is representable as `i16`, returns it; otherwise `null`.
    pub fn asI16(): i16? {
        const v = _.asI64() ?? return null;
        if (v < std.math.minInt(i16) || v > std.math.maxInt(i16)) {
            return null;
        }
        return @intCast(v);
    }

    /// If the integer is representable as `u16`, returns it; otherwise `null`.
    pub fn asU16(): u16? {
        const v = _.asU64() ?? return null;
        if (v > std.math.maxInt(u16)) {
            return null;
        }
        return @intCast(v);
    }

    /// If the integer is representable as `i8`, returns it; otherwise `null`.
    pub fn asI8(): i8? {
        const v = _.asI64() ?? return null;
        if (v < std.math.minInt(i8) || v > std.math.maxInt(i8)) {
            return null;
        }
        return @intCast(v);
    }

    /// If the integer is representable as `u8`, returns it; otherwise `null`.
    pub fn asU8(): u8? {
        const v = _.asU64() ?? return null;
        if (v > std.math.maxInt(u8)) {
            return null;
        }
        return @intCast(v);
    }

    /// If the integer is representable as `usize`, returns it; otherwise `null`.
    pub fn asUsize(): usize? {
        const v = _.asU64() ?? return null;
        if (v > std.math.maxInt(usize)) {
            return null;
        }
        return @intCast(v);
    }

    /// Convert the integer to `f64` (may lose precision for values > 2^53).
    pub fn asF64(): f64 {
        switch (_.n) {
            .PosInt => |n| return @floatFromInt(n),
            .NegInt => |n| return @floatFromInt(n),
        }
    }

    /// Convert the integer to `f32` (may lose precision for values > 2^24).
    pub fn asF32(): f32 {
        switch (_.n) {
            .PosInt => |n| return @floatFromInt(n),
            .NegInt => |n| return @floatFromInt(n),
        }
    }

    /// Returns `true` if `_` and `other` represent the exact same integer value.
    pub fn eql(other: Integer): bool {
        switch (_.n) {
            .PosInt => |a| switch (other.n) {
                .PosInt => |b| return a == b,
                .NegInt => return false,
            },
            .NegInt => |a| switch (other.n) {
                .PosInt => return false,
                .NegInt => |b| return a == b,
            },
        }
    }

    /// Total ordering comparison between two `Integer` values.
    pub fn cmp(other: Integer): Ordering {
        switch (_.n) {
            .PosInt => |a| switch (other.n) {
                .PosInt => |b| {
                    if (a < b) { return Ordering.Less; }
                    if (a > b) { return Ordering.Greater; }
                    return Ordering.Equal;
                },
                .NegInt => return Ordering.Greater,
            },
            .NegInt => |a| switch (other.n) {
                .PosInt => return Ordering.Less,
                .NegInt => |b| {
                    if (a < b) { return Ordering.Less; }
                    if (a > b) { return Ordering.Greater; }
                    return Ordering.Equal;
                },
            },
        }
    }

    /// Returns the number of wire bytes required to encode this integer in MessagePack.
    pub fn encodedSize(): usize {
        switch (_.n) {
            .PosInt => |v| {
                if (v <= 0x7F) { return 1; }
                if (v <= 0xFF) { return 2; }
                if (v <= 0xFFFF) { return 3; }
                if (v <= 0xFFFFFFFF) { return 5; }
                return 9;
            },
            .NegInt => |v| {
                if (v >= -32) { return 1; }
                if (v >= -128) { return 2; }
                if (v >= -32768) { return 3; }
                if (v >= -2147483648) { return 5; }
                return 9;
            },
        }
    }

    /// Computes a deterministic 64-bit FNV-1a hash of this integer.
    pub fn hash64(): u64 {
        const prime: u64 = 1099511628211;
        let h: u64 = 14695981039346656037;
        switch (_.n) {
            .PosInt => |v| {
                h = (h ^ 1) *% prime;
                h = (h ^ v) *% prime;
            },
            .NegInt => |v| {
                const bits: u64 = @bitCast(v);
                h = (h ^ 2) *% prime;
                h = (h ^ bits) *% prime;
            },
        }
        return h;
    }

    /// Formats the integer in base-10 into `buf` and returns the written slice.
    pub fn formatBuf(buf: []u8): ![]u8 {
        switch (_.n) {
            .PosInt => |v| return std.fmt.bufPrint(buf, "{d}", .{v}),
            .NegInt => |v| return std.fmt.bufPrint(buf, "{d}", .{v}),
        }
    }
}
