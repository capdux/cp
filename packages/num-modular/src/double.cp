// Double-width unsigned integer (`udouble` = 256-bit) based on `u128`.
// Ported 1:1 from crates.io/num-modular@0.7.0 (`src/double.rs`).

const std = @import("std");

/// Alias of the built-in unsigned integer type with max width (`u128`).
pub type umax = u128;

/// Alias of the built-in signed integer type with max width (`i128`).
pub type imax = i128;

const HALF_BITS: u7 = 64;
const LOW_MASK: u128 = 0xFFFF_FFFF_FFFF_FFFF;

/// Split result `(hi, lo)` of a `u128` into two 64-bit halves (stored in `u128`).
pub struct Split128 {
    hi: u128;
    lo: u128;
}

/// Quotient and remainder pair for `u128` division.
pub struct DivRem128 {
    q: u128;
    r: u128;
}

/// Quotient and remainder pair for `udouble` division.
pub struct DivRem256 {
    q: udouble;
    r: udouble;
}

/// Overflowing arithmetic result for `udouble`.
pub struct OverflowDouble {
    val: udouble;
    overflow: bool;
}

fn split128(v: u128): Split128 {
    return Split128 {
        hi: v >> HALF_BITS,
        lo: v & LOW_MASK,
    };
}

fn divRem128(n: u128, d: u128): DivRem128 {
    return DivRem128 {
        q: n / d,
        r: n % d,
    };
}

/// A 256-bit double-width unsigned integer type based on `umax` (`u128`).
pub struct Udouble {
    /// Most significant 128-bit half.
    hi: u128;
    /// Least significant 128-bit half.
    lo: u128;

    /// Maximum representable 256-bit value.
    pub static fn maxVal(): Udouble {
        return Udouble {
            hi: ~@as(u128, 0),
            lo: ~@as(u128, 0),
        };
    }

    /// Zero value.
    pub static fn zero(): Udouble {
        return Udouble { hi: 0, lo: 0 };
    }

    /// Constructs a `Udouble` from a single `u128` (`From<umax>`).
    pub static fn from(v: u128): Udouble {
        return Udouble { hi: 0, lo: v };
    }

    /// Constructs a `Udouble` from `(lo, hi)` halves.
    pub static fn fromHalves(lo: u128, hi: u128): Udouble {
        return Udouble { hi: hi, lo: lo };
    }

    /// Widening addition of two `u128` values into a 256-bit `Udouble`.
    pub static fn wideningAdd(lhs: u128, rhs: u128): Udouble {
        const res = @addWithOverflow(lhs, rhs);
        return Udouble {
            hi: @as(u128, res[1]),
            lo: res[0],
        };
    }

    /// Widening multiplication of two `u128` values into a 256-bit `Udouble`.
    pub static fn wideningMul(lhs: u128, rhs: u128): Udouble {
        const x = split128(lhs);
        const y = split128(rhs);

        let z2 = x.hi * y.hi;
        const p0 = split128(x.lo * y.lo);
        const p1 = split128(x.hi * y.lo + p0.hi);
        z2 += p1.hi;
        const p2 = split128(x.lo * y.hi + p1.lo);
        return Udouble {
            hi: z2 + p2.hi,
            lo: p0.lo | (p2.lo << HALF_BITS),
        };
    }

    /// Optimized widening squaring of a `u128` into a 256-bit `Udouble`.
    pub static fn wideningSquare(x_val: u128): Udouble {
        const x = split128(x_val);
        let z2 = x.hi * x.hi;
        const m = x.hi * x.lo;
        const p0 = split128(x.lo * x.lo);
        const p1 = split128(m + p0.hi);
        z2 += p1.hi;
        const p2 = split128(m + p1.lo);
        return Udouble {
            hi: z2 + p2.hi,
            lo: p0.lo | (p2.lo << HALF_BITS),
        };
    }

    /// Equality comparison.
    pub fn eql(rhs: Udouble): bool {
        return _.hi == rhs.hi && _.lo == rhs.lo;
    }

    /// Ordering comparison: returns -1 if `<`, 0 if `==`, 1 if `>`.
    pub fn cmp(rhs: Udouble): i8 {
        if (_.hi < rhs.hi) { return -1; }
        if (_.hi > rhs.hi) { return 1; }
        if (_.lo < rhs.lo) { return -1; }
        if (_.lo > rhs.lo) { return 1; }
        return 0;
    }

    /// Returns `true` if `self >= rhs`.
    pub fn gte(rhs: Udouble): bool {
        return _.cmp(rhs) >= 0;
    }

    /// Overflowing 256-bit addition.
    pub fn overflowingAdd(rhs: Udouble): OverflowDouble {
        const r_lo = @addWithOverflow(_.lo, rhs.lo);
        const r_hi1 = @addWithOverflow(_.hi, rhs.hi);
        const r_hi2 = @addWithOverflow(r_hi1[0], @as(u128, r_lo[1]));
        return OverflowDouble {
            val: Udouble { hi: r_hi2[0], lo: r_lo[0] },
            overflow: (r_hi1[1] != 0) || (r_hi2[1] != 0),
        };
    }

    /// 256-bit wrapping/unchecked addition (`Add<udouble>`).
    pub fn add(rhs: Udouble): Udouble {
        return _.overflowingAdd(rhs).val;
    }

    /// Adds a `u128` word to this `Udouble` (`Add<umax>`).
    pub fn addWord(rhs: u128): Udouble {
        const r_lo = @addWithOverflow(_.lo, rhs);
        const hi = if (r_lo[1] != 0) _.hi +% 1 else _.hi;
        return Udouble { hi: hi, lo: r_lo[0] };
    }

    /// 256-bit subtraction (`Sub<udouble>`).
    pub fn sub(rhs: Udouble): Udouble {
        const borrow: u128 = if (_.lo < rhs.lo) 1 else 0;
        const lo = _.lo -% rhs.lo;
        const hi = (_.hi -% rhs.hi) -% borrow;
        return Udouble { hi: hi, lo: lo };
    }

    /// Subtracts a `u128` word from this `Udouble` (`Sub<umax>`).
    pub fn subWord(rhs: u128): Udouble {
        const borrow: u128 = if (_.lo < rhs) 1 else 0;
        const lo = _.lo -% rhs;
        const hi = _.hi -% borrow;
        return Udouble { hi: hi, lo: lo };
    }

    /// Overflowing 256-bit by 256-bit multiplication.
    pub fn overflowingMul(rhs: Udouble): OverflowDouble {
        const c2 = _.hi != 0 && rhs.hi != 0;
        const p0 = Udouble.wideningMul(_.lo, rhs.lo);
        const z1x = @mulWithOverflow(_.lo, rhs.hi);
        const z1y = @mulWithOverflow(_.hi, rhs.lo);
        const z1z = @addWithOverflow(z1x[0], z1y[0]);
        const z1 = @addWithOverflow(z1z[0], p0.hi);
        const ovf = c2 || (z1x[1] != 0) || (z1y[1] != 0) || (z1z[1] != 0) || (z1[1] != 0);
        return OverflowDouble {
            val: Udouble { hi: z1[0], lo: p0.lo },
            overflow: ovf,
        };
    }

    /// Overflowing multiplication of `Udouble` by a single `u128` word.
    pub fn overflowingMul1(rhs: u128): OverflowDouble {
        const p0 = Udouble.wideningMul(_.lo, rhs);
        const m1 = @mulWithOverflow(_.hi, rhs);
        const a1 = @addWithOverflow(m1[0], p0.hi);
        return OverflowDouble {
            val: Udouble { hi: a1[0], lo: p0.lo },
            overflow: (m1[1] != 0) || (a1[1] != 0),
        };
    }

    /// Checked multiplication of `Udouble` by a single `u128` word.
    pub fn checkedMul1(rhs: u128): Udouble? {
        const res = _.overflowingMul1(rhs);
        if (res.overflow) {
            return null;
        }
        return res.val;
    }

    /// Multiplies `Udouble` by a single `u128` word (`Mul<umax>`).
    pub fn mulWord(rhs: u128): Udouble {
        return _.overflowingMul1(rhs).val;
    }

    /// Left shift by `rhs` bits (0..255).
    pub fn shlU32(rhs: u32): Udouble {
        if (rhs == 0) {
            return Udouble { hi: _.hi, lo: _.lo };
        }
        if (rhs >= 256) {
            return Udouble.zero();
        }
        if (rhs >= 128) {
            const s = @as(u7, @intCast(rhs - 128));
            return Udouble { hi: _.lo << s, lo: 0 };
        }
        const s = @as(u7, @intCast(rhs));
        const inv_s = @as(u7, @intCast(128 - rhs));
        return Udouble {
            hi: (_.hi << s) | (_.lo >> inv_s),
            lo: _.lo << s,
        };
    }

    /// Right shift by `rhs` bits (0..255).
    pub fn shrU32(rhs: u32): Udouble {
        if (rhs == 0) {
            return Udouble { hi: _.hi, lo: _.lo };
        }
        if (rhs >= 256) {
            return Udouble.zero();
        }
        if (rhs >= 128) {
            const s = @as(u7, @intCast(rhs - 128));
            return Udouble { hi: 0, lo: _.hi >> s };
        }
        const s = @as(u7, @intCast(rhs));
        const inv_s = @as(u7, @intCast(128 - rhs));
        return Udouble {
            hi: _.hi >> s,
            lo: (_.lo >> s) | (_.hi << inv_s),
        };
    }

    /// Checked left shift (returns `null` if `rhs >= 256`).
    pub fn checkedShl(rhs: u32): Udouble? {
        if (rhs < 256) {
            return _.shlU32(rhs);
        }
        return null;
    }

    /// Checked right shift (returns `null` if `rhs >= 256`).
    pub fn checkedShr(rhs: u32): Udouble? {
        if (rhs < 256) {
            return _.shrU32(rhs);
        }
        return null;
    }

    /// Bitwise AND.
    pub fn bitAnd(rhs: Udouble): Udouble {
        return Udouble { hi: _.hi & rhs.hi, lo: _.lo & rhs.lo };
    }

    /// Bitwise OR.
    pub fn bitOr(rhs: Udouble): Udouble {
        return Udouble { hi: _.hi | rhs.hi, lo: _.lo | rhs.lo };
    }

    /// Bitwise XOR.
    pub fn bitXor(rhs: Udouble): Udouble {
        return Udouble { hi: _.hi ^ rhs.hi, lo: _.lo ^ rhs.lo };
    }

    /// Bitwise NOT.
    pub fn bitNot(): Udouble {
        return Udouble { hi: ~_.hi, lo: ~_.lo };
    }

    /// Counts leading zero bits across all 256 bits.
    pub fn leadingZeros(): u32 {
        if (_.hi == 0) {
            return @as(u32, @clz(_.lo)) + 128;
        }
        return @as(u32, @clz(_.hi));
    }

    /// 256-bit by 256-bit long division returning `(quotient, remainder)`.
    pub fn divRem2by2(other: Udouble): DivRem256 {
        let n = Udouble { hi: _.hi, lo: _.lo };
        let d = other;
        let q = Udouble.zero();

        const nbits = 256 - n.leadingZeros();
        const dbits = 256 - d.leadingZeros();
        if (dbits == 0 || nbits < dbits) {
            return DivRem256 { q: q, r: n };
        }

        let shift = nbits - dbits;
        d = d.shlU32(shift);
        while (true) {
            if (n.gte(d)) {
                q = q.addWord(1);
                n = n.sub(d);
            }
            if (shift == 0) {
                break;
            }
            d = d.shrU32(1);
            q = q.shlU32(1);
            shift -= 1;
        }
        return DivRem256 { q: q, r: n };
    }

    /// Double-by-single division (`udiv_qrnnd`) assuming `self.hi < other`.
    pub fn divRem2by1(other: u128): DivRem128 {
        const B: u128 = @as(u128, 1) << HALF_BITS;
        const s: u32 = @as(u32, @clz(other));
        const n = _.shlU32(s);
        const d = if (s == 0) other else (other << @as(u7, @intCast(s)));
        const ds = split128(d);
        const ns = split128(n.lo);

        const qr1 = divRem128(n.hi, ds.hi);
        let q1 = qr1.q;
        let rhat = qr1.r;
        while (q1 >= B || q1 * ds.lo > B * rhat + ns.hi) {
            q1 -= 1;
            rhat += ds.hi;
            if (rhat >= B) {
                break;
            }
        }

        const r21 = (n.hi *% B +% ns.hi) -% (q1 *% d);

        const qr0 = divRem128(r21, ds.hi);
        let q0 = qr0.q;
        let rhat0 = qr0.r;
        while (q0 >= B || q0 * ds.lo > B * rhat0 + ns.lo) {
            q0 -= 1;
            rhat0 += ds.hi;
            if (rhat0 >= B) {
                break;
            }
        }

        const rem_shifted = (r21 *% B +% ns.lo) -% (q0 *% d);
        const r = if (s == 0) rem_shifted else (rem_shifted >> @as(u7, @intCast(s)));
        const q = q1 * B + q0;
        return DivRem128 { q: q, r: r };
    }

    /// Divides this `Udouble` by a `u128` word (`Div<umax>`).
    pub fn divWord(rhs: u128): Udouble {
        if (_.hi < rhs) {
            return Udouble { hi: 0, lo: _.divRem2by1(rhs).q };
        }
        const qr = divRem128(_.hi, rhs);
        const low_q = (Udouble { hi: qr.r, lo: _.lo }).divRem2by1(rhs).q;
        return Udouble { hi: qr.q, lo: low_q };
    }

    /// Computes remainder of this `Udouble` divided by a `u128` word (`Rem<umax>`).
    pub fn remWord(rhs: u128): u128 {
        if (_.hi < rhs) {
            return _.divRem2by1(rhs).r;
        }
        const reduced = Udouble { hi: _.hi % rhs, lo: _.lo };
        return reduced.divRem2by1(rhs).r;
    }
}

/// Alias matching upstream `num_modular::udouble`.
pub type udouble = Udouble;
