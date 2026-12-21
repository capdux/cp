// 64-bit two's-complement signed and unsigned Long integer implementation.
// Mirrors upstream `src/long.ts` with full bit-level, arithmetic, radix string,
// and byte-order conversion APIs.
const std = @import("std");
import { BSONError } from "./error.cp";

const DIGITS = "0123456789abcdefghijklmnopqrstuvwxyz";

/// A class representing a 64-bit two's-complement integer (signed or unsigned).
pub struct Long {
    /// The low 32 bits as a signed value.
    pub low: i32,
    /// The high 32 bits as a signed value.
    pub high: i32,
    /// Whether unsigned (`true`) or signed (`false`).
    pub unsigned: bool = false,

    pub const ZERO = Long { low: 0, high: 0, unsigned: false };
    pub const UZERO = Long { low: 0, high: 0, unsigned: true };
    pub const ONE = Long { low: 1, high: 0, unsigned: false };
    pub const UONE = Long { low: 1, high: 0, unsigned: true };
    pub const NEG_ONE = Long { low: -1, high: -1, unsigned: false };
    pub const MAX_VALUE = Long { low: -1, high: 0x7FFFFFFF, unsigned: false };
    pub const MAX_UNSIGNED_VALUE = Long { low: -1, high: -1, unsigned: true };
    pub const MIN_VALUE = Long { low: 0, high: -0x80000000, unsigned: false };

    /// Construct a `Long` from low and high 32-bit signed integers.
    pub static fn fromBits(low_bits: i32, high_bits: i32, unsigned: bool): Long {
        return Long { low: low_bits, high: high_bits, unsigned: unsigned };
    }

    /// Construct a `Long` from a 32-bit signed integer.
    pub static fn fromInt(val: i32, unsigned: bool): Long {
        if (unsigned) {
            return Long { low: val, high: 0, unsigned: true };
        }
        return Long { low: val, high: if (val < 0) -1 else 0, unsigned: false };
    }

    /// Construct a `Long` from a 64-bit signed integer (`i64`).
    pub static fn fromBigInt(val: i64, unsigned: bool): Long {
        const u: u64 = @bitCast(val);
        return Long {
            low: @bitCast(@as(u32, @truncate(u))),
            high: @bitCast(@as(u32, @truncate(u >> 32))),
            unsigned: unsigned,
        };
    }

    /// Construct a `Long` from a 64-bit unsigned integer (`u64`).
    pub static fn fromUnsignedBigInt(val: u64): Long {
        return Long {
            low: @bitCast(@as(u32, @truncate(val))),
            high: @bitCast(@as(u32, @truncate(val >> 32))),
            unsigned: true,
        };
    }

    /// Construct a `Long` from an IEEE-754 `f64` number.
    pub static fn fromNumber(val: f64, unsigned: bool): Long {
        if (std.math.isNan(val)) return if (unsigned) Long.UZERO else Long.ZERO;
        if (unsigned) {
            if (val < 0.0) return Long.UZERO;
            if (val >= 18446744073709551616.0) return Long.MAX_UNSIGNED_VALUE;
            const u: u64 = @intFromFloat(val);
            return Long.fromUnsignedBigInt(u);
        } else {
            if (val <= -9223372036854775808.0) return Long.MIN_VALUE;
            if (val >= 9223372036854775807.0) return Long.MAX_VALUE;
            const i: i64 = @intFromFloat(val);
            return Long.fromBigInt(i, false);
        }
    }

    /// Parse a `Long` from a string in the given radix (2..36, default 10).
    pub static fn fromString(str: []const u8, unsigned: bool, radix: u8): !Long {
        if (str.len == 0) return BSONError.InvalidLong;
        if (radix < 2 or radix > 36) return BSONError.InvalidLong;

        let s = str;
        let negative = false;
        if (s[0] == '-') {
            if (unsigned) return BSONError.InvalidLong;
            negative = true;
            s = s[1..];
        } else if (s[0] == '+') {
            s = s[1..];
        }
        if (s.len == 0) return BSONError.InvalidLong;

        let acc: u128 = 0;
        const r: u128 = @as(u128, radix);
        for (c of s) {
            let d: u8 = 255;
            if (c >= '0' and c <= '9') d = c - '0'
            else if (c >= 'a' and c <= 'z') d = c - 'a' + 10
            else if (c >= 'A' and c <= 'Z') d = c - 'A' + 10;
            if (d >= radix) return BSONError.InvalidLong;
            acc = acc * r + @as(u128, d);
            if (acc > 0xFFFFFFFFFFFFFFFF) {
                if (!negative or acc > 0x8000000000000000) return BSONError.InvalidLong;
            }
        }
        if (unsigned) {
            return Long.fromUnsignedBigInt(@as(u64, @truncate(acc)));
        }
        if (negative) {
            if (acc == 0x8000000000000000) return Long.MIN_VALUE;
            if (acc > 0x7FFFFFFFFFFFFFFF) return BSONError.InvalidLong;
            const neg_i: i64 = -@as(i64, @intCast(acc));
            return Long.fromBigInt(neg_i, false);
        }
        if (acc > 0x7FFFFFFFFFFFFFFF) return BSONError.InvalidLong;
        return Long.fromBigInt(@as(i64, @intCast(acc)), false);
    }

    /// Construct a `Long` from 8 little-endian bytes.
    pub static fn fromBytesLE(bytes: []const u8, unsigned: bool): !Long {
        if (bytes.len < 8) return BSONError.BufferTooShort;
        const lo = std.mem.readInt(i32, bytes[0..4], .little);
        const hi = std.mem.readInt(i32, bytes[4..8], .little);
        return Long { low: lo, high: hi, unsigned: unsigned };
    }

    /// Construct a `Long` from 8 big-endian bytes.
    pub static fn fromBytesBE(bytes: []const u8, unsigned: bool): !Long {
        if (bytes.len < 8) return BSONError.BufferTooShort;
        const hi = std.mem.readInt(i32, bytes[0..4], .big);
        const lo = std.mem.readInt(i32, bytes[4..8], .big);
        return Long { low: lo, high: hi, unsigned: unsigned };
    }

    /// Construct a `Long` from 8 bytes (little-endian if `le == true`, else big-endian).
    pub static fn fromBytes(bytes: []const u8, unsigned: bool, le: bool): !Long {
        return if (le) try Long.fromBytesLE(bytes, unsigned) else try Long.fromBytesBE(bytes, unsigned);
    }

    // ========================================================================
    // Conversions
    // ========================================================================

    pub fn toU64(): u64 {
        const lo: u64 = @as(u32, @bitCast(_.low));
        const hi: u64 = @as(u32, @bitCast(_.high));
        return (hi << 32) | lo;
    }

    pub fn toI64(): i64 {
        return @bitCast(_.toU64());
    }

    pub fn toInt(): i32 {
        return _.low;
    }

    pub fn toNumber(): f64 {
        if (_.unsigned) {
            return @floatFromInt(_.toU64());
        }
        return @floatFromInt(_.toI64());
    }

    pub fn getLowBits(): i32 { return _.low; }
    pub fn getHighBits(): i32 { return _.high; }
    pub fn getLowBitsUnsigned(): u32 { return @bitCast(_.low); }
    pub fn getHighBitsUnsigned(): u32 { return @bitCast(_.high); }

    pub fn toSigned(): Long {
        return Long { low: _.low, high: _.high, unsigned: false };
    }

    pub fn toUnsigned(): Long {
        return Long { low: _.low, high: _.high, unsigned: true };
    }

    pub fn toBytesLE(): [8]u8 {
        let out: [8]u8 = undefined;
        std.mem.writeInt(i32, out[0..4], _.low, .little);
        std.mem.writeInt(i32, out[4..8], _.high, .little);
        return out;
    }

    pub fn toBytesBE(): [8]u8 {
        let out: [8]u8 = undefined;
        std.mem.writeInt(i32, out[0..4], _.high, .big);
        std.mem.writeInt(i32, out[4..8], _.low, .big);
        return out;
    }

    pub fn toBytes(le: bool): [8]u8 {
        return if (le) _.toBytesLE() else _.toBytesBE();
    }

    /// Convert this `Long` to a string in the given radix (2..36).
    pub fn toString(alloc: std.mem.Allocator, radix: u8): ![]u8 {
        if (radix < 2 or radix > 36) return BSONError.InvalidLong;
        if (_.isZero()) return try unsafe { alloc.dupe(u8, "0") };

        let buf: [72]u8 = undefined;
        let pos: usize = buf.len;
        let negative = false;
        let mag: u64 = 0;

        if (_.unsigned) {
            mag = _.toU64();
        } else {
            const iv = _.toI64();
            if (iv < 0) {
                negative = true;
                mag = @as(u64, @intCast(-@as(i128, iv)));
            } else {
                mag = @intCast(iv);
            }
        }

        const r: u64 = @as(u64, radix);
        while (mag > 0) {
            pos -= 1;
            buf[pos] = DIGITS[@as(usize, @intCast(mag % r))];
            mag /= r;
        }
        if (negative) {
            pos -= 1;
            buf[pos] = '-';
        }
        return try unsafe { alloc.dupe(u8, buf[pos..]) };
    }

    // ========================================================================
    // Predicates & Comparisons
    // ========================================================================

    pub fn isZero(): bool { return _.low == 0 and _.high == 0; }
    pub fn isNegative(): bool { return !_.unsigned and _.high < 0; }
    pub fn isPositive(): bool { return _.unsigned or _.high >= 0; }
    pub fn isOdd(): bool { return (_.low & 1) == 1; }
    pub fn isEven(): bool { return (_.low & 1) == 0; }

    pub fn equals(other: Long): bool {
        if (_.unsigned != other.unsigned and (_.high < 0 or other.high < 0)) return false;
        return _.low == other.low and _.high == other.high;
    }

    pub fn notEquals(other: Long): bool {
        return !_.equals(other);
    }

    pub fn compare(other: Long): i8 {
        if (_.equals(other)) return 0;
        if (_.unsigned) {
            const a = _.toU64();
            const b = other.toU64();
            return if (a < b) -1 else 1;
        }
        const a = _.toI64();
        const b = other.toI64();
        return if (a < b) -1 else 1;
    }

    pub fn lessThan(other: Long): bool { return _.compare(other) < 0; }
    pub fn lessThanOrEqual(other: Long): bool { return _.compare(other) <= 0; }
    pub fn greaterThan(other: Long): bool { return _.compare(other) > 0; }
    pub fn greaterThanOrEqual(other: Long): bool { return _.compare(other) >= 0; }

    // ========================================================================
    // Arithmetic & Bitwise Operations
    // ========================================================================

    pub fn negate(): Long {
        const neg: u64 = @as(u64, 0) -% _.toU64();
        return Long {
            low: @bitCast(@as(u32, @truncate(neg))),
            high: @bitCast(@as(u32, @truncate(neg >> 32))),
            unsigned: _.unsigned,
        };
    }

    pub fn add(other: Long): Long {
        const res = _.toU64() +% other.toU64();
        return Long {
            low: @bitCast(@as(u32, @truncate(res))),
            high: @bitCast(@as(u32, @truncate(res >> 32))),
            unsigned: _.unsigned,
        };
    }

    pub fn subtract(other: Long): Long {
        const res = _.toU64() -% other.toU64();
        return Long {
            low: @bitCast(@as(u32, @truncate(res))),
            high: @bitCast(@as(u32, @truncate(res >> 32))),
            unsigned: _.unsigned,
        };
    }

    pub fn multiply(other: Long): Long {
        const res = _.toU64() *% other.toU64();
        return Long {
            low: @bitCast(@as(u32, @truncate(res))),
            high: @bitCast(@as(u32, @truncate(res >> 32))),
            unsigned: _.unsigned,
        };
    }

    pub fn divide(other: Long): !Long {
        if (other.isZero()) return BSONError.DivisionByZero;
        if (_.unsigned) {
            const q = _.toU64() / other.toU64();
            return Long.fromUnsignedBigInt(q);
        }
        const a = _.toI64();
        const b = other.toI64();
        if (a == std.math.minInt(i64) and b == -1) return Long.MIN_VALUE;
        return Long.fromBigInt(@divTrunc(a, b), false);
    }

    pub fn modulo(other: Long): !Long {
        if (other.isZero()) return BSONError.DivisionByZero;
        if (_.unsigned) {
            const r = _.toU64() % other.toU64();
            return Long.fromUnsignedBigInt(r);
        }
        const a = _.toI64();
        const b = other.toI64();
        if (a == std.math.minInt(i64) and b == -1) return Long.ZERO;
        return Long.fromBigInt(@rem(a, b), false);
    }

    pub fn bitNot(): Long {
        return Long { low: ~_.low, high: ~_.high, unsigned: _.unsigned };
    }

    pub fn bitAnd(other: Long): Long {
        return Long { low: _.low & other.low, high: _.high & other.high, unsigned: _.unsigned };
    }

    pub fn bitOr(other: Long): Long {
        return Long { low: _.low | other.low, high: _.high | other.high, unsigned: _.unsigned };
    }

    pub fn bitXor(other: Long): Long {
        return Long { low: _.low ^ other.low, high: _.high ^ other.high, unsigned: _.unsigned };
    }

    pub fn shiftLeft(num_bits: u32): Long {
        const s: u6 = @intCast(num_bits & 63);
        const res = _.toU64() << s;
        return Long {
            low: @bitCast(@as(u32, @truncate(res))),
            high: @bitCast(@as(u32, @truncate(res >> 32))),
            unsigned: _.unsigned,
        };
    }

    pub fn shiftRight(num_bits: u32): Long {
        const s: u6 = @intCast(num_bits & 63);
        if (_.unsigned) {
            const res = _.toU64() >> s;
            return Long.fromUnsignedBigInt(res);
        }
        const res = _.toI64() >> s;
        return Long.fromBigInt(res, false);
    }

    pub fn shiftRightUnsigned(num_bits: u32): Long {
        const s: u6 = @intCast(num_bits & 63);
        const res = _.toU64() >> s;
        return Long {
            low: @bitCast(@as(u32, @truncate(res))),
            high: @bitCast(@as(u32, @truncate(res >> 32))),
            unsigned: _.unsigned,
        };
    }

    pub fn rotateLeft(num_bits: u32): Long {
        const s: u6 = @intCast(num_bits & 63);
        const res = std.math.rotl(u64, _.toU64(), s);
        return Long {
            low: @bitCast(@as(u32, @truncate(res))),
            high: @bitCast(@as(u32, @truncate(res >> 32))),
            unsigned: _.unsigned,
        };
    }

    pub fn rotateRight(num_bits: u32): Long {
        const s: u6 = @intCast(num_bits & 63);
        const res = std.math.rotr(u64, _.toU64(), s);
        return Long {
            low: @bitCast(@as(u32, @truncate(res))),
            high: @bitCast(@as(u32, @truncate(res >> 32))),
            unsigned: _.unsigned,
        };
    }

    pub fn countLeadingZeros(): u32 {
        return @clz(_.toU64());
    }

    /// Format as Canonical Extended JSON `{"$numberLong":"<decimal>"}`.
    pub fn toExtendedJSON(alloc: std.mem.Allocator): ![]u8 {
        const dec_str = try _.toString(alloc, 10);
        defer { unsafe { alloc.free(dec_str); } }
        return try std.fmt.allocPrint(alloc, "{{\"$numberLong\":\"{s}\"}}", .{ dec_str });
    }
}
