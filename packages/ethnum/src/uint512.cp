// 512-bit unsigned integer `U512` for exact 256x256 widening products, 512/256 division,
// `mulDiv` (`floor(a * b / denom)` and `ceil(a * b / denom)`), and multi-word arithmetic.

const std = @import("std");
import {
    Ordering,
    OverflowResult,
    DivRemResult,
} from "./error.cp";
import { U256 } from "./u256.cp";

/// A 512-bit unsigned integer represented as `(low: U256, high: U256)`.
pub struct U512 {
    low: U256,
    high: U256,

    /// Number of bits in `U512` (512).
    pub const BITS: u32 = 512;

    /// Additive identity `0`.
    pub const ZERO: U512 = U512{ .low = U256.ZERO, .high = U256.ZERO };

    /// Multiplicative identity `1`.
    pub const ONE: U512 = U512{ .low = U256.ONE, .high = U256.ZERO };

    /// Largest representable 512-bit value (`2^512 - 1`).
    pub const MAX: U512 = U512{ .low = U256.MAX, .high = U256.MAX };

    /// Construct a `U512` from a `U256` (zero-extended).
    pub static fn fromU256(v: U256): U512 {
        return U512{ .low = v, .high = U256.ZERO };
    }

    /// Construct a `U512` from explicit `(high, low)` 256-bit halves.
    pub static fn fromHalves(high: U256, low: U256): U512 {
        return U512{ .low = low, .high = high };
    }

    /// Construct a `U512` as the exact 512-bit product `a * b` of two `U256` values.
    pub static fn mulU256(a: U256, b: U256): U512 {
        const wide = a.wideningMul(b);
        return U512{ .low = wide.low, .high = wide.high };
    }

    /// Returns `true` if `self == 0`.
    pub fn isZero(): bool {
        return _.low.isZero() && _.high.isZero();
    }

    /// Returns `true` if `self` fits in `U256` (`high == 0`).
    pub fn fitsInU256(): bool {
        return _.high.isZero();
    }

    /// Fallibly narrow to `U256`, returning `null` if `high != 0`.
    pub fn tryIntoU256(): U256? {
        if (!_.high.isZero()) {
            return null;
        }
        return _.low;
    }

    /// Truncate to the low 256 bits.
    pub fn asU256(): U256 {
        return _.low;
    }

    /// Equality comparison.
    pub fn eql(other: U512): bool {
        return _.low.eql(other.low) && _.high.eql(other.high);
    }

    /// Total ordering comparison.
    pub fn cmp(other: U512): Ordering {
        const hi_cmp = _.high.cmp(other.high);
        if (!hi_cmp.isEq()) {
            return hi_cmp;
        }
        return _.low.cmp(other.low);
    }

    pub fn lt(other: U512): bool {
        return _.cmp(other).isLt();
    }

    pub fn le(other: U512): bool {
        return !_.cmp(other).isGt();
    }

    pub fn gt(other: U512): bool {
        return _.cmp(other).isGt();
    }

    pub fn ge(other: U512): bool {
        return !_.cmp(other).isLt();
    }

    /// Bitwise AND.
    pub fn bitAnd(rhs: U512): U512 {
        return U512{ .low = _.low.bitAnd(rhs.low), .high = _.high.bitAnd(rhs.high) };
    }

    /// Bitwise OR.
    pub fn bitOr(rhs: U512): U512 {
        return U512{ .low = _.low.bitOr(rhs.low), .high = _.high.bitOr(rhs.high) };
    }

    /// Bitwise XOR.
    pub fn bitXor(rhs: U512): U512 {
        return U512{ .low = _.low.bitXor(rhs.low), .high = _.high.bitXor(rhs.high) };
    }

    /// Bitwise NOT.
    pub fn bitNot(): U512 {
        return U512{ .low = _.low.bitNot(), .high = _.high.bitNot() };
    }

    /// Count leading zeros (`0..=512`).
    pub fn leadingZeros(): u32 {
        if (!_.high.isZero()) {
            return _.high.leadingZeros();
        }
        return 256 + _.low.leadingZeros();
    }

    /// Count trailing zeros (`0..=512`).
    pub fn trailingZeros(): u32 {
        if (!_.low.isZero()) {
            return _.low.trailingZeros();
        }
        return 256 + _.high.trailingZeros();
    }

    /// Count set bits (`0..=512`).
    pub fn countOnes(): u32 {
        return _.low.countOnes() + _.high.countOnes();
    }

    /// Bit-length (`512 - leadingZeros()`).
    pub fn bitLength(): u32 {
        return 512 - _.leadingZeros();
    }

    /// Overflowing 512-bit addition.
    pub fn overflowingAdd(rhs: U512): OverflowResult(U512) {
        const lo = _.low.overflowingAdd(rhs.low);
        const hi = _.high.carryingAdd(rhs.high, lo.overflow);
        return OverflowResult(U512){
            .value = U512{ .low = lo.value, .high = hi.value },
            .overflow = hi.carry,
        };
    }

    /// Wrapping 512-bit addition.
    pub fn wrappingAdd(rhs: U512): U512 {
        return _.overflowingAdd(rhs).value;
    }

    /// Checked 512-bit addition.
    pub fn checkedAdd(rhs: U512): U512? {
        const res = _.overflowingAdd(rhs);
        if (res.overflow) { return null; }
        return res.value;
    }

    /// Overflowing 512-bit subtraction.
    pub fn overflowingSub(rhs: U512): OverflowResult(U512) {
        const lo = _.low.overflowingSub(rhs.low);
        const hi = _.high.borrowingSub(rhs.high, lo.overflow);
        return OverflowResult(U512){
            .value = U512{ .low = lo.value, .high = hi.value },
            .overflow = hi.carry,
        };
    }

    /// Wrapping 512-bit subtraction.
    pub fn wrappingSub(rhs: U512): U512 {
        return _.overflowingSub(rhs).value;
    }

    /// Checked 512-bit subtraction.
    pub fn checkedSub(rhs: U512): U512? {
        const res = _.overflowingSub(rhs);
        if (res.overflow) { return null; }
        return res.value;
    }

    /// Logical left shift by `shift` bits (`0..511`, returns `0` if `>= 512`).
    pub fn shl(shift: u32): U512 {
        if (shift == 0) {
            return _;
        }
        if (shift >= 512) {
            return U512.ZERO;
        }
        if (shift >= 256) {
            return U512{
                .low = U256.ZERO,
                .high = _.low.wrappingShl(shift - 256),
            };
        }
        return U512{
            .low = _.low.wrappingShl(shift),
            .high = _.high.wrappingShl(shift).bitOr(_.low.wrappingShr(256 - shift)),
        };
    }

    /// Logical right shift by `shift` bits (`0..511`, returns `0` if `>= 512`).
    pub fn shr(shift: u32): U512 {
        if (shift == 0) {
            return _;
        }
        if (shift >= 512) {
            return U512.ZERO;
        }
        if (shift >= 256) {
            return U512{
                .low = _.high.wrappingShr(shift - 256),
                .high = U256.ZERO,
            };
        }
        return U512{
            .low = _.low.wrappingShr(shift).bitOr(_.high.wrappingShl(256 - shift)),
            .high = _.high.wrappingShr(shift),
        };
    }

    /// Exact 512-bit division and remainder by a non-zero `U512` divisor.
    pub fn divRem(divisor: U512): DivRemResult(U512) {
        if (_.lt(divisor)) {
            return DivRemResult(U512){ .quot = U512.ZERO, .rem = _ };
        }
        if (_.eql(divisor)) {
            return DivRemResult(U512){ .quot = U512.ONE, .rem = U512.ZERO };
        }
        if (_.high.isZero() && divisor.high.isZero()) {
            const dm = _.low.wrappingDivRem(divisor.low);
            return DivRemResult(U512){
                .quot = U512.fromU256(dm.quot),
                .rem = U512.fromU256(dm.rem),
            };
        }

        const shift_diff: u32 = divisor.leadingZeros() - _.leadingZeros();
        let q = U512.ZERO;
        let r = _;
        let d = divisor.shl(shift_diff);
        let bit = U512.ONE.shl(shift_diff);

        let step: u32 = 0;
        while (step <= shift_diff) {
            if (r.ge(d)) {
                r = r.wrappingSub(d);
                q = q.bitOr(bit);
            }
            d = d.shr(1);
            bit = bit.shr(1);
            step += 1;
        }
        return DivRemResult(U512){ .quot = q, .rem = r };
    }

    /// Checked 512-bit division by `U512` returning `null` if `divisor == 0`.
    pub fn checkedDivRem(divisor: U512): DivRemResult(U512)? {
        if (divisor.isZero()) {
            return null;
        }
        return _.divRem(divisor);
    }

    /// Checked 512-bit division by a `U256` divisor returning `U256` quotient,
    /// or `null` if `divisor == 0` or quotient overflows `U256`.
    pub fn checkedDivByU256(divisor: U256): U256? {
        if (divisor.isZero() || _.high.ge(divisor)) {
            return null;
        }
        const dm = _.divRem(U512.fromU256(divisor));
        return dm.quot.tryIntoU256();
    }

    /// Return 64-byte big-endian representation of this `U512`.
    pub fn toBeBytes(): [64]u8 {
        let out: [64]u8 = undefined;
        const hi_b = _.high.toBeBytes();
        const lo_b = _.low.toBeBytes();
        @memcpy(out[0..32], &hi_b);
        @memcpy(out[32..64], &lo_b);
        return out;
    }

    /// Construct a `U512` from 64 big-endian bytes.
    pub static fn fromBeBytes(bytes: [64]u8): U512 {
        let hi_b: [32]u8 = undefined;
        let lo_b: [32]u8 = undefined;
        @memcpy(&hi_b, bytes[0..32]);
        @memcpy(&lo_b, bytes[32..64]);
        return U512{
            .high = U256.fromBeBytes(hi_b),
            .low = U256.fromBeBytes(lo_b),
        };
    }
}

/// Exact overflow-free `floor(a * b / denom)` using 512-bit intermediate product (Uniswap `FullMath.mulDiv`).
/// Returns `null` if `denom == 0` or the final quotient exceeds `U256::MAX`.
pub fn mulDivFloor(a: U256, b: U256, denom: U256): U256? {
    if (denom.isZero()) {
        return null;
    }
    const prod = U512.mulU256(a, b);
    return prod.checkedDivByU256(denom);
}

/// Exact overflow-free `ceil(a * b / denom)` using 512-bit intermediate product (`FullMath.mulDivRoundingUp`).
/// Returns `null` if `denom == 0` or the final quotient exceeds `U256::MAX`.
pub fn mulDivCeil(a: U256, b: U256, denom: U256): U256? {
    if (denom.isZero()) {
        return null;
    }
    const prod = U512.mulU256(a, b);
    if (prod.high.ge(denom)) {
        return null;
    }
    const dm = prod.divRem(U512.fromU256(denom));
    const q = dm.quot.tryIntoU256() ?? return null;
    if (!dm.rem.isZero()) {
        return q.checkedAdd(U256.ONE);
    }
    return q;
}
