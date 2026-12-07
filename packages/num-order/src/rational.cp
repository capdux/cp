// Exact Rational (Ratio) and Complex number ordering & hashing for num-order
// Mirrors crates.io/num-order@1.2.0 num-rational and num-complex support.
const std = @import("std");
import { Ordering, cmpSame, floatExp64 } from "./ord.cp";
import {
    M127U,
    HASH_INF,
    HASH_NEGINF,
    PROOT,
    mulModM127,
    modInvM127,
    hashI128,
    floatHash32,
    floatHash64,
    feedKey,
    NumHasher,
} from "./hash.cp";

/// Exact 256-bit unsigned integer for lossless 128x128 cross-multiplication.
pub struct U256 {
    hi: u128,
    lo: u128,

    pub static fn mulWide(a: u128, b: u128) -> U256 {
        const a_lo: u128 = a & 0xffffffffffffffff;
        const a_hi: u128 = a >> 64;
        const b_lo: u128 = b & 0xffffffffffffffff;
        const b_hi: u128 = b >> 64;

        const p0: u128 = a_lo * b_lo;
        const p1: u128 = a_lo * b_hi;
        const p2: u128 = a_hi * b_lo;
        const p3: u128 = a_hi * b_hi;

        const mid = (p0 >> 64) + (p1 & 0xffffffffffffffff) + (p2 & 0xffffffffffffffff);
        const lo: u128 = (p0 & 0xffffffffffffffff) | (mid << 64);
        const hi: u128 = p3 + (p1 >> 64) + (p2 >> 64) + (mid >> 64);
        return U256 { hi: hi, lo: lo };
    }

    pub fn cmp(other: U256) -> Ordering {
        if (_.hi < other.hi) return Ordering.Less;
        if (_.hi > other.hi) return Ordering.Greater;
        if (_.lo < other.lo) return Ordering.Less;
        if (_.lo > other.lo) return Ordering.Greater;
        return Ordering.Equal;
    }

    pub fn shl(shift: u8) -> U256 {
        if (shift == 0) return _.*;
        if (shift >= 255) return U256 { hi: 0, lo: 0 };
        if (shift >= 128) {
            const s: u7 = @intCast(shift - 128);
            return U256 { hi: _.lo << s, lo: 0 };
        }
        const s: u7 = @intCast(shift);
        const inv: u7 = @intCast(128 - @as(u16, shift));
        return U256 {
            hi: (_.hi << s) | (_.lo >> inv),
            lo: _.lo << s,
        };
    }
}

fn gcdU128(a_in: u128, b_in: u128) -> u128 {
    let a = a_in;
    let b = b_in;
    while (b != 0) {
        const t = a % b;
        a = b;
        b = t;
    }
    return a;
}

fn absI128(x: i128) -> u128 {
    if (x >= 0) return @intCast(x);
    return @as(u128, @bitCast(@as(i128, 0) -% x));
}

/// Exact rational number `numer / denom` with `denom > 0` and `gcd(|numer|, denom) == 1`.
pub struct Ratio {
    numer: i128,
    denom: i128,

    /// Create a reduced `Ratio` from `numer` and `denom`. Panics if `denom == 0`.
    pub static fn new(numer_in: i128, denom_in: i128) -> Ratio {
        if (denom_in == 0) {
            @panic("Ratio denominator cannot be zero");
        }
        let n = numer_in;
        let d = denom_in;
        if (d < 0) {
            n = -n;
            d = -d;
        }
        if (n == 0) {
            return Ratio { numer: 0, denom: 1 };
        }
        const g = gcdU128(absI128(n), @intCast(d));
        const g_signed: i128 = @intCast(g);
        return Ratio {
            numer: @divTrunc(n, g_signed),
            denom: @divTrunc(d, g_signed),
        };
    }

    /// Create a `Ratio` from an integer `n / 1`.
    pub static fn fromInt(n: i128) -> Ratio {
        return Ratio { numer: n, denom: 1 };
    }

    pub fn isZero() -> bool {
        return _.numer == 0;
    }

    pub fn isNegative() -> bool {
        return _.numer < 0;
    }

    pub fn isInteger() -> bool {
        return _.denom == 1;
    }

    /// Compare two `Ratio` values using lossless 256-bit cross-multiplication.
    pub fn cmpRatio(other: Ratio) -> Ordering {
        const an = _.numer;
        const bn = other.numer;
        if (an < 0 and bn >= 0) return Ordering.Less;
        if (an >= 0 and bn < 0) return Ordering.Greater;
        if (an == 0 and bn == 0) return Ordering.Equal;

        const lhs = U256.mulWide(absI128(an), @intCast(other.denom));
        const rhs = U256.mulWide(absI128(bn), @intCast(_.denom));
        const mag = lhs.cmp(rhs);
        return if (an < 0) mag.reverse() else mag;
    }

    /// Compare a `Ratio` against any signed or unsigned primitive integer.
    pub fn cmpInt(val: anytype) -> Ordering {
        const T = @TypeOf(val);
        const info = @typeInfo(T).int;
        if (info.signedness == .signed) {
            return _.cmpRatio(Ratio.fromInt(@intCast(val)));
        }
        // Unsigned integer
        if (_.numer < 0) return Ordering.Less;
        const uv: u128 = @intCast(val);
        const lhs = U256 { hi: 0, lo: @intCast(_.numer) };
        const rhs = U256.mulWide(uv, @intCast(_.denom));
        return lhs.cmp(rhs);
    }

    /// Compare a `Ratio` against an `f64` with exact IEEE-754 mantissa/exponent arithmetic.
    pub fn partialCmpF64(fv: f64) -> Ordering? {
        if (std.math.isNan(fv)) return null;
        if (std.math.isInf(fv)) {
            return if (fv > 0.0) Ordering.Less else Ordering.Greater;
        }
        if (fv == 0.0) {
            if (_.numer < 0) return Ordering.Less;
            if (_.numer > 0) return Ordering.Greater;
            return Ordering.Equal;
        }
        if (_.numer < 0 and fv > 0.0) return Ordering.Less;
        if (_.numer >= 0 and fv < 0.0) return Ordering.Greater;

        // Same sign: compare |numer / denom| vs |fv| = mant * 2^exp
        const bits: u64 = @bitCast(fv);
        const raw_exp: i32 = @intCast((bits >> 52) & 0x7ff);
        const raw_mant: u64 = bits & 0xfffffffffffff;
        let mant: u128 = if (raw_exp == 0)
            @as(u128, raw_mant) << 1
        else
            @as(u128, raw_mant | 0x10000000000000);
        let exp: i32 = raw_exp - (0x3ff + 52);

        // Strip trailing zeros from mantissa to minimize shift width
        while (mant != 0 and (mant & 1) == 0) {
            mant >>= 1;
            exp += 1;
        }

        const abs_n = absI128(_.numer);
        const d: u128 = @intCast(_.denom);

        let mag_ord: Ordering = Ordering.Equal;
        if (exp >= 0) {
            // Compare abs_n vs (mant * d) * 2^exp
            if (exp >= 192) {
                mag_ord = Ordering.Less;
            } else {
                const rhs_base = U256.mulWide(mant, d);
                const shifted = rhs_base.shl(@intCast(exp));
                // Check overflow on shift
                const leading = @clz(rhs_base.hi);
                const overflowed = if (rhs_base.hi != 0)
                    exp > @as(i32, leading)
                else
                    exp > (128 + @as(i32, @clz(rhs_base.lo)));
                if (overflowed) {
                    mag_ord = Ordering.Less;
                } else {
                    const lhs = U256 { hi: 0, lo: abs_n };
                    mag_ord = lhs.cmp(shifted);
                }
            }
        } else {
            // exp < 0: compare abs_n * 2^(-exp) vs mant * d
            const neg_exp: i32 = -exp;
            if (neg_exp >= 256) {
                mag_ord = Ordering.Greater;
            } else {
                const lhs_base = U256 { hi: 0, lo: abs_n };
                const overflowed = neg_exp > (128 + @as(i32, @clz(abs_n)));
                if (overflowed) {
                    mag_ord = Ordering.Greater;
                } else {
                    const lhs = lhs_base.shl(@intCast(neg_exp));
                    const rhs = U256.mulWide(mant, d);
                    mag_ord = lhs.cmp(rhs);
                }
            }
        }

        return if (_.numer < 0) mag_ord.reverse() else mag_ord;
    }

    /// Compare a `Ratio` against an `f32`.
    pub fn partialCmpF32(fv: f32) -> Ordering? {
        return _.partialCmpF64(@floatCast(fv));
    }

    /// Numerically consistent hash key modulo `M127`:
    /// `sgn(numer) * (|numer| * denom^-1 mod M127)`.
    pub fn hashKey() -> i128 {
        const ub: u128 = @intCast(_.denom);
        const binv_opt = modInvM127(ub);
        if (binv_opt == null) {
            return if (_.numer > 0) HASH_INF else HASH_NEGINF;
        }
        const binv = binv_opt.?;
        const ua = absI128(_.numer);
        const ab: i128 = @intCast(mulModM127(ua, binv));
        return if (_.numer >= 0) hashI128(ab) else hashI128(-ab);
    }

    /// Feed consistent numeric hash into a streaming hasher.
    pub fn hashInto(hasher: anytype) {
        feedKey(hasher, _.hashKey());
    }

    /// One-shot 64-bit consistent hash matching equal integers and floats.
    pub fn hash64() -> u64 {
        let h = NumHasher.init();
        feedKey(&h, _.hashKey());
        return h.finish();
    }
}

/// Complex number with `f64` real and imaginary parts, mirroring `num_complex::Complex64`.
pub struct Complex64 {
    re: f64,
    im: f64,

    pub static fn new(re: f64, im: f64) -> Complex64 {
        return Complex64 { re: re, im: im };
    }

    pub fn isReal() -> bool {
        return _.im == 0.0;
    }

    pub fn eqlComplex(other: Complex64) -> bool {
        return cmpSame(f64, _.re, other.re) == Ordering.Equal and
            cmpSame(f64, _.im, other.im) == Ordering.Equal;
    }

    /// Partial comparison with a real number: returns `null` if `im != 0` or `NaN`.
    pub fn partialCmpReal(val: anytype) -> Ordering? {
        if (std.math.isNan(_.re) or std.math.isNan(_.im)) return null;
        if (_.im != 0.0) return null;
        return @import("./ord.cp").numPartialCmp(_.re, val);
    }

    /// Numerically consistent hash key matching real numbers when `im == 0`.
    pub fn hashKey() -> i128 {
        const a = floatHash64(_.re);
        const b = floatHash64(_.im);
        if (b == 0) {
            return hashI128(a);
        }
        let bterm: i128 = 0;
        if (b >= 0) {
            const pb = mulModM127(@intCast(b), PROOT);
            const sq = mulModM127(pb, pb);
            bterm = -@as(i128, @intCast(sq));
        } else {
            const pb = mulModM127(absI128(b), PROOT);
            const sq = mulModM127(pb, pb);
            bterm = @intCast(sq);
        }
        // Reduce a + bterm modulo M127
        const sum = a +% bterm;
        return hashI128(sum);
    }

    pub fn hash64() -> u64 {
        let h = NumHasher.init();
        feedKey(&h, _.hashKey());
        return h.finish();
    }
}

/// Complex number with `f32` real and imaginary parts, mirroring `num_complex::Complex32`.
pub struct Complex32 {
    re: f32,
    im: f32,

    pub static fn new(re: f32, im: f32) -> Complex32 {
        return Complex32 { re: re, im: im };
    }

    pub fn toComplex64() -> Complex64 {
        return Complex64 {
            re: @floatCast(_.re),
            im: @floatCast(_.im),
        };
    }

    pub fn hashKey() -> i128 {
        const a = floatHash32(_.re);
        const b = floatHash32(_.im);
        if (b == 0) {
            return hashI128(a);
        }
        let bterm: i128 = 0;
        if (b >= 0) {
            const pb = mulModM127(@intCast(b), PROOT);
            const sq = mulModM127(pb, pb);
            bterm = -@as(i128, @intCast(sq));
        } else {
            const pb = mulModM127(absI128(b), PROOT);
            const sq = mulModM127(pb, pb);
            bterm = @intCast(sq);
        }
        return hashI128(a +% bterm);
    }

    pub fn hash64() -> u64 {
        let h = NumHasher.init();
        feedKey(&h, _.hashKey());
        return h.finish();
    }
}
