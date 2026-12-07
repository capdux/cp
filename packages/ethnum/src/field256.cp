// 256-bit prime field arithmetic (`PrimeField256`) for Ethereum curves (secp256k1, BN254)
// and arbitrary 256-bit odd prime moduli, built on `U256`, `U512`, and `divmod_knuth`.

import { U256 } from "./u256.cp";
import {
    addMod256,
    subMod256,
    mulMod256,
    expMod256,
    invMod256,
} from "./divmod_knuth.cp";

/// secp256k1 base field prime `p = 2^256 - 2^32 - 977`.
pub const SECP256K1_P: U256 = U256.fromU64Words(
    0xFFFFFFFFFFFFFFFF,
    0xFFFFFFFFFFFFFFFF,
    0xFFFFFFFFFFFFFFFF,
    0xFFFFFFFEFFFFFC2F,
);

/// secp256k1 scalar field order `n`.
pub const SECP256K1_N: U256 = U256.fromU64Words(
    0xFFFFFFFFFFFFFFFF,
    0xFFFFFFFFFFFFFFFE,
    0xBAAEDCE6AF48A03B,
    0xBFD25E8CD0364141,
);

/// BN254 (alt_bn128, EIP-196/197) base field prime `Fq`.
pub const BN254_FQ: U256 = U256.fromU64Words(
    0x30644E72E131A029,
    0xB85045B68181585D,
    0x97816A916871CA8D,
    0x3C208C16D87CFD47,
);

/// BN254 (alt_bn128, EIP-196/197) scalar field prime `Fr`.
pub const BN254_FR: U256 = U256.fromU64Words(
    0x30644E72E131A029,
    0xB85045B68181585D,
    0x2833E84879B97091,
    0x43E1F593F0000001,
);

/// Parameterized 256-bit prime field `F_p` supporting full modular arithmetic,
/// inversion, division, exponentiation, Legendre symbol, and modular square roots.
pub struct PrimeField256 {
    modulus: U256,

    /// Construct a prime field modulo `p` (returns `null` if `p < 2`).
    pub static fn init(p: U256): PrimeField256? {
        if (p.lt(U256.new(2))) {
            return null;
        }
        return PrimeField256{ .modulus = p };
    }

    /// Pre-configured secp256k1 base field `F_p`.
    pub static fn secp256k1(): PrimeField256 {
        return PrimeField256{ .modulus = SECP256K1_P };
    }

    /// Pre-configured secp256k1 scalar field `F_n`.
    pub static fn secp256k1Scalar(): PrimeField256 {
        return PrimeField256{ .modulus = SECP256K1_N };
    }

    /// Pre-configured BN254 base field `F_q`.
    pub static fn bn254Fq(): PrimeField256 {
        return PrimeField256{ .modulus = BN254_FQ };
    }

    /// Pre-configured BN254 scalar field `F_r`.
    pub static fn bn254Fr(): PrimeField256 {
        return PrimeField256{ .modulus = BN254_FR };
    }

    /// Reduce an arbitrary `U256` into the canonical range `0..modulus`.
    pub fn reduce(a: U256): U256 {
        return a.wrappingRem(_.modulus);
    }

    /// Return `true` if `a` is already in canonical reduced form (`a < modulus`).
    pub fn isCanonical(a: U256): bool {
        return a.lt(_.modulus);
    }

    /// Field addition `(a + b) mod p`.
    pub fn add(a: U256, b: U256): U256 {
        return addMod256(a, b, _.modulus);
    }

    /// Field subtraction `(a - b) mod p`.
    pub fn sub(a: U256, b: U256): U256 {
        return subMod256(a, b, _.modulus);
    }

    /// Field additive inverse `(-a) mod p`.
    pub fn neg(a: U256): U256 {
        const r = _.reduce(a);
        if (r.isZero()) {
            return U256.ZERO;
        }
        return _.modulus.wrappingSub(r);
    }

    /// Field doubling `(2 * a) mod p`.
    pub fn double(a: U256): U256 {
        return _.add(a, a);
    }

    /// Field multiplication `(a * b) mod p`.
    pub fn mul(a: U256, b: U256): U256 {
        return mulMod256(a, b, _.modulus);
    }

    /// Field squaring `(a^2) mod p`.
    pub fn square(a: U256): U256 {
        const r = _.reduce(a);
        return mulMod256(r, r, _.modulus);
    }

    /// Field exponentiation `(a^exp) mod p`.
    pub fn pow(a: U256, exp: U256): U256 {
        return expMod256(a, exp, _.modulus);
    }

    /// Field multiplicative inverse `a^(-1) mod p`, or `null` if `a == 0 (mod p)` or not coprime.
    pub fn inv(a: U256): U256? {
        return invMod256(a, _.modulus);
    }

    /// Field division `(a * b^(-1)) mod p`, or `null` if `b` is not invertible.
    pub fn div(a: U256, b: U256): U256? {
        const b_inv = _.inv(b) ?? return null;
        return _.mul(a, b_inv);
    }

    /// Compute the Legendre symbol `(a / p)` for an odd prime `p`:
    /// returns `0` if `a == 0 (mod p)`, `1` if `a` is a quadratic residue, `-1` if non-residue.
    pub fn legendre(a: U256): i8 {
        const r = _.reduce(a);
        if (r.isZero()) {
            return 0;
        }
        const exp = _.modulus.wrappingSub(U256.ONE).wrappingShr(1);
        const res = _.pow(r, exp);
        if (res.eql(U256.ONE)) {
            return 1;
        }
        return -1;
    }

    /// Return `true` if `a` has a square root modulo `p` (for odd prime `p`).
    pub fn isQuadraticResidue(a: U256): bool {
        return _.legendre(a) >= 0;
    }

    /// Compute a square root `r` such that `r^2 == a (mod p)` for primes with `p ≡ 3 (mod 4)`
    /// (such as `secp256k1` and `BN254_FQ`), or `null` if `a` is not a quadratic residue or `p % 4 != 3`.
    pub fn sqrtMod3Mod4(a: U256): U256? {
        if ((_.modulus.asU8() & 3) != 3) {
            return null;
        }
        const r = _.reduce(a);
        if (r.isZero()) {
            return U256.ZERO;
        }
        // exp = (p + 1) / 4 = ((p - 3) / 4) + 1 (overflow-free even when p is near 2^256)
        const exp = _.modulus.wrappingSub(U256.new(3)).wrappingShr(2).wrappingAdd(U256.ONE);
        const cand = _.pow(r, exp);
        if (_.square(cand).eql(r)) {
            return cand;
        }
        return null;
    }

    /// Batch inversion of a slice of field elements using Montgomery's trick (1 inversion + 3(n-1) muls).
    /// Returns `false` if any input element is zero (not invertible).
    pub fn batchInvert(inputs: []const U256, outputs: []U256): bool {
        if (inputs.len != outputs.len) {
            return false;
        }
        if (inputs.len == 0) {
            return true;
        }
        let acc = U256.ONE;
        for (i of 0..inputs.len) {
            const v = _.reduce(inputs[i]);
            if (v.isZero()) {
                return false;
            }
            outputs[i] = acc;
            acc = _.mul(acc, v);
        }
        let inv_acc = _.inv(acc) ?? return false;
        let idx: usize = inputs.len;
        while (idx > 0) {
            idx -= 1;
            const orig = _.reduce(inputs[idx]);
            outputs[idx] = _.mul(outputs[idx], inv_acc);
            inv_acc = _.mul(inv_acc, orig);
        }
        return true;
    }

    /// Compute inner product `sum_i (a[i] * b[i]) mod p`.
    pub fn dotProduct(a: []const U256, b: []const U256): U256 {
        const n = @min(a.len, b.len);
        let acc = U256.ZERO;
        for (i of 0..n) {
            acc = _.add(acc, _.mul(a[i], b[i]));
        }
        return acc;
    }

    /// Evaluate polynomial `coeffs[0] + coeffs[1]*x + ... + coeffs[k]*x^k (mod p)` via Horner's method.
    pub fn evalPoly(coeffs: []const U256, x: U256): U256 {
        if (coeffs.len == 0) {
            return U256.ZERO;
        }
        let acc = U256.ZERO;
        let idx: usize = coeffs.len;
        while (idx > 0) {
            idx -= 1;
            acc = _.add(_.mul(acc, x), coeffs[idx]);
        }
        return acc;
    }
}
