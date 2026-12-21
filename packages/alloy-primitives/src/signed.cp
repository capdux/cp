// 256-bit two's-complement signed integer `I256` & `Sign` for alloy-primitives
// Ported from alloy-primitives/src/signed/{int,ops,sign,conversions,serde,utils}.rs
const std = @import("std");
import { AlloyErr, Ordering } from "./errors.cp";
import { stripHexPrefix } from "./hex_codec.cp";
import { U256, U256DivRem } from "./uint256.cp";

pub enum Sign {
    Positive,
    Negative,

    pub fn isPositive(): bool {
        return _ == .Positive;
    }

    pub fn isNegative(): bool {
        return _ == .Negative;
    }

    pub fn neg(): Sign {
        return switch (_) {
            .Positive => .Negative,
            .Negative => .Positive,
        };
    }

    pub fn mul(other: Sign): Sign {
        if (_ == other) {
            return .Positive;
        }
        return .Negative;
    }

    pub fn asChar(): u8 {
        return switch (_) {
            .Positive => '+',
            .Negative => '-',
        };
    }

    pub fn asI8(): i8 {
        return switch (_) {
            .Positive => 1,
            .Negative => -1,
        };
    }
}

pub struct I256SignAndAbs {
    pub sign: Sign;
    pub abs: U256;
}

pub struct I256Overflow {
    pub value: I256;
    pub overflow: bool;
}

pub struct I256 {
    // Two's complement bit representation stored in U256
    pub raw: U256 = U256.ZERO;

    pub const ZERO: I256 = I256{ raw: U256.ZERO };
    pub const ONE: I256 = I256{ raw: U256.ONE };
    pub const MINUS_ONE: I256 = I256{ raw: U256.MAX };
    pub const MAX: I256 = I256{
        raw: U256{
            limbs: [
                0xffffffffffffffff,
                0xffffffffffffffff,
                0xffffffffffffffff,
                0x7fffffffffffffff,
            ],
        },
    };
    pub const MIN: I256 = I256{
        raw: U256{
            limbs: [0, 0, 0, 0x8000000000000000],
        },
    };
    pub const BITS: usize = 256;
    pub const BYTES: usize = 32;

    pub static fn zero(): I256 { return I256.ZERO; }
    pub static fn one(): I256 { return I256.ONE; }
    pub static fn minusOne(): I256 { return I256.MINUS_ONE; }

    pub static fn fromRaw(raw: U256): I256 {
        return I256{ raw: raw };
    }

    pub fn intoRaw(): U256 {
        return _.raw;
    }

    pub static fn fromI64(v: i64): I256 {
        if (v >= 0) {
            return I256{ raw: U256.fromU64(v as u64) };
        }
        const mag: u64 = if (v == std.math.minInt(i64)) 0x8000000000000000 else ((-v) as u64);
        return I256{ raw: U256.fromU64(mag).wrappingNeg() };
    }

    pub static fn fromI128(v: i128): I256 {
        if (v >= 0) {
            return I256{ raw: U256.fromU128(v as u128) };
        }
        const mag: u128 = if (v == std.math.minInt(i128)) ((1 as u128) << 127) else ((-v) as u128);
        return I256{ raw: U256.fromU128(mag).wrappingNeg() };
    }

    pub static fn tryFromU256(v: U256): !I256 {
        if (v.gt(I256.MAX.raw)) {
            return AlloyErr.Overflow;
        }
        return I256{ raw: v };
    }

    pub static fn checkedFromSignAndAbs(s_sign: Sign, abs_val: U256): I256? {
        if (s_sign == .Positive) {
            if (abs_val.gt(I256.MAX.raw)) {
                return null;
            }
            return I256{ raw: abs_val };
        }
        if (abs_val.isZero()) {
            return I256.ZERO;
        }
        if (abs_val.gt(I256.MIN.raw)) {
            return null;
        }
        return I256{ raw: abs_val.wrappingNeg() };
    }

    pub static fn fromBeBytes(bytes: [32]u8): I256 {
        return I256{ raw: U256.fromBeBytes(bytes) };
    }

    pub static fn fromLeBytes(bytes: [32]u8): I256 {
        return I256{ raw: U256.fromLeBytes(bytes) };
    }

    pub fn toBeBytes(): [32]u8 {
        return _.raw.toBeBytes();
    }

    pub fn toLeBytes(): [32]u8 {
        return _.raw.toLeBytes();
    }

    pub fn isNegative(): bool {
        return (_.raw.limbs[3] & 0x8000000000000000) != 0;
    }

    pub fn isPositive(): bool {
        return !_.isNegative() && !_.raw.isZero();
    }

    pub fn isZero(): bool {
        return _.raw.isZero();
    }

    pub fn sign(): Sign {
        return if (_.isNegative()) .Negative else .Positive;
    }

    pub fn unsignedAbs(): U256 {
        if (_.isNegative()) {
            return _.raw.wrappingNeg();
        }
        return _.raw;
    }

    pub fn intoSignAndAbs(): I256SignAndAbs {
        return I256SignAndAbs{
            sign: _.sign(),
            abs: _.unsignedAbs(),
        };
    }

    pub fn tryToU256(): !U256 {
        if (_.isNegative()) {
            return AlloyErr.Underflow;
        }
        return _.raw;
    }

    pub fn tryToI64(): !i64 {
        const sa = _.intoSignAndAbs();
        if (sa.sign == .Positive) {
            const u = sa.abs.toU64()?;
            if (u > (std.math.maxInt(i64) as u64)) {
                return AlloyErr.Overflow;
            }
            return u as i64;
        }
        const u = sa.abs.toU64()?;
        if (u == 0x8000000000000000) {
            return std.math.minInt(i64);
        }
        if (u > 0x7fffffffffffffff) {
            return AlloyErr.Underflow;
        }
        return -(u as i64);
    }

    pub fn eql(other: I256): bool {
        return _.raw.eql(other.raw);
    }

    pub fn cmp(other: I256): Ordering {
        const neg_a = _.isNegative();
        const neg_b = other.isNegative();
        if (neg_a && !neg_b) { return .Less; }
        if (!neg_a && neg_b) { return .Greater; }
        return _.raw.cmp(other.raw);
    }

    pub fn lt(other: I256): bool { return _.cmp(other).isLt(); }
    pub fn le(other: I256): bool { return _.cmp(other).isLe(); }
    pub fn gt(other: I256): bool { return _.cmp(other).isGt(); }
    pub fn ge(other: I256): bool { return _.cmp(other).isGe(); }

    pub fn min(other: I256): I256 {
        return if (_.le(other)) _ else other;
    }

    pub fn max(other: I256): I256 {
        return if (_.ge(other)) _ else other;
    }

    pub fn overflowingNeg(): I256Overflow {
        if (_.eql(I256.MIN)) {
            return I256Overflow{ value: I256.MIN, overflow: true };
        }
        return I256Overflow{ value: I256{ raw: _.raw.wrappingNeg() }, overflow: false };
    }

    pub fn checkedNeg(): I256? {
        const res = _.overflowingNeg();
        if (res.overflow) { return null; }
        return res.value;
    }

    pub fn wrappingNeg(): I256 {
        return I256{ raw: _.raw.wrappingNeg() };
    }

    pub fn saturatingNeg(): I256 {
        if (_.eql(I256.MIN)) {
            return I256.MAX;
        }
        return _.wrappingNeg();
    }

    pub fn checkedAbs(): I256? {
        if (_.isNegative()) {
            return _.checkedNeg();
        }
        return _;
    }

    pub fn wrappingAbs(): I256 {
        if (_.isNegative()) {
            return _.wrappingNeg();
        }
        return _;
    }

    pub fn saturatingAbs(): I256 {
        if (_.isNegative()) {
            return _.saturatingNeg();
        }
        return _;
    }

    pub fn overflowingAdd(other: I256): I256Overflow {
        const res = I256{ raw: _.raw.wrappingAdd(other.raw) };
        const same_sign = _.isNegative() == other.isNegative();
        const ov = same_sign && (res.isNegative() != _.isNegative());
        return I256Overflow{ value: res, overflow: ov };
    }

    pub fn wrappingAdd(other: I256): I256 {
        return I256{ raw: _.raw.wrappingAdd(other.raw) };
    }

    pub fn checkedAdd(other: I256): I256? {
        const res = _.overflowingAdd(other);
        if (res.overflow) { return null; }
        return res.value;
    }

    pub fn saturatingAdd(other: I256): I256 {
        const res = _.overflowingAdd(other);
        if (!res.overflow) { return res.value; }
        return if (_.isNegative()) I256.MIN else I256.MAX;
    }

    pub fn overflowingSub(other: I256): I256Overflow {
        const res = I256{ raw: _.raw.wrappingSub(other.raw) };
        const diff_sign = _.isNegative() != other.isNegative();
        const ov = diff_sign && (res.isNegative() != _.isNegative());
        return I256Overflow{ value: res, overflow: ov };
    }

    pub fn wrappingSub(other: I256): I256 {
        return I256{ raw: _.raw.wrappingSub(other.raw) };
    }

    pub fn checkedSub(other: I256): I256? {
        const res = _.overflowingSub(other);
        if (res.overflow) { return null; }
        return res.value;
    }

    pub fn saturatingSub(other: I256): I256 {
        const res = _.overflowingSub(other);
        if (!res.overflow) { return res.value; }
        return if (_.isNegative()) I256.MIN else I256.MAX;
    }

    pub fn overflowingMul(other: I256): I256Overflow {
        const sa = _.intoSignAndAbs();
        const sb = other.intoSignAndAbs();
        const out_sign = sa.sign.mul(sb.sign);
        const mul_res = sa.abs.overflowingMul(sb.abs);
        if (mul_res.overflow) {
            const wrapped = I256{ raw: _.raw.wrappingMul(other.raw) };
            return I256Overflow{ value: wrapped, overflow: true };
        }
        if (checked := I256.checkedFromSignAndAbs(out_sign, mul_res.value)) {
            return I256Overflow{ value: checked, overflow: false };
        }
        const wrapped = I256{ raw: _.raw.wrappingMul(other.raw) };
        return I256Overflow{ value: wrapped, overflow: true };
    }

    pub fn wrappingMul(other: I256): I256 {
        return I256{ raw: _.raw.wrappingMul(other.raw) };
    }

    pub fn checkedMul(other: I256): I256? {
        const res = _.overflowingMul(other);
        if (res.overflow) { return null; }
        return res.value;
    }

    pub fn saturatingMul(other: I256): I256 {
        const res = _.overflowingMul(other);
        if (!res.overflow) { return res.value; }
        return if (_.sign().mul(other.sign()) == .Negative) I256.MIN else I256.MAX;
    }

    pub fn checkedDiv(divisor: I256): I256? {
        if (divisor.isZero()) {
            return null;
        }
        if (_.eql(I256.MIN) && divisor.eql(I256.MINUS_ONE)) {
            return null;
        }
        const sa = _.intoSignAndAbs();
        const sb = divisor.intoSignAndAbs();
        const dr = sa.abs.divRem(sb.abs) catch return null;
        return I256.checkedFromSignAndAbs(sa.sign.mul(sb.sign), dr.quotient);
    }

    pub fn checkedRem(divisor: I256): I256? {
        if (divisor.isZero()) {
            return null;
        }
        if (_.eql(I256.MIN) && divisor.eql(I256.MINUS_ONE)) {
            return null;
        }
        const sa = _.intoSignAndAbs();
        const sb = divisor.intoSignAndAbs();
        const dr = sa.abs.divRem(sb.abs) catch return null;
        return I256.checkedFromSignAndAbs(sa.sign, dr.remainder);
    }

    // Arithmetic right shift (sign-extending)
    pub fn asr(shift: usize): I256 {
        if (shift == 0) { return _; }
        if (!_.isNegative()) {
            return I256{ raw: _.raw.shr(shift) };
        }
        if (shift >= 256) {
            return I256.MINUS_ONE;
        }
        const shifted = _.raw.shr(shift);
        const mask = U256.MAX.shl(256 - shift);
        return I256{ raw: shifted.bitOr(mask) };
    }

    pub fn shl(shift: usize): I256 {
        return I256{ raw: _.raw.shl(shift) };
    }

    pub fn bitAnd(other: I256): I256 { return I256{ raw: _.raw.bitAnd(other.raw) }; }
    pub fn bitOr(other: I256): I256 { return I256{ raw: _.raw.bitOr(other.raw) }; }
    pub fn bitXor(other: I256): I256 { return I256{ raw: _.raw.bitXor(other.raw) }; }
    pub fn bitNot(): I256 { return I256{ raw: _.raw.bitNot() }; }

    pub static fn fromDecStr(s: string): !I256 {
        if (s.len == 0) {
            return AlloyErr.EmptyInput;
        }
        let s_sign = Sign.Positive;
        let rest = s;
        if (rest[0] == '-') {
            s_sign = Sign.Negative;
            rest = rest[1..];
        } else if (rest[0] == '+') {
            rest = rest[1..];
        }
        if (rest.len == 0) {
            return AlloyErr.EmptyInput;
        }
        const abs_val = U256.fromDecStr(rest)?;
        return I256.checkedFromSignAndAbs(s_sign, abs_val) orelse AlloyErr.Overflow;
    }

    pub static fn fromHexStr(s: string): !I256 {
        if (s.len == 0) {
            return AlloyErr.EmptyInput;
        }
        let s_sign = Sign.Positive;
        let rest = s;
        if (rest[0] == '-') {
            s_sign = Sign.Negative;
            rest = rest[1..];
        } else if (rest[0] == '+') {
            rest = rest[1..];
        }
        const abs_val = U256.fromHexStr(rest)?;
        return I256.checkedFromSignAndAbs(s_sign, abs_val) orelse AlloyErr.Overflow;
    }

    pub static fn fromRawHexStr(s: string): !I256 {
        const raw = U256.fromHexStr(s)?;
        return I256{ raw: raw };
    }

    pub fn toDecString(alloc: std.mem.Allocator): ![]u8 {
        const sa = _.intoSignAndAbs();
        const mag_str = sa.abs.toDecString(alloc)?;
        if (sa.sign == .Positive || sa.abs.isZero()) {
            return mag_str;
        }
        defer { unsafe { alloc.free(mag_str); } }
        let out = unsafe { alloc.alloc(u8, mag_str.len + 1) }?;
        out[0] = '-';
        @memcpy(out[1..], mag_str);
        return out;
    }

    pub fn toHexString(alloc: std.mem.Allocator): ![]u8 {
        const sa = _.intoSignAndAbs();
        const hex_str = sa.abs.toHexString(alloc)?;
        if (sa.sign == .Positive || sa.abs.isZero()) {
            return hex_str;
        }
        defer { unsafe { alloc.free(hex_str); } }
        let out = unsafe { alloc.alloc(u8, hex_str.len + 1) }?;
        out[0] = '-';
        @memcpy(out[1..], hex_str);
        return out;
    }
}

pub type I8 = i8;
pub type I16 = i16;
pub type I32 = i32;
pub type I64 = i64;
pub type I128 = i128;
