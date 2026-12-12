// packages/p521/src/scalar.cp
// Ported from p521@0.14.1 `src/arithmetic/scalar.rs`
// NIST P-521 scalar field F_n where n is the 521-bit prime group order:
// n = 0x01fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffa51868783bf2f966b7fcc0148f709a5d03bb5c9b8899c47aebb6fb71e91386409

import { P521Error, U576 } from "./u576.cp";

/// NIST P-521 curve order `n`.
pub fn p521Order(): U576 {
    return U576.fromLimbs([
        0xBB6FB71E91386409,
        0x3BB5C9B8899C47AE,
        0x7FCC0148F709A5D0,
        0x51868783BF2F966B,
        0xFFFFFFFFFFFFFFFA,
        0xFFFFFFFFFFFFFFFF,
        0xFFFFFFFFFFFFFFFF,
        0xFFFFFFFFFFFFFFFF,
        0x00000000000001FF,
    ]);
}

/// Half of NIST P-521 order: `(n - 1) / 2` for BIP-0062 / low-S ECDSA normalization.
pub fn p521HalfOrder(): U576 {
    return p521Order().shr1();
}

/// Precomputed Montgomery parameters for P-521 scalar field F_n:
/// R = 2^576 mod n, R^2 = 2^1152 mod n, inv = -n^{-1} mod 2^64.
pub struct ScalarMontParams {
    modulus: U576;
    inv: u64;
    r: U576;
    r2: U576;

    pub static fn computeInv(m0: u64): u64 {
        let inv: u64 = 1;
        let i: usize = 0;
        while (i < 63) {
            inv = inv *% inv;
            inv = inv *% m0;
            i += 1;
        }
        return 0 -% inv;
    }

    pub static fn modReduceWide(wide: [18]u64, modulus: U576): U576 {
        let rem = U576.zero();
        let bit_idx: usize = 1152;
        while (bit_idx > 0) {
            bit_idx -= 1;
            let limb_idx = bit_idx >> 6;
            let b_idx: u6 = @intCast(bit_idx & 63);
            let b: u64 = (wide[limb_idx] >> b_idx) & 1;

            let top = (rem.limbs[8] >> 63) != 0;
            rem = rem.shl1();
            rem.limbs[0] |= b;
            if (top || rem.ge(modulus)) {
                rem = rem.subWrapping(modulus);
            }
        }
        return rem;
    }

    pub static fn init(): ScalarMontParams {
        let n = p521Order();
        let inv = ScalarMontParams.computeInv(n.limbs[0]);
        let r_wide: [18]u64 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0];
        let r = ScalarMontParams.modReduceWide(r_wide, n);
        let r2 = ScalarMontParams.modReduceWide(r.mulWide(r), n);
        return ScalarMontParams { modulus: n, inv: inv, r: r, r2: r2 };
    }

    pub fn montReduce(t_in: [18]u64): U576 {
        let t: [18]u64 = [
            t_in[0], t_in[1], t_in[2], t_in[3], t_in[4], t_in[5],
            t_in[6], t_in[7], t_in[8], t_in[9], t_in[10], t_in[11],
            t_in[12], t_in[13], t_in[14], t_in[15], t_in[16], t_in[17],
        ];
        let i: usize = 0;
        while (i < 9) {
            let k: u64 = t[i] *% _.inv;
            let carry: u128 = 0;
            let j: usize = 0;
            while (j < 9) {
                let prod: u128 = @as(u128, k) * @as(u128, _.modulus.limbs[j]) +
                    @as(u128, t[i + j]) + carry;
                t[i + j] = @truncate(prod);
                carry = prod >> 64;
                j += 1;
            }
            let pos: usize = i + 9;
            while (carry != 0 && pos < 18) {
                let sum: u128 = @as(u128, t[pos]) + carry;
                t[pos] = @truncate(sum);
                carry = sum >> 64;
                pos += 1;
            }
            i += 1;
        }
        let res = U576.fromLimbs([t[9], t[10], t[11], t[12], t[13], t[14], t[15], t[16], t[17]]);
        let sub_n = res.subWrapping(_.modulus);
        return res.ctSelect(sub_n, res.ge(_.modulus));
    }

    pub fn mul(a: U576, b: U576): U576 {
        let am = _.montReduce(a.mulWide(_.r2));
        let bm = _.montReduce(b.mulWide(_.r2));
        let pm = _.montReduce(am.mulWide(bm));
        let wide: [18]u64 = [pm.limbs[0], pm.limbs[1], pm.limbs[2], pm.limbs[3], pm.limbs[4], pm.limbs[5], pm.limbs[6], pm.limbs[7], pm.limbs[8], 0, 0, 0, 0, 0, 0, 0, 0, 0];
        return _.montReduce(wide);
    }

    pub fn pow(base: U576, exp: U576): U576 {
        let bm = _.montReduce(base.mulWide(_.r2));
        let acc = _.r;
        let bits = exp.numBits();
        let i: usize = bits;
        while (i > 0) {
            i -= 1;
            acc = _.montReduce(acc.mulWide(acc));
            if (exp.bit(i)) {
                acc = _.montReduce(acc.mulWide(bm));
            }
        }
        let wide: [18]u64 = [acc.limbs[0], acc.limbs[1], acc.limbs[2], acc.limbs[3], acc.limbs[4], acc.limbs[5], acc.limbs[6], acc.limbs[7], acc.limbs[8], 0, 0, 0, 0, 0, 0, 0, 0, 0];
        return _.montReduce(wide);
    }
}

/// Scalar element modulo NIST P-521 group order `n` (canonical representation in `[0, n-1]`).
pub struct Scalar {
    val: U576;

    pub static fn zero(): Scalar {
        return Scalar { val: U576.zero() };
    }

    pub static fn one(): Scalar {
        return Scalar { val: U576.one() };
    }

    pub static fn fromU64(v: u64): Scalar {
        return Scalar { val: U576.fromU64(v) };
    }

    pub static fn fromHex(hex_str: []const u8): P521Error!Scalar {
        let u = try U576.fromHex(hex_str);
        if (u.ge(p521Order())) return P521Error.OutOfRange;
        return Scalar { val: u };
    }

    /// Decode a canonical 66-byte big-endian scalar (rejects values >= n).
    pub static fn fromBytes(bytes: []const u8): P521Error!Scalar {
        let u = try U576.fromBeBytes66(bytes);
        if (u.ge(p521Order())) return P521Error.OutOfRange;
        return Scalar { val: u };
    }

    /// Reduce arbitrary big-endian bytes modulo `n` (used for hashes, RFC 6979, and hash-to-scalar).
    pub static fn fromBytesReduced(bytes: []const u8): Scalar {
        return Scalar { val: U576.reduceBeBytesMod(bytes, p521Order()) };
    }

    /// Reduce a 64-byte SHA-512 digest modulo `n` (FIPS 186-4: for P-521, 512 < 521 so no truncation needed!).
    pub static fn fromSha512Digest(digest: []const u8): Scalar {
        return Scalar.fromBytesReduced(digest);
    }

    pub fn toBytes(): [66]u8 {
        return _.val.toBeBytes66();
    }

    pub fn isZero(): bool {
        return _.val.isZero();
    }

    pub fn isOne(): bool {
        return _.val.eq(U576.one());
    }

    pub fn isOdd(): bool {
        return _.val.isOdd();
    }

    /// Check if scalar > (n - 1) / 2 (high-S check for canonical ECDSA signatures).
    pub fn isHigh(): bool {
        return _.val.gt(p521HalfOrder());
    }

    pub fn eq(other: Scalar): bool {
        return _.val.eq(other.val);
    }

    pub fn ctSelect(other: Scalar, choice: bool): Scalar {
        return Scalar { val: _.val.ctSelect(other.val, choice) };
    }

    pub fn add(other: Scalar): Scalar {
        let n = p521Order();
        let sum = _.val.addWithCarry(other.val);
        let sub_n = sum.value.subWrapping(n);
        let need_sub = sum.carry || sum.value.ge(n);
        return Scalar { val: sum.value.ctSelect(sub_n, need_sub) };
    }

    pub fn sub(other: Scalar): Scalar {
        let n = p521Order();
        let res = _.val.subWithBorrow(other.val);
        let added = res.value.addWrapping(n);
        return Scalar { val: res.value.ctSelect(added, res.borrow) };
    }

    pub fn neg(): Scalar {
        let n = p521Order();
        let negated = n.subWrapping(_.val);
        return Scalar { val: negated.ctSelect(U576.zero(), _.isZero()) };
    }

    pub fn double(): Scalar {
        return _.add(_);
    }

    pub fn mul(other: Scalar): Scalar {
        let params = ScalarMontParams.init();
        return Scalar { val: params.mul(_.val, other.val) };
    }

    pub fn square(): Scalar {
        return _.mul(_);
    }

    pub fn pow(exp: U576): Scalar {
        let params = ScalarMontParams.init();
        return Scalar { val: params.pow(_.val, exp) };
    }

    /// Multiplicative inverse modulo `n` via Fermat's Little Theorem: a^{n-2} mod n.
    pub fn invert(): P521Error!Scalar {
        if (_.isZero()) return P521Error.NotInvertible;
        let exp = p521Order().subWrapping(U576.fromU64(2));
        return _.pow(exp);
    }

    pub fn bit(idx: usize): bool {
        return _.val.bit(idx);
    }

    pub fn numBits(): usize {
        return _.val.numBits();
    }

    pub fn getWindow(bit_offset: usize, width: usize): u64 {
        return _.val.getWindow(bit_offset, width);
    }
}

/// Non-zero scalar wrapper (`NonZeroScalar`) guaranteeing `1 <= val < n`.
pub struct NonZeroScalar {
    scalar: Scalar;

    pub static fn new(s: Scalar): P521Error!NonZeroScalar {
        if (s.isZero()) return P521Error.InvalidSecretKey;
        return NonZeroScalar { scalar: s };
    }

    pub static fn fromBytes(bytes: []const u8): P521Error!NonZeroScalar {
        let s = try Scalar.fromBytes(bytes);
        return try NonZeroScalar.new(s);
    }

    pub fn toBytes(): [66]u8 {
        return _.scalar.toBytes();
    }

    pub fn invert(): NonZeroScalar {
        let inv = _.scalar.invert() catch Scalar.one();
        return NonZeroScalar { scalar: inv };
    }
}
