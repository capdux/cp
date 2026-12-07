// Vanilla reducers and generic `ReducedInt<T, R>` modular ring wrapper.
// Ported 1:1 from crates.io/num-modular@0.7.0 (`src/reduced.rs`).

import { udouble } from "./double.cp";
import { wmulU8, wsqrU8, extendU8, wmulU16, wsqrU16, extendU16, wmulU32, wsqrU32, extendU32, wmulU64, wsqrU64, extendU64 } from "./word.cp";
import { invmU8, invmU16, invmU32, invmU64, invmU128 } from "./prim.cp";

// ============================================================================
// Vanilla constant-time-style modular add/dbl/sub/neg primitives
// ============================================================================

pub fn vanillaAddU8(m: u8, lhs: u8, rhs: u8): u8 {
    const res = @addWithOverflow(lhs, rhs);
    if (res[1] != 0 || res[0] >= m) { return res[0] -% m; }
    return res[0];
}
pub fn vanillaDblU8(m: u8, target: u8): u8 { return vanillaAddU8(m, target, target); }
pub fn vanillaSubU8(m: u8, lhs: u8, rhs: u8): u8 { return if (lhs >= rhs) lhs - rhs else m - (rhs - lhs); }
pub fn vanillaNegU8(m: u8, target: u8): u8 { return if (target == 0) 0 else m - target; }

pub fn vanillaAddU16(m: u16, lhs: u16, rhs: u16): u16 {
    const res = @addWithOverflow(lhs, rhs);
    if (res[1] != 0 || res[0] >= m) { return res[0] -% m; }
    return res[0];
}
pub fn vanillaDblU16(m: u16, target: u16): u16 { return vanillaAddU16(m, target, target); }
pub fn vanillaSubU16(m: u16, lhs: u16, rhs: u16): u16 { return if (lhs >= rhs) lhs - rhs else m - (rhs - lhs); }
pub fn vanillaNegU16(m: u16, target: u16): u16 { return if (target == 0) 0 else m - target; }

pub fn vanillaAddU32(m: u32, lhs: u32, rhs: u32): u32 {
    const res = @addWithOverflow(lhs, rhs);
    if (res[1] != 0 || res[0] >= m) { return res[0] -% m; }
    return res[0];
}
pub fn vanillaDblU32(m: u32, target: u32): u32 { return vanillaAddU32(m, target, target); }
pub fn vanillaSubU32(m: u32, lhs: u32, rhs: u32): u32 { return if (lhs >= rhs) lhs - rhs else m - (rhs - lhs); }
pub fn vanillaNegU32(m: u32, target: u32): u32 { return if (target == 0) 0 else m - target; }

pub fn vanillaAddU64(m: u64, lhs: u64, rhs: u64): u64 {
    const res = @addWithOverflow(lhs, rhs);
    if (res[1] != 0 || res[0] >= m) { return res[0] -% m; }
    return res[0];
}
pub fn vanillaDblU64(m: u64, target: u64): u64 { return vanillaAddU64(m, target, target); }
pub fn vanillaSubU64(m: u64, lhs: u64, rhs: u64): u64 { return if (lhs >= rhs) lhs - rhs else m - (rhs - lhs); }
pub fn vanillaNegU64(m: u64, target: u64): u64 { return if (target == 0) 0 else m - target; }

pub fn vanillaAddU128(m: u128, lhs: u128, rhs: u128): u128 {
    const res = @addWithOverflow(lhs, rhs);
    if (res[1] != 0 || res[0] >= m) { return res[0] -% m; }
    return res[0];
}
pub fn vanillaDblU128(m: u128, target: u128): u128 { return vanillaAddU128(m, target, target); }
pub fn vanillaSubU128(m: u128, lhs: u128, rhs: u128): u128 { return if (lhs >= rhs) lhs - rhs else m - (rhs - lhs); }
pub fn vanillaNegU128(m: u128, target: u128): u128 { return if (target == 0) 0 else m - target; }

// ============================================================================
// Vanilla Reducers (u8, u16, u32, u64, u128)
// ============================================================================

/// Plain modular reducer for `u8` keeping values in `[0, modulus)`.
pub struct VanillaU8 {
    m: u8;

    pub static fn new(m: u8): VanillaU8 { return VanillaU8 { m: m }; }
    pub fn transform(target: u8): u8 { return target % _.m; }
    pub fn check(target: u8): bool { return target < _.m; }
    pub fn residue(target: u8): u8 { return target; }
    pub fn modulus(): u8 { return _.m; }
    pub fn isZero(target: u8): bool { return target == 0; }
    pub fn add(lhs: u8, rhs: u8): u8 { return vanillaAddU8(_.m, lhs, rhs); }
    pub fn dbl(target: u8): u8 { return vanillaDblU8(_.m, target); }
    pub fn sub(lhs: u8, rhs: u8): u8 { return vanillaSubU8(_.m, lhs, rhs); }
    pub fn neg(target: u8): u8 { return vanillaNegU8(_.m, target); }
    pub fn mul(lhs: u8, rhs: u8): u8 { return @as(u8, @truncate(wmulU8(lhs, rhs) % extendU8(_.m))); }
    pub fn sqr(target: u8): u8 { return @as(u8, @truncate(wsqrU8(target) % extendU8(_.m))); }
    pub fn inv(target: u8): u8? { return invmU8(target, _.m); }
    pub fn pow(base: u8, exp_in: u8): u8 {
        if (exp_in == 1) { return base; }
        if (exp_in == 2) { return _.sqr(base); }
        let multi = base;
        let exp = exp_in;
        let result = _.transform(1);
        while (exp > 0) {
            if ((exp & 1) != 0) { result = _.mul(result, multi); }
            multi = _.sqr(multi);
            exp >>= 1;
        }
        return result;
    }
}

/// Plain modular reducer for `u16` keeping values in `[0, modulus)`.
pub struct VanillaU16 {
    m: u16;

    pub static fn new(m: u16): VanillaU16 { return VanillaU16 { m: m }; }
    pub fn transform(target: u16): u16 { return target % _.m; }
    pub fn check(target: u16): bool { return target < _.m; }
    pub fn residue(target: u16): u16 { return target; }
    pub fn modulus(): u16 { return _.m; }
    pub fn isZero(target: u16): bool { return target == 0; }
    pub fn add(lhs: u16, rhs: u16): u16 { return vanillaAddU16(_.m, lhs, rhs); }
    pub fn dbl(target: u16): u16 { return vanillaDblU16(_.m, target); }
    pub fn sub(lhs: u16, rhs: u16): u16 { return vanillaSubU16(_.m, lhs, rhs); }
    pub fn neg(target: u16): u16 { return vanillaNegU16(_.m, target); }
    pub fn mul(lhs: u16, rhs: u16): u16 { return @as(u16, @truncate(wmulU16(lhs, rhs) % extendU16(_.m))); }
    pub fn sqr(target: u16): u16 { return @as(u16, @truncate(wsqrU16(target) % extendU16(_.m))); }
    pub fn inv(target: u16): u16? { return invmU16(target, _.m); }
    pub fn pow(base: u16, exp_in: u16): u16 {
        if (exp_in == 1) { return base; }
        if (exp_in == 2) { return _.sqr(base); }
        let multi = base;
        let exp = exp_in;
        let result = _.transform(1);
        while (exp > 0) {
            if ((exp & 1) != 0) { result = _.mul(result, multi); }
            multi = _.sqr(multi);
            exp >>= 1;
        }
        return result;
    }
}

/// Plain modular reducer for `u32` keeping values in `[0, modulus)`.
pub struct VanillaU32 {
    m: u32;

    pub static fn new(m: u32): VanillaU32 { return VanillaU32 { m: m }; }
    pub fn transform(target: u32): u32 { return target % _.m; }
    pub fn check(target: u32): bool { return target < _.m; }
    pub fn residue(target: u32): u32 { return target; }
    pub fn modulus(): u32 { return _.m; }
    pub fn isZero(target: u32): bool { return target == 0; }
    pub fn add(lhs: u32, rhs: u32): u32 { return vanillaAddU32(_.m, lhs, rhs); }
    pub fn dbl(target: u32): u32 { return vanillaDblU32(_.m, target); }
    pub fn sub(lhs: u32, rhs: u32): u32 { return vanillaSubU32(_.m, lhs, rhs); }
    pub fn neg(target: u32): u32 { return vanillaNegU32(_.m, target); }
    pub fn mul(lhs: u32, rhs: u32): u32 { return @as(u32, @truncate(wmulU32(lhs, rhs) % extendU32(_.m))); }
    pub fn sqr(target: u32): u32 { return @as(u32, @truncate(wsqrU32(target) % extendU32(_.m))); }
    pub fn inv(target: u32): u32? { return invmU32(target, _.m); }
    pub fn pow(base: u32, exp_in: u32): u32 {
        if (exp_in == 1) { return base; }
        if (exp_in == 2) { return _.sqr(base); }
        let multi = base;
        let exp = exp_in;
        let result = _.transform(1);
        while (exp > 0) {
            if ((exp & 1) != 0) { result = _.mul(result, multi); }
            multi = _.sqr(multi);
            exp >>= 1;
        }
        return result;
    }
}

/// Plain modular reducer for `u64` keeping values in `[0, modulus)`.
pub struct VanillaU64 {
    m: u64;

    pub static fn new(m: u64): VanillaU64 { return VanillaU64 { m: m }; }
    pub fn transform(target: u64): u64 { return target % _.m; }
    pub fn check(target: u64): bool { return target < _.m; }
    pub fn residue(target: u64): u64 { return target; }
    pub fn modulus(): u64 { return _.m; }
    pub fn isZero(target: u64): bool { return target == 0; }
    pub fn add(lhs: u64, rhs: u64): u64 { return vanillaAddU64(_.m, lhs, rhs); }
    pub fn dbl(target: u64): u64 { return vanillaDblU64(_.m, target); }
    pub fn sub(lhs: u64, rhs: u64): u64 { return vanillaSubU64(_.m, lhs, rhs); }
    pub fn neg(target: u64): u64 { return vanillaNegU64(_.m, target); }
    pub fn mul(lhs: u64, rhs: u64): u64 { return @as(u64, @truncate(wmulU64(lhs, rhs) % extendU64(_.m))); }
    pub fn sqr(target: u64): u64 { return @as(u64, @truncate(wsqrU64(target) % extendU64(_.m))); }
    pub fn inv(target: u64): u64? { return invmU64(target, _.m); }
    pub fn pow(base: u64, exp_in: u64): u64 {
        if (exp_in == 1) { return base; }
        if (exp_in == 2) { return _.sqr(base); }
        let multi = base;
        let exp = exp_in;
        let result = _.transform(1);
        while (exp > 0) {
            if ((exp & 1) != 0) { result = _.mul(result, multi); }
            multi = _.sqr(multi);
            exp >>= 1;
        }
        return result;
    }
}

/// Plain modular reducer for `u128` keeping values in `[0, modulus)`.
pub struct VanillaU128 {
    m: u128;

    pub static fn new(m: u128): VanillaU128 { return VanillaU128 { m: m }; }
    pub fn transform(target: u128): u128 { return target % _.m; }
    pub fn check(target: u128): bool { return target < _.m; }
    pub fn residue(target: u128): u128 { return target; }
    pub fn modulus(): u128 { return _.m; }
    pub fn isZero(target: u128): bool { return target == 0; }
    pub fn add(lhs: u128, rhs: u128): u128 { return vanillaAddU128(_.m, lhs, rhs); }
    pub fn dbl(target: u128): u128 { return vanillaDblU128(_.m, target); }
    pub fn sub(lhs: u128, rhs: u128): u128 { return vanillaSubU128(_.m, lhs, rhs); }
    pub fn neg(target: u128): u128 { return vanillaNegU128(_.m, target); }
    pub fn mul(lhs: u128, rhs: u128): u128 { return udouble.wideningMul(lhs, rhs).remWord(_.m); }
    pub fn sqr(target: u128): u128 { return udouble.wideningSquare(target).remWord(_.m); }
    pub fn inv(target: u128): u128? { return invmU128(target, _.m); }
    pub fn pow(base: u128, exp_in: u128): u128 {
        if (exp_in == 1) { return base; }
        if (exp_in == 2) { return _.sqr(base); }
        let multi = base;
        let exp = exp_in;
        let result = _.transform(1);
        while (exp > 0) {
            if ((exp & 1) != 0) { result = _.mul(result, multi); }
            multi = _.sqr(multi);
            exp >>= 1;
        }
        return result;
    }
}

// ============================================================================
// Generic ReducedInt<T, R> (ModularInteger implementation)
// ============================================================================

/// An integer in a modulo ring `Z/mZ` backed by reducer `R`.
pub struct ReducedInt<T, R> {
    a: T;
    r: R;

    /// Converts `n` into the modulo ring `Z/mZ` using reducer `R.new(m)`.
    pub static fn new(n: T, m: T): ReducedInt<T, R> {
        const r = R.new(m);
        return ReducedInt<T, R> { a: r.transform(n), r: r };
    }

    /// Constructs from an already-initialized reducer `r` and raw integer `n`.
    pub static fn fromReducer(n: T, r: R): ReducedInt<T, R> {
        return ReducedInt<T, R> { a: r.transform(n), r: r };
    }

    /// Returns the internal reduced representation.
    pub fn repr(): T { return _.a; }

    /// Returns the modulus of the ring.
    pub fn modulus(): T { return _.r.modulus(); }

    /// Returns the normalized residue in `[0, modulus)`.
    pub fn residue(): T { return _.r.residue(_.a); }

    /// Checks whether the residue is zero.
    pub fn isZero(): bool { return _.r.isZero(_.a); }

    /// Converts another integer `n` into the same ring without re-initializing the reducer.
    pub fn convert(n: T): ReducedInt<T, R> {
        return ReducedInt<T, R> { a: _.r.transform(n), r: _.r };
    }

    /// Modular equality check.
    pub fn eql(rhs: ReducedInt<T, R>): bool {
        return _.a == rhs.a;
    }

    /// Modular addition `self + rhs`.
    pub fn add(rhs: ReducedInt<T, R>): ReducedInt<T, R> {
        return ReducedInt<T, R> { a: _.r.add(_.a, rhs.a), r: _.r };
    }

    /// Modular addition with a plain integer `self + rhs`.
    pub fn addVal(rhs: T): ReducedInt<T, R> {
        return ReducedInt<T, R> { a: _.r.add(_.a, _.r.transform(rhs)), r: _.r };
    }

    /// In-place modular addition `self += rhs`.
    pub fn addAssign(*_, rhs: ReducedInt<T, R>) {
        _.a = _.r.add(_.a, rhs.a);
    }

    /// Modular subtraction `self - rhs`.
    pub fn sub(rhs: ReducedInt<T, R>): ReducedInt<T, R> {
        return ReducedInt<T, R> { a: _.r.sub(_.a, rhs.a), r: _.r };
    }

    /// Modular subtraction with a plain integer `self - rhs`.
    pub fn subVal(rhs: T): ReducedInt<T, R> {
        return ReducedInt<T, R> { a: _.r.sub(_.a, _.r.transform(rhs)), r: _.r };
    }

    /// In-place modular subtraction `self -= rhs`.
    pub fn subAssign(*_, rhs: ReducedInt<T, R>) {
        _.a = _.r.sub(_.a, rhs.a);
    }

    /// Modular negation `-self`.
    pub fn neg(): ReducedInt<T, R> {
        return ReducedInt<T, R> { a: _.r.neg(_.a), r: _.r };
    }

    /// Modular doubling `self + self`.
    pub fn double(): ReducedInt<T, R> {
        return ReducedInt<T, R> { a: _.r.dbl(_.a), r: _.r };
    }

    /// Modular multiplication `self * rhs`.
    pub fn mul(rhs: ReducedInt<T, R>): ReducedInt<T, R> {
        return ReducedInt<T, R> { a: _.r.mul(_.a, rhs.a), r: _.r };
    }

    /// Modular multiplication with a plain integer `self * rhs`.
    pub fn mulVal(rhs: T): ReducedInt<T, R> {
        return ReducedInt<T, R> { a: _.r.mul(_.a, _.r.transform(rhs)), r: _.r };
    }

    /// In-place modular multiplication `self *= rhs`.
    pub fn mulAssign(*_, rhs: ReducedInt<T, R>) {
        _.a = _.r.mul(_.a, rhs.a);
    }

    /// Modular squaring `self * self`.
    pub fn square(): ReducedInt<T, R> {
        return ReducedInt<T, R> { a: _.r.sqr(_.a), r: _.r };
    }

    /// Modular inverse `self^-1`, or `null` if not invertible.
    pub fn inv(): ReducedInt<T, R>? {
        const inv_a = _.r.inv(_.a) ?? return null;
        return ReducedInt<T, R> { a: inv_a, r: _.r };
    }

    /// Modular division `self * rhs^-1`, returning `null` if `rhs` is not invertible.
    pub fn div(rhs: ReducedInt<T, R>): ReducedInt<T, R>? {
        const inv_rhs = _.r.inv(rhs.a) ?? return null;
        return ReducedInt<T, R> { a: _.r.mul(_.a, inv_rhs), r: _.r };
    }

    /// Modular exponentiation `self^exp`.
    pub fn pow(exp: T): ReducedInt<T, R> {
        return ReducedInt<T, R> { a: _.r.pow(_.a, exp), r: _.r };
    }
}
