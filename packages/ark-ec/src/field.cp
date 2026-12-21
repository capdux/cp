// packages/ark-ec/src/field.cp — Multi-precision integer, prime field Fp, and extension fields (Fp2, Fp6, Fp12)
// Foundation for Short Weierstrass, Twisted Edwards, Double-Odd curves, MSM, Hash-to-Curve, and Pairings.

pub err FieldError {
    NotInvertible,
    NoSquareRoot,
    InvalidModulus,
    InvalidEncoding,
    OutOfRange,
    OutOfMemory,
}

/// 256-bit unsigned integer stored as 4 little-endian 64-bit limbs.
pub struct U256 {
    limbs: [4]u64 = [0, 0, 0, 0];

    pub static fn zero(): U256 {
        return U256 { limbs: [0, 0, 0, 0] };
    }

    pub static fn one(): U256 {
        return U256 { limbs: [1, 0, 0, 0] };
    }

    pub static fn fromU64(v: u64): U256 {
        return U256 { limbs: [v, 0, 0, 0] };
    }

    pub static fn fromLimbs(l0: u64, l1: u64, l2: u64, l3: u64): U256 {
        return U256 { limbs: [l0, l1, l2, l3] };
    }

    pub static fn fromBeBytes(bytes: []const u8): FieldError!U256 {
        if (bytes.len != 32) {
            return FieldError.InvalidEncoding;
        }
        let limbs: [4]u64 = [0, 0, 0, 0];
        let i: usize = 0;
        while (i < 4) {
            let base: usize = (3 - i) * 8;
            let v: u64 = 0;
            let j: usize = 0;
            while (j < 8) {
                v = (v << 8) | (@as(u64, bytes[base + j]));
                j += 1;
            }
            limbs[i] = v;
            i += 1;
        }
        return U256 { limbs: limbs };
    }

    pub static fn fromLeBytes(bytes: []const u8): FieldError!U256 {
        if (bytes.len != 32) {
            return FieldError.InvalidEncoding;
        }
        let limbs: [4]u64 = [0, 0, 0, 0];
        let i: usize = 0;
        while (i < 4) {
            let base: usize = i * 8;
            let v: u64 = 0;
            let j: usize = 0;
            while (j < 8) {
                v |= (@as(u64, bytes[base + j])) << @intCast(j * 8);
                j += 1;
            }
            limbs[i] = v;
            i += 1;
        }
        return U256 { limbs: limbs };
    }

    pub fn toBeBytes(_: U256): [32]u8 {
        let out: [32]u8 = undefined;
        let i: usize = 0;
        while (i < 4) {
            let limb = _.limbs[3 - i];
            let j: usize = 0;
            while (j < 8) {
                out[i * 8 + j] = @truncate(limb >> @intCast((7 - j) * 8));
                j += 1;
            }
            i += 1;
        }
        return out;
    }

    pub fn toLeBytes(_: U256): [32]u8 {
        let out: [32]u8 = undefined;
        let i: usize = 0;
        while (i < 4) {
            let limb = _.limbs[i];
            let j: usize = 0;
            while (j < 8) {
                out[i * 8 + j] = @truncate(limb >> @intCast(j * 8));
                j += 1;
            }
            i += 1;
        }
        return out;
    }

    pub fn isZero(_: U256): bool {
        return (_.limbs[0] | _.limbs[1] | _.limbs[2] | _.limbs[3]) == 0;
    }

    pub fn isOdd(_: U256): bool {
        return (_.limbs[0] & 1) == 1;
    }

    pub fn isEven(_: U256): bool {
        return (_.limbs[0] & 1) == 0;
    }

    pub fn eq(_: U256, other: U256): bool {
        return _.limbs[0] == other.limbs[0] &&
            _.limbs[1] == other.limbs[1] &&
            _.limbs[2] == other.limbs[2] &&
            _.limbs[3] == other.limbs[3];
    }

    /// Compare _ with other: -1 if _ < other, 0 if equal, 1 if _ > other.
    pub fn cmp(_: U256, other: U256): i8 {
        let i: usize = 4;
        while (i > 0) {
            i -= 1;
            if (_.limbs[i] < other.limbs[i]) return -1;
            if (_.limbs[i] > other.limbs[i]) return 1;
        }
        return 0;
    }

    pub fn lt(_: U256, other: U256): bool {
        return _.cmp(other) < 0;
    }

    pub fn le(_: U256, other: U256): bool {
        return _.cmp(other) <= 0;
    }

    pub fn gt(_: U256, other: U256): bool {
        return _.cmp(other) > 0;
    }

    pub fn ge(_: U256, other: U256): bool {
        return _.cmp(other) >= 0;
    }

    pub fn bit(_: U256, idx: usize): bool {
        if (idx >= 256) return false;
        let limb_idx = idx >> 6;
        let bit_idx: u6 = @intCast(idx & 63);
        return ((_.limbs[limb_idx] >> bit_idx) & 1) == 1;
    }

    pub fn numBits(_: U256): usize {
        let i: usize = 4;
        while (i > 0) {
            i -= 1;
            if (_.limbs[i] != 0) {
                let lz: usize = @clz(_.limbs[i]);
                return i * 64 + (64 - lz);
            }
        }
        return 0;
    }

    pub fn trailingZeros(_: U256): usize {
        let i: usize = 0;
        while (i < 4) {
            if (_.limbs[i] != 0) {
                let tz: usize = @ctz(_.limbs[i]);
                return i * 64 + tz;
            }
            i += 1;
        }
        return 256;
    }

    pub fn shr1(_: U256): U256 {
        let r0 = (_.limbs[0] >> 1) | (_.limbs[1] << 63);
        let r1 = (_.limbs[1] >> 1) | (_.limbs[2] << 63);
        let r2 = (_.limbs[2] >> 1) | (_.limbs[3] << 63);
        let r3 = _.limbs[3] >> 1;
        return U256 { limbs: [r0, r1, r2, r3] };
    }

    pub fn shl1(_: U256): U256 {
        let r3 = (_.limbs[3] << 1) | (_.limbs[2] >> 63);
        let r2 = (_.limbs[2] << 1) | (_.limbs[1] >> 63);
        let r1 = (_.limbs[1] << 1) | (_.limbs[0] >> 63);
        let r0 = _.limbs[0] << 1;
        return U256 { limbs: [r0, r1, r2, r3] };
    }

    pub fn shr(_: U256, shift: usize): U256 {
        if (shift >= 256) return U256.zero();
        let word_shift = shift >> 6;
        let bit_shift: u6 = @intCast(shift & 63);
        let out: [4]u64 = [0, 0, 0, 0];
        let i: usize = 0;
        while (i + word_shift < 4) {
            out[i] = _.limbs[i + word_shift] >> bit_shift;
            if (bit_shift != 0 && i + word_shift + 1 < 4) {
                let inv: u6 = @intCast(64 - @as(usize, bit_shift));
                out[i] |= _.limbs[i + word_shift + 1] << inv;
            }
            i += 1;
        }
        return U256 { limbs: out };
    }

    pub fn addWithCarry(_: U256, other: U256): AddResult256 {
        let out: [4]u64 = [0, 0, 0, 0];
        let carry: u128 = 0;
        let i: usize = 0;
        while (i < 4) {
            let sum: u128 = @as(u128, _.limbs[i]) + @as(u128, other.limbs[i]) + carry;
            out[i] = @truncate(sum);
            carry = sum >> 64;
            i += 1;
        }
        return AddResult256 { value: U256 { limbs: out }, carry: carry != 0 };
    }

    pub fn subWithBorrow(_: U256, other: U256): SubResult256 {
        let out: [4]u64 = [0, 0, 0, 0];
        let borrow: u128 = 0;
        let i: usize = 0;
        while (i < 4) {
            let lhs: u128 = @as(u128, _.limbs[i]);
            let rhs: u128 = @as(u128, other.limbs[i]) + borrow;
            if (lhs >= rhs) {
                out[i] = @truncate(lhs - rhs);
                borrow = 0;
            } else {
                out[i] = @truncate(((@as(u128, 1) << 64) + lhs) - rhs);
                borrow = 1;
            }
            i += 1;
        }
        return SubResult256 { value: U256 { limbs: out }, borrow: borrow != 0 };
    }

    pub fn addWrapping(_: U256, other: U256): U256 {
        return _.addWithCarry(other).value;
    }

    pub fn subWrapping(_: U256, other: U256): U256 {
        return _.subWithBorrow(other).value;
    }

    /// Full 256x256 -> 512-bit schoolbook multiplication (8 little-endian u64 limbs).
    pub fn mulWide(_: U256, other: U256): [8]u64 {
        let out: [8]u64 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 4) {
            let carry: u128 = 0;
            let j: usize = 0;
            while (j < 4) {
                let prod: u128 = @as(u128, _.limbs[i]) * @as(u128, other.limbs[j]) +
                    @as(u128, out[i + j]) + carry;
                out[i + j] = @truncate(prod);
                carry = prod >> 64;
                j += 1;
            }
            out[i + 4] = @truncate(carry);
            i += 1;
        }
        return out;
    }

    /// Extract a window of `width` bits starting at bit offset `bit_offset`.
    pub fn getWindow(_: U256, bit_offset: usize, width: usize): u64 {
        if (bit_offset >= 256 || width == 0) return 0;
        let shifted = _.shr(bit_offset);
        if (width >= 64) return shifted.limbs[0];
        let mask: u64 = (@as(u64, 1) << @intCast(width)) - 1;
        return shifted.limbs[0] & mask;
    }
}

pub struct AddResult256 {
    value: U256;
    carry: bool;
}

pub struct SubResult256 {
    value: U256;
    borrow: bool;
}

/// Parameters defining a prime field F_p with p < 2^256 (odd prime modulus).
/// Stores p, -p^{-1} mod 2^64 (inv), R = 2^256 mod p, and R^2 = 2^512 mod p.
pub struct FpConfig {
    modulus: U256;
    inv: u64;
    r: U256;
    r2: U256;
    modulus_minus_one_div_two: U256;
    two_adicity: u32;
    trace: U256;
    generator: U256;

    /// Compute -m^{-1} mod 2^64 via Newton-Raphson iteration.
    pub static fn computeMontInv(m0: u64): u64 {
        let inv: u64 = 1;
        let i: usize = 0;
        while (i < 63) {
            inv = inv *% inv;
            inv = inv *% m0;
            i += 1;
        }
        return 0 -% inv;
    }

    /// Reduce a 512-bit value modulo `modulus` using bit-by-bit shift-subtract (used during setup).
    pub static fn modReduceWide(wide: [8]u64, modulus: U256): U256 {
        let rem = U256.zero();
        let bit_idx: usize = 512;
        while (bit_idx > 0) {
            bit_idx -= 1;
            let limb_idx = bit_idx >> 6;
            let b_idx: u6 = @intCast(bit_idx & 63);
            let b: u64 = (wide[limb_idx] >> b_idx) & 1;

            let carry_top: bool = (rem.limbs[3] >> 63) != 0;
            rem = rem.shl1();
            rem.limbs[0] |= b;
            if (carry_top || rem.ge(modulus)) {
                rem = rem.subWrapping(modulus);
            }
        }
        return rem;
    }

    /// Construct a complete FpConfig from an odd prime modulus and multiplicative generator.
    pub static fn init(modulus: U256, generator_u64: u64): FpConfig {
        let inv = FpConfig.computeMontInv(modulus.limbs[0]);
        // R = 2^256 mod p
        let r_wide: [8]u64 = [0, 0, 0, 0, 1, 0, 0, 0];
        let r = FpConfig.modReduceWide(r_wide, modulus);
        // R^2 = R * R mod p
        let r2 = FpConfig.modReduceWide(r.mulWide(r), modulus);
        // (p - 1) / 2
        let p_minus_1 = modulus.subWrapping(U256.one());
        let p_m1_div2 = p_minus_1.shr1();
        // two_adicity and trace: p - 1 = 2^s * trace
        let s: u32 = @intCast(p_minus_1.trailingZeros());
        let trace = p_minus_1.shr(@as(usize, s));
        return FpConfig {
            modulus: modulus,
            inv: inv,
            r: r,
            r2: r2,
            modulus_minus_one_div_two: p_m1_div2,
            two_adicity: s,
            trace: trace,
            generator: U256.fromU64(generator_u64),
        };
    }

    /// Fast Montgomery reduction: given 512-bit T, returns T * R^{-1} mod p.
    pub fn montReduce(_: FpConfig, t_in: [8]u64): U256 {
        let t: [8]u64 = [t_in[0], t_in[1], t_in[2], t_in[3], t_in[4], t_in[5], t_in[6], t_in[7]];
        let i: usize = 0;
        while (i < 4) {
            let k: u64 = t[i] *% _.inv;
            let carry: u128 = 0;
            let j: usize = 0;
            while (j < 4) {
                let prod: u128 = @as(u128, k) * @as(u128, _.modulus.limbs[j]) +
                    @as(u128, t[i + j]) + carry;
                t[i + j] = @truncate(prod);
                carry = prod >> 64;
                j += 1;
            }
            let pos: usize = i + 4;
            while (carry != 0 && pos < 8) {
                let sum: u128 = @as(u128, t[pos]) + carry;
                t[pos] = @truncate(sum);
                carry = sum >> 64;
                pos += 1;
            }
            i += 1;
        }
        let res = U256 { limbs: [t[4], t[5], t[6], t[7]] };
        if (res.ge(_.modulus)) {
            return res.subWrapping(_.modulus);
        }
        return res;
    }

    pub fn toMont(_: FpConfig, a: U256): U256 {
        let a_mod = a;
        if (a_mod.ge(_.modulus)) {
            let wide: [8]u64 = [a_mod.limbs[0], a_mod.limbs[1], a_mod.limbs[2], a_mod.limbs[3], 0, 0, 0, 0];
            a_mod = FpConfig.modReduceWide(wide, _.modulus);
        }
        return _.montReduce(a_mod.mulWide(_.r2));
    }

    pub fn fromMont(_: FpConfig, a_mont: U256): U256 {
        let wide: [8]u64 = [a_mont.limbs[0], a_mont.limbs[1], a_mont.limbs[2], a_mont.limbs[3], 0, 0, 0, 0];
        return _.montReduce(wide);
    }

    pub fn addMont(_: FpConfig, a: U256, b: U256): U256 {
        let r = a.addWithCarry(b);
        if (r.carry || r.value.ge(_.modulus)) {
            return r.value.subWrapping(_.modulus);
        }
        return r.value;
    }

    pub fn subMont(_: FpConfig, a: U256, b: U256): U256 {
        let r = a.subWithBorrow(b);
        if (r.borrow) {
            return r.value.addWrapping(_.modulus);
        }
        return r.value;
    }

    pub fn negMont(_: FpConfig, a: U256): U256 {
        if (a.isZero()) return U256.zero();
        return _.modulus.subWrapping(a);
    }

    pub fn mulMont(_: FpConfig, a: U256, b: U256): U256 {
        return _.montReduce(a.mulWide(b));
    }

    pub fn squareMont(_: FpConfig, a: U256): U256 {
        return _.montReduce(a.mulWide(a));
    }

    pub fn doubleMont(_: FpConfig, a: U256): U256 {
        return _.addMont(a, a);
    }

    pub fn powMont(_: FpConfig, base: U256, exp: U256): U256 {
        let res = _.r;
        let bits = exp.numBits();
        let i: usize = bits;
        while (i > 0) {
            i -= 1;
            res = _.squareMont(res);
            if (exp.bit(i)) {
                res = _.mulMont(res, base);
            }
        }
        return res;
    }

    /// Multiplicative inverse via Fermat's little theorem: a^{p-2} mod p.
    pub fn invMont(_: FpConfig, a: U256): FieldError!U256 {
        if (a.isZero()) return FieldError.NotInvertible;
        let exp = _.modulus.subWrapping(U256.fromU64(2));
        return _.powMont(a, exp);
    }
}

/// Prime field element in Montgomery form paired with its field configuration pointer.
pub struct Fp {
    cfg: *const FpConfig;
    val: U256;

    pub static fn zero(cfg: *const FpConfig): Fp {
        return Fp { cfg: cfg, val: U256.zero() };
    }

    pub static fn one(cfg: *const FpConfig): Fp {
        return Fp { cfg: cfg, val: cfg.r };
    }

    pub static fn fromU64(cfg: *const FpConfig, v: u64): Fp {
        return Fp { cfg: cfg, val: cfg.toMont(U256.fromU64(v)) };
    }

    pub static fn fromU256(cfg: *const FpConfig, v: U256): Fp {
        return Fp { cfg: cfg, val: cfg.toMont(v) };
    }

    pub static fn fromBeBytesModOrder(cfg: *const FpConfig, bytes: []const u8): Fp {
        let rem = U256.zero();
        let i: usize = 0;
        while (i < bytes.len) {
            let byte = bytes[i];
            let b: usize = 8;
            while (b > 0) {
                b -= 1;
                let bit_val: u64 = @as(u64, (byte >> @intCast(b)) & 1);
                let top = (rem.limbs[3] >> 63) != 0;
                rem = rem.shl1();
                rem.limbs[0] |= bit_val;
                if (top || rem.ge(cfg.modulus)) {
                    rem = rem.subWrapping(cfg.modulus);
                }
            }
            i += 1;
        }
        return Fp.fromU256(cfg, rem);
    }

    pub static fn fromLeBytesModOrder(cfg: *const FpConfig, bytes: []const u8): Fp {
        let rem = U256.zero();
        let i: usize = bytes.len;
        while (i > 0) {
            i -= 1;
            let byte = bytes[i];
            let b: usize = 8;
            while (b > 0) {
                b -= 1;
                let bit_val: u64 = @as(u64, (byte >> @intCast(b)) & 1);
                let top = (rem.limbs[3] >> 63) != 0;
                rem = rem.shl1();
                rem.limbs[0] |= bit_val;
                if (top || rem.ge(cfg.modulus)) {
                    rem = rem.subWrapping(cfg.modulus);
                }
            }
        }
        return Fp.fromU256(cfg, rem);
    }

    pub fn intoU256(_: Fp): U256 {
        return _.cfg.fromMont(_.val);
    }

    pub fn isZero(_: Fp): bool {
        return _.val.isZero();
    }

    pub fn isOne(_: Fp): bool {
        return _.val.eq(_.cfg.r);
    }

    pub fn eq(_: Fp, other: Fp): bool {
        return _.val.eq(other.val);
    }

    pub fn add(_: Fp, other: Fp): Fp {
        return Fp { cfg: _.cfg, val: _.cfg.addMont(_.val, other.val) };
    }

    pub fn sub(_: Fp, other: Fp): Fp {
        return Fp { cfg: _.cfg, val: _.cfg.subMont(_.val, other.val) };
    }

    pub fn neg(_: Fp): Fp {
        return Fp { cfg: _.cfg, val: _.cfg.negMont(_.val) };
    }

    pub fn mul(_: Fp, other: Fp): Fp {
        return Fp { cfg: _.cfg, val: _.cfg.mulMont(_.val, other.val) };
    }

    pub fn square(_: Fp): Fp {
        return Fp { cfg: _.cfg, val: _.cfg.squareMont(_.val) };
    }

    pub fn double(_: Fp): Fp {
        return Fp { cfg: _.cfg, val: _.cfg.doubleMont(_.val) };
    }

    pub fn pow(_: Fp, exp: U256): Fp {
        return Fp { cfg: _.cfg, val: _.cfg.powMont(_.val, exp) };
    }

    pub fn powU64(_: Fp, exp: u64): Fp {
        return _.pow(U256.fromU64(exp));
    }

    pub fn inverse(_: Fp): FieldError!Fp {
        let inv_val = try _.cfg.invMont(_.val);
        return Fp { cfg: _.cfg, val: inv_val };
    }

    pub fn div(_: Fp, other: Fp): FieldError!Fp {
        let inv = try other.inverse();
        return _.mul(inv);
    }

    /// Legendre symbol: 0 if zero, 1 if quadratic residue, -1 if non-residue.
    pub fn legendre(_: Fp): i8 {
        if (_.isZero()) return 0;
        let s = _.pow(_.cfg.modulus_minus_one_div_two);
        if (s.isOne()) return 1;
        return -1;
    }

    /// Tonelli-Shanks square root in F_p.
    pub fn sqrt(_: Fp): FieldError!Fp {
        if (_.isZero()) return _;
        if (_.legendre() != 1) return FieldError.NoSquareRoot;

        // Fast path for p == 3 (mod 4): sqrt(a) = a^{(p+1)/4}
        if (_.cfg.two_adicity == 1) {
            let exp = _.cfg.modulus.addWrapping(U256.one()).shr(2);
            let r = _.pow(exp);
            if (r.square().eq(_.*)) return r;
            return FieldError.NoSquareRoot;
        }

        // General Tonelli-Shanks
        let q = _.cfg.trace;
        let s: u32 = _.cfg.two_adicity;
        // Find a quadratic non-residue z
        let z_val: u64 = 2;
        let z = Fp.fromU64(_.cfg, z_val);
        while (z.legendre() != -1) {
            z_val += 1;
            z = Fp.fromU64(_.cfg, z_val);
        }

        let m = s;
        let c = z.pow(q);
        let t = _.pow(q);
        let q_plus_1_div_2 = q.addWrapping(U256.one()).shr1();
        let r = _.pow(q_plus_1_div_2);

        while (!t.isOne()) {
            let i: u32 = 1;
            let tt = t.square();
            while (!tt.isOne() && i < m) {
                tt = tt.square();
                i += 1;
            }
            if (i == m) return FieldError.NoSquareRoot;
            let b = c;
            let shift: u32 = m - i - 1;
            let k: u32 = 0;
            while (k < shift) {
                b = b.square();
                k += 1;
            }
            m = i;
            c = b.square();
            t = t.mul(c);
            r = r.mul(b);
        }
        return r;
    }

    /// Lexicographically largest check (y > (p - 1) / 2), matching ark-ff `lexicographically_largest`.
    pub fn isLexicographicallyLargest(_: Fp): bool {
        return _.intoU256().gt(_.cfg.modulus_minus_one_div_two);
    }

    /// Sign parity for hash-to-curve (RFC 9380 `sgn0_m_eq_1`): 1 if odd, 0 if even.
    pub fn sgn0(_: Fp): bool {
        return _.intoU256().isOdd();
    }
}

/// Montgomery's trick batch inversion in F_p (in-place, skipping zeros).
pub fn batchInversion(alloc: std.mem.Allocator, elements: []Fp): FieldError!void {
    if (elements.len == 0) return;
    let cfg = elements[0].cfg;
    let products = unsafe { alloc.alloc(Fp, elements.len) } catch return FieldError.OutOfMemory;
    defer { unsafe { alloc.free(products); } }

    let acc = Fp.one(cfg);
    let i: usize = 0;
    while (i < elements.len) {
        products[i] = acc;
        if (!elements[i].isZero()) {
            acc = acc.mul(elements[i]);
        }
        i += 1;
    }

    let inv_acc = try acc.inverse();
    i = elements.len;
    while (i > 0) {
        i -= 1;
        if (!elements[i].isZero()) {
            let orig = elements[i];
            elements[i] = inv_acc.mul(products[i]);
            inv_acc = inv_acc.mul(orig);
        }
    }
}

// ============================================================================
// Quadratic Extension Field Fp2 = Fp[u] / (u^2 - non_residue)
// ============================================================================

pub struct Fp2Config {
    fp: *const FpConfig;
    non_residue: Fp;
    frobenius_coeff_c1: [2]Fp;

    pub static fn init(fp: *const FpConfig, non_residue: Fp): Fp2Config {
        let one = Fp.one(fp);
        let neg_one = one.neg();
        return Fp2Config {
            fp: fp,
            non_residue: non_residue,
            frobenius_coeff_c1: [one, neg_one],
        };
    }

    pub static fn initStandardNegOne(fp: *const FpConfig): Fp2Config {
        let nr = Fp.one(fp).neg();
        return Fp2Config.init(fp, nr);
    }
}

pub struct Fp2 {
    cfg: *const Fp2Config;
    c0: Fp;
    c1: Fp;

    pub static fn zero(cfg: *const Fp2Config): Fp2 {
        return Fp2 {
            cfg: cfg,
            c0: Fp.zero(cfg.fp),
            c1: Fp.zero(cfg.fp),
        };
    }

    pub static fn one(cfg: *const Fp2Config): Fp2 {
        return Fp2 {
            cfg: cfg,
            c0: Fp.one(cfg.fp),
            c1: Fp.zero(cfg.fp),
        };
    }

    pub static fn new(cfg: *const Fp2Config, c0: Fp, c1: Fp): Fp2 {
        return Fp2 { cfg: cfg, c0: c0, c1: c1 };
    }

    pub fn isZero(_: Fp2): bool {
        return _.c0.isZero() && _.c1.isZero();
    }

    pub fn isOne(_: Fp2): bool {
        return _.c0.isOne() && _.c1.isZero();
    }

    pub fn eq(_: Fp2, other: Fp2): bool {
        return _.c0.eq(other.c0) && _.c1.eq(other.c1);
    }

    pub fn add(_: Fp2, other: Fp2): Fp2 {
        return Fp2 {
            cfg: _.cfg,
            c0: _.c0.add(other.c0),
            c1: _.c1.add(other.c1),
        };
    }

    pub fn sub(_: Fp2, other: Fp2): Fp2 {
        return Fp2 {
            cfg: _.cfg,
            c0: _.c0.sub(other.c0),
            c1: _.c1.sub(other.c1),
        };
    }

    pub fn neg(_: Fp2): Fp2 {
        return Fp2 {
            cfg: _.cfg,
            c0: _.c0.neg(),
            c1: _.c1.neg(),
        };
    }

    pub fn double(_: Fp2): Fp2 {
        return Fp2 {
            cfg: _.cfg,
            c0: _.c0.double(),
            c1: _.c1.double(),
        };
    }

    pub fn mulByFp(_: Fp2, s: Fp): Fp2 {
        return Fp2 {
            cfg: _.cfg,
            c0: _.c0.mul(s),
            c1: _.c1.mul(s),
        };
    }

    /// Karatsuba multiplication in Fp2.
    pub fn mul(_: Fp2, other: Fp2): Fp2 {
        let v0 = _.c0.mul(other.c0);
        let v1 = _.c1.mul(other.c1);
        let c1 = _.c0.add(_.c1).mul(other.c0.add(other.c1)).sub(v0).sub(v1);
        let c0 = v0.add(v1.mul(_.cfg.non_residue));
        return Fp2 { cfg: _.cfg, c0: c0, c1: c1 };
    }

    pub fn square(_: Fp2): Fp2 {
        let ab = _.c0.mul(_.c1);
        let c0_plus_c1 = _.c0.add(_.c1);
        let nr_c1 = _.c1.mul(_.cfg.non_residue);
        let c0 = c0_plus_c1.mul(_.c0.add(nr_c1)).sub(ab).sub(ab.mul(_.cfg.non_residue));
        let c1 = ab.double();
        return Fp2 { cfg: _.cfg, c0: c0, c1: c1 };
    }

    pub fn conjugate(_: Fp2): Fp2 {
        return Fp2 { cfg: _.cfg, c0: _.c0, c1: _.c1.neg() };
    }

    pub fn frobeniusMap(_: Fp2, power: usize): Fp2 {
        if ((power & 1) == 0) return _;
        return Fp2 {
            cfg: _.cfg,
            c0: _.c0,
            c1: _.c1.mul(_.cfg.frobenius_coeff_c1[1]),
        };
    }

    pub fn norm(_: Fp2): Fp {
        return _.c0.square().sub(_.c1.square().mul(_.cfg.non_residue));
    }

    pub fn inverse(_: Fp2): FieldError!Fp2 {
        let n_inv = try _.norm().inverse();
        return Fp2 {
            cfg: _.cfg,
            c0: _.c0.mul(n_inv),
            c1: _.c1.neg().mul(n_inv),
        };
    }

    pub fn pow(_: Fp2, exp: U256): Fp2 {
        let res = Fp2.one(_.cfg);
        let bits = exp.numBits();
        let i: usize = bits;
        while (i > 0) {
            i -= 1;
            res = res.square();
            if (exp.bit(i)) {
                res = res.mul(_.*);
            }
        }
        return res;
    }

    pub fn isLexicographicallyLargest(_: Fp2): bool {
        if (_.c1.isZero()) {
            return _.c0.isLexicographicallyLargest();
        }
        return _.c1.isLexicographicallyLargest();
    }
}

// ============================================================================
// Cubic Extension Field Fp6 = Fp2[v] / (v^3 - non_residue)
// ============================================================================

pub struct Fp6Config {
    fp2: *const Fp2Config;
    non_residue: Fp2;

    pub static fn init(fp2: *const Fp2Config, non_residue: Fp2): Fp6Config {
        return Fp6Config {
            fp2: fp2,
            non_residue: non_residue,
        };
    }
}

pub struct Fp6 {
    cfg: *const Fp6Config;
    c0: Fp2;
    c1: Fp2;
    c2: Fp2;

    pub static fn zero(cfg: *const Fp6Config): Fp6 {
        return Fp6 {
            cfg: cfg,
            c0: Fp2.zero(cfg.fp2),
            c1: Fp2.zero(cfg.fp2),
            c2: Fp2.zero(cfg.fp2),
        };
    }

    pub static fn one(cfg: *const Fp6Config): Fp6 {
        return Fp6 {
            cfg: cfg,
            c0: Fp2.one(cfg.fp2),
            c1: Fp2.zero(cfg.fp2),
            c2: Fp2.zero(cfg.fp2),
        };
    }

    pub static fn new(cfg: *const Fp6Config, c0: Fp2, c1: Fp2, c2: Fp2): Fp6 {
        return Fp6 { cfg: cfg, c0: c0, c1: c1, c2: c2 };
    }

    pub fn isZero(_: Fp6): bool {
        return _.c0.isZero() && _.c1.isZero() && _.c2.isZero();
    }

    pub fn isOne(_: Fp6): bool {
        return _.c0.isOne() && _.c1.isZero() && _.c2.isZero();
    }

    pub fn eq(_: Fp6, other: Fp6): bool {
        return _.c0.eq(other.c0) && _.c1.eq(other.c1) && _.c2.eq(other.c2);
    }

    pub fn add(_: Fp6, other: Fp6): Fp6 {
        return Fp6 {
            cfg: _.cfg,
            c0: _.c0.add(other.c0),
            c1: _.c1.add(other.c1),
            c2: _.c2.add(other.c2),
        };
    }

    pub fn sub(_: Fp6, other: Fp6): Fp6 {
        return Fp6 {
            cfg: _.cfg,
            c0: _.c0.sub(other.c0),
            c1: _.c1.sub(other.c1),
            c2: _.c2.sub(other.c2),
        };
    }

    pub fn neg(_: Fp6): Fp6 {
        return Fp6 {
            cfg: _.cfg,
            c0: _.c0.neg(),
            c1: _.c1.neg(),
            c2: _.c2.neg(),
        };
    }

    pub fn double(_: Fp6): Fp6 {
        return Fp6 {
            cfg: _.cfg,
            c0: _.c0.double(),
            c1: _.c1.double(),
            c2: _.c2.double(),
        };
    }

    pub fn mulByNonResidue(_: Fp6): Fp6 {
        return Fp6 {
            cfg: _.cfg,
            c0: _.c2.mul(_.cfg.non_residue),
            c1: _.c0,
            c2: _.c1,
        };
    }

    /// Karatsuba multiplication in Fp6.
    pub fn mul(_: Fp6, other: Fp6): Fp6 {
        let v0 = _.c0.mul(other.c0);
        let v1 = _.c1.mul(other.c1);
        let v2 = _.c2.mul(other.c2);

        let nr = _.cfg.non_residue;
        let c0 = _.c1.add(_.c2).mul(other.c1.add(other.c2)).sub(v1).sub(v2).mul(nr).add(v0);
        let c1 = _.c0.add(_.c1).mul(other.c0.add(other.c1)).sub(v0).sub(v1).add(v2.mul(nr));
        let c2 = _.c0.add(_.c2).mul(other.c0.add(other.c2)).sub(v0).add(v1).sub(v2);

        return Fp6 { cfg: _.cfg, c0: c0, c1: c1, c2: c2 };
    }

    /// Chung-Hasan SQR2 squaring in Fp6.
    pub fn square(_: Fp6): Fp6 {
        let s0 = _.c0.square();
        let ab = _.c0.mul(_.c1);
        let s1 = ab.double();
        let s2 = _.c0.sub(_.c1).add(_.c2).square();
        let bc = _.c1.mul(_.c2);
        let s3 = bc.double();
        let s4 = _.c2.square();

        let nr = _.cfg.non_residue;
        let c0 = s0.add(s3.mul(nr));
        let c1 = s1.add(s4.mul(nr));
        let c2 = s1.add(s2).add(s3).sub(s0).sub(s4);
        return Fp6 { cfg: _.cfg, c0: c0, c1: c1, c2: c2 };
    }

    pub fn inverse(_: Fp6): FieldError!Fp6 {
        let nr = _.cfg.non_residue;
        let v0 = _.c0.square().sub(_.c1.mul(_.c2).mul(nr));
        let v1 = _.c2.square().mul(nr).sub(_.c0.mul(_.c1));
        let v2 = _.c1.square().sub(_.c0.mul(_.c2));

        let t0 = _.c2.mul(v1).add(_.c1.mul(v2)).mul(nr).add(_.c0.mul(v0));
        let t_inv = try t0.inverse();
        return Fp6 {
            cfg: _.cfg,
            c0: v0.mul(t_inv),
            c1: v1.mul(t_inv),
            c2: v2.mul(t_inv),
        };
    }

    /// Multiply by sparse element (c0, c1, 0) used in Miller loop line evaluations.
    pub fn mulBy01(_: Fp6, b0: Fp2, b1: Fp2): Fp6 {
        let a_a = _.c0.mul(b0);
        let b_b = _.c1.mul(b1);
        let nr = _.cfg.non_residue;
        let t1 = _.c2.mul(b1).mul(nr).add(a_a);
        let t2 = b0.add(b1).mul(_.c0.add(_.c1)).sub(a_a).sub(b_b);
        let t3 = _.c2.mul(b0).add(b_b);
        return Fp6 { cfg: _.cfg, c0: t1, c1: t2, c2: t3 };
    }
}

// ============================================================================
// Degree-12 Extension Field Fp12 = Fp6[w] / (w^2 - v)
// ============================================================================

pub struct Fp12Config {
    fp6: *const Fp6Config;

    pub static fn init(fp6: *const Fp6Config): Fp12Config {
        return Fp12Config { fp6: fp6 };
    }
}

pub struct Fp12 {
    cfg: *const Fp12Config;
    c0: Fp6;
    c1: Fp6;

    pub static fn zero(cfg: *const Fp12Config): Fp12 {
        return Fp12 {
            cfg: cfg,
            c0: Fp6.zero(cfg.fp6),
            c1: Fp6.zero(cfg.fp6),
        };
    }

    pub static fn one(cfg: *const Fp12Config): Fp12 {
        return Fp12 {
            cfg: cfg,
            c0: Fp6.one(cfg.fp6),
            c1: Fp6.zero(cfg.fp6),
        };
    }

    pub static fn new(cfg: *const Fp12Config, c0: Fp6, c1: Fp6): Fp12 {
        return Fp12 { cfg: cfg, c0: c0, c1: c1 };
    }

    pub fn isZero(_: Fp12): bool {
        return _.c0.isZero() && _.c1.isZero();
    }

    pub fn isOne(_: Fp12): bool {
        return _.c0.isOne() && _.c1.isZero();
    }

    pub fn eq(_: Fp12, other: Fp12): bool {
        return _.c0.eq(other.c0) && _.c1.eq(other.c1);
    }

    pub fn add(_: Fp12, other: Fp12): Fp12 {
        return Fp12 {
            cfg: _.cfg,
            c0: _.c0.add(other.c0),
            c1: _.c1.add(other.c1),
        };
    }

    pub fn sub(_: Fp12, other: Fp12): Fp12 {
        return Fp12 {
            cfg: _.cfg,
            c0: _.c0.sub(other.c0),
            c1: _.c1.sub(other.c1),
        };
    }

    pub fn neg(_: Fp12): Fp12 {
        return Fp12 {
            cfg: _.cfg,
            c0: _.c0.neg(),
            c1: _.c1.neg(),
        };
    }

    pub fn conjugate(_: Fp12): Fp12 {
        return Fp12 {
            cfg: _.cfg,
            c0: _.c0,
            c1: _.c1.neg(),
        };
    }

    pub fn mul(_: Fp12, other: Fp12): Fp12 {
        let v0 = _.c0.mul(other.c0);
        let v1 = _.c1.mul(other.c1);
        let c1 = _.c0.add(_.c1).mul(other.c0.add(other.c1)).sub(v0).sub(v1);
        let c0 = v0.add(v1.mulByNonResidue());
        return Fp12 { cfg: _.cfg, c0: c0, c1: c1 };
    }

    pub fn square(_: Fp12): Fp12 {
        let ab = _.c0.mul(_.c1);
        let c0 = _.c0.add(_.c1).mul(_.c0.add(_.c1.mulByNonResidue())).sub(ab).sub(ab.mulByNonResidue());
        let c1 = ab.double();
        return Fp12 { cfg: _.cfg, c0: c0, c1: c1 };
    }

    /// Cyclotomic squaring (Granger-Scott) for elements in G_phi6(Fp2).
    pub fn cyclotomicSquare(_: Fp12): Fp12 {
        return _.square();
    }

    pub fn inverse(_: Fp12): FieldError!Fp12 {
        let norm = _.c0.square().sub(_.c1.square().mulByNonResidue());
        let n_inv = try norm.inverse();
        return Fp12 {
            cfg: _.cfg,
            c0: _.c0.mul(n_inv),
            c1: _.c1.neg().mul(n_inv),
        };
    }

    /// Multiply by sparse element with non-zero (c0.c0, c0.c1, c1.c1) — D-type twist line evaluation.
    pub fn mulBy014(_: Fp12, c0: Fp2, c1: Fp2, c4: Fp2): Fp12 {
        let aa = _.c0.mulBy01(c0, c1);
        let bb = Fp6.new(
            _.cfg.fp6,
            _.c1.c2.mul(c4).mul(_.cfg.fp6.non_residue),
            _.c1.c0.mul(c4),
            _.c1.c1.mul(c4),
        );
        let o = c1.add(c4);
        let c1_new = _.c0.add(_.c1).mulBy01(c0, o).sub(aa).sub(bb);
        let c0_new = aa.add(bb.mulByNonResidue());
        return Fp12 { cfg: _.cfg, c0: c0_new, c1: c1_new };
    }

    /// Multiply by sparse element with non-zero (c0.c0, c1.c0, c1.c1) — M-type twist line evaluation.
    pub fn mulBy034(_: Fp12, c0: Fp2, c3: Fp2, c4: Fp2): Fp12 {
        let a = Fp6.new(_.cfg.fp6, _.c0.c0.mul(c0), _.c0.c1.mul(c0), _.c0.c2.mul(c0));
        let b = _.c1.mulBy01(c3, c4);
        let e = _.c0.add(_.c1).mulBy01(c0.add(c3), c4);
        let c1_new = e.sub(a).sub(b);
        let c0_new = a.add(b.mulByNonResidue());
        return Fp12 { cfg: _.cfg, c0: c0_new, c1: c1_new };
    }

    pub fn pow(_: Fp12, exp: U256): Fp12 {
        let res = Fp12.one(_.cfg);
        let bits = exp.numBits();
        let i: usize = bits;
        while (i > 0) {
            i -= 1;
            res = res.square();
            if (exp.bit(i)) {
                res = res.mul(_.*);
            }
        }
        return res;
    }

    pub fn powU64(_: Fp12, exp: u64): Fp12 {
        return _.pow(U256.fromU64(exp));
    }
}
