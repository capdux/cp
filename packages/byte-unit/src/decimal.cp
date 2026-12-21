// Copyright Magic Len / byte-unit authors
// SPDX-License-Identifier: MIT
// Exact unsigned 128-bit fixed-point Decimal for crates.io/byte-unit@5.2.6

const std = @import("std");
import { isDigit } from "cap:ascii";

pub const MAX_DECIMAL_SCALE: u8 = 28;
pub const MAX_DECIMAL_MANTISSA: u128 = 79_228_162_514_264_337_593_543_950_335; // 2^96 - 1 (matches rust_decimal)

/// Returns `10^exp` as `u128`, or `null` if `exp > 38`.
pub fn pow10U128(exp: u8): u128? {
    if (exp > 38) return null;
    let res: u128 = 1;
    let i: u8 = 0;
    while (i < exp) : (i += 1) {
        res *= 10;
    }
    return res;
}

/// Exact non-negative base-10 fixed-point decimal (`mantissa / 10^scale`, `scale <= 28`).
///
/// Mirrors the subset of `rust_decimal::Decimal` used by `byte-unit` for exact
/// parsing, unit conversion, and recoverable unit formatting.
pub struct Decimal {
    pub mantissa: u128,
    pub scale: u8,

    pub const ZERO: Decimal = Decimal { mantissa: 0, scale: 0 };
    pub const ONE: Decimal = Decimal { mantissa: 1, scale: 0 };
    pub const EIGHT: Decimal = Decimal { mantissa: 8, scale: 0 };
    pub const TEN: Decimal = Decimal { mantissa: 10, scale: 0 };

    pub static fn init(mantissa: u128, scale: u8): Decimal? {
        if (scale > MAX_DECIMAL_SCALE) return null;
        return Decimal { mantissa: mantissa, scale: scale };
    }

    pub static fn fromU128(v: u128): Decimal {
        return Decimal { mantissa: v, scale: 0 };
    }

    pub static fn fromU64(v: u64): Decimal {
        return Decimal { mantissa: v as u128, scale: 0 };
    }

    pub static fn fromU8(v: u8): Decimal {
        return Decimal { mantissa: v as u128, scale: 0 };
    }

    /// Converts a finite non-negative `f64` to a `Decimal` (up to 15 significant digits).
    pub static fn fromF64(v: f64): Decimal? {
        if (std.math.isNan(v) || std.math.isInf(v) || v < 0.0) return null;
        if (v == 0.0) return Decimal.ZERO;
        let buf: [64]u8 = undefined;
        const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return null;
        return Decimal.parseStr(s);
    }

    /// Parses a non-negative decimal string like `"123"`, `"50.84"`, `"0.001"`.
    pub static fn parseStr(s: []const u8): Decimal? {
        if (s.len == 0) return null;
        let mantissa: u128 = 0;
        let scale: u8 = 0;
        let seen_dot = false;
        let seen_digit = false;

        for (i of 0..s.len) {
            const c = s[i];
            if (isDigit(c)) {
                seen_digit = true;
                if (seen_dot) {
                    if (scale >= MAX_DECIMAL_SCALE) return null;
                    scale += 1;
                }
                const mul = @mulWithOverflow(mantissa, 10 as u128);
                if (mul[1] != 0) return null;
                const add = @addWithOverflow(mul[0], (c - '0') as u128);
                if (add[1] != 0) return null;
                mantissa = add[0];
            } else if (c == '.' && !seen_dot) {
                seen_dot = true;
            } else {
                return null;
            }
        }
        if (!seen_digit) return null;
        return Decimal { mantissa: mantissa, scale: scale };
    }

    pub fn isZero(): bool {
        return _.mantissa == 0;
    }

    /// Strips trailing fractional zeros (e.g. `12.500` -> `12.5`, `10.0` -> `10`).
    pub fn normalize(): Decimal {
        if (_.mantissa == 0) return Decimal.ZERO;
        let m = _.mantissa;
        let sc = _.scale;
        while (sc > 0 && (m % 10) == 0) {
            m /= 10;
            sc -= 1;
        }
        return Decimal { mantissa: m, scale: sc };
    }

    /// Returns the integer part (truncating any fractional digits).
    pub fn trunc(): Decimal {
        if (_.scale == 0) return _;
        const div = pow10U128(_.scale) ?? return Decimal.ZERO;
        return Decimal { mantissa: _.mantissa / div, scale: 0 };
    }

    /// Returns the fractional part (`0 <= result < 1`).
    pub fn fract(): Decimal {
        if (_.scale == 0) return Decimal.ZERO;
        const div = pow10U128(_.scale) ?? return Decimal.ZERO;
        return Decimal { mantissa: _.mantissa % div, scale: _.scale };
    }

    /// Returns the integer part as `u128` (truncated).
    pub fn toU128Trunc(): u128 {
        if (_.scale == 0) return _.mantissa;
        const div = pow10U128(_.scale) ?? return 0;
        return _.mantissa / div;
    }

    /// Returns the ceiling as `u128` (`ceil(self)`), or `null` on overflow.
    pub fn toU128Ceil(): u128? {
        if (_.scale == 0) return _.mantissa;
        const div = pow10U128(_.scale) ?? return null;
        const q = _.mantissa / div;
        const r = _.mantissa % div;
        if (r == 0) return q;
        const res = @addWithOverflow(q, 1 as u128);
        if (res[1] != 0) return null;
        return res[0];
    }

    /// Converts to `f64`.
    pub fn toF64(): f64 {
        const m_f: f64 = _.mantissa as f64;
        if (_.scale == 0) return m_f;
        const div = pow10U128(_.scale) ?? return 0.0;
        return m_f / (div as f64);
    }

    /// Rounds to the nearest integer (half-away-from-zero).
    pub fn round(): Decimal {
        return _.roundDp(0);
    }

    /// Rounds to `dp` decimal places (half-away-from-zero).
    pub fn roundDp(dp: u8): Decimal {
        if (dp >= _.scale) return _;
        const diff = _.scale - dp;
        const div = pow10U128(diff) ?? return Decimal.ZERO;
        const q = _.mantissa / div;
        const r = _.mantissa % div;
        const half = div / 2;
        const rounded = if (r >= half) q + 1 else q;
        return Decimal { mantissa: rounded, scale: dp };
    }

    /// Ceiling to integer `Decimal`.
    pub fn ceil(): Decimal? {
        const c = _.toU128Ceil() ?? return null;
        return Decimal.fromU128(c);
    }

    /// Aligns two decimals to a common scale, returning `(m1, m2, common_scale)` or `null` on overflow.
    fn alignScale(other: Decimal): struct { a: u128, b: u128, scale: u8 }? {
        if (_.scale == other.scale) {
            return .{ .a = _.mantissa, .b = other.mantissa, .scale = _.scale };
        }
        if (_.scale < other.scale) {
            const factor = pow10U128(other.scale - _.scale) ?? return null;
            const mul = @mulWithOverflow(_.mantissa, factor);
            if (mul[1] != 0) return null;
            return .{ .a = mul[0], .b = other.mantissa, .scale = other.scale };
        } else {
            const factor = pow10U128(_.scale - other.scale) ?? return null;
            const mul = @mulWithOverflow(other.mantissa, factor);
            if (mul[1] != 0) return null;
            return .{ .a = _.mantissa, .b = mul[0], .scale = _.scale };
        }
    }

    /// Checked addition.
    pub fn checkedAdd(other: Decimal): Decimal? {
        const al = _.alignScale(other) ?? return null;
        const sum = @addWithOverflow(al.a, al.b);
        if (sum[1] != 0) return null;
        return Decimal { mantissa: sum[0], scale: al.scale };
    }

    /// Checked subtraction (`self - other`, returns `null` if `self < other`).
    pub fn checkedSub(other: Decimal): Decimal? {
        const al = _.alignScale(other) ?? return null;
        if (al.a < al.b) return null;
        return Decimal { mantissa: al.a - al.b, scale: al.scale };
    }

    /// Checked multiplication. Automatically normalizes if combined scale exceeds `MAX_DECIMAL_SCALE`.
    pub fn checkedMul(other: Decimal): Decimal? {
        const a = _.normalize();
        const b = other.normalize();
        if (a.mantissa == 0 || b.mantissa == 0) return Decimal.ZERO;

        let total_scale: u16 = (a.scale as u16) + (b.scale as u16);
        const prod = @mulWithOverflow(a.mantissa, b.mantissa);
        if (prod[1] != 0) {
            // Try reducing precision if scale > 0
            if (total_scale == 0) return null;
            // Fallback using f64-assisted check only when u128 overflows
            return null;
        }
        let m = prod[0];
        while (total_scale > MAX_DECIMAL_SCALE) {
            m = (m + 5) / 10;
            total_scale -= 1;
        }
        return Decimal { mantissa: m, scale: total_scale as u8 }.normalize();
    }

    /// Checked multiplication by a `u128` integer.
    pub fn checkedMulU128(rhs: u128): Decimal? {
        if (_.mantissa == 0 || rhs == 0) return Decimal.ZERO;
        const a = _.normalize();
        const prod = @mulWithOverflow(a.mantissa, rhs);
        if (prod[1] != 0) {
            // Try dividing out scale first if possible
            if (a.scale > 0) {
                const div = pow10U128(a.scale) ?? return null;
                const whole = a.mantissa / div;
                const rem = a.mantissa % div;
                const p_whole = @mulWithOverflow(whole, rhs);
                if (p_whole[1] != 0) return null;
                const p_rem_mul = @mulWithOverflow(rem, rhs);
                if (p_rem_mul[1] != 0) return null;
                const carry = p_rem_mul[0] / div;
                const new_rem = p_rem_mul[0] % div;
                const final_whole = @addWithOverflow(p_whole[0], carry);
                if (final_whole[1] != 0) return null;
                if (new_rem == 0) return Decimal { mantissa: final_whole[0], scale: 0 };
                const scaled_whole = @mulWithOverflow(final_whole[0], div);
                if (scaled_whole[1] != 0) return null;
                const combined = @addWithOverflow(scaled_whole[0], new_rem);
                if (combined[1] != 0) return null;
                return Decimal { mantissa: combined[0], scale: a.scale }.normalize();
            }
            return null;
        }
        return Decimal { mantissa: prod[0], scale: a.scale }.normalize();
    }

    /// Checked division by a non-zero `u128` with up to `max_dp` decimal places.
    pub fn checkedDivU128(rhs: u128, max_dp: u8): Decimal? {
        if (rhs == 0) return null;
        if (_.mantissa == 0) return Decimal.ZERO;

        const target_dp: u8 = if (max_dp > MAX_DECIMAL_SCALE) MAX_DECIMAL_SCALE else max_dp;
        let cur_m = _.mantissa;
        let cur_scale = _.scale;

        let q = cur_m / rhs;
        let r = cur_m % rhs;

        while (r != 0 && cur_scale < target_dp) {
            const m10 = @mulWithOverflow(q, 10 as u128);
            if (m10[1] != 0) break;
            const r10 = @mulWithOverflow(r, 10 as u128);
            if (r10[1] != 0) break;
            const digit = r10[0] / rhs;
            const next_q = @addWithOverflow(m10[0], digit);
            if (next_q[1] != 0) break;
            q = next_q[0];
            r = r10[0] % rhs;
            cur_scale += 1;
        }

        // Round half-up on remaining remainder
        if (r != 0) {
            const half = rhs / 2;
            if (r >= half && (r > half || (rhs % 2) == 0)) {
                const inc = @addWithOverflow(q, 1 as u128);
                if (inc[1] == 0) q = inc[0];
            }
        }

        return Decimal { mantissa: q, scale: cur_scale }.normalize();
    }

    /// Compares two `Decimal` values numerically (`1.5 == 1.50`).
    pub fn cmp(other: Decimal): std.math.Order {
        const a = _.normalize();
        const b = other.normalize();
        if (al := a.alignScale(b)) {
            return std.math.order(al.a, al.b);
        }
        const aw = a.toU128Trunc();
        const bw = b.toU128Trunc();
        if (aw != bw) return std.math.order(aw, bw);
        return std.math.order(a.toF64(), b.toF64());
    }

    /// Returns `true` if two `Decimal` values are numerically equal.
    pub fn eql(other: Decimal): bool {
        return _.cmp(other) == std.math.Order.eq;
    }

    /// Formats the decimal into `buf` without unnecessary trailing zeros.
    pub fn formatBuf(buf: []u8): []const u8 {
        const norm = _.normalize();
        if (norm.scale == 0) {
            return std.fmt.bufPrint(buf, "{d}", .{norm.mantissa}) catch "";
        }
        const div = pow10U128(norm.scale) ?? return "";
        const whole = norm.mantissa / div;
        const frac = norm.mantissa % div;

        let frac_buf: [32]u8 = undefined;
        let idx: usize = norm.scale as usize;
        let rem = frac;
        while (idx > 0) {
            idx -= 1;
            frac_buf[idx] = ('0' as u8) + ((rem % 10) as u8);
            rem /= 10;
        }
        return std.fmt.bufPrint(buf, "{d}.{s}", .{ whole, frac_buf[0..(norm.scale as usize)] }) catch "";
    }

    /// Allocates and returns the formatted string representation.
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        let buf: [64]u8 = undefined;
        const s = _.formatBuf(&buf);
        return try unsafe { allocator.dupe(u8, s) };
    }
}
