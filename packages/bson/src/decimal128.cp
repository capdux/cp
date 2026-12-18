// IEEE 754-2008 128-bit Binary Integer Decimal (BID) Decimal128 implementation.
// Mirrors upstream `src/decimal128.ts` with exact 34-digit significand parsing,
// exponent range [-6176, +6111], NaN/Infinity/-0 support, and canonical BID string formatting.
const std = @import("std");
import { BSONError } from "./error.cp";

const EXPONENT_MAX: i32 = 6111;
const EXPONENT_MIN: i32 = -6176;
const EXPONENT_BIAS: i32 = 6176;
const MAX_DIGITS: usize = 34;

const SIGN_BIT_MASK: u64 = 0x8000000000000000;
const COMBINATION_INFINITY: u64 = 0x7800000000000000;
const COMBINATION_NAN: u64 = 0x7C00000000000000;
const MAX_SIGNIFICAND: u128 = 9999999999999999999999999999999999; // 10^34 - 1

/// IEEE 754-2008 Decimal128 stored in 16 little-endian bytes (BID encoding).
pub struct Decimal128 {
    pub bytes: [16]u8,

    pub static fn fromBytes(raw: []const u8): !Decimal128 {
        if (raw.len != 16) return BSONError.InvalidDecimal128;
        let out: [16]u8 = undefined;
        @memcpy(&out, raw);
        return Decimal128 { bytes: out };
    }

    pub fn toBytes(): [16]u8 {
        return _.bytes;
    }

    fn readLowHigh(): struct { lo: u64, hi: u64 } {
        return .{
            .lo = std.mem.readInt(u64, _.bytes[0..8], .little),
            .hi = std.mem.readInt(u64, _.bytes[8..16], .little),
        };
    }

    static fn fromLowHigh(lo: u64, hi: u64): Decimal128 {
        let out: [16]u8 = undefined;
        std.mem.writeInt(u64, out[0..8], lo, .little);
        std.mem.writeInt(u64, out[8..16], hi, .little);
        return Decimal128 { bytes: out };
    }

    pub static fn nan(): Decimal128 {
        return Decimal128.fromLowHigh(0, COMBINATION_NAN);
    }

    pub static fn infinity(negative: bool): Decimal128 {
        const hi = COMBINATION_INFINITY | (if (negative) SIGN_BIT_MASK else 0);
        return Decimal128.fromLowHigh(0, hi);
    }

    pub fn isNegative(): bool {
        const lh = _.readLowHigh();
        return (lh.hi & SIGN_BIT_MASK) != 0;
    }

    pub fn isNaN(): bool {
        const lh = _.readLowHigh();
        const comb = (lh.hi >> 58) & 0x1F;
        return comb == 0x1F;
    }

    pub fn isInfinity(): bool {
        const lh = _.readLowHigh();
        const comb = (lh.hi >> 58) & 0x1F;
        return comb == 0x1E;
    }

    pub fn equals(other: Decimal128): bool {
        const a = _.bytes;
        const b = other.bytes;
        return std.mem.eql(u8, &a, &b);
    }

    /// Encode sign, biased exponent, and 128-bit significand into IEEE 754 BID layout.
    static fn encodeBid(negative: bool, exponent: i32, significand: u128): !Decimal128 {
        if (exponent < EXPONENT_MIN or exponent > EXPONENT_MAX) return BSONError.InvalidDecimal128;
        if (significand > MAX_SIGNIFICAND) return BSONError.InvalidDecimal128;

        const biased: u64 = @intCast(exponent + EXPONENT_BIAS);
        const lo: u64 = @truncate(significand);
        const sig_hi: u64 = @truncate(significand >> 64);

        let hi: u64 = 0;
        // Normal form (significand fits in 113 bits, which all <= 10^34 - 1 do since 10^34 < 2^113)
        hi = (biased << 49) | (sig_hi & 0x0001FFFFFFFFFFFF);
        if (negative) hi |= SIGN_BIT_MASK;
        return Decimal128.fromLowHigh(lo, hi);
    }

    /// Parse a decimal string into a `Decimal128` (strict, no silent rounding).
    pub static fn fromString(input: []const u8): !Decimal128 {
        return try Decimal128.parseStringInternal(input, false);
    }

    /// Parse a decimal string into a `Decimal128` with half-to-even rounding when > 34 digits.
    pub static fn fromStringWithRounding(input: []const u8): !Decimal128 {
        return try Decimal128.parseStringInternal(input, true);
    }

    static fn parseStringInternal(input: []const u8, allow_rounding: bool): !Decimal128 {
        if (input.len == 0) return BSONError.InvalidDecimal128;
        let idx: usize = 0;
        let negative = false;
        if (input[idx] == '+') {
            idx += 1;
        } else if (input[idx] == '-') {
            negative = true;
            idx += 1;
        }
        if (idx >= input.len) return BSONError.InvalidDecimal128;
        const rest = input[idx..];

        // Special values: NaN, Infinity, Inf
        if (std.ascii.eqlIgnoreCase(rest, "nan") or std.ascii.eqlIgnoreCase(rest, "snan")) {
            let d = Decimal128.nan();
            if (negative) {
                const lh = d.readLowHigh();
                return Decimal128.fromLowHigh(lh.lo, lh.hi | SIGN_BIT_MASK);
            }
            return d;
        }
        if (std.ascii.eqlIgnoreCase(rest, "infinity") or std.ascii.eqlIgnoreCase(rest, "inf")) {
            return Decimal128.infinity(negative);
        }

        // Parse digits, decimal point, and optional exponent
        let digits: [256]u8 = undefined;
        let digit_count: usize = 0;
        let saw_digit = false;
        let saw_dot = false;
        let frac_digits: i32 = 0;
        let exp_part: i32 = 0;
        let i: usize = 0;

        while (i < rest.len) {
            const c = rest[i];
            if (c >= '0' and c <= '9') {
                saw_digit = true;
                if (digit_count > 0 or c != '0') {
                    if (digit_count < digits.len) {
                        digits[digit_count] = c - '0';
                        digit_count += 1;
                    } else if (!allow_rounding) {
                        return BSONError.InvalidDecimal128;
                    }
                }
                if (saw_dot) frac_digits += 1;
                i += 1;
            } else if (c == '.' and !saw_dot) {
                saw_dot = true;
                i += 1;
            } else if (c == 'e' or c == 'E') {
                i += 1;
                if (i >= rest.len) return BSONError.InvalidDecimal128;
                let exp_neg = false;
                if (rest[i] == '-') { exp_neg = true; i += 1; }
                else if (rest[i] == '+') { i += 1; }
                if (i >= rest.len) return BSONError.InvalidDecimal128;
                let exp_val: i64 = 0;
                let exp_digits: usize = 0;
                while (i < rest.len and rest[i] >= '0' and rest[i] <= '9') {
                    if (exp_val < 1_000_000) {
                        exp_val = exp_val * 10 + @as(i64, rest[i] - '0');
                    }
                    exp_digits += 1;
                    i += 1;
                }
                if (exp_digits == 0 or i != rest.len) return BSONError.InvalidDecimal128;
                exp_part = @intCast(if (exp_neg) -exp_val else exp_val);
                break;
            } else {
                return BSONError.InvalidDecimal128;
            }
        }
        if (!saw_digit) return BSONError.InvalidDecimal128;

        let exponent: i32 = exp_part - frac_digits;

        // Zero significand
        if (digit_count == 0) {
            const clamped_exp = @max(EXPONENT_MIN, @min(EXPONENT_MAX, exponent));
            return try Decimal128.encodeBid(negative, clamped_exp, 0);
        }

        // Trim trailing zeros if digit_count > MAX_DIGITS or exponent > EXPONENT_MAX
        while (digit_count > MAX_DIGITS and digits[digit_count - 1] == 0) {
            digit_count -= 1;
            exponent += 1;
        }

        // Handle rounding if still > MAX_DIGITS
        if (digit_count > MAX_DIGITS) {
            if (!allow_rounding) return BSONError.InvalidDecimal128;
            const extra = digit_count - MAX_DIGITS;
            const round_digit = digits[MAX_DIGITS];
            let has_tail = false;
            for (k of (MAX_DIGITS + 1)..digit_count) {
                if (digits[k] != 0) { has_tail = true; break; }
            }
            digit_count = MAX_DIGITS;
            exponent += @as(i32, @intCast(extra));
            const round_up = (round_digit > 5) or (round_digit == 5 and (has_tail or (digits[MAX_DIGITS - 1] % 2 == 1)));
            if (round_up) {
                let carry: u8 = 1;
                let k = digit_count;
                while (k > 0 and carry > 0) {
                    k -= 1;
                    const sum = digits[k] + carry;
                    digits[k] = sum % 10;
                    carry = sum / 10;
                }
                if (carry > 0) {
                    // 999...9 -> 1000...0
                    digits[0] = 1;
                    for (m of 1..MAX_DIGITS) digits[m] = 0;
                    exponent += 1;
                }
            }
        }

        // Adjust exponent into [EXPONENT_MIN, EXPONENT_MAX] if possible
        while (exponent > EXPONENT_MAX and digit_count < MAX_DIGITS) {
            digits[digit_count] = 0;
            digit_count += 1;
            exponent -= 1;
        }
        if (exponent > EXPONENT_MAX) return BSONError.InvalidDecimal128;

        while (exponent < EXPONENT_MIN) {
            if (digit_count > 0 and digits[digit_count - 1] == 0) {
                digit_count -= 1;
                exponent += 1;
            } else if (allow_rounding) {
                if (digit_count == 0) { exponent = EXPONENT_MIN; break; }
                digit_count -= 1;
                exponent += 1;
            } else {
                return BSONError.InvalidDecimal128;
            }
        }

        let significand: u128 = 0;
        for (k of 0..digit_count) {
            significand = significand * 10 + @as(u128, digits[k]);
        }
        return try Decimal128.encodeBid(negative, exponent, significand);
    }

    /// Format this `Decimal128` into its canonical MongoDB BSON string representation.
    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        const lh = _.readLowHigh();
        const negative = (lh.hi & SIGN_BIT_MASK) != 0;
        const comb = (lh.hi >> 58) & 0x1F;

        if (comb == 0x1F) return try alloc.dupe(u8, "NaN");
        if (comb == 0x1E) return try alloc.dupe(u8, if (negative) "-Infinity" else "Infinity");

        let biased_exp: i32 = 0;
        let significand: u128 = 0;
        if ((comb & 0x18) == 0x18) {
            // Non-canonical significand (> 2^113) -> treated as 0 per IEEE 754 BID
            biased_exp = @intCast((lh.hi >> 47) & 0x3FFF);
            significand = 0;
        } else {
            biased_exp = @intCast((lh.hi >> 49) & 0x3FFF);
            const sig_hi: u128 = @as(u128, lh.hi & 0x0001FFFFFFFFFFFF);
            significand = (sig_hi << 64) | @as(u128, lh.lo);
            if (significand > MAX_SIGNIFICAND) significand = 0;
        }
        const exponent: i32 = biased_exp - EXPONENT_BIAS;

        // Convert significand to decimal digits
        let dig_buf: [40]u8 = undefined;
        let dig_start: usize = dig_buf.len;
        if (significand == 0) {
            dig_start -= 1;
            dig_buf[dig_start] = '0';
        } else {
            let v = significand;
            while (v > 0) {
                dig_start -= 1;
                dig_buf[dig_start] = @as(u8, @intCast(v % 10)) + '0';
                v /= 10;
            }
        }
        const digs = dig_buf[dig_start..];
        const adj_exp: i32 = exponent + @as(i32, @intCast(digs.len)) - 1;

        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        if (negative) try out.append(alloc, '-');

        if (exponent <= 0 and adj_exp >= -6) {
            if (exponent == 0) {
                try out.appendSlice(alloc, digs);
            } else {
                const shift: usize = @intCast(-exponent);
                if (shift < digs.len) {
                    const split = digs.len - shift;
                    try out.appendSlice(alloc, digs[0..split]);
                    try out.append(alloc, '.');
                    try out.appendSlice(alloc, digs[split..]);
                } else {
                    try out.appendSlice(alloc, "0.");
                    const zeros = shift - digs.len;
                    for (z of 0..zeros) { * = z; try out.append(alloc, '0'); }
                    try out.appendSlice(alloc, digs);
                }
            }
        } else {
            // Scientific notation
            try out.append(alloc, digs[0]);
            if (digs.len > 1) {
                try out.append(alloc, '.');
                try out.appendSlice(alloc, digs[1..]);
            }
            try out.append(alloc, 'E');
            if (adj_exp >= 0) try out.append(alloc, '+');
            const exp_s = try std.fmt.allocPrint(alloc, "{d}", .{ adj_exp });
            defer alloc.free(exp_s);
            try out.appendSlice(alloc, exp_s);
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Format as Extended JSON `{"$numberDecimal":"<str>"}`.
    pub fn toExtendedJSON(alloc: std.mem.Allocator): ![]u8 {
        const s = try _.toString(alloc);
        defer alloc.free(s);
        return try std.fmt.allocPrint(alloc, "{{\"$numberDecimal\":\"{s}\"}}", .{ s });
    }
}
