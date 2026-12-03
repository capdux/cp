// Source: crates.io/fastrand (https://github.com/smol-rs/fastrand)
// @cap/fastrand — Zero-allocation WyRand 64-bit PRNG for CP
// 1:1 parity port of Rust `fastrand` v2.3.0 (lib.rs + global_rng.rs).
//
// The implementation uses WyRand (https://github.com/wangyi-fudan/wyhash),
// a simple and fast generator, **not** cryptographically secure.

/// WyRand v3 increment constant preserved for backward-compatible `nextU64`.
pub const WYRAND_INC: u64 = ((0xa0761d64 as u64) << 32) | (0x78bd642f as u64);

/// WyRand v3 mix constant preserved for backward-compatible `nextU64`.
pub const WYRAND_MIX: u64 = ((0xe7037ed1 as u64) << 32) | (0xa0b428db as u64);

/// WyRand v4.2 increment constant from upstream `fastrand` 2.3.0 (`wyhash.h`).
pub const WY_CONST_0: u64 = ((0x2d358dcc as u64) << 32) | (0xaa6c78a5 as u64);

/// WyRand v4.2 mix constant from upstream `fastrand` 2.3.0 (`wyhash.h`).
pub const WY_CONST_1: u64 = ((0x8bb84b93 as u64) << 32) | (0x962eacc9 as u64);

/// Default seed for the global RNG when platform entropy is unavailable.
/// Chosen by fair roll of the dice (matches upstream `DEFAULT_RNG_SEED`).
pub const DEFAULT_RNG_SEED: u64 = ((0x0ef6f79e as u64) << 32) | (0xd30ba75a as u64);

/// Fallback seed for `Rng.new()` when global RNG access is unavailable.
pub const FALLBACK_RNG_SEED: u64 = ((0x4d595df4 as u64) << 32) | (0xd0f33173 as u64);

const U64_MAX: u64 = ((0xFFFFFFFF as u64) << 32) | (0xFFFFFFFF as u64);
const U32_MAX: u32 = 0xFFFFFFFF as u32;
const U16_MAX: u16 = 0xFFFF as u16;
const U8_MAX: u8 = 0xFF as u8;
const I64_SIGN_BIT: u64 = (1 as u64) << 63;
const I32_SIGN_BIT: u32 = (1 as u32) << 31;
const I16_SIGN_BIT: u16 = (1 as u16) << 15;
const I8_SIGN_BIT: u8 = (1 as u8) << 7;

/// Start of the UTF-16 surrogate code point range (`0xD800`).
const SURROGATE_START: u32 = 0xD800 as u32;

/// Number of surrogate code points (`0x800`, covering `0xD800..=0xDFFF`).
const SURROGATE_LEN: u32 = 0x800 as u32;

/// Maximum valid Unicode scalar value (`U+10FFFF`).
const UNICODE_CHAR_MAX: u32 = 0x10FFFF as u32;

const ALPHANUM: string = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
const ALPHA_CHARS: string = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
const ALPHANUM_CHARS: string = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
const LOWER_CHARS: string = "abcdefghijklmnopqrstuvwxyz";
const UPPER_CHARS: string = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

// ---------------------------------------------------------------------------
// Overflow-Safe 32-bit / 64-bit / 128-bit Arithmetic Helpers
// ---------------------------------------------------------------------------

/// Wrapping 64-bit unsigned addition `(a + b) mod 2^64`.
fn addWrap64(a: u64, b: u64) -> u64 {
    const space = U64_MAX - b;
    if (a > space) {
        return (a - space) - 1;
    }
    return a + b;
}

/// Wrapping 64-bit unsigned subtraction `(a - b) mod 2^64`.
fn subWrap64(a: u64, b: u64) -> u64 {
    if (a >= b) {
        return a - b;
    }
    return (U64_MAX - (b - a)) + 1;
}

/// Wrapping 32-bit unsigned addition `(a + b) mod 2^32`.
fn addWrap32(a: u32, b: u32) -> u32 {
    return (((a as u64) + (b as u64)) & (0xFFFFFFFF as u64)) as u32;
}

/// Wrapping 32-bit unsigned multiplication `(a * b) mod 2^32`.
fn mulWrap32(a: u32, b: u32) -> u32 {
    return (((a as u64) * (b as u64)) & (0xFFFFFFFF as u64)) as u32;
}

/// Wrapping 32-bit negation `(-a) mod 2^32`.
fn negWrap32(a: u32) -> u32 {
    if (a == (0 as u32)) {
        return 0 as u32;
    }
    return (U32_MAX - a) + (1 as u32);
}

/// Wrapping 64-bit negation `(-a) mod 2^64`.
fn negWrap64(a: u64) -> u64 {
    if (a == (0 as u64)) {
        return 0 as u64;
    }
    return (U64_MAX - a) + (1 as u64);
}

/// Computes `(a * b) >> 32`.
/// Mirrors upstream `fastrand::mul_high_u32`.
pub fn mulHighU32(a: u32, b: u32) -> u32 {
    return (((a as u64) * (b as u64)) >> 32) as u32;
}

/// Exact 64x64 -> 128-bit product returning `(lo, hi)` using 32-bit limbs.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct U128Pair {
    /// Low 64 bits of the 128-bit unsigned integer.
    pub lo: u64,
    /// High 64 bits of the 128-bit unsigned integer.
    pub hi: u64,

    /// Constructs a `U128Pair` from `hi` and `lo` 64-bit halves.
    pub static fn fromParts(hi: u64, lo: u64) -> U128Pair {
        return U128Pair{ lo: lo, hi: hi };
    }

    /// Constructs a `U128Pair` from a 64-bit unsigned integer.
    pub static fn fromU64(v: u64) -> U128Pair {
        return U128Pair{ lo: v, hi: 0 as u64 };
    }

    /// Returns `true` if both `lo` and `hi` are zero.
    pub fn isZero() -> bool {
        return _.lo == (0 as u64) && _.hi == (0 as u64);
    }

    /// Returns `true` if `self < other` as unsigned 128-bit integers.
    pub fn lt(other: U128Pair) -> bool {
        if (_.hi != other.hi) {
            return _.hi < other.hi;
        }
        return _.lo < other.lo;
    }

    /// Returns `true` if `self <= other` as unsigned 128-bit integers.
    pub fn le(other: U128Pair) -> bool {
        if (_.hi != other.hi) {
            return _.hi < other.hi;
        }
        return _.lo <= other.lo;
    }

    /// Wrapping 128-bit unsigned addition.
    pub fn addWrap(other: U128Pair) -> U128Pair {
        const lo = addWrap64(_.lo, other.lo);
        const carry: u64 = if (lo < _.lo) { 1 as u64 } else { 0 as u64 };
        const hi = addWrap64(addWrap64(_.hi, other.hi), carry);
        return U128Pair{ lo: lo, hi: hi };
    }

    /// Wrapping 128-bit unsigned subtraction.
    pub fn subWrap(other: U128Pair) -> U128Pair {
        const borrow: u64 = if (_.lo < other.lo) { 1 as u64 } else { 0 as u64 };
        const lo = subWrap64(_.lo, other.lo);
        const hi = subWrap64(subWrap64(_.hi, other.hi), borrow);
        return U128Pair{ lo: lo, hi: hi };
    }

    /// Bitwise XOR of two 128-bit integers.
    pub fn bitXor(other: U128Pair) -> U128Pair {
        return U128Pair{ lo: _.lo ^ other.lo, hi: _.hi ^ other.hi };
    }
}

/// Computes the exact 128-bit product of two 64-bit unsigned integers.
fn mulWide64(a: u64, b: u64) -> U128Pair {
    const a_lo = a & 0xFFFFFFFF;
    const a_hi = a >> 32;
    const b_lo = b & 0xFFFFFFFF;
    const b_hi = b >> 32;

    const p0 = a_lo * b_lo;
    const p1 = a_lo * b_hi;
    const p2 = a_hi * b_lo;
    const p3 = a_hi * b_hi;

    const mid = (p0 >> 32) + (p1 & 0xFFFFFFFF) + (p2 & 0xFFFFFFFF);
    const lo = (p0 & 0xFFFFFFFF) | ((mid & 0xFFFFFFFF) << 32);
    const hi = p3 + (p1 >> 32) + (p2 >> 32) + (mid >> 32);
    return U128Pair{ lo: lo, hi: hi };
}

/// Computes `(a * b) >> 64`.
/// Mirrors upstream `fastrand::mul_high_u64`.
pub fn mulHighU64(a: u64, b: u64) -> u64 {
    return mulWide64(a, b).hi;
}

/// Exact 64x64 -> 128-bit multiplication returning `lo ^ hi` (WyRand core mixer).
/// Implemented with 32-bit limbs so it never overflows `u64` in debug or release builds.
fn mulWide64Xor(a: u64, b: u64) -> u64 {
    const prod = mulWide64(a, b);
    return prod.lo ^ prod.hi;
}

/// Computes `(a * b) >> 128` for 128-bit unsigned integers represented as `U128Pair`.
/// Adapted from upstream `fastrand::mul_high_u128`.
pub fn mulHighU128(a: U128Pair, b: U128Pair) -> U128Pair {
    const ll = mulWide64(a.lo, b.lo);
    const hl = mulWide64(a.hi, b.lo);
    const lh = mulWide64(a.lo, b.hi);
    const hh = mulWide64(a.hi, b.hi);

    // carry_lo = (hl.lo + lh.lo + ll.hi) >> 64
    let mid_lo = addWrap64(hl.lo, lh.lo);
    let c1: u64 = if (mid_lo < hl.lo) { 1 as u64 } else { 0 as u64 };
    const mid_lo2 = addWrap64(mid_lo, ll.hi);
    const c2: u64 = if (mid_lo2 < mid_lo) { 1 as u64 } else { 0 as u64 };
    const carry = U128Pair.fromU64(c1 + c2);

    const hl_hi = U128Pair.fromU64(hl.hi);
    const lh_hi = U128Pair.fromU64(lh.hi);
    return hh.addWrap(hl_hi).addWrap(lh_hi).addWrap(carry);
}

/// Wrapping 128-bit multiplication `(a * b) mod 2^128`.
fn mulWrap128(a: U128Pair, b: U128Pair) -> U128Pair {
    const ll = mulWide64(a.lo, b.lo);
    const hl = mulWide64(a.hi, b.lo);
    const lh = mulWide64(a.lo, b.hi);
    const hi = addWrap64(addWrap64(ll.hi, hl.lo), lh.lo);
    return U128Pair{ lo: ll.lo, hi: hi };
}

/// Maps signed `i64` into an order-preserving `u64` (`i64::MIN -> 0`, `i64::MAX -> U64_MAX`).
fn i64ToOrderedU64(v: i64) -> u64 {
    if (v >= 0) {
        return (v as u64) + I64_SIGN_BIT;
    }
    const mag = ((0 - (v + 1)) as u64) + 1;
    return I64_SIGN_BIT - mag;
}

/// Inverse of `i64ToOrderedU64`.
fn orderedU64ToI64(u: u64) -> i64 {
    if (u >= I64_SIGN_BIT) {
        return (u - I64_SIGN_BIT) as i64;
    }
    const mag = I64_SIGN_BIT - u;
    return -((mag - 1) as i64) - 1;
}

/// Maps signed `i32` into an order-preserving `u32`.
fn i32ToOrderedU32(v: i32) -> u32 {
    if (v >= 0) {
        return (v as u32) + I32_SIGN_BIT;
    }
    const mag = ((0 - (v + 1)) as u32) + (1 as u32);
    return I32_SIGN_BIT - mag;
}

/// Inverse of `i32ToOrderedU32`.
fn orderedU32ToI32(u: u32) -> i32 {
    if (u >= I32_SIGN_BIT) {
        return (u - I32_SIGN_BIT) as i32;
    }
    const mag = I32_SIGN_BIT - u;
    return -((mag - (1 as u32)) as i32) - 1;
}

/// Maps signed `i16` into an order-preserving `u16`.
fn i16ToOrderedU16(v: i16) -> u16 {
    if (v >= (0 as i16)) {
        return (v as u16) + I16_SIGN_BIT;
    }
    const mag = ((0 - ((v as i32) + 1)) as u16) + (1 as u16);
    return I16_SIGN_BIT - mag;
}

/// Inverse of `i16ToOrderedU16`.
fn orderedU16ToI16(u: u16) -> i16 {
    if (u >= I16_SIGN_BIT) {
        return (u - I16_SIGN_BIT) as i16;
    }
    const mag = I16_SIGN_BIT - u;
    return -(((mag - (1 as u16)) as i32) + 1) as i16;
}

/// Maps signed `i8` into an order-preserving `u8`.
fn i8ToOrderedU8(v: i8) -> u8 {
    if (v >= (0 as i8)) {
        return (v as u8) + I8_SIGN_BIT;
    }
    const mag = ((0 - ((v as i32) + 1)) as u8) + (1 as u8);
    return I8_SIGN_BIT - mag;
}

/// Inverse of `i8ToOrderedU8`.
fn orderedU8ToI8(u: u8) -> i8 {
    if (u >= I8_SIGN_BIT) {
        return (u - I8_SIGN_BIT) as i8;
    }
    const mag = I8_SIGN_BIT - u;
    return -(((mag - (1 as u8)) as i32) + 1) as i8;
}

// ---------------------------------------------------------------------------
// Range Bound Representation (Mirrors `core::ops::Bound<T>`)
// ---------------------------------------------------------------------------

/// Endpoint kind for range-bounded random integer/char generation.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum BoundKind {
    /// No bound in this direction (`..`).
    Unbounded,
    /// Inclusive bound (`..=x` or `x..`).
    Included,
    /// Exclusive bound (`..x`).
    Excluded,
}

/// A 64-bit unsigned range bound pair (`start..end`), mirroring Rust `RangeBounds<u64>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct U64Bounds {
    /// Start bound kind.
    pub start_kind: BoundKind,
    /// Start bound value (ignored when `start_kind == BoundKind.Unbounded`).
    pub start_val: u64,
    /// End bound kind.
    pub end_kind: BoundKind,
    /// End bound value (ignored when `end_kind == BoundKind.Unbounded`).
    pub end_val: u64,

    /// Full unbounded range (`..`).
    pub static fn full() -> U64Bounds {
        return U64Bounds{
            start_kind: BoundKind.Unbounded,
            start_val: 0 as u64,
            end_kind: BoundKind.Unbounded,
            end_val: U64_MAX,
        };
    }

    /// Half-open range `lo..hi`.
    pub static fn halfOpen(lo: u64, hi: u64) -> U64Bounds {
        return U64Bounds{
            start_kind: BoundKind.Included,
            start_val: lo,
            end_kind: BoundKind.Excluded,
            end_val: hi,
        };
    }

    /// Inclusive range `lo..=hi`.
    pub static fn inclusive(lo: u64, hi: u64) -> U64Bounds {
        return U64Bounds{
            start_kind: BoundKind.Included,
            start_val: lo,
            end_kind: BoundKind.Included,
            end_val: hi,
        };
    }
}

/// A 64-bit signed range bound pair (`start..end`), mirroring Rust `RangeBounds<i64>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct I64Bounds {
    /// Start bound kind.
    pub start_kind: BoundKind,
    /// Start bound value.
    pub start_val: i64,
    /// End bound kind.
    pub end_kind: BoundKind,
    /// End bound value.
    pub end_val: i64,

    /// Full unbounded range (`..`).
    pub static fn full() -> I64Bounds {
        return I64Bounds{
            start_kind: BoundKind.Unbounded,
            start_val: 0,
            end_kind: BoundKind.Unbounded,
            end_val: 0,
        };
    }

    /// Half-open range `lo..hi`.
    pub static fn halfOpen(lo: i64, hi: i64) -> I64Bounds {
        return I64Bounds{
            start_kind: BoundKind.Included,
            start_val: lo,
            end_kind: BoundKind.Excluded,
            end_val: hi,
        };
    }

    /// Inclusive range `lo..=hi`.
    pub static fn inclusive(lo: i64, hi: i64) -> I64Bounds {
        return I64Bounds{
            start_kind: BoundKind.Included,
            start_val: lo,
            end_kind: BoundKind.Included,
            end_val: hi,
        };
    }
}

// ---------------------------------------------------------------------------
// Core Traits (Mirrors Rust `Clone`, `Default`, and `RngCore`)
// ---------------------------------------------------------------------------

/// Core random number generator trait providing low-level Lemire modular
/// reduction and WyRand output primitives.
pub trait RngCore {
    /// Generates a uniform 32-bit unsigned integer using WyRand v4.2 constants.
    fn genU32(*_) -> u32;

    /// Generates a uniform 64-bit unsigned integer using WyRand v4.2 constants.
    fn genU64(*_) -> u64;

    /// Generates a uniform 128-bit unsigned integer as a `U128Pair`.
    fn genU128(*_) -> U128Pair;

    /// Generates an unbiased `u32` in `0..n` using Lemire's fast nearly-divisionless method.
    fn genModU32(*_, n: u32) -> u32;

    /// Generates an unbiased `u64` in `0..n` using Lemire's fast nearly-divisionless method.
    fn genModU64(*_, n: u64) -> u64;
}

/// Trait for types that can be initialized with a default instance.
pub trait DefaultRng {
    /// Creates a default random number generator instance.
    fn defaultRng() -> Self;
}

// ---------------------------------------------------------------------------
// Public WyRand PRNG Struct
// ---------------------------------------------------------------------------

/// A random number generator backed by a 64-bit WyRand state.
///
/// Mirrors Rust `fastrand::Rng`. All existing `@cap/fastrand` methods are
/// preserved alongside the complete `fastrand` v2.3.0 API surface.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Rng {
    /// Internal 64-bit WyRand state / current seed.
    pub state: u64,

    /// Creates a new random number generator seeded from the global generator.
    ///
    /// Mirrors `fastrand::Rng::new()`.
    pub static fn new() -> Rng {
        return globalFork();
    }

    /// Creates a deterministic `Rng` seeded with `seed`.
    ///
    /// Mirrors `fastrand::Rng::with_seed(seed)`.
    pub static fn withSeed(seed: u64) -> Rng {
        return Rng{ state: seed };
    }

    /// Initializes this generator with the given seed.
    ///
    /// Mirrors `fastrand::Rng::seed(&mut self, seed)`.
    pub fn seed(*_, seed: u64) {
        _.state = seed;
    }

    /// Gives back the **current** seed that is being held by this generator.
    ///
    /// Mirrors `fastrand::Rng::get_seed(&self)`.
    pub fn getSeed() -> u64 {
        return _.state;
    }

    /// Clones the generator by creating a new generator with the same seed.
    ///
    /// Mirrors `impl Clone for fastrand::Rng`.
    pub fn cloneRng() -> Rng {
        return Rng.withSeed(_.state);
    }

    /// Generates the next uniform 64-bit unsigned integer via WyRand.
    pub fn nextU64(*_) -> u64 {
        _.state = addWrap64(_.state, WYRAND_INC);
        return mulWide64Xor(_.state, _.state ^ WYRAND_MIX);
    }

    /// Generates the next uniform 32-bit unsigned integer.
    pub fn nextU32(*_) -> u32 {
        return (_.nextU64() >> 32) as u32;
    }

    /// Generates a uniform boolean (`true` / `false`).
    pub fn nextBool(*_) -> bool {
        return (_.nextU64() & 1) != 0;
    }

    /// Generates a random `bool`.
    ///
    /// Mirrors `fastrand::Rng::bool(&mut self)`.
    pub fn boolVal(*_) -> bool {
        return (_.genU32() & (1 as u32)) == (0 as u32);
    }

    /// Clones the generator by deterministically deriving a new generator based
    /// on the current state. The new generator will not produce the same
    /// sequence of values as the old generator.
    ///
    /// Mirrors `fastrand::Rng::fork(&mut self)`.
    pub fn fork(*_) -> Rng {
        return Rng.withSeed(_.nextU64());
    }

    /// Generates an unbiased `u64` in `[0, bound)` via rejection sampling.
    pub fn u64Below(*_, bound: u64) -> u64 {
        if (bound <= 1) {
            return 0;
        }
        // threshold = 2^64 % bound without overflow
        const threshold = (((U64_MAX - bound) % bound) + 1) % bound;
        while (true) {
            const r = _.nextU64();
            if (r >= threshold) {
                return r % bound;
            }
        }
        return 0;
    }

    /// Returns `true` with probability `numerator / denominator`.
    pub fn nextChance(*_, numerator: u32, denominator: u32) -> bool {
        if (denominator == 0 || numerator == 0) {
            return false;
        }
        if (numerator >= denominator) {
            return true;
        }
        return _.u64Below(denominator as u64) < (numerator as u64);
    }

    // -----------------------------------------------------------------------
    // Migrated `rng_integer!` macro methods (u8..u128, i8..i128, usize, isize)
    // -----------------------------------------------------------------------

    /// Generates a random `u8` across the full `0..=255` range.
    pub fn u8Full(*_) -> u8 {
        return (_.genU32() & (0xFF as u32)) as u8;
    }

    /// Generates an unbiased `u8` in `[lo, hi_exclusive)`.
    pub fn u8Range(*_, lo: u8, hi_exclusive: u8) -> u8 {
        if (hi_exclusive <= lo) {
            return lo;
        }
        const span = (hi_exclusive - lo) as u32;
        return lo + (_.genModU32(span) as u8);
    }

    /// Generates an unbiased `u8` in `[lo, hi_inclusive]`.
    pub fn u8Inclusive(*_, lo: u8, hi_inclusive: u8) -> u8 {
        if (hi_inclusive <= lo) {
            return lo;
        }
        if (lo == (0 as u8) && hi_inclusive == U8_MAX) {
            return _.u8Full();
        }
        const span = ((hi_inclusive - lo) as u32) + (1 as u32);
        return lo + (_.genModU32(span) as u8);
    }

    /// Generates a random `u16` across the full `0..=65535` range.
    pub fn u16Full(*_) -> u16 {
        return (_.genU32() & (0xFFFF as u32)) as u16;
    }

    /// Generates an unbiased `u16` in `[lo, hi_exclusive)`.
    pub fn u16Range(*_, lo: u16, hi_exclusive: u16) -> u16 {
        if (hi_exclusive <= lo) {
            return lo;
        }
        const span = (hi_exclusive - lo) as u32;
        return lo + (_.genModU32(span) as u16);
    }

    /// Generates an unbiased `u16` in `[lo, hi_inclusive]`.
    pub fn u16Inclusive(*_, lo: u16, hi_inclusive: u16) -> u16 {
        if (hi_inclusive <= lo) {
            return lo;
        }
        if (lo == (0 as u16) && hi_inclusive == U16_MAX) {
            return _.u16Full();
        }
        const span = ((hi_inclusive - lo) as u32) + (1 as u32);
        return lo + (_.genModU32(span) as u16);
    }

    /// Generates a random `u32` across the full `0..=u32::MAX` range.
    pub fn u32Full(*_) -> u32 {
        return _.genU32();
    }

    /// Generates an unbiased `u32` in `[lo, hi_exclusive)`.
    pub fn u32Range(*_, lo: u32, hi_exclusive: u32) -> u32 {
        if (hi_exclusive <= lo) {
            return lo;
        }
        return lo + _.genModU32(hi_exclusive - lo);
    }

    /// Generates an unbiased `u32` in `[lo, hi_inclusive]`.
    pub fn u32Inclusive(*_, lo: u32, hi_inclusive: u32) -> u32 {
        if (hi_inclusive <= lo) {
            return lo;
        }
        if (lo == (0 as u32) && hi_inclusive == U32_MAX) {
            return _.genU32();
        }
        return lo + _.genModU32((hi_inclusive - lo) + (1 as u32));
    }

    /// Generates an unbiased `u64` in `[lo, hi_exclusive)`.
    pub fn u64Range(*_, lo: u64, hi_exclusive: u64) -> u64 {
        if (hi_exclusive <= lo) {
            return lo;
        }
        return lo + _.u64Below(hi_exclusive - lo);
    }

    /// Generates an unbiased `u64` in `[lo, hi_inclusive]`.
    pub fn u64Inclusive(*_, lo: u64, hi_inclusive: u64) -> u64 {
        if (hi_inclusive <= lo) {
            return lo;
        }
        if (lo == (0 as u64) && hi_inclusive == U64_MAX) {
            return _.genU64();
        }
        return lo + _.genModU64((hi_inclusive - lo) + (1 as u64));
    }

    /// Generates an unbiased `u64` within arbitrary `U64Bounds` (`..`, `a..b`, `a..=b`).
    pub fn u64Bounds(*_, bounds: U64Bounds) -> u64 {
        let low: u64 = 0 as u64;
        if (bounds.start_kind == BoundKind.Included) {
            low = bounds.start_val;
        } else if (bounds.start_kind == BoundKind.Excluded) {
            if (bounds.start_val == U64_MAX) {
                return U64_MAX;
            }
            low = bounds.start_val + (1 as u64);
        }

        let high: u64 = U64_MAX;
        if (bounds.end_kind == BoundKind.Included) {
            high = bounds.end_val;
        } else if (bounds.end_kind == BoundKind.Excluded) {
            if (bounds.end_val == (0 as u64)) {
                return low;
            }
            high = bounds.end_val - (1 as u64);
        }

        return _.u64Inclusive(low, high);
    }

    /// Generates a random 128-bit unsigned integer (`U128Pair`).
    pub fn u128Full(*_) -> U128Pair {
        return _.genU128();
    }

    /// Generates a random `i8` across the full `-128..=127` range.
    pub fn i8Full(*_) -> i8 {
        return orderedU8ToI8(_.u8Full());
    }

    /// Generates an unbiased `i8` in `[lo, hi_inclusive]`.
    pub fn i8Range(*_, lo: i8, hi_inclusive: i8) -> i8 {
        if (hi_inclusive <= lo) {
            return lo;
        }
        const lo_u = i8ToOrderedU8(lo);
        const hi_u = i8ToOrderedU8(hi_inclusive);
        const diff = hi_u - lo_u;
        if (diff == U8_MAX) {
            return orderedU8ToI8(_.u8Full());
        }
        const offset = _.genModU32((diff as u32) + (1 as u32)) as u8;
        return orderedU8ToI8(lo_u + offset);
    }

    /// Generates a random `i16` across the full `-32768..=32767` range.
    pub fn i16Full(*_) -> i16 {
        return orderedU16ToI16(_.u16Full());
    }

    /// Generates an unbiased `i16` in `[lo, hi_inclusive]`.
    pub fn i16Range(*_, lo: i16, hi_inclusive: i16) -> i16 {
        if (hi_inclusive <= lo) {
            return lo;
        }
        const lo_u = i16ToOrderedU16(lo);
        const hi_u = i16ToOrderedU16(hi_inclusive);
        const diff = hi_u - lo_u;
        if (diff == U16_MAX) {
            return orderedU16ToI16(_.u16Full());
        }
        const offset = _.genModU32((diff as u32) + (1 as u32)) as u16;
        return orderedU16ToI16(lo_u + offset);
    }

    /// Generates a random `i32` across the full `i32::MIN..=i32::MAX` range.
    pub fn i32Full(*_) -> i32 {
        return orderedU32ToI32(_.genU32());
    }

    /// Generates an unbiased `i32` in `[lo, hi_inclusive]`.
    pub fn i32Range(*_, lo: i32, hi_inclusive: i32) -> i32 {
        if (hi_inclusive <= lo) {
            return lo;
        }
        const lo_u = i32ToOrderedU32(lo);
        const hi_u = i32ToOrderedU32(hi_inclusive);
        const diff = hi_u - lo_u;
        if (diff == U32_MAX) {
            return orderedU32ToI32(_.genU32());
        }
        const offset = _.genModU32(diff + (1 as u32));
        return orderedU32ToI32(lo_u + offset);
    }

    /// Generates an unbiased `i64` in `[lo, hi_inclusive]` (overflow-safe across full `i64` range).
    pub fn i64Range(*_, lo: i64, hi_inclusive: i64) -> i64 {
        if (hi_inclusive <= lo) {
            return lo;
        }
        const lo_u = i64ToOrderedU64(lo);
        const hi_u = i64ToOrderedU64(hi_inclusive);
        const diff = hi_u - lo_u;
        if (diff == U64_MAX) {
            return orderedU64ToI64(_.nextU64());
        }
        const offset = _.u64Below(diff + 1);
        return orderedU64ToI64(lo_u + offset);
    }

    /// Generates an unbiased `i64` within arbitrary `I64Bounds`.
    pub fn i64Bounds(*_, bounds: I64Bounds) -> i64 {
        let low_u: u64 = 0 as u64;
        if (bounds.start_kind == BoundKind.Included) {
            low_u = i64ToOrderedU64(bounds.start_val);
        } else if (bounds.start_kind == BoundKind.Excluded) {
            const s_u = i64ToOrderedU64(bounds.start_val);
            if (s_u == U64_MAX) {
                return orderedU64ToI64(U64_MAX);
            }
            low_u = s_u + (1 as u64);
        }

        let high_u: u64 = U64_MAX;
        if (bounds.end_kind == BoundKind.Included) {
            high_u = i64ToOrderedU64(bounds.end_val);
        } else if (bounds.end_kind == BoundKind.Excluded) {
            const e_u = i64ToOrderedU64(bounds.end_val);
            if (e_u == (0 as u64)) {
                return orderedU64ToI64(low_u);
            }
            high_u = e_u - (1 as u64);
        }

        if (high_u <= low_u) {
            return orderedU64ToI64(low_u);
        }
        const diff = high_u - low_u;
        if (diff == U64_MAX) {
            return orderedU64ToI64(_.genU64());
        }
        return orderedU64ToI64(low_u + _.genModU64(diff + (1 as u64)));
    }

    /// Generates an unbiased `usize` in `[lo, hi_exclusive)`.
    pub fn usizeRange(*_, lo: usize, hi_exclusive: usize) -> usize {
        if (hi_exclusive <= lo) {
            return lo;
        }
        return _.u64Range(lo as u64, hi_exclusive as u64) as usize;
    }

    /// Generates an unbiased `usize` in `[lo, hi_inclusive]`.
    pub fn usizeInclusive(*_, lo: usize, hi_inclusive: usize) -> usize {
        if (hi_inclusive <= lo) {
            return lo;
        }
        return _.u64Inclusive(lo as u64, hi_inclusive as u64) as usize;
    }

    /// Generates an unbiased `isize` in `[lo, hi_inclusive]`.
    pub fn isizeRange(*_, lo: isize, hi_inclusive: isize) -> isize {
        if (hi_inclusive <= lo) {
            return lo;
        }
        return _.i64Range(lo as i64, hi_inclusive as i64) as isize;
    }

    // -----------------------------------------------------------------------
    // Floating-point generators (`f32`, `f64`, `f64Unit`)
    // -----------------------------------------------------------------------

    /// Generates a random `f32` in range `[0.0, 1.0)` with 24-bit mantissa precision.
    ///
    /// Mirrors `fastrand::Rng::f32(&mut self)`.
    pub fn f32Unit(*_) -> f32 {
        const bits = _.genU32() >> 8;
        return (bits as f32) * (1.0 / 16777216.0);
    }

    /// Generates a uniform 53-bit precision `f64` strictly in `[0.0, 1.0)`.
    ///
    /// Mirrors `fastrand::Rng::f64(&mut self)`.
    pub fn f64Unit(*_) -> f64 {
        const bits = _.nextU64() >> 11;
        return (bits as f64) * (1.0 / 9007199254740992.0);
    }

    // -----------------------------------------------------------------------
    // Character & Unicode scalar generators
    // -----------------------------------------------------------------------

    /// Generates a random ASCII `u8` character in ranges `a-z` and `A-Z`.
    ///
    /// Mirrors `fastrand::Rng::alphabetic(&mut self)`.
    pub fn alphabetic(*_) -> u8 {
        const idx = _.genModU32(ALPHA_CHARS.len as u32) as usize;
        return ALPHA_CHARS[idx];
    }

    /// Generates a random ASCII `u8` character in ranges `a-z`, `A-Z`, and `0-9`.
    ///
    /// Mirrors `fastrand::Rng::alphanumeric(&mut self)` (single-character variant).
    pub fn alphanumericChar(*_) -> u8 {
        const idx = _.genModU32(ALPHANUM_CHARS.len as u32) as usize;
        return ALPHANUM_CHARS[idx];
    }

    /// Generates a random ASCII `u8` character in range `a-z`.
    ///
    /// Mirrors `fastrand::Rng::lowercase(&mut self)`.
    pub fn lowercase(*_) -> u8 {
        const idx = _.genModU32(LOWER_CHARS.len as u32) as usize;
        return LOWER_CHARS[idx];
    }

    /// Generates a random ASCII `u8` character in range `A-Z`.
    ///
    /// Mirrors `fastrand::Rng::uppercase(&mut self)`.
    pub fn uppercase(*_) -> u8 {
        const idx = _.genModU32(UPPER_CHARS.len as u32) as usize;
        return UPPER_CHARS[idx];
    }

    /// Generates a random ASCII digit in the given `base` (`1..=36`).
    ///
    /// Digits are represented by bytes in ranges `'0'..'9'` and `'a'..'z'`.
    /// Clamps invalid bases (`0` -> `'0'`, `> 36` -> `36`).
    /// Mirrors `fastrand::Rng::digit(&mut self, base)`.
    pub fn digit(*_, base: u32) -> u8 {
        if (base == (0 as u32)) {
            return '0' as u8;
        }
        const effective: u32 = if (base > (36 as u32)) { 36 as u32 } else { base };
        const num = _.genModU32(effective) as u8;
        if (num < (10 as u8)) {
            return ('0' as u8) + num;
        }
        return ('a' as u8) + (num - (10 as u8));
    }

    /// Generates a random Unicode scalar value (`u32` code point) in `[lo, hi_inclusive]`,
    /// automatically skipping the UTF-16 surrogate gap (`0xD800..=0xDFFF`).
    ///
    /// Mirrors `fastrand::Rng::char(&mut self, range)`.
    pub fn charRange(*_, lo_in: u32, hi_in: u32) -> u32 {
        let lo = lo_in;
        let hi = hi_in;
        if (lo >= SURROGATE_START && lo < SURROGATE_START + SURROGATE_LEN) {
            lo = SURROGATE_START + SURROGATE_LEN;
        }
        if (hi > UNICODE_CHAR_MAX) {
            hi = UNICODE_CHAR_MAX;
        }
        if (hi >= SURROGATE_START && hi < SURROGATE_START + SURROGATE_LEN) {
            hi = SURROGATE_START - (1 as u32);
        }
        if (hi <= lo) {
            return lo;
        }
        const gap: u32 = if (lo < SURROGATE_START && hi >= SURROGATE_START) {
            SURROGATE_LEN
        } else {
            0 as u32
        };
        const span = (hi - lo) - gap;
        let val = _.u32Inclusive(0 as u32, span) + lo;
        if (val >= SURROGATE_START) {
            val += gap;
        }
        return val;
    }

    // -----------------------------------------------------------------------
    // Byte filling, slicing, shuffling & reservoir sampling
    // -----------------------------------------------------------------------

    /// Fills `buf` in-place with pseudorandom bytes.
    pub fn fillBytes(*_, buf: []u8) {
        let i: usize = 0;
        while (i + 8 <= buf.len) {
            const v = _.nextU64();
            buf[i] = (v & 0xFF) as u8;
            buf[i + 1] = ((v >> 8) & 0xFF) as u8;
            buf[i + 2] = ((v >> 16) & 0xFF) as u8;
            buf[i + 3] = ((v >> 24) & 0xFF) as u8;
            buf[i + 4] = ((v >> 32) & 0xFF) as u8;
            buf[i + 5] = ((v >> 40) & 0xFF) as u8;
            buf[i + 6] = ((v >> 48) & 0xFF) as u8;
            buf[i + 7] = ((v >> 56) & 0xFF) as u8;
            i += 8;
        }
        if (i < buf.len) {
            let v = _.nextU64();
            while (i < buf.len) {
                buf[i] = (v & 0xFF) as u8;
                v >>= 8;
                i += 1;
            }
        }
    }

    /// Fills a byte slice with random data (alias matching `fastrand::Rng::fill`).
    pub fn fill(*_, slice: []u8) {
        _.fillBytes(slice);
    }

    /// Shuffles `slice` in-place using the unbiased Fisher-Yates algorithm.
    pub fn shuffleU64(*_, slice: []u64) {
        if (slice.len <= 1) {
            return;
        }
        let i = slice.len - 1;
        while (i > 0) {
            const j = _.usizeRange(0 as usize, i + 1);
            const tmp = slice[i];
            slice[i] = slice[j];
            slice[j] = tmp;
            i -= 1;
        }
    }

    /// Shuffles a generic slice randomly in-place (Fisher-Yates).
    ///
    /// Mirrors `fastrand::Rng::shuffle<T>(&mut self, slice: &mut [T])`.
    pub fn shuffle<T>(*_, slice: []T) {
        if (slice.len <= 1) {
            return;
        }
        let i: usize = 1;
        while (i < slice.len) {
            const j = _.usizeInclusive(0 as usize, i);
            const tmp = slice[i];
            slice[i] = slice[j];
            slice[j] = tmp;
            i += 1;
        }
    }

    /// Chooses an element from `slice` at random, returning `null` if empty.
    ///
    /// Mirrors `fastrand::Rng::choice(&mut self, iter)`.
    pub fn choice<T>(*_, slice: []const T) -> T? {
        if (slice.len == 0) {
            return null;
        }
        const idx = _.usizeRange(0 as usize, slice.len);
        return slice[idx];
    }

    /// Samples up to `out.len` elements uniformly at random from `source`
    /// using Algorithm R reservoir sampling (`O(n)` complexity, zero allocation).
    /// Returns the number of elements written to `out`.
    ///
    /// Mirrors `fastrand::Rng::choose_multiple(&mut self, source, amount)`.
    pub fn chooseMultiple<T>(*_, source: []const T, out: []T) -> usize {
        if (out.len == 0 || source.len == 0) {
            return 0;
        }
        const amount = out.len;
        let count: usize = 0;
        let i: usize = 0;
        while (i < source.len && count < amount) {
            out[count] = source[i];
            count += 1;
            i += 1;
        }
        while (i < source.len) {
            const k = _.usizeRange(0 as usize, i + 1);
            if (k < amount) {
                out[k] = source[i];
            }
            i += 1;
        }
        return count;
    }

    /// Fills `out` with random ASCII alphanumeric characters (`0-9A-Za-z`) and returns it as `string`.
    pub fn alphanumeric(*_, out: []u8) -> string {
        let i: usize = 0;
        while (i < out.len) {
            const idx = _.u64Below(ALPHANUM.len as u64) as usize;
            out[i] = ALPHANUM[idx];
            i += 1;
        }
        return out[0..out.len];
    }
}

impl RngCore for Rng {
    /// Generates a uniform 32-bit unsigned integer using WyRand v4.2 constants.
    pub fn genU32(*_) -> u32 {
        return (_.genU64() & (0xFFFFFFFF as u64)) as u32;
    }

    /// Generates a uniform 64-bit unsigned integer using WyRand v4.2 constants.
    pub fn genU64(*_) -> u64 {
        const s = addWrap64(_.state, WY_CONST_0);
        _.state = s;
        return mulWide64Xor(s, s ^ WY_CONST_1);
    }

    /// Generates a uniform 128-bit unsigned integer as a `U128Pair`.
    pub fn genU128(*_) -> U128Pair {
        const hi = _.genU64();
        const lo = _.genU64();
        return U128Pair{ lo: lo, hi: hi };
    }

    /// Generates an unbiased `u32` in `0..n` using Lemire's fast method.
    /// Adapted from https://lemire.me/blog/2016/06/30/fast-random-shuffling/
    pub fn genModU32(*_, n: u32) -> u32 {
        if (n <= (1 as u32)) {
            return 0 as u32;
        }
        let r = _.genU32();
        let hi = mulHighU32(r, n);
        let lo = mulWrap32(r, n);
        if (lo < n) {
            const t = negWrap32(n) % n;
            while (lo < t) {
                r = _.genU32();
                hi = mulHighU32(r, n);
                lo = mulWrap32(r, n);
            }
        }
        return hi;
    }

    /// Generates an unbiased `u64` in `0..n` using Lemire's fast method.
    /// Adapted from https://lemire.me/blog/2016/06/30/fast-random-shuffling/
    pub fn genModU64(*_, n: u64) -> u64 {
        if (n <= (1 as u64)) {
            return 0 as u64;
        }
        let r = _.genU64();
        let prod = mulWide64(r, n);
        let hi = prod.hi;
        let lo = prod.lo;
        if (lo < n) {
            const t = negWrap64(n) % n;
            while (lo < t) {
                r = _.genU64();
                const p2 = mulWide64(r, n);
                hi = p2.hi;
                lo = p2.lo;
            }
        }
        return hi;
    }
}

impl DefaultRng for Rng {
    /// Initializes a new `Rng` from the global generator (equivalent to `Rng.new()`).
    pub fn defaultRng() -> Rng {
        return Rng.new();
    }
}

// ---------------------------------------------------------------------------
// Global RNG Module (Mirrors `fastrand-2.3.0/src/global_rng.rs`)
// ---------------------------------------------------------------------------

/// Global PRNG state (mirrors `std::thread_local! static RNG: Cell<Rng>`).
let GLOBAL_RNG_STATE: u64 = DEFAULT_RNG_SEED;

/// Fork a new `Rng` from the global generator.
fn globalFork() -> Rng {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    const child = r.fork();
    GLOBAL_RNG_STATE = r.state;
    return child;
}

/// Initializes the global generator with the given seed.
///
/// Mirrors `fastrand::seed(seed)`.
pub fn seed(s: u64) {
    GLOBAL_RNG_STATE = s;
}

/// Gives back the **current** seed that is being held by the global generator.
///
/// Mirrors `fastrand::get_seed()`.
pub fn getSeed() -> u64 {
    return GLOBAL_RNG_STATE;
}

/// Generates a random `bool` using the global generator.
///
/// Mirrors `fastrand::bool()`.
pub fn randBool() -> bool {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    const v = r.boolVal();
    GLOBAL_RNG_STATE = r.state;
    return v;
}

/// Generates a random ASCII letter (`a-z`, `A-Z`) using the global generator.
///
/// Mirrors `fastrand::alphabetic()`.
pub fn alphabetic() -> u8 {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    const v = r.alphabetic();
    GLOBAL_RNG_STATE = r.state;
    return v;
}

/// Generates a random ASCII alphanumeric character (`a-z`, `A-Z`, `0-9`) using the global generator.
///
/// Mirrors `fastrand::alphanumeric()`.
pub fn alphanumeric() -> u8 {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    const v = r.alphanumericChar();
    GLOBAL_RNG_STATE = r.state;
    return v;
}

/// Generates a random ASCII lowercase letter (`a-z`) using the global generator.
///
/// Mirrors `fastrand::lowercase()`.
pub fn lowercase() -> u8 {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    const v = r.lowercase();
    GLOBAL_RNG_STATE = r.state;
    return v;
}

/// Generates a random ASCII uppercase letter (`A-Z`) using the global generator.
///
/// Mirrors `fastrand::uppercase()`.
pub fn uppercase() -> u8 {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    const v = r.uppercase();
    GLOBAL_RNG_STATE = r.state;
    return v;
}

/// Generates a random ASCII digit in the given `base` (`1..=36`) using the global generator.
///
/// Mirrors `fastrand::digit(base)`.
pub fn digit(base: u32) -> u8 {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    const v = r.digit(base);
    GLOBAL_RNG_STATE = r.state;
    return v;
}

/// Chooses an element from `slice` at random using the global generator.
///
/// Mirrors `fastrand::choice(iter)`.
pub fn choice<T>(slice: []const T) -> T? {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    const v = r.choice(slice);
    GLOBAL_RNG_STATE = r.state;
    return v;
}

/// Shuffles `slice` randomly in-place using the global generator.
///
/// Mirrors `fastrand::shuffle(slice)`.
pub fn shuffle<T>(slice: []T) {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    r.shuffle(slice);
    GLOBAL_RNG_STATE = r.state;
}

/// Fills a byte slice with random data using the global generator.
///
/// Mirrors `fastrand::fill(slice)`.
pub fn fill(slice: []u8) {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    r.fill(slice);
    GLOBAL_RNG_STATE = r.state;
}

/// Samples up to `out.len` elements uniformly at random from `source` using the global generator.
///
/// Mirrors `fastrand::choose_multiple(source, amount)`.
pub fn chooseMultiple<T>(source: []const T, out: []T) -> usize {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    const n = r.chooseMultiple(source, out);
    GLOBAL_RNG_STATE = r.state;
    return n;
}

// ---------------------------------------------------------------------------
// Migrated `integer!` macro global functions (`global_rng.rs`)
// ---------------------------------------------------------------------------

/// Generates a random `u8` in `[lo, hi_exclusive)` using the global generator.
pub fn randU8(lo: u8, hi_exclusive: u8) -> u8 {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    const v = r.u8Range(lo, hi_exclusive);
    GLOBAL_RNG_STATE = r.state;
    return v;
}

/// Generates a random `i8` in `[lo, hi_inclusive]` using the global generator.
pub fn randI8(lo: i8, hi_inclusive: i8) -> i8 {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    const v = r.i8Range(lo, hi_inclusive);
    GLOBAL_RNG_STATE = r.state;
    return v;
}

/// Generates a random `u16` in `[lo, hi_exclusive)` using the global generator.
pub fn randU16(lo: u16, hi_exclusive: u16) -> u16 {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    const v = r.u16Range(lo, hi_exclusive);
    GLOBAL_RNG_STATE = r.state;
    return v;
}

/// Generates a random `i16` in `[lo, hi_inclusive]` using the global generator.
pub fn randI16(lo: i16, hi_inclusive: i16) -> i16 {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    const v = r.i16Range(lo, hi_inclusive);
    GLOBAL_RNG_STATE = r.state;
    return v;
}

/// Generates a random `u32` in `[lo, hi_exclusive)` using the global generator.
pub fn randU32(lo: u32, hi_exclusive: u32) -> u32 {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    const v = r.u32Range(lo, hi_exclusive);
    GLOBAL_RNG_STATE = r.state;
    return v;
}

/// Generates a random `i32` in `[lo, hi_inclusive]` using the global generator.
pub fn randI32(lo: i32, hi_inclusive: i32) -> i32 {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    const v = r.i32Range(lo, hi_inclusive);
    GLOBAL_RNG_STATE = r.state;
    return v;
}

/// Generates a random `u64` in `[lo, hi_exclusive)` using the global generator.
pub fn randU64(lo: u64, hi_exclusive: u64) -> u64 {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    const v = r.u64Range(lo, hi_exclusive);
    GLOBAL_RNG_STATE = r.state;
    return v;
}

/// Generates a random `i64` in `[lo, hi_inclusive]` using the global generator.
pub fn randI64(lo: i64, hi_inclusive: i64) -> i64 {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    const v = r.i64Range(lo, hi_inclusive);
    GLOBAL_RNG_STATE = r.state;
    return v;
}

/// Generates a random 128-bit unsigned integer (`U128Pair`) using the global generator.
pub fn randU128() -> U128Pair {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    const v = r.u128Full();
    GLOBAL_RNG_STATE = r.state;
    return v;
}

/// Generates a random `usize` in `[lo, hi_exclusive)` using the global generator.
pub fn randUsize(lo: usize, hi_exclusive: usize) -> usize {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    const v = r.usizeRange(lo, hi_exclusive);
    GLOBAL_RNG_STATE = r.state;
    return v;
}

/// Generates a random `isize` in `[lo, hi_inclusive]` using the global generator.
pub fn randIsize(lo: isize, hi_inclusive: isize) -> isize {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    const v = r.isizeRange(lo, hi_inclusive);
    GLOBAL_RNG_STATE = r.state;
    return v;
}

/// Generates a random Unicode scalar value (`u32`) in `[lo, hi_inclusive]` using the global generator.
pub fn randChar(lo: u32, hi_inclusive: u32) -> u32 {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    const v = r.charRange(lo, hi_inclusive);
    GLOBAL_RNG_STATE = r.state;
    return v;
}

/// Generates a random `f32` in `[0.0, 1.0)` using the global generator.
///
/// Mirrors `fastrand::f32()`.
pub fn randF32() -> f32 {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    const v = r.f32Unit();
    GLOBAL_RNG_STATE = r.state;
    return v;
}

/// Generates a random `f64` in `[0.0, 1.0)` using the global generator.
///
/// Mirrors `fastrand::f64()`.
pub fn randF64() -> f64 {
    let r = Rng.withSeed(GLOBAL_RNG_STATE);
    const v = r.f64Unit();
    GLOBAL_RNG_STATE = r.state;
    return v;
}

/// Platform-gated seed source fallback (mirrors `global_rng::random_seed`).
@cfg(feature = "std")
pub fn platformSeedHint() -> u64 {
    return DEFAULT_RNG_SEED;
}
