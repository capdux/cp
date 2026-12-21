// Extended signed integer operations for I256, I160, I192, I128 (matching signed/int.rs, signed/ops.rs, signed/conversions.rs)
const std = @import("std");
import { AlloyErr, Ordering, rlpEncodeBytes, rlpDecodeBytes } from "./errors.cp";
import { stripHexPrefix, hexEncodePrefixed, hexDecode } from "./hex_codec.cp";
import { U256, U160 } from "./uint256.cp";
import { I256, Sign, I256Overflow, I256SignAndAbs } from "./signed.cp";

pub struct I256DivRem {
    pub quotient: I256;
    pub remainder: I256;
}

// Euclidean division and remainder for I256 (remainder is always non-negative: 0 <= r < |rhs|)
pub fn i256DivRemEuclid(lhs: I256, rhs: I256): !I256DivRem {
    if (rhs.isZero()) {
        return AlloyErr.DivisionByZero;
    }
    if (lhs.eql(I256.MIN) && rhs.eql(I256.MINUS_ONE)) {
        return AlloyErr.Overflow;
    }
    const q0 = lhs.checkedDiv(rhs) orelse return AlloyErr.Overflow;
    const r0 = lhs.checkedRem(rhs) orelse return AlloyErr.Overflow;
    if (!r0.isNegative()) {
        return I256DivRem{ quotient: q0, remainder: r0 };
    }
    if (rhs.isPositive()) {
        const q = q0.checkedSub(I256.ONE) orelse return AlloyErr.Overflow;
        const r = r0.checkedAdd(rhs) orelse return AlloyErr.Overflow;
        return I256DivRem{ quotient: q, remainder: r };
    } else {
        const q = q0.checkedAdd(I256.ONE) orelse return AlloyErr.Overflow;
        const r = r0.checkedSub(rhs) orelse return AlloyErr.Overflow;
        return I256DivRem{ quotient: q, remainder: r };
    }
}

pub fn i256DivEuclid(lhs: I256, rhs: I256): !I256 {
    const dr = i256DivRemEuclid(lhs, rhs)?;
    return dr.quotient;
}

pub fn i256RemEuclid(lhs: I256, rhs: I256): !I256 {
    const dr = i256DivRemEuclid(lhs, rhs)?;
    return dr.remainder;
}

// Checked, wrapping, and saturating exponentiation for I256
pub fn i256CheckedPow(base: I256, exp: u32): I256? {
    if (exp == 0) {
        return I256.ONE;
    }
    let acc = I256.ONE;
    let b = base;
    let e = exp;
    while (e > 0) {
        if ((e & 1) != 0) {
            acc = acc.checkedMul(b) orelse return null;
        }
        e >>= 1;
        if (e > 0) {
            b = b.checkedMul(b) orelse return null;
        }
    }
    return acc;
}

pub fn i256WrappingPow(base: I256, exp: u32): I256 {
    let acc = I256.ONE;
    let b = base;
    let e = exp;
    while (e > 0) {
        if ((e & 1) != 0) {
            acc = acc.wrappingMul(b);
        }
        e >>= 1;
        if (e > 0) {
            b = b.wrappingMul(b);
        }
    }
    return acc;
}

pub fn i256SaturatingPow(base: I256, exp: u32): I256 {
    if (val := i256CheckedPow(base, exp)) {
        return val;
    }
    if (base.isNegative() && (exp & 1) != 0) {
        return I256.MIN;
    }
    return I256.MAX;
}

// Signum: -1 if negative, 0 if zero, +1 if positive
pub fn i256Signum(v: I256): I256 {
    if (v.isZero()) { return I256.ZERO; }
    if (v.isNegative()) { return I256.MINUS_ONE; }
    return I256.ONE;
}

// Clamp v into [lo, hi]
pub fn i256Clamp(v: I256, lo: I256, hi: I256): I256 {
    if (v.lt(lo)) { return lo; }
    if (v.gt(hi)) { return hi; }
    return v;
}

// Overflow-free midpoint: floor((a + b) / 2)
pub fn i256Midpoint(a: I256, b: I256): I256 {
    const xor_val = a.bitXor(b);
    const and_val = a.bitAnd(b);
    return and_val.wrappingAdd(xor_val.asr(1));
}

// Absolute difference |a - b| as U256 (never overflows)
pub fn i256AbsDiff(a: I256, b: I256): U256 {
    if (a.ge(b)) {
        return a.raw.wrappingSub(b.raw);
    }
    return b.raw.wrappingSub(a.raw);
}

// Bitwise introspection for I256
pub fn i256CountOnes(v: I256): usize { return v.raw.countOnes(); }
pub fn i256CountZeros(v: I256): usize { return 256 - v.raw.countOnes(); }
pub fn i256LeadingZeros(v: I256): usize { return v.raw.leadingZeros(); }
pub fn i256TrailingZeros(v: I256): usize { return v.raw.trailingZeros(); }
pub fn i256LeadingOnes(v: I256): usize { return v.raw.bitNot().leadingZeros(); }
pub fn i256TrailingOnes(v: I256): usize { return v.raw.bitNot().trailingZeros(); }

pub fn i256Bit(v: I256, idx: usize): bool {
    return v.raw.bit(idx);
}

pub fn i256RotateLeft(v: I256, shift: usize): I256 {
    const s = shift % 256;
    if (s == 0) { return v; }
    const hi = v.raw.shl(s);
    const lo = v.raw.shr(256 - s);
    return I256.fromRaw(hi.bitOr(lo));
}

pub fn i256RotateRight(v: I256, shift: usize): I256 {
    const s = shift % 256;
    if (s == 0) { return v; }
    const lo = v.raw.shr(s);
    const hi = v.raw.shl(256 - s);
    return I256.fromRaw(lo.bitOr(hi));
}

pub fn i256SwapBytes(v: I256): I256 {
    const be = v.toBeBytes();
    let rev: [32]u8 = [0; 32];
    let i: usize = 0;
    while (i < 32) {
        rev[i] = be[31 - i];
        i += 1;
    }
    return I256.fromBeBytes(rev);
}

pub fn i256ReverseBits(v: I256): I256 {
    const be = v.toBeBytes();
    let rev: [32]u8 = [0; 32];
    let i: usize = 0;
    while (i < 32) {
        rev[i] = @bitReverse(be[31 - i]);
        i += 1;
    }
    return I256.fromBeBytes(rev);
}

// Parse signed integer in arbitrary radix 2..=36
pub fn i256FromStrRadix(s: string, radix: u8): !I256 {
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
    const mag = U256.fromStrRadix(rest, radix)?;
    return I256.checkedFromSignAndAbs(s_sign, mag) orelse AlloyErr.Overflow;
}

// Format signed integer in arbitrary radix 2..=36
pub fn i256ToRadixString(alloc: std.mem.Allocator, v: I256, radix: u8): ![]u8 {
    if (radix < 2 || radix > 36) {
        return AlloyErr.InvalidDigit;
    }
    const sa = v.intoSignAndAbs();
    if (sa.abs.isZero()) {
        let z = unsafe { alloc.alloc(u8, 1) }?;
        z[0] = '0';
        return z;
    }
    const alphabet = "0123456789abcdefghijklmnopqrstuvwxyz";
    let buf: [260]u8 = [0; 260];
    let pos: usize = 260;
    let cur = sa.abs;
    const base = U256.fromU64(radix as u64);
    while (!cur.isZero()) {
        const dr = cur.divRem(base) catch unreachable;
        pos -= 1;
        buf[pos] = alphabet[dr.remainder.limbs[0] as usize];
        cur = dr.quotient;
    }
    if (sa.sign == .Negative) {
        pos -= 1;
        buf[pos] = '-';
    }
    let out = unsafe { alloc.alloc(u8, 260 - pos) }?;
    @memcpy(out, buf[pos..260]);
    return out;
}

// Twos-complement Borsh & JSON serialization for I256
pub fn i256BorshEncode(v: I256): [32]u8 {
    return v.toLeBytes();
}

pub fn i256BorshDecode(input: []const u8): !I256 {
    if (input.len < 32) {
        return AlloyErr.BorshUnexpectedEof;
    }
    let arr: [32]u8 = [0; 32];
    @memcpy(&arr, input[0..32]);
    return I256.fromLeBytes(arr);
}

pub fn i256ToJsonString(alloc: std.mem.Allocator, v: I256): ![]u8 {
    const dec_str = v.toDecString(alloc)?;
    defer { unsafe { alloc.free(dec_str); } }
    let out = unsafe { alloc.alloc(u8, dec_str.len + 2) }?;
    out[0] = '"';
    @memcpy(out[1..(1 + dec_str.len)], dec_str);
    out[1 + dec_str.len] = '"';
    return out;
}

pub fn i256FromJsonString(json_str: string): !I256 {
    if (json_str.len >= 2 && json_str[0] == '"' && json_str[json_str.len - 1] == '"') {
        const inner = json_str[1..(json_str.len - 1)];
        if (inner.len >= 2 && (inner[0] == '0' && (inner[1] == 'x' || inner[1] == 'X'))) {
            return I256.fromHexStr(inner);
        }
        if (inner.len >= 3 && inner[0] == '-' && inner[1] == '0' && (inner[2] == 'x' || inner[2] == 'X')) {
            return I256.fromHexStr(inner);
        }
        return I256.fromDecStr(inner);
    }
    return I256.fromDecStr(json_str);
}

// Signed 160-bit two's-complement integer (used in Uniswap V3 / Solidity int160)
pub struct I160 {
    // Sign-extended into I256 for exact range [-2^159, 2^159 - 1]
    pub inner: I256 = I256.ZERO;

    pub const ZERO: I160 = I160{ inner: I256.ZERO };
    pub const ONE: I160 = I160{ inner: I256.ONE };
    pub const MINUS_ONE: I160 = I160{ inner: I256.MINUS_ONE };
    pub const MAX_ABS: U256 = U256{ limbs: [0xffffffffffffffff, 0xffffffffffffffff, 0x7fffffff, 0] };
    pub const MIN_ABS: U256 = U256{ limbs: [0, 0, 0x80000000, 0] };

    pub static fn tryFromI256(v: I256): !I160 {
        const sa = v.intoSignAndAbs();
        if (sa.sign == .Positive) {
            if (sa.abs.gt(I160.MAX_ABS)) {
                return AlloyErr.Overflow;
            }
        } else {
            if (sa.abs.gt(I160.MIN_ABS)) {
                return AlloyErr.Underflow;
            }
        }
        return I160{ inner: v };
    }

    pub static fn fromI64(v: i64): I160 {
        return I160{ inner: I256.fromI64(v) };
    }

    pub static fn fromBeBytes(bytes: [20]u8): I160 {
        let full: [32]u8 = [0; 32];
        const is_neg = (bytes[0] & 0x80) != 0;
        if (is_neg) {
            @memset(full[0..12], 0xff);
        }
        @memcpy(full[12..32], &bytes);
        return I160{ inner: I256.fromBeBytes(full) };
    }

    pub fn toBeBytes(): [20]u8 {
        const full = _.inner.toBeBytes();
        let out: [20]u8 = [0; 20];
        @memcpy(&out, full[12..32]);
        return out;
    }

    pub fn isNegative(): bool { return _.inner.isNegative(); }
    pub fn isPositive(): bool { return _.inner.isPositive(); }
    pub fn isZero(): bool { return _.inner.isZero(); }
    pub fn eql(other: I160): bool { return _.inner.eql(other.inner); }
    pub fn cmp(other: I160): Ordering { return _.inner.cmp(other.inner); }

    pub fn checkedAdd(other: I160): I160? {
        const sum = _.inner.checkedAdd(other.inner) orelse return null;
        return I160.tryFromI256(sum) catch return null;
    }

    pub fn checkedSub(other: I160): I160? {
        const diff = _.inner.checkedSub(other.inner) orelse return null;
        return I160.tryFromI256(diff) catch return null;
    }

    pub fn checkedMul(other: I160): I160? {
        const prod = _.inner.checkedMul(other.inner) orelse return null;
        return I160.tryFromI256(prod) catch return null;
    }

    pub fn checkedDiv(other: I160): I160? {
        const q = _.inner.checkedDiv(other.inner) orelse return null;
        return I160.tryFromI256(q) catch return null;
    }

    pub fn toDecString(alloc: std.mem.Allocator): ![]u8 {
        return _.inner.toDecString(alloc);
    }

    pub static fn fromDecStr(s: string): !I160 {
        const v = I256.fromDecStr(s)?;
        return I160.tryFromI256(v);
    }
}

// Signed 24-bit integer (Solidity int24, Uniswap V3 tick indices)
pub struct I24 {
    pub value: i32 = 0;

    pub const MIN_VAL: i32 = -8388608;
    pub const MAX_VAL: i32 = 8388607;

    pub static fn tryFromI32(v: i32): !I24 {
        if (v < I24.MIN_VAL || v > I24.MAX_VAL) {
            return AlloyErr.Overflow;
        }
        return I24{ value: v };
    }

    pub static fn fromBeBytes(bytes: [3]u8): I24 {
        const sign_ext: u32 = if ((bytes[0] & 0x80) != 0) 0xff000000 else 0;
        const raw: u32 = sign_ext | ((bytes[0] as u32) << 16) | ((bytes[1] as u32) << 8) | (bytes[2] as u32);
        return I24{ value: @bitCast(raw) };
    }

    pub fn toBeBytes(): [3]u8 {
        const raw: u32 = @bitCast(_.value);
        return [
            ((raw >> 16) & 0xff) as u8,
            ((raw >> 8) & 0xff) as u8,
            (raw & 0xff) as u8,
        ];
    }

    pub fn checkedAdd(other: I24): I24? {
        return I24.tryFromI32(_.value + other.value) catch return null;
    }

    pub fn checkedSub(other: I24): I24? {
        return I24.tryFromI32(_.value - other.value) catch return null;
    }

    pub fn eql(other: I24): bool { return _.value == other.value; }
}

// Safe narrowing/widening conversions between I256 and native signed/unsigned integers
pub fn i256TryToI128(v: I256): !i128 {
    const sa = v.intoSignAndAbs();
    if (sa.sign == .Positive) {
        const u = sa.abs.toU128()?;
        if (u > (std.math.maxInt(i128) as u128)) {
            return AlloyErr.Overflow;
        }
        return u as i128;
    }
    const u = sa.abs.toU128()?;
    const min_mag: u128 = (1 as u128) << 127;
    if (u == min_mag) {
        return std.math.minInt(i128);
    }
    if (u > min_mag) {
        return AlloyErr.Underflow;
    }
    return -(u as i128);
}

pub fn i256TryToU64(v: I256): !u64 {
    if (v.isNegative()) {
        return AlloyErr.Underflow;
    }
    return v.raw.toU64();
}

pub fn i256TryToU128(v: I256): !u128 {
    if (v.isNegative()) {
        return AlloyErr.Underflow;
    }
    return v.raw.toU128();
}
