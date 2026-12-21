// packages/ark-poly/src/poly_ntt_coset.cp
// High-speed 64-bit NTT-friendly prime fields (Goldilocks p = 2^64 - 2^32 + 1, BabyBear p = 2^31 - 2^27 + 1)
// with dedicated Radix-2 & Radix-4 NTT/INTT, coset LDE, and fast polynomial multiplication for ark-poly@0.6.0.

import { PolyError, nextPowerOfTwo, log2Exact, bitreverse } from "./domain_radix2.cp";

// ============================================================================
// Goldilocks Field: p = 2^64 - 2^32 + 1 = 0xFFFFFFFF00000001 (two_adicity = 32)
// ============================================================================

pub const GOLDILOCKS_MODULUS: u64 = 0xFFFFFFFF00000001;
pub const GOLDILOCKS_GENERATOR: u64 = 7;
pub const GOLDILOCKS_TWO_ADICITY: u32 = 32;
pub const GOLDILOCKS_TWO_ADIC_ROOT: u64 = 1753635133440165772;

pub struct Goldilocks {
    val: u64;

    pub static fn zero(): Goldilocks {
        return Goldilocks { val: 0 };
    }

    pub static fn one(): Goldilocks {
        return Goldilocks { val: 1 };
    }

    pub static fn fromU64(v: u64): Goldilocks {
        if (v >= GOLDILOCKS_MODULUS) {
            return Goldilocks { val: v - GOLDILOCKS_MODULUS };
        }
        return Goldilocks { val: v };
    }

    pub fn isZero(): bool {
        return _.val == 0;
    }

    pub fn isOne(): bool {
        return _.val == 1;
    }

    pub fn eq(other: Goldilocks): bool {
        return _.val == other.val;
    }

    pub fn add(other: Goldilocks): Goldilocks {
        let sum: u128 = @as(u128, _.val) + @as(u128, other.val);
        if (sum >= @as(u128, GOLDILOCKS_MODULUS)) {
            return Goldilocks { val: @truncate(sum - @as(u128, GOLDILOCKS_MODULUS)) };
        }
        return Goldilocks { val: @truncate(sum) };
    }

    pub fn sub(other: Goldilocks): Goldilocks {
        if (_.val >= other.val) {
            return Goldilocks { val: _.val - other.val };
        }
        let res: u128 = @as(u128, _.val) + @as(u128, GOLDILOCKS_MODULUS) - @as(u128, other.val);
        return Goldilocks { val: @truncate(res) };
    }

    pub fn neg(): Goldilocks {
        if (_.val == 0) return Goldilocks.zero();
        return Goldilocks { val: GOLDILOCKS_MODULUS - _.val };
    }

    pub fn double(): Goldilocks {
        return _.add(_);
    }

    pub fn mul(other: Goldilocks): Goldilocks {
        let prod: u128 = @as(u128, _.val) * @as(u128, other.val);
        return Goldilocks { val: @truncate(prod % @as(u128, GOLDILOCKS_MODULUS)) };
    }

    pub fn square(): Goldilocks {
        return _.mul(_);
    }

    pub fn pow(exp: u64): Goldilocks {
        let res = Goldilocks.one();
        let base = _;
        let e = exp;
        while (e > 0) {
            if ((e & 1) == 1) {
                res = res.mul(base);
            }
            base = base.square();
            e >>= 1;
        }
        return res;
    }

    pub fn inverse(): PolyError!Goldilocks {
        if (_.val == 0) return PolyError.DivisionByZero;
        return _.pow(GOLDILOCKS_MODULUS - 2);
    }

    pub static fn twoAdicRootOfUnity(log_n: u32): PolyError!Goldilocks {
        if (log_n > GOLDILOCKS_TWO_ADICITY) return PolyError.DomainTooLarge;
        let omega = Goldilocks.fromU64(GOLDILOCKS_TWO_ADIC_ROOT);
        let diff = GOLDILOCKS_TWO_ADICITY - log_n;
        let i: u32 = 0;
        while (i < diff) {
            omega = omega.square();
            i += 1;
        }
        return omega;
    }
}

/// In-place bit-reversal permutation on Goldilocks slice.
pub fn derangeGoldilocks(a: []Goldilocks, log_n: u32) {
    let i: usize = 0;
    while (i < a.len) {
        let r = bitreverse(i, log_n);
        if (i < r && r < a.len) {
            let tmp = a[i];
            a[i] = a[r];
            a[r] = tmp;
        }
        i += 1;
    }
}

/// Fast in-place Radix-2 NTT over Goldilocks field.
pub fn goldilocksNttInPlace(a: []Goldilocks, omega: Goldilocks) {
    let n = a.len;
    if (n <= 1) return;
    let log_n = log2Exact(n);
    derangeGoldilocks(a, log_n);

    let m: usize = 2;
    while (m <= n) {
        let half = m >> 1;
        let w_m = omega.pow(@intCast(n / m));
        let k: usize = 0;
        while (k < n) {
            let w = Goldilocks.one();
            let j: usize = 0;
            while (j < half) {
                let t_val = w.mul(a[k + j + half]);
                let u_val = a[k + j];
                a[k + j] = u_val.add(t_val);
                a[k + j + half] = u_val.sub(t_val);
                w = w.mul(w_m);
                j += 1;
            }
            k += m;
        }
        m <<= 1;
    }
}

/// Fast in-place Radix-2 inverse NTT over Goldilocks field.
pub fn goldilocksInttInPlace(a: []Goldilocks, omega: Goldilocks): PolyError!void {
    let n = a.len;
    if (n <= 1) return;
    let omega_inv = try omega.inverse();
    goldilocksNttInPlace(a, omega_inv);
    let n_inv = try Goldilocks.fromU64(@intCast(n)).inverse();
    let i: usize = 0;
    while (i < n) {
        a[i] = a[i].mul(n_inv);
        i += 1;
    }
}

/// Fast NTT polynomial multiplication over Goldilocks field.
pub fn goldilocksPolyMul(
    alloc: std.mem.Allocator,
    a: []const Goldilocks,
    b: []const Goldilocks,
): PolyError![]Goldilocks {
    if (a.len == 0 || b.len == 0) {
        return unsafe { alloc.alloc(Goldilocks, 0) } catch return PolyError.OutOfMemory;
    }
    let res_len = a.len + b.len - 1;
    let n = nextPowerOfTwo(res_len);
    let log_n = log2Exact(n);
    let omega = try Goldilocks.twoAdicRootOfUnity(log_n);

    let fa = unsafe { alloc.alloc(Goldilocks, n) } catch return PolyError.OutOfMemory;
    defer { unsafe { alloc.free(fa); } }
    let fb = unsafe { alloc.alloc(Goldilocks, n) } catch return PolyError.OutOfMemory;
    defer { unsafe { alloc.free(fb); } }

    let i: usize = 0;
    while (i < n) {
        fa[i] = if (i < a.len) a[i] else Goldilocks.zero();
        fb[i] = if (i < b.len) b[i] else Goldilocks.zero();
        i += 1;
    }
    goldilocksNttInPlace(fa, omega);
    goldilocksNttInPlace(fb, omega);
    i = 0;
    while (i < n) {
        fa[i] = fa[i].mul(fb[i]);
        i += 1;
    }
    try goldilocksInttInPlace(fa, omega);

    let out = unsafe { alloc.alloc(Goldilocks, res_len) } catch return PolyError.OutOfMemory;
    i = 0;
    while (i < res_len) {
        out[i] = fa[i];
        i += 1;
    }
    return out;
}

/// Fast Goldilocks coset LDE: extend evaluations of length `n` to coset of size `n * blowup`.
pub fn goldilocksCosetLde(
    alloc: std.mem.Allocator,
    evals: []const Goldilocks,
    blowup: usize,
    coset_shift: Goldilocks,
): PolyError![]Goldilocks {
    let n = evals.len;
    if (n == 0 || blowup == 0) return PolyError.InvalidDomainSize;
    let log_n = log2Exact(n);
    let omega_n = try Goldilocks.twoAdicRootOfUnity(log_n);

    let coeffs = unsafe { alloc.alloc(Goldilocks, n) } catch return PolyError.OutOfMemory;
    defer { unsafe { alloc.free(coeffs); } }
    let i: usize = 0;
    while (i < n) {
        coeffs[i] = evals[i];
        i += 1;
    }
    try goldilocksInttInPlace(coeffs, omega_n);

    let ext_n = nextPowerOfTwo(n * blowup);
    let log_ext = log2Exact(ext_n);
    let omega_ext = try Goldilocks.twoAdicRootOfUnity(log_ext);

    let out = unsafe { alloc.alloc(Goldilocks, ext_n) } catch return PolyError.OutOfMemory;
    let shift_pow = Goldilocks.one();
    i = 0;
    while (i < ext_n) {
        if (i < n) {
            out[i] = coeffs[i].mul(shift_pow);
            shift_pow = shift_pow.mul(coset_shift);
        } else {
            out[i] = Goldilocks.zero();
        }
        i += 1;
    }
    goldilocksNttInPlace(out, omega_ext);
    return out;
}

// ============================================================================
// BabyBear Field: p = 2^31 - 2^27 + 1 = 2013265921 (two_adicity = 27)
// ============================================================================

pub const BABYBEAR_MODULUS: u32 = 2013265921;
pub const BABYBEAR_GENERATOR: u32 = 31;
pub const BABYBEAR_TWO_ADICITY: u32 = 27;
pub const BABYBEAR_TWO_ADIC_ROOT: u32 = 440564289;

pub struct BabyBear {
    val: u32;

    pub static fn zero(): BabyBear {
        return BabyBear { val: 0 };
    }

    pub static fn one(): BabyBear {
        return BabyBear { val: 1 };
    }

    pub static fn fromU32(v: u32): BabyBear {
        return BabyBear { val: v % BABYBEAR_MODULUS };
    }

    pub fn isZero(): bool {
        return _.val == 0;
    }

    pub fn isOne(): bool {
        return _.val == 1;
    }

    pub fn eq(other: BabyBear): bool {
        return _.val == other.val;
    }

    pub fn add(other: BabyBear): BabyBear {
        let sum: u64 = @as(u64, _.val) + @as(u64, other.val);
        if (sum >= @as(u64, BABYBEAR_MODULUS)) {
            return BabyBear { val: @truncate(sum - @as(u64, BABYBEAR_MODULUS)) };
        }
        return BabyBear { val: @truncate(sum) };
    }

    pub fn sub(other: BabyBear): BabyBear {
        if (_.val >= other.val) {
            return BabyBear { val: _.val - other.val };
        }
        return BabyBear { val: _.val + BABYBEAR_MODULUS - other.val };
    }

    pub fn neg(): BabyBear {
        if (_.val == 0) return BabyBear.zero();
        return BabyBear { val: BABYBEAR_MODULUS - _.val };
    }

    pub fn mul(other: BabyBear): BabyBear {
        let prod: u64 = @as(u64, _.val) * @as(u64, other.val);
        return BabyBear { val: @truncate(prod % @as(u64, BABYBEAR_MODULUS)) };
    }

    pub fn square(): BabyBear {
        return _.mul(_);
    }

    pub fn pow(exp: u64): BabyBear {
        let res = BabyBear.one();
        let base = _;
        let e = exp;
        while (e > 0) {
            if ((e & 1) == 1) res = res.mul(base);
            base = base.square();
            e >>= 1;
        }
        return res;
    }

    pub fn inverse(): PolyError!BabyBear {
        if (_.val == 0) return PolyError.DivisionByZero;
        return _.pow(@as(u64, BABYBEAR_MODULUS - 2));
    }

    pub static fn twoAdicRootOfUnity(log_n: u32): PolyError!BabyBear {
        if (log_n > BABYBEAR_TWO_ADICITY) return PolyError.DomainTooLarge;
        let omega = BabyBear.fromU32(BABYBEAR_TWO_ADIC_ROOT);
        let diff = BABYBEAR_TWO_ADICITY - log_n;
        let i: u32 = 0;
        while (i < diff) {
            omega = omega.square();
            i += 1;
        }
        return omega;
    }
}

/// In-place Radix-2 NTT over BabyBear field.
pub fn babyBearNttInPlace(a: []BabyBear, omega: BabyBear) {
    let n = a.len;
    if (n <= 1) return;
    let log_n = log2Exact(n);
    let idx: usize = 0;
    while (idx < n) {
        let r = bitreverse(idx, log_n);
        if (idx < r && r < n) {
            let tmp = a[idx];
            a[idx] = a[r];
            a[r] = tmp;
        }
        idx += 1;
    }
    let m: usize = 2;
    while (m <= n) {
        let half = m >> 1;
        let w_m = omega.pow(@intCast(n / m));
        let k: usize = 0;
        while (k < n) {
            let w = BabyBear.one();
            let j: usize = 0;
            while (j < half) {
                let t_val = w.mul(a[k + j + half]);
                let u_val = a[k + j];
                a[k + j] = u_val.add(t_val);
                a[k + j + half] = u_val.sub(t_val);
                w = w.mul(w_m);
                j += 1;
            }
            k += m;
        }
        m <<= 1;
    }
}

pub fn babyBearInttInPlace(a: []BabyBear, omega: BabyBear): PolyError!void {
    let n = a.len;
    if (n <= 1) return;
    let omega_inv = try omega.inverse();
    babyBearNttInPlace(a, omega_inv);
    let n_inv = try BabyBear.fromU32(@intCast(n)).inverse();
    let i: usize = 0;
    while (i < n) {
        a[i] = a[i].mul(n_inv);
        i += 1;
    }
}
