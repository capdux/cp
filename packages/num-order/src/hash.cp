// Numerically consistent hashing modulo Mersenne prime M127 = 2^127 - 1
// Mirrors crates.io/num-order@1.2.0 src/hash.rs
const std = @import("std");
import { NumValue } from "./ord.cp";

/// Mersenne prime 2^127 - 1 (i128.max).
pub const M127: i128 = std.math.maxInt(i128);
pub const M127U: u128 = @intCast(M127);
pub const M127D: u128 = M127U + M127U;

/// Special hash sentinels that never collide with normal reduced residues in (-M127, M127).
pub const HASH_INF: i128 = std.math.maxInt(i128); // 2^127 - 1
pub const HASH_NEGINF: i128 = std.math.minInt(i128) + 1; // -(2^127 - 1)
pub const HASH_NAN: i128 = std.math.minInt(i128); // -2^127

/// Mersenne prime 2^31 - 1 used for complex number hashing.
pub const PROOT: u128 = @intCast(std.math.maxInt(i32));

/// Reduce a `u128` modulo `M127 = 2^127 - 1` into `[0, M127U - 1]`.
pub fn reduceM127(x: u128) -> u128 {
    let r = (x & M127U) + (x >> 127);
    if (r >= M127U) {
        r -= M127U;
    }
    if (r >= M127U) {
        r -= M127U;
    }
    return r;
}

/// Add two residues in `[0, M127U - 1]` modulo `M127`.
pub fn addModM127(a: u128, b: u128) -> u128 {
    const s = a + b;
    return if (s >= M127U) s - M127U else s;
}

/// Subtract two residues in `[0, M127U - 1]` modulo `M127`.
pub fn subModM127(a: u128, b: u128) -> u128 {
    return if (a >= b) a - b else M127U - (b - a);
}

/// Exact 128x128 -> 256-bit multiplication reduced modulo `M127 = 2^127 - 1`.
/// Uses the Mersenne identity: `hi * 2^128 + lo ≡ 2 * hi + lo (mod 2^127 - 1)`.
pub fn mulModM127(a_in: u128, b_in: u128) -> u128 {
    const a = reduceM127(a_in);
    const b = reduceM127(b_in);

    const a_lo: u128 = a & 0xffffffffffffffff;
    const a_hi: u128 = a >> 64;
    const b_lo: u128 = b & 0xffffffffffffffff;
    const b_hi: u128 = b >> 64;

    const p0: u128 = a_lo * b_lo;
    const p1: u128 = a_lo * b_hi;
    const p2: u128 = a_hi * b_lo;
    const p3: u128 = a_hi * b_hi;

    const mid1 = (p0 >> 64) + (p1 & 0xffffffffffffffff) + (p2 & 0xffffffffffffffff);
    const lo: u128 = (p0 & 0xffffffffffffffff) | (mid1 << 64);
    const hi: u128 = p3 + (p1 >> 64) + (p2 >> 64) + (mid1 >> 64);

    // Since 2^128 ≡ 2 (mod 2^127 - 1), hi * 2^128 + lo ≡ 2 * hi + lo (mod M127)
    const r_lo = reduceM127(lo);
    const r_hi = reduceM127(hi);
    const r_hi2 = addModM127(r_hi, r_hi);
    return addModM127(r_lo, r_hi2);
}

/// Compute `base^exp mod M127` by binary exponentiation.
pub fn powModM127(base_in: u128, exp_in: u128) -> u128 {
    let result: u128 = 1;
    let base = reduceM127(base_in);
    let exp = exp_in;
    while (exp > 0) {
        if ((exp & 1) != 0) {
            result = mulModM127(result, base);
        }
        base = mulModM127(base, base);
        exp >>= 1;
    }
    return result;
}

/// Compute modular inverse `a^-1 mod M127` using Fermat's Little Theorem:
/// Since `M127` is prime, `a^-1 ≡ a^(M127 - 2) (mod M127)`.
/// Returns `null` if `a ≡ 0 (mod M127)`.
pub fn modInvM127(a_in: u128) -> u128? {
    const a = reduceM127(a_in);
    if (a == 0) return null;
    return powModM127(a, M127U - 2);
}

/// Compute `2^(exp mod 127) mod M127` for any signed exponent `exp`.
/// Since `2^127 ≡ 1 (mod M127)`, negative exponents wrap cleanly into `[0, 126]`.
pub fn pow2SignedModM127(exp: i32) -> u128 {
    let r = @mod(exp, 127);
    if (r < 0) r += 127;
    const shift: u7 = @intCast(r);
    return @as(u128, 1) << shift;
}

/// Normalize an `i128` into the canonical hash residue in `(-M127, M127)`.
pub fn hashI128(v: i128) -> i128 {
    const minp1: i128 = std.math.minInt(i128) + 1;
    if (v == std.math.maxInt(i128) or v == minp1) {
        return 0;
    }
    if (v == std.math.minInt(i128)) {
        return -1;
    }
    return v;
}

/// Normalize a `u128` into the canonical hash residue in `[0, M127)`.
pub fn hashU128(v: u128) -> i128 {
    if (v == std.math.maxInt(u128)) return 1;
    if (v == M127D) return 0;
    if (v >= M127U) return @intCast(v - M127U);
    return @intCast(v);
}

/// Compute canonical hash residue of an `f32` modulo `M127`.
pub fn floatHash32(x: f32) -> i128 {
    const bits: u32 = @bitCast(x);
    const sign_bit: u32 = bits >> 31;
    const mantissa_bits: u32 = bits & 0x7fffff;
    let exponent: i32 = @intCast((bits >> 23) & 0xff);

    if (exponent == 0xff) {
        if (mantissa_bits != 0) return HASH_NAN;
        if (sign_bit != 0) return HASH_NEGINF;
        return HASH_INF;
    }

    if (exponent == 0 and mantissa_bits == 0) {
        return 0;
    }

    const mantissa: u128 = if (exponent == 0)
        @as(u128, mantissa_bits) << 1
    else
        @as(u128, mantissa_bits | 0x800000);
    exponent -= 0x7f + 23;

    const pow = pow2SignedModM127(exponent);
    const v = mulModM127(mantissa, pow);
    const signed_v: i128 = @intCast(v);
    return if (sign_bit == 0) signed_v else -signed_v;
}

/// Compute canonical hash residue of an `f64` modulo `M127`.
pub fn floatHash64(x: f64) -> i128 {
    const bits: u64 = @bitCast(x);
    const sign_bit: u64 = bits >> 63;
    const mantissa_bits: u64 = bits & 0xfffffffffffff;
    let exponent: i32 = @intCast((bits >> 52) & 0x7ff);

    if (exponent == 0x7ff) {
        if (mantissa_bits != 0) return HASH_NAN;
        if (sign_bit != 0) return HASH_NEGINF;
        return HASH_INF;
    }

    if (exponent == 0 and mantissa_bits == 0) {
        return 0;
    }

    const mantissa: u128 = if (exponent == 0)
        @as(u128, mantissa_bits) << 1
    else
        @as(u128, mantissa_bits | 0x10000000000000);
    exponent -= 0x3ff + 52;

    const pow = pow2SignedModM127(exponent);
    const v = mulModM127(mantissa, pow);
    const signed_v: i128 = @intCast(v);
    return if (sign_bit == 0) signed_v else -signed_v;
}

/// Compute the canonical `i128` hash key for any primitive numeric type.
/// Guaranteed: if `numEq(a, b)` then `numHashKey(a) == numHashKey(b)`.
pub fn numHashKey(val: anytype) -> i128 {
    const T = @TypeOf(val);
    if (T == i128) return hashI128(val);
    if (T == u128) return hashU128(val);
    if (T == f32) return hashI128(floatHash32(val));
    if (T == f64) return hashI128(floatHash64(val));

    const info = @typeInfo(T);
    if (info == .int) {
        if (info.int.signedness == .signed) {
            return hashI128(@intCast(val));
        } else {
            return hashU128(@intCast(val));
        }
    }
    @compileError("numHashKey requires a primitive integer or float type");
}

/// Compute the canonical `i128` hash key for a dynamic `NumValue`.
pub fn numValueHashKey(v: NumValue) -> i128 {
    return switch (v) {
        .u8 => |x| numHashKey(x),
        .u16 => |x| numHashKey(x),
        .u32 => |x| numHashKey(x),
        .u64 => |x| numHashKey(x),
        .u128 => |x| numHashKey(x),
        .i8 => |x| numHashKey(x),
        .i16 => |x| numHashKey(x),
        .i32 => |x| numHashKey(x),
        .i64 => |x| numHashKey(x),
        .i128 => |x| numHashKey(x),
        .f32 => |x| numHashKey(x),
        .f64 => |x| numHashKey(x),
    };
}

/// Feed a canonical `i128` hash key into a streaming hasher (any type with `update([]const u8)`).
pub fn feedKey(hasher: anytype, key: i128) {
    const bytes: [16]u8 = @bitCast(std.mem.nativeToLittle(i128, key));
    hasher.update(&bytes);
}

/// Feed any primitive numeric value into a streaming hasher with cross-type consistency.
pub fn numHash(val: anytype, hasher: anytype) {
    feedKey(hasher, numHashKey(val));
}

/// Simple deterministic 64-bit hasher for `numHash` (backed by `std.hash.Wyhash`).
pub struct NumHasher {
    inner: std.hash.Wyhash,

    pub static fn init() -> NumHasher {
        return NumHasher {
            inner: std.hash.Wyhash.init(0),
        };
    }

    pub static fn initWithSeed(seed: u64) -> NumHasher {
        return NumHasher {
            inner: std.hash.Wyhash.init(seed),
        };
    }

    pub fn update(*_, bytes: []const u8) {
        _.inner.update(bytes);
    }

    pub fn writeNum(*_, val: anytype) {
        numHash(val, _);
    }

    pub fn finish() -> u64 {
        let copy = _.inner;
        return copy.final();
    }
}

/// One-shot cross-type consistent 64-bit hash of any primitive numeric value.
pub fn numHash64(val: anytype) -> u64 {
    let h = NumHasher.init();
    h.writeNum(val);
    return h.finish();
}

/// One-shot cross-type consistent 64-bit hash of a `NumValue`.
pub fn numValueHash64(v: NumValue) -> u64 {
    let h = NumHasher.init();
    feedKey(&h, numValueHashKey(v));
    return h.finish();
}
