// Modular arithmetic operations on primitive unsigned & signed integer types.
// Ported 1:1 from crates.io/num-modular@0.7.0 (`src/prim.rs`).

import { udouble } from "./double.cp";

// ============================================================================
// Core modular ops: addm, subm, mulm, negm, dblm, sqm, invm, powm
// ============================================================================

/// Returns `(a + b) % m` for `u8`.
pub fn addmU8(a: u8, b: u8, m: u8): u8 {
    return @as(u8, @truncate((@as(u16, a) + @as(u16, b)) % @as(u16, m)));
}
/// Returns `(a - b) % m` normalized to `[0, m)` for `u8`.
pub fn submU8(a: u8, b: u8, m: u8): u8 {
    if (a >= b) { return (a - b) % m; }
    return negmU8((b - a) % m, m);
}
/// Returns `(a * b) % m` for `u8`.
pub fn mulmU8(a: u8, b: u8, m: u8): u8 {
    return @as(u8, @truncate((@as(u16, a) * @as(u16, b)) % @as(u16, m)));
}
/// Returns `(-a) % m` normalized to `[0, m)` for `u8`.
pub fn negmU8(a: u8, m: u8): u8 {
    const x = a % m;
    return if (x == 0) 0 else m - x;
}
pub fn dblmU8(a: u8, m: u8): u8 { return addmU8(a, a, m); }
pub fn sqmU8(a: u8, m: u8): u8 { return mulmU8(a, a, m); }

/// Extended Euclidean modular inverse for `u8`, returning `null` if `gcd(a, m) > 1`.
pub fn invmU8(a: u8, m: u8): u8? {
    let last_r = m;
    let r = if (a >= m) a % m else a;
    let last_t: u8 = 0;
    let t: u8 = 1;
    while (r > 0) {
        const quo = last_r / r;
        const rem = last_r % r;
        last_r = r;
        r = rem;
        const new_t = submU8(last_t, mulmU8(quo, t, m), m);
        last_t = t;
        t = new_t;
    }
    if (last_r > 1) { return null; }
    return last_t;
}

/// Binary modular exponentiation `(base ^ exp) % m` for `u8`.
pub fn powmU8(base_in: u8, exp_in: u8, m: u8): u8 {
    if (m <= 1) { return 0; }
    let base = base_in % m;
    let result: u8 = 1;
    let exp = exp_in;
    while (exp > 0) {
        if ((exp & 1) == 1) { result = mulmU8(result, base, m); }
        exp >>= 1;
        base = sqmU8(base, m);
    }
    return result;
}

// ---- u16 ----

pub fn addmU16(a: u16, b: u16, m: u16): u16 {
    return @as(u16, @truncate((@as(u32, a) + @as(u32, b)) % @as(u32, m)));
}
pub fn submU16(a: u16, b: u16, m: u16): u16 {
    if (a >= b) { return (a - b) % m; }
    return negmU16((b - a) % m, m);
}
pub fn mulmU16(a: u16, b: u16, m: u16): u16 {
    return @as(u16, @truncate((@as(u32, a) * @as(u32, b)) % @as(u32, m)));
}
pub fn negmU16(a: u16, m: u16): u16 {
    const x = a % m;
    return if (x == 0) 0 else m - x;
}
pub fn dblmU16(a: u16, m: u16): u16 { return addmU16(a, a, m); }
pub fn sqmU16(a: u16, m: u16): u16 { return mulmU16(a, a, m); }

pub fn invmU16(a: u16, m: u16): u16? {
    let last_r = m;
    let r = if (a >= m) a % m else a;
    let last_t: u16 = 0;
    let t: u16 = 1;
    while (r > 0) {
        const quo = last_r / r;
        const rem = last_r % r;
        last_r = r;
        r = rem;
        const new_t = submU16(last_t, mulmU16(quo, t, m), m);
        last_t = t;
        t = new_t;
    }
    if (last_r > 1) { return null; }
    return last_t;
}

pub fn powmU16(base_in: u16, exp_in: u16, m: u16): u16 {
    if (m <= 1) { return 0; }
    let base = base_in % m;
    let result: u16 = 1;
    let exp = exp_in;
    while (exp > 0) {
        if ((exp & 1) == 1) { result = mulmU16(result, base, m); }
        exp >>= 1;
        base = sqmU16(base, m);
    }
    return result;
}

// ---- u32 ----

pub fn addmU32(a: u32, b: u32, m: u32): u32 {
    return @as(u32, @truncate((@as(u64, a) + @as(u64, b)) % @as(u64, m)));
}
pub fn submU32(a: u32, b: u32, m: u32): u32 {
    if (a >= b) { return (a - b) % m; }
    return negmU32((b - a) % m, m);
}
pub fn mulmU32(a: u32, b: u32, m: u32): u32 {
    return @as(u32, @truncate((@as(u64, a) * @as(u64, b)) % @as(u64, m)));
}
pub fn negmU32(a: u32, m: u32): u32 {
    const x = a % m;
    return if (x == 0) 0 else m - x;
}
pub fn dblmU32(a: u32, m: u32): u32 { return addmU32(a, a, m); }
pub fn sqmU32(a: u32, m: u32): u32 { return mulmU32(a, a, m); }

pub fn invmU32(a: u32, m: u32): u32? {
    let last_r = m;
    let r = if (a >= m) a % m else a;
    let last_t: u32 = 0;
    let t: u32 = 1;
    while (r > 0) {
        const quo = last_r / r;
        const rem = last_r % r;
        last_r = r;
        r = rem;
        const new_t = submU32(last_t, mulmU32(quo, t, m), m);
        last_t = t;
        t = new_t;
    }
    if (last_r > 1) { return null; }
    return last_t;
}

pub fn powmU32(base_in: u32, exp_in: u32, m: u32): u32 {
    if (m <= 1) { return 0; }
    let base = base_in % m;
    let result: u32 = 1;
    let exp = exp_in;
    while (exp > 0) {
        if ((exp & 1) == 1) { result = mulmU32(result, base, m); }
        exp >>= 1;
        base = sqmU32(base, m);
    }
    return result;
}

// ---- u64 ----

pub fn addmU64(a: u64, b: u64, m: u64): u64 {
    return @as(u64, @truncate((@as(u128, a) + @as(u128, b)) % @as(u128, m)));
}
pub fn submU64(a: u64, b: u64, m: u64): u64 {
    if (a >= b) { return (a - b) % m; }
    return negmU64((b - a) % m, m);
}
pub fn mulmU64(a: u64, b: u64, m: u64): u64 {
    return @as(u64, @truncate((@as(u128, a) * @as(u128, b)) % @as(u128, m)));
}
pub fn negmU64(a: u64, m: u64): u64 {
    const x = a % m;
    return if (x == 0) 0 else m - x;
}
pub fn dblmU64(a: u64, m: u64): u64 { return addmU64(a, a, m); }
pub fn sqmU64(a: u64, m: u64): u64 { return mulmU64(a, a, m); }

pub fn invmU64(a: u64, m: u64): u64? {
    let last_r = m;
    let r = if (a >= m) a % m else a;
    let last_t: u64 = 0;
    let t: u64 = 1;
    while (r > 0) {
        const quo = last_r / r;
        const rem = last_r % r;
        last_r = r;
        r = rem;
        const new_t = submU64(last_t, mulmU64(quo, t, m), m);
        last_t = t;
        t = new_t;
    }
    if (last_r > 1) { return null; }
    return last_t;
}

pub fn powmU64(base_in: u64, exp_in: u64, m: u64): u64 {
    if (m <= 1) { return 0; }
    let base = base_in % m;
    let result: u64 = 1;
    let exp = exp_in;
    while (exp > 0) {
        if ((exp & 1) == 1) { result = mulmU64(result, base, m); }
        exp >>= 1;
        base = sqmU64(base, m);
    }
    return result;
}

// ---- u128 ----

pub fn addmU128(a: u128, b: u128, m: u128): u128 {
    const res = @addWithOverflow(a, b);
    if (res[1] == 0) {
        return res[0] % m;
    }
    return udouble.wideningAdd(a, b).remWord(m);
}

pub fn submU128(a: u128, b: u128, m: u128): u128 {
    if (a >= b) { return (a - b) % m; }
    return negmU128((b - a) % m, m);
}

pub fn mulmU128(a: u128, b: u128, m: u128): u128 {
    const res = @mulWithOverflow(a, b);
    if (res[1] == 0) {
        return res[0] % m;
    }
    return udouble.wideningMul(a, b).remWord(m);
}

pub fn negmU128(a: u128, m: u128): u128 {
    const x = a % m;
    return if (x == 0) 0 else m - x;
}

pub fn dblmU128(a: u128, m: u128): u128 { return addmU128(a, a, m); }
pub fn sqmU128(a: u128, m: u128): u128 { return mulmU128(a, a, m); }

pub fn invmU128(a: u128, m: u128): u128? {
    let last_r = m;
    let r = if (a >= m) a % m else a;
    let last_t: u128 = 0;
    let t: u128 = 1;
    while (r > 0) {
        const quo = last_r / r;
        const rem = last_r % r;
        last_r = r;
        r = rem;
        const new_t = submU128(last_t, mulmU128(quo, t, m), m);
        last_t = t;
        t = new_t;
    }
    if (last_r > 1) { return null; }
    return last_t;
}

pub fn powmU128(base_in: u128, exp_in: u128, m: u128): u128 {
    if (m <= 1) { return 0; }
    let base = base_in % m;
    let result: u128 = 1;
    let exp = exp_in;
    while (exp > 0) {
        if ((exp & 1) == 1) { result = mulmU128(result, base, m); }
        exp >>= 1;
        base = sqmU128(base, m);
    }
    return result;
}

// ============================================================================
// ModularSymbols: Legendre, Jacobi, Kronecker (unsigned & signed)
// ============================================================================

fn powI8(base: i8, exp: u32): i8 {
    if (base == 1) { return 1; }
    if (base == 0) { return if (exp == 0) 1 else 0; }
    // base == -1
    return if ((exp & 1) == 0) 1 else -1;
}

/// Checked Legendre symbol `(a | n)` for `u64`.
pub fn checkedLegendreU64(a: u64, n: u64): i8? {
    if (n < 2) { return null; }
    const r = powmU64(a, (n - 1) / 2, n);
    if (r == 0) { return 0; }
    if (r == 1) { return 1; }
    if (r == n - 1) { return -1; }
    return null;
}

/// Checked Jacobi symbol `(a | n)` for `u64`. Returns `null` if `n` is even.
pub fn checkedJacobiU64(a_in: u64, n_in: u64): i8? {
    if ((n_in & 1) == 0) { return null; }
    if (a_in == 0) { return if (n_in == 1) 1 else 0; }
    if (a_in == 1) { return 1; }

    let a = a_in % n_in;
    let n = n_in;
    let t: i8 = 1;
    while (a > 0) {
        while ((a & 1) == 0) {
            a >>= 1;
            const n8 = n & 7;
            if (n8 == 3 || n8 == 5) {
                t = -t;
            }
        }
        const tmp = a;
        a = n;
        n = tmp;
        if ((a & 3) == 3 && (n & 3) == 3) {
            t = -t;
        }
        a %= n;
    }
    return if (n == 1) t else 0;
}

/// Kronecker symbol `(a | n)` for `u64`.
pub fn kroneckerU64(a: u64, n: u64): i8 {
    if (n == 0) { return if (a == 1) 1 else 0; }
    if (n == 1) { return 1; }
    if (n == 2) {
        if ((a & 1) == 0) { return 0; }
        const a8 = a & 7;
        return if (a8 == 1 || a8 == 7) 1 else -1;
    }
    const f: u32 = @as(u32, @ctz(n));
    const odd_n = n >> @as(u6, @intCast(f));
    const k2 = kroneckerU64(a, 2);
    const jac = checkedJacobiU64(a, odd_n) ?? 0;
    return powI8(k2, f) * jac;
}

/// Checked Legendre symbol `(a | n)` for `u128`.
pub fn checkedLegendreU128(a: u128, n: u128): i8? {
    if (n < 2) { return null; }
    const r = powmU128(a, (n - 1) / 2, n);
    if (r == 0) { return 0; }
    if (r == 1) { return 1; }
    if (r == n - 1) { return -1; }
    return null;
}

/// Checked Jacobi symbol `(a | n)` for `u128`. Returns `null` if `n` is even.
pub fn checkedJacobiU128(a_in: u128, n_in: u128): i8? {
    if ((n_in & 1) == 0) { return null; }
    if (a_in == 0) { return if (n_in == 1) 1 else 0; }
    if (a_in == 1) { return 1; }

    let a = a_in % n_in;
    let n = n_in;
    let t: i8 = 1;
    while (a > 0) {
        while ((a & 1) == 0) {
            a >>= 1;
            const n8 = n & 7;
            if (n8 == 3 || n8 == 5) {
                t = -t;
            }
        }
        const tmp = a;
        a = n;
        n = tmp;
        if ((a & 3) == 3 && (n & 3) == 3) {
            t = -t;
        }
        a %= n;
    }
    return if (n == 1) t else 0;
}

/// Kronecker symbol `(a | n)` for `u128`.
pub fn kroneckerU128(a: u128, n: u128): i8 {
    if (n == 0) { return if (a == 1) 1 else 0; }
    if (n == 1) { return 1; }
    if (n == 2) {
        if ((a & 1) == 0) { return 0; }
        const a8 = a & 7;
        return if (a8 == 1 || a8 == 7) 1 else -1;
    }
    const f: u32 = @as(u32, @ctz(n));
    const odd_n = n >> @as(u7, @intCast(f));
    const k2 = kroneckerU128(a, 2);
    const jac = checkedJacobiU128(a, odd_n) ?? 0;
    return powI8(k2, f) * jac;
}

/// Signed `i64` checked Legendre symbol.
pub fn checkedLegendreI64(a: i64, n: i64): i8? {
    if (n < 1) { return null; }
    const rem = @mod(a, n);
    return checkedLegendreU64(@as(u64, @intCast(rem)), @as(u64, @intCast(n)));
}

/// Signed `i64` checked Jacobi symbol.
pub fn checkedJacobiI64(a: i64, n: i64): i8? {
    if (n < 1) { return null; }
    const rem = @mod(a, n);
    return checkedJacobiU64(@as(u64, @intCast(rem)), @as(u64, @intCast(n)));
}

/// Signed `i64` Kronecker symbol `(a | n)`.
pub fn kroneckerI64(a: i64, n: i64): i8 {
    if (n == -1) { return if (a < 0) -1 else 1; }
    if (n == 0) { return if (a == 1 || a == -1) 1 else 0; }
    if (n == 1) { return 1; }
    if (n == 2) {
        if (@rem(a, 2) == 0) { return 0; }
        const r8 = @mod(a, 8);
        return if (r8 == 1 || r8 == 7) 1 else -1;
    }
    if (n < -1) {
        const s: i8 = if (a < 0) -1 else 1;
        return s * kroneckerI64(a, -n);
    }
    const nu = @as(u64, @intCast(n));
    const f: u32 = @as(u32, @ctz(nu));
    const odd_n = @as(i64, @intCast(nu >> @as(u6, @intCast(f))));
    const k2 = kroneckerI64(a, 2);
    const jac = checkedJacobiI64(a, odd_n) ?? 0;
    return powI8(k2, f) * jac;
}

// ============================================================================
// ModularAbs (`absm`) and DivExact (`divExact`, `divExactAssign`)
// ============================================================================

/// Returns `a mod m` normalized to `[0, m)` for signed `i32` and unsigned `u32`.
pub fn absmI32(a: i32, m: u32): u32 {
    if (a >= 0) { return @as(u32, @intCast(a)) % m; }
    const abs_a: u32 = @as(u32, @intCast(-@as(i64, a)));
    return negmU32(abs_a % m, m);
}

/// Returns `a mod m` normalized to `[0, m)` for signed `i64` and unsigned `u64`.
pub fn absmI64(a: i64, m: u64): u64 {
    if (a >= 0) { return @as(u64, @intCast(a)) % m; }
    const abs_a: u64 = @as(u64, @intCast(-@as(i128, a)));
    return negmU64(abs_a % m, m);
}

/// Returns `a mod m` normalized to `[0, m)` for signed `i128` and unsigned `u128`.
pub fn absmI128(a: i128, m: u128): u128 {
    if (a >= 0) { return @as(u128, @intCast(a)) % m; }
    const abs_a: u128 = @as(u128, @bitCast(0 -% a));
    return negmU128(abs_a % m, m);
}

/// Native exact division without precomputation for `u32`.
pub fn divExactU32(n: u32, d: u32): u32? {
    if (n % d == 0) { return n / d; }
    return null;
}

/// Native exact division without precomputation for `u64`.
pub fn divExactU64(n: u64, d: u64): u64? {
    if (n % d == 0) { return n / d; }
    return null;
}

/// Native exact division without precomputation for `u128`.
pub fn divExactU128(n: u128, d: u128): u128? {
    if (n % d == 0) { return n / d; }
    return null;
}
