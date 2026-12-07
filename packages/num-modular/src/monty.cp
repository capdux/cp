// Montgomery modular reduction (`Montgomery` + `FixedMontgomery32`/`64`).
// Ported 1:1 from crates.io/num-modular@0.7.0 (`src/monty.rs`).

import { udouble } from "./double.cp";
import {
    extendU8, lowU8, highU8, mergeU8, wmulU8, wsqrU8, nremU8,
    extendU16, lowU16, highU16, mergeU16, wmulU16, wsqrU16, nremU16,
    extendU32, lowU32, highU32, mergeU32, wmulU32, wsqrU32, nremU32,
    extendU64, lowU64, highU64, mergeU64, wmulU64, wsqrU64, nremU64,
    extendU128, lowU128, highU128, mergeU128, wmulU128, wsqrU128, nremU128,
} from "./word.cp";
import { invmU8, invmU16, invmU32, invmU64, invmU128, powmU32, powmU64 } from "./prim.cp";
import {
    vanillaAddU8, vanillaDblU8, vanillaSubU8, vanillaNegU8,
    vanillaAddU16, vanillaDblU16, vanillaSubU16, vanillaNegU16,
    vanillaAddU32, vanillaDblU32, vanillaSubU32, vanillaNegU32,
    vanillaAddU64, vanillaDblU64, vanillaSubU64, vanillaNegU64,
    vanillaAddU128, vanillaDblU128, vanillaSubU128, vanillaNegU128,
} from "./reduced.cp";

// Entry i contains `(2i + 1)^(-1) mod 256`.
const BINV_TABLE: [128]u8 = [
    0x01, 0xAB, 0xCD, 0xB7, 0x39, 0xA3, 0xC5, 0xEF, 0xF1, 0x1B, 0x3D, 0xA7, 0x29, 0x13, 0x35, 0xDF,
    0xE1, 0x8B, 0xAD, 0x97, 0x19, 0x83, 0xA5, 0xCF, 0xD1, 0xFB, 0x1D, 0x87, 0x09, 0xF3, 0x15, 0xBF,
    0xC1, 0x6B, 0x8D, 0x77, 0xF9, 0x63, 0x85, 0xAF, 0xB1, 0xDB, 0xFD, 0x67, 0xE9, 0xD3, 0xF5, 0x9F,
    0xA1, 0x4B, 0x6D, 0x57, 0xD9, 0x43, 0x65, 0x8F, 0x91, 0xBB, 0xDD, 0x47, 0xC9, 0xB3, 0xD5, 0x7F,
    0x81, 0x2B, 0x4D, 0x37, 0xB9, 0x23, 0x45, 0x6F, 0x71, 0x9B, 0xBD, 0x27, 0xA9, 0x93, 0xB5, 0x5F,
    0x61, 0x0B, 0x2D, 0x17, 0x99, 0x03, 0x25, 0x4F, 0x51, 0x7B, 0x9D, 0x07, 0x89, 0x73, 0x95, 0x3F,
    0x41, 0xEB, 0x0D, 0xF7, 0x79, 0xE3, 0x05, 0x2F, 0x31, 0x5B, 0x7D, 0xE7, 0x69, 0x53, 0x75, 0x1F,
    0x21, 0xCB, 0xED, 0xD7, 0x59, 0xC3, 0xE5, 0x0F, 0x11, 0x3B, 0x5D, 0xC7, 0x49, 0x33, 0x55, 0xFF,
];

/// Computes `-(m^-1) mod 2^8` for odd `m`.
pub fn neginvU8(m: u8): u8 {
    const inv_val = BINV_TABLE[@as(usize, (m >> 1) & 0x7F)];
    return 0 -% inv_val;
}

/// Computes `-(m^-1) mod 2^16` via Hensel lifting for odd `m`.
pub fn neginvU16(m: u16): u16 {
    let inv_val: u16 = @as(u16, BINV_TABLE[@as(usize, (m >> 1) & 0x7F)]);
    inv_val = (2 -% (inv_val *% m)) *% inv_val;
    return 0 -% inv_val;
}

/// Computes `-(m^-1) mod 2^32` via Hensel lifting for odd `m`.
pub fn neginvU32(m: u32): u32 {
    let inv_val: u32 = @as(u32, BINV_TABLE[@as(usize, (m >> 1) & 0x7F)]);
    inv_val = (2 -% (inv_val *% m)) *% inv_val;
    inv_val = (2 -% (inv_val *% m)) *% inv_val;
    return 0 -% inv_val;
}

/// Computes `-(m^-1) mod 2^64` via Hensel lifting for odd `m`.
pub fn neginvU64(m: u64): u64 {
    let inv_val: u64 = @as(u64, BINV_TABLE[@as(usize, (m >> 1) & 0x7F)]);
    inv_val = (2 -% (inv_val *% m)) *% inv_val;
    inv_val = (2 -% (inv_val *% m)) *% inv_val;
    inv_val = (2 -% (inv_val *% m)) *% inv_val;
    return 0 -% inv_val;
}

/// Computes `-(m^-1) mod 2^128` via Hensel lifting for odd `m`.
pub fn neginvU128(m: u128): u128 {
    let inv_val: u128 = @as(u128, BINV_TABLE[@as(usize, (m >> 1) & 0x7F)]);
    inv_val = (2 -% (inv_val *% m)) *% inv_val;
    inv_val = (2 -% (inv_val *% m)) *% inv_val;
    inv_val = (2 -% (inv_val *% m)) *% inv_val;
    inv_val = (2 -% (inv_val *% m)) *% inv_val;
    return 0 -% inv_val;
}

// ============================================================================
// Montgomery Reducers (u8, u16, u32, u64, u128)
// ============================================================================

/// Montgomery modular reducer for odd `u8` moduli.
pub struct MontgomeryU8 {
    m: u8;
    inv_val: u8;

    pub static fn new(m: u8): MontgomeryU8 {
        return MontgomeryU8 { m: m, inv_val: neginvU8(m) };
    }

    pub fn reduce(monty: u16): u8 {
        const tm = lowU8(monty) *% _.inv_val;
        const add_res = @addWithOverflow(monty, wmulU8(tm, _.m));
        const t = highU8(add_res[0]);
        if (add_res[1] != 0) { return t +% (0 -% _.m); }
        if (t >= _.m) { return t - _.m; }
        return t;
    }

    pub fn transform(target: u8): u8 {
        if (target == 0) { return 0; }
        return nremU8(mergeU8(0, target), _.m);
    }
    pub fn check(target: u8): bool { return target < _.m; }
    pub fn residue(target: u8): u8 { return _.reduce(extendU8(target)); }
    pub fn modulus(): u8 { return _.m; }
    pub fn isZero(target: u8): bool { return target == 0; }
    pub fn add(lhs: u8, rhs: u8): u8 { return vanillaAddU8(_.m, lhs, rhs); }
    pub fn dbl(target: u8): u8 { return vanillaDblU8(_.m, target); }
    pub fn sub(lhs: u8, rhs: u8): u8 { return vanillaSubU8(_.m, lhs, rhs); }
    pub fn neg(target: u8): u8 { return vanillaNegU8(_.m, target); }
    pub fn mul(lhs: u8, rhs: u8): u8 { return _.reduce(wmulU8(lhs, rhs)); }
    pub fn sqr(target: u8): u8 { return _.reduce(wsqrU8(target)); }
    pub fn inv(target: u8): u8? {
        const v = invmU8(_.residue(target), _.m) ?? return null;
        return _.transform(v);
    }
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

/// Montgomery modular reducer for odd `u16` moduli.
pub struct MontgomeryU16 {
    m: u16;
    inv_val: u16;

    pub static fn new(m: u16): MontgomeryU16 {
        return MontgomeryU16 { m: m, inv_val: neginvU16(m) };
    }

    pub fn reduce(monty: u32): u16 {
        const tm = lowU16(monty) *% _.inv_val;
        const add_res = @addWithOverflow(monty, wmulU16(tm, _.m));
        const t = highU16(add_res[0]);
        if (add_res[1] != 0) { return t +% (0 -% _.m); }
        if (t >= _.m) { return t - _.m; }
        return t;
    }

    pub fn transform(target: u16): u16 {
        if (target == 0) { return 0; }
        return nremU16(mergeU16(0, target), _.m);
    }
    pub fn check(target: u16): bool { return target < _.m; }
    pub fn residue(target: u16): u16 { return _.reduce(extendU16(target)); }
    pub fn modulus(): u16 { return _.m; }
    pub fn isZero(target: u16): bool { return target == 0; }
    pub fn add(lhs: u16, rhs: u16): u16 { return vanillaAddU16(_.m, lhs, rhs); }
    pub fn dbl(target: u16): u16 { return vanillaDblU16(_.m, target); }
    pub fn sub(lhs: u16, rhs: u16): u16 { return vanillaSubU16(_.m, lhs, rhs); }
    pub fn neg(target: u16): u16 { return vanillaNegU16(_.m, target); }
    pub fn mul(lhs: u16, rhs: u16): u16 { return _.reduce(wmulU16(lhs, rhs)); }
    pub fn sqr(target: u16): u16 { return _.reduce(wsqrU16(target)); }
    pub fn inv(target: u16): u16? {
        const v = invmU16(_.residue(target), _.m) ?? return null;
        return _.transform(v);
    }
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

/// Montgomery modular reducer for odd `u32` moduli.
pub struct MontgomeryU32 {
    m: u32;
    inv_val: u32;

    pub static fn new(m: u32): MontgomeryU32 {
        return MontgomeryU32 { m: m, inv_val: neginvU32(m) };
    }

    pub fn reduce(monty: u64): u32 {
        const tm = lowU32(monty) *% _.inv_val;
        const add_res = @addWithOverflow(monty, wmulU32(tm, _.m));
        const t = highU32(add_res[0]);
        if (add_res[1] != 0) { return t +% (0 -% _.m); }
        if (t >= _.m) { return t - _.m; }
        return t;
    }

    pub fn transform(target: u32): u32 {
        if (target == 0) { return 0; }
        return nremU32(mergeU32(0, target), _.m);
    }
    pub fn check(target: u32): bool { return target < _.m; }
    pub fn residue(target: u32): u32 { return _.reduce(extendU32(target)); }
    pub fn modulus(): u32 { return _.m; }
    pub fn isZero(target: u32): bool { return target == 0; }
    pub fn add(lhs: u32, rhs: u32): u32 { return vanillaAddU32(_.m, lhs, rhs); }
    pub fn dbl(target: u32): u32 { return vanillaDblU32(_.m, target); }
    pub fn sub(lhs: u32, rhs: u32): u32 { return vanillaSubU32(_.m, lhs, rhs); }
    pub fn neg(target: u32): u32 { return vanillaNegU32(_.m, target); }
    pub fn mul(lhs: u32, rhs: u32): u32 { return _.reduce(wmulU32(lhs, rhs)); }
    pub fn sqr(target: u32): u32 { return _.reduce(wsqrU32(target)); }
    pub fn inv(target: u32): u32? {
        const v = invmU32(_.residue(target), _.m) ?? return null;
        return _.transform(v);
    }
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

/// Montgomery modular reducer for odd `u64` moduli.
pub struct MontgomeryU64 {
    m: u64;
    inv_val: u64;

    pub static fn new(m: u64): MontgomeryU64 {
        return MontgomeryU64 { m: m, inv_val: neginvU64(m) };
    }

    pub fn reduce(monty: u128): u64 {
        const tm = lowU64(monty) *% _.inv_val;
        const add_res = @addWithOverflow(monty, wmulU64(tm, _.m));
        const t = highU64(add_res[0]);
        if (add_res[1] != 0) { return t +% (0 -% _.m); }
        if (t >= _.m) { return t - _.m; }
        return t;
    }

    pub fn transform(target: u64): u64 {
        if (target == 0) { return 0; }
        return nremU64(mergeU64(0, target), _.m);
    }
    pub fn check(target: u64): bool { return target < _.m; }
    pub fn residue(target: u64): u64 { return _.reduce(extendU64(target)); }
    pub fn modulus(): u64 { return _.m; }
    pub fn isZero(target: u64): bool { return target == 0; }
    pub fn add(lhs: u64, rhs: u64): u64 { return vanillaAddU64(_.m, lhs, rhs); }
    pub fn dbl(target: u64): u64 { return vanillaDblU64(_.m, target); }
    pub fn sub(lhs: u64, rhs: u64): u64 { return vanillaSubU64(_.m, lhs, rhs); }
    pub fn neg(target: u64): u64 { return vanillaNegU64(_.m, target); }
    pub fn mul(lhs: u64, rhs: u64): u64 { return _.reduce(wmulU64(lhs, rhs)); }
    pub fn sqr(target: u64): u64 { return _.reduce(wsqrU64(target)); }
    pub fn inv(target: u64): u64? {
        const v = invmU64(_.residue(target), _.m) ?? return null;
        return _.transform(v);
    }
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

/// Montgomery modular reducer for odd `u128` moduli.
pub struct MontgomeryU128 {
    m: u128;
    inv_val: u128;

    pub static fn new(m: u128): MontgomeryU128 {
        return MontgomeryU128 { m: m, inv_val: neginvU128(m) };
    }

    pub fn reduce(monty: udouble): u128 {
        const tm = lowU128(monty) *% _.inv_val;
        const add_res = monty.overflowingAdd(wmulU128(tm, _.m));
        const t = highU128(add_res.val);
        if (add_res.overflow) { return t +% (0 -% _.m); }
        if (t >= _.m) { return t - _.m; }
        return t;
    }

    pub fn transform(target: u128): u128 {
        if (target == 0) { return 0; }
        return nremU128(mergeU128(0, target), _.m);
    }
    pub fn check(target: u128): bool { return target < _.m; }
    pub fn residue(target: u128): u128 { return _.reduce(extendU128(target)); }
    pub fn modulus(): u128 { return _.m; }
    pub fn isZero(target: u128): bool { return target == 0; }
    pub fn add(lhs: u128, rhs: u128): u128 { return vanillaAddU128(_.m, lhs, rhs); }
    pub fn dbl(target: u128): u128 { return vanillaDblU128(_.m, target); }
    pub fn sub(lhs: u128, rhs: u128): u128 { return vanillaSubU128(_.m, lhs, rhs); }
    pub fn neg(target: u128): u128 { return vanillaNegU128(_.m, target); }
    pub fn mul(lhs: u128, rhs: u128): u128 { return _.reduce(wmulU128(lhs, rhs)); }
    pub fn sqr(target: u128): u128 { return _.reduce(wsqrU128(target)); }
    pub fn inv(target: u128): u128? {
        const v = invmU128(_.residue(target), _.m) ?? return null;
        return _.transform(v);
    }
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
// FixedMontgomery32 & FixedMontgomery64 (precomputed N0 & R^2)
// ============================================================================

/// Montgomery reducer for 32-bit operands with precomputed `N0` and `R^2 mod P`.
pub struct FixedMontgomery32 {
    m: u32;
    n0: u32;
    r2: u32;

    pub static fn new(p: u32): FixedMontgomery32 {
        return FixedMontgomery32 {
            m: p,
            n0: neginvU32(p),
            r2: powmU32(2, 64, p),
        };
    }

    pub fn reduce(monty: u64): u32 {
        const tm = @as(u32, @truncate(monty)) *% _.n0;
        const add_res = @addWithOverflow(monty, @as(u64, tm) * @as(u64, _.m));
        const t = @as(u32, @truncate(add_res[0] >> 32));
        if (add_res[1] != 0) { return t +% (0 -% _.m); }
        if (t >= _.m) { return t - _.m; }
        return t;
    }

    pub fn transform(target: u32): u32 {
        if (target == 0) { return 0; }
        return _.reduce(@as(u64, target) * @as(u64, _.r2));
    }
    pub fn residue(target: u32): u32 {
        if (target == 0) { return 0; }
        return _.reduce(@as(u64, target));
    }
    pub fn check(target: u32): bool { return target < _.m; }
    pub fn modulus(): u32 { return _.m; }
    pub fn isZero(target: u32): bool { return target == 0; }
    pub fn add(lhs: u32, rhs: u32): u32 { return vanillaAddU32(_.m, lhs, rhs); }
    pub fn dbl(target: u32): u32 { return vanillaDblU32(_.m, target); }
    pub fn sub(lhs: u32, rhs: u32): u32 { return vanillaSubU32(_.m, lhs, rhs); }
    pub fn neg(target: u32): u32 { return vanillaNegU32(_.m, target); }
    pub fn mul(lhs: u32, rhs: u32): u32 { return _.reduce(@as(u64, lhs) * @as(u64, rhs)); }
    pub fn sqr(target: u32): u32 { return _.reduce(@as(u64, target) * @as(u64, target)); }
    pub fn inv(target: u32): u32? {
        const inv_plain = invmU32(_.residue(target), _.m) ?? return null;
        if (inv_plain == 0) { return 0; }
        return _.reduce(@as(u64, inv_plain) * @as(u64, _.r2));
    }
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

/// Montgomery reducer for 64-bit operands with precomputed `N0` and `R^2 mod P`.
pub struct FixedMontgomery64 {
    m: u64;
    n0: u64;
    r2: u64;

    pub static fn new(p: u64): FixedMontgomery64 {
        return FixedMontgomery64 {
            m: p,
            n0: neginvU64(p),
            r2: powmU64(2, 128, p),
        };
    }

    pub fn reduce(monty: u128): u64 {
        const tm = @as(u64, @truncate(monty)) *% _.n0;
        const add_res = @addWithOverflow(monty, @as(u128, tm) * @as(u128, _.m));
        const t = @as(u64, @truncate(add_res[0] >> 64));
        if (add_res[1] != 0) { return t +% (0 -% _.m); }
        if (t >= _.m) { return t - _.m; }
        return t;
    }

    pub fn transform(target: u64): u64 {
        if (target == 0) { return 0; }
        return _.reduce(@as(u128, target) * @as(u128, _.r2));
    }
    pub fn residue(target: u64): u64 {
        if (target == 0) { return 0; }
        return _.reduce(@as(u128, target));
    }
    pub fn check(target: u64): bool { return target < _.m; }
    pub fn modulus(): u64 { return _.m; }
    pub fn isZero(target: u64): bool { return target == 0; }
    pub fn add(lhs: u64, rhs: u64): u64 { return vanillaAddU64(_.m, lhs, rhs); }
    pub fn dbl(target: u64): u64 { return vanillaDblU64(_.m, target); }
    pub fn sub(lhs: u64, rhs: u64): u64 { return vanillaSubU64(_.m, lhs, rhs); }
    pub fn neg(target: u64): u64 { return vanillaNegU64(_.m, target); }
    pub fn mul(lhs: u64, rhs: u64): u64 { return _.reduce(@as(u128, lhs) * @as(u128, rhs)); }
    pub fn sqr(target: u64): u64 { return _.reduce(@as(u128, target) * @as(u128, target)); }
    pub fn inv(target: u64): u64? {
        const inv_plain = invmU64(_.residue(target), _.m) ?? return null;
        if (inv_plain == 0) { return 0; }
        return _.reduce(@as(u128, inv_plain) * @as(u128, _.r2));
    }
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
