// packages/p521/src/field.cp
// Ported from p521@0.14.1 `src/arithmetic/field.rs`, `src/arithmetic/field/loose.rs`,
// `src/arithmetic/field/p521_64.rs`, and `src/arithmetic/field/p521_32.rs`.
// Prime field F_p with Mersenne prime p = 2^521 - 1:
// Ultra-fast exact Mersenne reduction, LooseFieldElement, 32-bit 19-limb representation,
// addition-chain inversion (p - 2 = 2^521 - 3), and Mersenne square root (a^{2^{519}}).

import { P521Error, U576 } from "./u576.cp";

/// NIST P-521 Mersenne prime modulus p = 2^521 - 1.
pub fn p521PrimeModulus(): U576 {
    return U576.fromLimbs([
        0xFFFFFFFFFFFFFFFF,
        0xFFFFFFFFFFFFFFFF,
        0xFFFFFFFFFFFFFFFF,
        0xFFFFFFFFFFFFFFFF,
        0xFFFFFFFFFFFFFFFF,
        0xFFFFFFFFFFFFFFFF,
        0xFFFFFFFFFFFFFFFF,
        0xFFFFFFFFFFFFFFFF,
        0x00000000000001FF,
    ]);
}

/// Top limb mask for 521 bits: bits 512..520 = 9 bits = 0x1FF.
pub const TOP_LIMB_MASK: u64 = 0x00000000000001FF;

/// Element of the NIST P-521 prime field F_p (p = 2^521 - 1) in canonical [0, p-1] form.
pub struct FieldElement {
    val: U576;

    pub static fn zero(): FieldElement {
        return FieldElement { val: U576.zero() };
    }

    pub static fn one(): FieldElement {
        return FieldElement { val: U576.one() };
    }

    pub static fn fromU64(v: u64): FieldElement {
        return FieldElement { val: U576.fromU64(v) };
    }

    pub static fn fromHex(hex_str: []const u8): P521Error!FieldElement {
        let u = try U576.fromHex(hex_str);
        return FieldElement.reduceU576(u);
    }

    /// Decode a canonical 66-byte big-endian field element (rejects values >= 2^521 - 1).
    pub static fn fromBytes(bytes: []const u8): P521Error!FieldElement {
        let u = try U576.fromBeBytes66(bytes);
        if (u.ge(p521PrimeModulus())) return P521Error.OutOfRange;
        return FieldElement { val: u };
    }

    /// Decode and reduce an arbitrary big-endian byte slice modulo p = 2^521 - 1.
    pub static fn fromBeBytesReduced(bytes: []const u8): FieldElement {
        return FieldElement { val: U576.reduceBeBytesMod(bytes, p521PrimeModulus()) };
    }

    pub fn toBytes(): [66]u8 {
        return _.val.toBeBytes66();
    }

    /// Exact Mersenne reduction of a U576 value modulo p = 2^521 - 1:
    /// x = lo + hi * 2^521 == lo + hi (mod 2^521 - 1).
    pub static fn reduceU576(x: U576): FieldElement {
        let hi: u64 = x.limbs[8] >> 9;
        let lo = U576.fromLimbs([
            x.limbs[0], x.limbs[1], x.limbs[2], x.limbs[3],
            x.limbs[4], x.limbs[5], x.limbs[6], x.limbs[7],
            x.limbs[8] & TOP_LIMB_MASK,
        ]);

        let sum = lo.addWrapping(U576.fromU64(hi));
        let hi2: u64 = sum.limbs[8] >> 9;
        sum.limbs[8] &= TOP_LIMB_MASK;
        sum = sum.addWrapping(U576.fromU64(hi2));

        let p = p521PrimeModulus();
        let reduced = sum.subWrapping(p);
        let is_ge = sum.ge(p);
        return FieldElement { val: sum.ctSelect(reduced, is_ge) };
    }

    /// Exact Mersenne reduction of a 1152-bit product (18 limbs) modulo p = 2^521 - 1:
    /// Splits at bit 521 into low 521 bits and high bits (shifted right by 521 = 8*64 + 9),
    /// then adds them together in O(9) operations!
    pub static fn reduceWide(wide: [18]u64): FieldElement {
        // Low 521 bits: limbs 0..7 and bottom 9 bits of limb 8
        let lo = U576.fromLimbs([
            wide[0], wide[1], wide[2], wide[3],
            wide[4], wide[5], wide[6], wide[7],
            wide[8] & TOP_LIMB_MASK,
        ]);

        // High bits starting at bit 521 (= limb 8 bit 9):
        // hi[i] = (wide[8 + i] >> 9) | (wide[9 + i] << 55) for i = 0..8
        let hi_limbs: [9]u64 = [0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 9) {
            let low_part = wide[8 + i] >> 9;
            let high_part: u64 = if (9 + i < 18) (wide[9 + i] << 55) else 0;
            hi_limbs[i] = low_part | high_part;
            i += 1;
        }
        let hi = U576.fromLimbs(hi_limbs);

        // Since inputs < 2^521, product < 2^1042, so hi < 2^521!
        // Thus lo + hi < 2 * 2^521, requiring at most one fold of bits >= 521.
        let sum = lo.addWrapping(hi);
        let carry_hi: u64 = sum.limbs[8] >> 9;
        sum.limbs[8] &= TOP_LIMB_MASK;
        sum = sum.addWrapping(U576.fromU64(carry_hi));

        // Final conditional subtraction of p = 2^521 - 1
        let p = p521PrimeModulus();
        let sub_p = sum.subWrapping(p);
        let is_ge = sum.ge(p);
        return FieldElement { val: sum.ctSelect(sub_p, is_ge) };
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

    pub fn eq(other: FieldElement): bool {
        return _.val.eq(other.val);
    }

    pub fn ctSelect(other: FieldElement, choice: bool): FieldElement {
        return FieldElement { val: _.val.ctSelect(other.val, choice) };
    }

    pub fn add(other: FieldElement): FieldElement {
        let sum = _.val.addWrapping(other.val);
        return FieldElement.reduceU576(sum);
    }

    pub fn sub(other: FieldElement): FieldElement {
        let p = p521PrimeModulus();
        let res = _.val.subWithBorrow(other.val);
        let added = res.value.addWrapping(p);
        return FieldElement { val: res.value.ctSelect(added, res.borrow) };
    }

    pub fn neg(): FieldElement {
        let p = p521PrimeModulus();
        let negated = p.subWrapping(_.val);
        return FieldElement { val: negated.ctSelect(U576.zero(), _.isZero()) };
    }

    pub fn double(): FieldElement {
        return _.add(_);
    }

    pub fn mul(other: FieldElement): FieldElement {
        let wide = _.val.mulWide(other.val);
        return FieldElement.reduceWide(wide);
    }

    pub fn square(): FieldElement {
        return _.mul(_);
    }

    /// Repeated squaring `n` times: self^{2^n}.
    pub fn squareN(n: usize): FieldElement {
        let acc = _;
        let i: usize = 0;
        while (i < n) {
            acc = acc.square();
            i += 1;
        }
        return acc;
    }

    /// Multiplicative inverse in F_p via Fermat's Little Theorem with optimal Mersenne addition chain:
    /// p - 2 = 2^521 - 3 = (2^519 - 1) * 4 + 1!
    /// Uses only 520 squarings and 13 multiplications!
    pub fn invert(): P521Error!FieldElement {
        if (_.isZero()) return P521Error.NotInvertible;
        let x1 = _;
        // x2 = x^(2^2 - 1)
        let x2 = x1.square().mul(x1);
        // x4 = x^(2^4 - 1)
        let x4 = x2.squareN(2).mul(x2);
        // x8 = x^(2^8 - 1)
        let x8 = x4.squareN(4).mul(x4);
        // x16 = x^(2^16 - 1)
        let x16 = x8.squareN(8).mul(x8);
        // x32 = x^(2^32 - 1)
        let x32 = x16.squareN(16).mul(x16);
        // x64 = x^(2^64 - 1)
        let x64 = x32.squareN(32).mul(x32);
        // x128 = x^(2^128 - 1)
        let x128 = x64.squareN(64).mul(x64);
        // x256 = x^(2^256 - 1)
        let x256 = x128.squareN(128).mul(x128);
        // x512 = x^(2^512 - 1)
        let x512 = x256.squareN(256).mul(x256);
        // x516 = x^(2^516 - 1)
        let x516 = x512.squareN(4).mul(x4);
        // x518 = x^(2^518 - 1)
        let x518 = x516.squareN(2).mul(x2);
        // x519 = x^(2^519 - 1)
        let x519 = x518.square().mul(x1);
        // x^(2^521 - 3) = (x^(2^519 - 1))^4 * x
        return x519.squareN(2).mul(x1);
    }

    /// Square root in F_p: since p = 2^521 - 1 == 3 (mod 4),
    /// (p + 1) / 4 = 2^519, so sqrt(a) = a^{2^{519}} (literally 519 squarings!).
    pub fn sqrt(): P521Error!FieldElement {
        let candidate = _.squareN(519);
        if (!candidate.square().eq(_)) return P521Error.NoSquareRoot;
        return candidate;
    }

    /// Compute `sqrt(num / den)` in a single inversion + sqrt (or fast Mersenne exponentiation).
    pub static fn sqrtRatio(num: FieldElement, den: FieldElement): SqrtRatioResult {
        if (den.isZero()) {
            return SqrtRatioResult { is_square: false, value: FieldElement.zero() };
        }
        let den_inv = den.invert() catch {
            return SqrtRatioResult { is_square: false, value: FieldElement.zero() };
        };
        let ratio = num.mul(den_inv);
        let cand = ratio.squareN(519);
        if (cand.square().eq(ratio)) {
            return SqrtRatioResult { is_square: true, value: cand };
        }
        // Return sqrt(Z * ratio) with Z = -4 for SSWU hash-to-curve
        let neg4 = FieldElement.fromU64(4).neg();
        let alt = neg4.mul(ratio).squareN(519);
        return SqrtRatioResult { is_square: false, value: alt };
    }

    /// Convert to LooseFieldElement (unreduced accumulator mirroring `src/arithmetic/field/loose.rs`).
    pub fn toLoose(): LooseFieldElement {
        return LooseFieldElement { val: _.val };
    }
}

pub struct SqrtRatioResult {
    is_square: bool;
    value: FieldElement;
}

/// Unreduced "loose" field element (mirrors `p521/src/arithmetic/field/loose.rs` fiat-crypto LooseFieldElement).
pub struct LooseFieldElement {
    val: U576;

    pub static fn fromTight(fe: FieldElement): LooseFieldElement {
        return LooseFieldElement { val: fe.val };
    }

    pub fn add(other: LooseFieldElement): LooseFieldElement {
        return LooseFieldElement { val: _.val.addWrapping(other.val) };
    }

    pub fn relax(): FieldElement {
        return FieldElement.reduceU576(_.val);
    }

    pub fn mul(other: LooseFieldElement): FieldElement {
        let a = _.relax();
        let b = other.relax();
        return a.mul(b);
    }
}

/// 19-limb 28-bit unsaturated representation (mirrors `p521/src/arithmetic/field/p521_32.rs` for 32-bit targets).
pub struct FieldElement32 {
    limbs: [19]u32;

    pub static fn fromFieldElement(fe: FieldElement): FieldElement32 {
        let out: [19]u32 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 18) {
            out[i] = @truncate(fe.val.getWindow(i * 28, 28));
            i += 1;
        }
        // Remaining 521 - 18*28 = 17 bits in limb 18
        out[18] = @truncate(fe.val.getWindow(18 * 28, 17));
        return FieldElement32 { limbs: out };
    }

    pub fn toFieldElement(): FieldElement {
        let acc = U576.zero();
        let i: usize = 19;
        while (i > 0) {
            i -= 1;
            // Shift acc left by 28 bits (except top limb)
            if (i < 18) {
                let s: usize = 0;
                while (s < 28) {
                    acc = acc.shl1();
                    s += 1;
                }
            }
            acc.limbs[0] |= @as(u64, _.limbs[i]);
        }
        return FieldElement.reduceU576(acc);
    }

    pub fn add(other: FieldElement32): FieldElement32 {
        let out: [19]u32 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let carry: u64 = 0;
        let i: usize = 0;
        while (i < 18) {
            let sum = @as(u64, _.limbs[i]) + @as(u64, other.limbs[i]) + carry;
            out[i] = @truncate(sum & 0x0FFFFFFF);
            carry = sum >> 28;
            i += 1;
        }
        let top = @as(u64, _.limbs[18]) + @as(u64, other.limbs[18]) + carry;
        out[18] = @truncate(top & 0x1FFFF);
        let wrap = top >> 17;
        // Fold wrap back into limb 0
        let c: u64 = wrap;
        i = 0;
        while (i < 18 && c != 0) {
            let s = @as(u64, out[i]) + c;
            out[i] = @truncate(s & 0x0FFFFFFF);
            c = s >> 28;
            i += 1;
        }
        out[18] = @truncate(@as(u64, out[18]) + c);
        return FieldElement32 { limbs: out };
    }
}

/// Montgomery's trick batch inversion in F_p (p = 2^521 - 1).
pub fn fieldBatchInvert(alloc: std.mem.Allocator, elements: []FieldElement): P521Error!void {
    if (elements.len == 0) return;
    let prods = unsafe { alloc.alloc(FieldElement, elements.len) } catch return P521Error.OutOfMemory;
    defer { unsafe { alloc.free(prods); } }

    let acc = FieldElement.one();
    let i: usize = 0;
    while (i < elements.len) {
        prods[i] = acc;
        if (!elements[i].isZero()) {
            acc = acc.mul(elements[i]);
        }
        i += 1;
    }
    let inv_acc = try acc.invert();
    i = elements.len;
    while (i > 0) {
        i -= 1;
        if (!elements[i].isZero()) {
            let orig = elements[i];
            elements[i] = inv_acc.mul(prods[i]);
            inv_acc = inv_acc.mul(orig);
        }
    }
}
