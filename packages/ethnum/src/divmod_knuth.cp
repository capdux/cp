// Multi-word Knuth Algorithm D 64-bit limb division and 256-bit modular arithmetic.
// Mirrors `crates.io/ethnum@1.5.3/src/intrinsics/native/divmod.rs` and extends with
// exact 512-bit modular reduction (`addMod256`, `subMod256`, `mulMod256`, `expMod256`, `invMod256`, `gcd256`).

const std = @import("std");
import { U256 } from "./u256.cp";
import { DivRemResult } from "./error.cp";
import { umulWide, udivmod4, uclz, ucmp, usub3, uadd3, ushl3, ushr3 } from "./intrinsics.cp";

/// 4-limb 64-bit representation of a 256-bit unsigned integer in little-endian limb order
/// (`limbs[0]` = least significant 64 bits, `limbs[3]` = most significant 64 bits).
pub struct Limbs4 {
    limbs: [4]u64,

    /// Convert a `U256` into 4 little-endian `u64` limbs.
    pub static fn fromU256(v: U256): Limbs4 {
        const w = v.intoWords();
        return Limbs4{
            .limbs = [
                @truncate(w.lo),
                @truncate(w.lo >> 64),
                @truncate(w.hi),
                @truncate(w.hi >> 64),
            ],
        };
    }

    /// Reconstruct a `U256` from 4 little-endian `u64` limbs.
    pub fn toU256(): U256 {
        return U256.fromU64Words(_.limbs[3], _.limbs[2], _.limbs[1], _.limbs[0]);
    }

    /// Return the number of significant 64-bit limbs (0..=4).
    pub fn activeLen(): usize {
        let n: usize = 4;
        while (n > 0 && _.limbs[n - 1] == 0) {
            n -= 1;
        }
        return n;
    }

    /// Return `true` if all 4 limbs are zero.
    pub fn isZero(): bool {
        return _.limbs[0] == 0 && _.limbs[1] == 0 && _.limbs[2] == 0 && _.limbs[3] == 0;
    }

    /// Return the index of the highest non-zero limb, or `null` if zero.
    pub fn topLimbIndex(): usize? {
        const len = _.activeLen();
        if (len == 0) {
            return null;
        }
        return len - 1;
    }
}

/// Result of dividing a 256-bit unsigned integer by a 64-bit divisor.
pub struct DivRemU64 {
    quot: U256,
    rem: u64,
}

/// Result of dividing a 256-bit unsigned integer by a 128-bit divisor.
pub struct DivRemU128 {
    quot: U256,
    rem: u128,
}

/// Fast 256-bit by 64-bit division (`udiv256By64`), returning `(U256 quotient, u64 remainder)`.
/// Caller must ensure `divisor != 0`.
pub fn udiv256By64(dividend: U256, divisor: u64): DivRemU64 {
    const src = Limbs4.fromU256(dividend);
    let q_limbs: [4]u64 = [0, 0, 0, 0];
    let rem: u128 = 0;
    const d128: u128 = divisor as u128;

    let idx: usize = 4;
    while (idx > 0) {
        idx -= 1;
        const cur: u128 = (rem << 64) | @as(u128, src.limbs[idx]);
        q_limbs[idx] = @intCast(cur / d128);
        rem = cur % d128;
    }

    const q = Limbs4{ .limbs = q_limbs }.toU256();
    return DivRemU64{
        .quot = q,
        .rem = @intCast(rem),
    };
}

/// Checked 256-bit by 64-bit division returning `null` if `divisor == 0`.
pub fn checkedUdiv256By64(dividend: U256, divisor: u64): DivRemU64? {
    if (divisor == 0) {
        return null;
    }
    return udiv256By64(dividend, divisor);
}

/// Fast 256-bit by 128-bit division (`udiv256By128`), returning `(U256 quotient, u128 remainder)`.
/// Caller must ensure `divisor != 0`.
pub fn udiv256By128(dividend: U256, divisor: u128): DivRemU128 {
    if (divisor <= std.math.maxInt(u64)) {
        const res = udiv256By64(dividend, @intCast(divisor));
        return DivRemU128{
            .quot = res.quot,
            .rem = res.rem as u128,
        };
    }
    const w = dividend.intoWords();
    if (w.hi == 0) {
        return DivRemU128{
            .quot = U256.new(w.lo / divisor),
            .rem = w.lo % divisor,
        };
    }
    const dm = udivmod4([w.lo, w.hi], [divisor, 0]);
    return DivRemU128{
        .quot = U256.fromWords(dm.quot[1], dm.quot[0]),
        .rem = dm.rem[0],
    };
}

/// Checked 256-bit by 128-bit division returning `null` if `divisor == 0`.
pub fn checkedUdiv256By128(dividend: U256, divisor: u128): DivRemU128? {
    if (divisor == 0) {
        return null;
    }
    return udiv256By128(dividend, divisor);
}

/// Knuth Algorithm D normalization shift for a multi-limb 64-bit array.
fn shiftLeftLimbs(src: []const u64, dst: []u64, shift: u6): u64 {
    if (shift == 0) {
        for (i of 0..src.len) {
            dst[i] = src[i];
        }
        return 0;
    }
    const inv: u6 = @intCast(64 - @as(u7, shift));
    let carry: u64 = 0;
    for (i of 0..src.len) {
        const cur = src[i];
        dst[i] = (cur << shift) | carry;
        carry = cur >> inv;
    }
    return carry;
}

/// Knuth Algorithm D denormalization right-shift for a multi-limb 64-bit array.
fn shiftRightLimbs(src: []const u64, dst: []u64, shift: u6) {
    if (shift == 0) {
        for (i of 0..src.len) {
            dst[i] = src[i];
        }
        return;
    }
    const inv: u6 = @intCast(64 - @as(u7, shift));
    let carry: u64 = 0;
    let idx: usize = src.len;
    while (idx > 0) {
        idx -= 1;
        const cur = src[idx];
        dst[idx] = (cur >> shift) | carry;
        carry = cur << inv;
    }
}

/// Knuth Algorithm D 4-limb unsigned 256-bit division (`udivmod4Knuth`).
/// Mirrors `ethnum::intrinsics::native::divmod::udivmod4` with 64-bit limb normalization.
/// Caller must ensure `divisor != 0`.
pub fn udivmod4Knuth(dividend: U256, divisor: U256): DivRemResult(U256) {
    if (dividend.lt(divisor)) {
        return DivRemResult(U256){ .quot = U256.ZERO, .rem = dividend };
    }
    if (dividend.eql(divisor)) {
        return DivRemResult(U256){ .quot = U256.ONE, .rem = U256.ZERO };
    }

    const u_limbs = Limbs4.fromU256(dividend);
    const v_limbs = Limbs4.fromU256(divisor);
    const n = v_limbs.activeLen();
    const m_plus_n = u_limbs.activeLen();

    // Fast path for single 64-bit limb divisor
    if (n == 1) {
        const res = udiv256By64(dividend, v_limbs.limbs[0]);
        return DivRemResult(U256){
            .quot = res.quot,
            .rem = U256.fromU64(res.rem),
        };
    }

    const m = m_plus_n - n;
    const s_u32: u32 = @clz(v_limbs.limbs[n - 1]);
    const s: u6 = @intCast(s_u32);

    // Normalize divisor `vn[0..n]` and dividend `un[0..m+n+1]`
    let vn: [4]u64 = [0, 0, 0, 0];
    * = shiftLeftLimbs(v_limbs.limbs[0..n], vn[0..n], s);

    let un: [5]u64 = [0, 0, 0, 0, 0];
    un[m_plus_n] = shiftLeftLimbs(u_limbs.limbs[0..m_plus_n], un[0..m_plus_n], s);

    let q: [4]u64 = [0, 0, 0, 0];
    const vn_hi: u128 = vn[n - 1] as u128;
    const vn_next: u128 = vn[n - 2] as u128;

    let j_plus_1: usize = m + 1;
    while (j_plus_1 > 0) {
        j_plus_1 -= 1;
        const j = j_plus_1;

        // Estimate quotient digit `qhat`
        const num: u128 = (@as(u128, un[j + n]) << 64) | @as(u128, un[j + n - 1]);
        let qhat: u128 = num / vn_hi;
        let rhat: u128 = num % vn_hi;

        const base: u128 = @as(u128, 1) << 64;
        while (qhat >= base || (qhat * vn_next > (rhat << 64) + @as(u128, un[j + n - 2]))) {
            qhat -= 1;
            rhat += vn_hi;
            if (rhat >= base) {
                break;
            }
        }

        // Multiply and subtract `qhat * vn` from `un[j .. j + n + 1]`
        let borrow: i128 = 0;
        let carry: u128 = 0;
        for (i of 0..n) {
            const p: u128 = qhat * @as(u128, vn[i]) + carry;
            carry = p >> 64;
            const p_lo: u64 = @truncate(p);
            const t: i128 = @as(i128, un[j + i]) - @as(i128, p_lo) - borrow;
            if (t < 0) {
                un[j + i] = @truncate(@as(u128, @bitCast(t + @as(i128, 1 << 64))));
                borrow = 1;
            } else {
                un[j + i] = @intCast(t);
                borrow = 0;
            }
        }
        const t_top: i128 = @as(i128, un[j + n]) - @as(i128, @intCast(carry)) - borrow;
        if (t_top < 0) {
            // Overestimated by 1: add back `vn`
            qhat -= 1;
            let add_c: u128 = 0;
            for (i of 0..n) {
                const sum: u128 = @as(u128, un[j + i]) + @as(u128, vn[i]) + add_c;
                un[j + i] = @truncate(sum);
                add_c = sum >> 64;
            }
            un[j + n] = @truncate(@as(u128, @bitCast(t_top)) +% add_c);
        } else {
            un[j + n] = @intCast(t_top);
        }
        q[j] = @intCast(qhat);
    }

    // Denormalize remainder `un[0..n]`
    let r: [4]u64 = [0, 0, 0, 0];
    shiftRightLimbs(un[0..n], r[0..n], s);

    return DivRemResult(U256){
        .quot = Limbs4{ .limbs = q }.toU256(),
        .rem = Limbs4{ .limbs = r }.toU256(),
    };
}

// ============================================================================
// Exact 512-bit modular reduction & 256-bit modular arithmetic
// ============================================================================

/// Reduce a 512-bit unsigned integer `(high * 2^256 + low)` modulo `modulus` (`modulus != 0`).
pub fn remU512ByU256(high: U256, low: U256, modulus: U256): U256 {
    if (high.isZero()) {
        return low.wrappingRem(modulus);
    }
    let rem = high.wrappingRem(modulus);
    // Shift in the 256 bits of `low` one bit at a time with modular reduction.
    const lo_words = low.intoWords();
    let bit_idx: u32 = 256;
    while (bit_idx > 0) {
        bit_idx -= 1;
        const bit_val: u1 = if (bit_idx >= 128)
            @truncate(lo_words.hi >> @as(u7, @intCast(bit_idx - 128)))
        else
            @truncate(lo_words.lo >> @as(u7, @intCast(bit_idx)));

        // Compute `2 * rem + bit_val (mod modulus)` without overflow
        const dbl = rem.overflowingAdd(rem);
        let cur = dbl.value;
        let carry = dbl.overflow;
        if (bit_val == 1) {
            const inc = cur.overflowingAdd(U256.ONE);
            cur = inc.value;
            carry = carry || inc.overflow;
        }
        if (carry || cur.ge(modulus)) {
            cur = cur.wrappingSub(modulus);
        }
        rem = cur;
    }
    return rem;
}

/// Exact overflow-free modular addition `(a + b) mod m`, returning `0` if `m == 0`.
pub fn addMod256(a: U256, b: U256, m: U256): U256 {
    if (m.isZero()) {
        return U256.ZERO;
    }
    const ar = a.wrappingRem(m);
    const br = b.wrappingRem(m);
    const sum = ar.overflowingAdd(br);
    if (sum.overflow || sum.value.ge(m)) {
        return sum.value.wrappingSub(m);
    }
    return sum.value;
}

/// Exact overflow-free modular subtraction `(a - b) mod m`, returning `0` if `m == 0`.
pub fn subMod256(a: U256, b: U256, m: U256): U256 {
    if (m.isZero()) {
        return U256.ZERO;
    }
    const ar = a.wrappingRem(m);
    const br = b.wrappingRem(m);
    if (ar.ge(br)) {
        return ar.wrappingSub(br);
    }
    return m.wrappingSub(br.wrappingSub(ar));
}

/// Exact overflow-free modular multiplication `(a * b) mod m` via 512-bit widening product.
/// Returns `0` if `m == 0` (matching EVM `MULMOD`).
pub fn mulMod256(a: U256, b: U256, m: U256): U256 {
    if (m.isZero()) {
        return U256.ZERO;
    }
    const ar = a.wrappingRem(m);
    const br = b.wrappingRem(m);
    if (ar.isZero() || br.isZero()) {
        return U256.ZERO;
    }
    const wide = ar.wideningMul(br);
    return remU512ByU256(wide.high, wide.low, m);
}

/// Modular exponentiation `(base^exp) mod m` using binary square-and-multiply.
/// Returns `0` if `m == 0` or `m == 1`.
pub fn expMod256(base: U256, exp: U256, m: U256): U256 {
    if (m.isZero() || m.eql(U256.ONE)) {
        return U256.ZERO;
    }
    let result = U256.ONE;
    let b = base.wrappingRem(m);
    let e = exp;
    while (!e.isZero()) {
        if ((e.asU8() & 1) == 1) {
            result = mulMod256(result, b, m);
        }
        e = e.wrappingShr(1);
        if (!e.isZero()) {
            b = mulMod256(b, b, m);
        }
    }
    return result;
}

/// Greatest common divisor `gcd(a, b)` using the binary Stein algorithm.
pub fn gcd256(a_in: U256, b_in: U256): U256 {
    if (a_in.isZero()) { return b_in; }
    if (b_in.isZero()) { return a_in; }

    let a = a_in;
    let b = b_in;
    const shift = @min(a.trailingZeros(), b.trailingZeros());
    a = a.wrappingShr(a.trailingZeros());
    while (!b.isZero()) {
        b = b.wrappingShr(b.trailingZeros());
        if (a.gt(b)) {
            const tmp = a;
            a = b;
            b = tmp;
        }
        b = b.wrappingSub(a);
    }
    return a.wrappingShl(shift);
}

/// Checked least common multiple `lcm(a, b)`, returning `null` on 256-bit overflow.
pub fn checkedLcm256(a: U256, b: U256): U256? {
    if (a.isZero() || b.isZero()) {
        return U256.ZERO;
    }
    const g = gcd256(a, b);
    return a.wrappingDiv(g).checkedMul(b);
}

/// Modular multiplicative inverse `a^(-1) mod m` using the extended Euclidean algorithm.
/// Returns `null` if `m <= 1` or `gcd(a, m) != 1`.
pub fn invMod256(a: U256, m: U256): U256? {
    if (m.le(U256.ONE)) {
        return null;
    }
    const ar = a.wrappingRem(m);
    if (ar.isZero()) {
        return null;
    }

    // Track `(t, new_t)` with explicit sign flags to avoid 256-bit signed overflow.
    let t = U256.ZERO;
    let t_neg = false;
    let new_t = U256.ONE;
    let new_t_neg = false;

    let r = m;
    let new_r = ar;

    while (!new_r.isZero()) {
        const dm = r.wrappingDivRem(new_r);
        const q = dm.quot;

        // next_t = t - q * new_t (signed magnitude arithmetic)
        const q_nt = q.wrappingMul(new_t);
        let next_t = U256.ZERO;
        let next_t_neg = false;
        if (t_neg == new_t_neg) {
            if (t.ge(q_nt)) {
                next_t = t.wrappingSub(q_nt);
                next_t_neg = t_neg;
            } else {
                next_t = q_nt.wrappingSub(t);
                next_t_neg = !t_neg;
            }
        } else {
            next_t = t.wrappingAdd(q_nt);
            next_t_neg = t_neg;
        }

        t = new_t;
        t_neg = new_t_neg;
        new_t = next_t;
        new_t_neg = next_t_neg;

        r = new_r;
        new_r = dm.rem;
    }

    if (!r.eql(U256.ONE)) {
        return null;
    }
    if (t_neg) {
        const rem_t = t.wrappingRem(m);
        if (rem_t.isZero()) {
            return U256.ZERO;
        }
        return m.wrappingSub(rem_t);
    }
    return t.wrappingRem(m);
}
