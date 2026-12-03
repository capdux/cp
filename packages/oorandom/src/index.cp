// Source: crates.io/oorandom (https://hg.sr.ht/~icefox/oorandom)
// @cap/oorandom — Tiny, robust, zero-heap PCG pseudorandom number generator.
//
// Implements PCG-XSH-RR 64/32 (`Rand32`), dual-PCG32 (`Rand64`), and 128-bit
// PCG-XSH-RR 128/64 (`Pcg64`) with Lemire's unbiased bounded range algorithm,
// O(log n) stream advance, state save/restore, and Rust-parity traits.

/// Default increment for 32-bit PCG (`Rand32`), from the PCG reference C implementation.
pub const RAND32_DEFAULT_INC: u64 = 1442695040888963407;

/// LCG multiplier for 32-bit PCG (`Rand32`), from the PCG reference C implementation.
pub const RAND32_MULTIPLIER: u64 = 6364136223846793005;

/// Default increment for 128-bit PCG (`Pcg64`), from the PCG reference C implementation.
pub const RAND64_DEFAULT_INC: u128 = 0x2FE0E169_FFBD06E3_5BC307BD_4D2F814F;

/// LCG multiplier for 128-bit PCG (`Pcg64`), from the PCG reference C implementation.
pub const RAND64_MULTIPLIER: u128 = 47026247687942121848144207491837523525;

const OOR_MULTIPLIER: u64 = RAND32_MULTIPLIER;
const OOR_DEFAULT_INC: u64 = RAND32_DEFAULT_INC;
const OOR_SECOND_INC: u64 = 1575024926850110891;
const OOR_HI_MIX: u64 = 0x517C_C1B7_2722_0A95;

/// Precision bits in an IEEE-754 `f32` significand (`f32::MANTISSA_DIGITS`).
const F32_MANTISSA_DIGITS: u32 = 24;

/// Precision bits in an IEEE-754 `f64` significand (`f64::MANTISSA_DIGITS`).
const F64_MANTISSA_DIGITS: u32 = 53;

/// Scaling factor `1.0 / 2^24` for uniform `f32` generation in `[0.0, 1.0)`.
const F32_MANTISSA_SCALE: f32 = 1.0 / 16777216.0;

/// Scaling factor `1.0 / 2^53` for uniform `f64` generation in `[0.0, 1.0)`.
const F64_MANTISSA_SCALE: f64 = 1.0 / 9007199254740992.0;

/// Half-open `u32` interval `[start, end)`, mirroring `core::ops::Range<u32>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct RangeU32 {
    /// Inclusive lower bound of the range.
    pub start: u32,
    /// Exclusive upper bound of the range.
    pub end: u32,

    /// Creates a new half-open range `[start, end)`.
    static fn new(start: u32, end: u32): RangeU32 {
        return RangeU32 { start: start, end: end };
    }

    /// Returns `true` if the range contains no elements (`start >= end`).
    fn isEmpty(): bool {
        return _.start >= _.end;
    }

    /// Returns the number of elements in the range, or `0` if empty.
    fn len(): u32 {
        if (_.start >= _.end) {
            return 0;
        }
        return _.end - _.start;
    }
}

/// Half-open `u64` interval `[start, end)`, mirroring `core::ops::Range<u64>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct RangeU64 {
    /// Inclusive lower bound of the range.
    pub start: u64,
    /// Exclusive upper bound of the range.
    pub end: u64,

    /// Creates a new half-open range `[start, end)`.
    static fn new(start: u64, end: u64): RangeU64 {
        return RangeU64 { start: start, end: end };
    }

    /// Returns `true` if the range contains no elements (`start >= end`).
    fn isEmpty(): bool {
        return _.start >= _.end;
    }

    /// Returns the number of elements in the range, or `0` if empty.
    fn len(): u64 {
        if (_.start >= _.end) {
            return 0;
        }
        return _.end - _.start;
    }
}

/// Serializable `(state, inc)` snapshot for `Rand32`, mirroring Rust `(u64, u64)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct Rand32State {
    /// Internal 64-bit LCG state word.
    pub state: u64,
    /// Odd 64-bit stream increment word.
    pub inc: u64,
}

/// Serializable `(state, inc)` snapshot for `Pcg64`, mirroring Rust `(u128, u128)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct Rand64State {
    /// Internal 128-bit LCG state word.
    pub state: u128,
    /// Odd 128-bit stream increment word.
    pub inc: u128,
}

/// Core 32-bit pseudorandom generator trait.
pub trait RngCore32 {
    /// Generates the next uniform `u32` in `[0, u32::MAX]`.
    fn nextU32(*_): u32;
    /// Generates the next uniform `i32` in `[i32::MIN, i32::MAX]`.
    fn nextI32(*_): i32;
    /// Generates the next uniform `f32` in `[0.0, 1.0)`.
    fn nextFloat32(*_): f32;
    /// Fills `dst` with pseudorandom bytes.
    fn fillBytes(*_, dst: []u8);
}

/// Core 64-bit pseudorandom generator trait.
pub trait RngCore64 {
    /// Generates the next uniform `u64` in `[0, u64::MAX]`.
    fn nextU64(*_): u64;
    /// Generates the next uniform `i64` in `[i64::MIN, i64::MAX]`.
    fn nextI64(*_): i64;
    /// Generates the next uniform `f64` in `[0.0, 1.0)`.
    fn nextFloat64(*_): f64;
    /// Fills `dst` with pseudorandom bytes.
    fn fillBytes(*_, dst: []u8);
}

/// Value-to-value conversion trait mirroring Rust `core::convert::From<T>`.
pub trait From<T> {
    /// Converts `val` into `Self`.
    static fn from(val: T): Self;
}

/// Trait for types that have a sensible default instance, mirroring `core::default::Default`.
pub trait Default {
    /// Returns the default value for `Self`.
    static fn default(): Self;
}

/// Advances a 64-bit PCG LCG state by one step.
fn oorStep(st: u64, inc: u64): u64 {
    return (st *% OOR_MULTIPLIER) +% inc;
}

/// Applies the PCG-XSH-RR 64/32 output permutation to `oldstate`.
fn oorOutput(oldstate: u64): u32 {
    const xorshifted: u32 = (((oldstate >> 18) ^ oldstate) >> 27) as u32;
    const rot: u5 = @as(u5, @truncate(oldstate >> 59));
    return std.math.rotr(u32, xorshifted, rot);
}

/// Advances a 64-bit PCG LCG state by `delta_in` steps in `O(log(delta))` time.
fn oorAdvanceState(st_in: u64, inc: u64, delta_in: u64): u64 {
    let cur_mult: u64 = OOR_MULTIPLIER;
    let cur_plus: u64 = inc;
    let acc_mult: u64 = 1;
    let acc_plus: u64 = 0;
    let delta: u64 = delta_in;

    while (delta > 0) {
        if ((delta & 1) != 0) {
            acc_mult = acc_mult *% cur_mult;
            acc_plus = (acc_plus *% cur_mult) +% cur_plus;
        }
        cur_plus = (cur_mult +% 1) *% cur_plus;
        cur_mult = cur_mult *% cur_mult;
        delta = delta >> 1;
    }
    return (acc_mult *% st_in) +% acc_plus;
}

/// Advances a 128-bit PCG LCG state by one step.
fn oorStep128(st: u128, inc: u128): u128 {
    return (st *% RAND64_MULTIPLIER) +% inc;
}

/// Applies the PCG-XSH-RR 128/64 output permutation to `oldstate`.
fn oorOutput128(oldstate: u128): u64 {
    const xorshifted: u64 = (((oldstate >> 29) ^ oldstate) >> 58) as u64;
    const rot: u6 = @as(u6, @truncate(oldstate >> 122));
    return std.math.rotr(u64, xorshifted, rot);
}

/// Advances a 128-bit PCG LCG state by `delta_in` steps in `O(log(delta))` time.
fn oorAdvanceState128(st_in: u128, inc: u128, delta_in: u128): u128 {
    let cur_mult: u128 = RAND64_MULTIPLIER;
    let cur_plus: u128 = inc;
    let acc_mult: u128 = 1;
    let acc_plus: u128 = 0;
    let delta: u128 = delta_in;

    while (delta > 0) {
        if ((delta & 1) != 0) {
            acc_mult = acc_mult *% cur_mult;
            acc_plus = (acc_plus *% cur_mult) +% cur_plus;
        }
        cur_plus = (cur_mult +% 1) *% cur_plus;
        cur_mult = cur_mult *% cur_mult;
        delta = delta >> 1;
    }
    return (acc_mult *% st_in) +% acc_plus;
}

/// A PRNG producing a 32-bit output.
///
/// The current implementation is `PCG-XSH-RR` (64-bit state, 32-bit output).
/// Designed as a minimalist, zero-allocation PRNG with no global state.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Rand32 {
    st: u64,
    inc: u64,

    /// Creates a new PRNG. The two inputs, `seed` and `inc`, determine the
    /// generated sequence: `inc` selects which stream is produced and `seed`
    /// selects the starting position within that stream.
    static fn newInc(seed: u64, inc: u64): Rand32 {
        const odd_inc: u64 = (inc << 1) | 1;
        let rng = Rand32 {
            st: 0,
            inc: odd_inc,
        };
        * = rng.randU32();
        rng.st = rng.st +% seed;
        * = rng.randU32();
        return rng;
    }

    /// Rust-parity alias for `Rand32.newInc(seed, increment)`.
    static fn new_inc(seed: u64, increment: u64): Rand32 {
        return Rand32.newInc(seed, increment);
    }

    /// Creates a new PRNG with the given `seed` and `RAND32_DEFAULT_INC`.
    static fn new(seed: u64): Rand32 {
        return Rand32.newInc(seed, OOR_DEFAULT_INC);
    }

    /// Restores a `Rand32` directly from a previously captured `(state, inc)` pair.
    ///
    /// This is not the same as `newInc()` because `newInc()` performs extra
    /// initialization steps to scramble the initial state.
    static fn fromState(st: u64, inc: u64): Rand32 {
        return Rand32 {
            st: st,
            inc: inc | 1,
        };
    }

    /// Restores a `Rand32` directly from a `Rand32State` snapshot.
    static fn from_state(saved: Rand32State): Rand32 {
        return Rand32 {
            st: saved.state,
            inc: saved.inc,
        };
    }

    /// Produces a random `u32` in the range `[0, u32::MAX]`.
    fn randU32(*_): u32 {
        const oldstate = _.st;
        _.st = oorStep(oldstate, _.inc);
        return oorOutput(oldstate);
    }

    /// Rust-parity alias for `randU32()`.
    fn rand_u32(*_): u32 {
        return _.randU32();
    }

    /// Produces a random `i32` in the range `[i32::MIN, i32::MAX]`.
    fn randI32(*_): i32 {
        return @as(i32, @bitCast(_.randU32()));
    }

    /// Rust-parity alias for `randI32()`.
    fn rand_i32(*_): i32 {
        return _.randI32();
    }

    /// Produces a uniform random `f32` in the range `[0.0, 1.0)`.
    fn randFloat(*_): f32 {
        const total_bits: u32 = 32;
        const bits: u32 = _.randU32() >> (total_bits - F32_MANTISSA_DIGITS);
        return @as(f32, @floatFromInt(bits)) * F32_MANTISSA_SCALE;
    }

    /// Rust-parity alias for `randFloat()`.
    fn rand_float(*_): f32 {
        return _.randFloat();
    }

    /// Produces a uniform random boolean.
    fn randBool(*_): bool {
        return (_.randU32() & 1) != 0;
    }

    /// Produces an unbiased uniform `u32` in `[start, end)` using Lemire's
    /// rejection algorithm. Returns `start` if `start >= end`.
    fn randRange(*_, start: u32, end: u32): u32 {
        if (start >= end) {
            return start;
        }
        const s: u32 = end - start;
        let m: u64 = (_.randU32() as u64) *% (s as u64);
        let leftover: u32 = (m & 0xFFFF_FFFF) as u32;

        if (leftover < s) {
            const threshold: u32 = ((~s) +% 1) % s;
            while (leftover < threshold) {
                m = (_.randU32() as u64) *% (s as u64);
                leftover = (m & 0xFFFF_FFFF) as u32;
            }
        }
        return ((m >> 32) as u32) + start;
    }

    /// Rust-parity alias for `randRange(range.start, range.end)` accepting `RangeU32`.
    fn rand_range(*_, range: RangeU32): u32 {
        return _.randRange(range.start, range.end);
    }

    /// Produces an unbiased uniform `i32` in `[start, end)`. Returns `start` if `start >= end`.
    fn randRangeI32(*_, start: i32, end: i32): i32 {
        if (start >= end) {
            return start;
        }
        const ustart: u32 = @as(u32, @bitCast(start));
        const uend: u32 = @as(u32, @bitCast(end));
        const bound: u32 = uend -% ustart;
        const threshold: u32 = ((~bound) +% 1) % bound;
        while (true) {
            const r = _.randU32();
            if (r >= threshold) {
                return @as(i32, @bitCast(ustart +% (r % bound)));
            }
        }
        return start;
    }

    /// Jumps the generator forward by `delta` steps in `O(log(delta))` time.
    fn advance(*_, delta: u64) {
        _.st = oorAdvanceState(_.st, _.inc, delta);
    }

    /// Returns the internal 64-bit state word.
    fn state(): u64 {
        return _.st;
    }

    /// Returns both internal state words `[state, inc]` for serialization.
    fn statePair(): [2]u64 {
        let out: [2]u64 = [_.st, _.inc];
        return out;
    }

    /// Returns the full internal `(state, inc)` snapshot as a `Rand32State`.
    fn savedState(): Rand32State {
        return Rand32State { state: _.st, inc: _.inc };
    }

    /// Returns `true` if `self` and `other` have identical state and increment.
    fn eq(other: Rand32): bool {
        return _.st == other.st && _.inc == other.inc;
    }
}

/// 64-bit PRNG backed by two independent PCG32 streams.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Rand64 {
    lo: Rand32,
    hi: Rand32,

    /// Creates a new `Rand64` seeded from a single 64-bit `seed`.
    static fn new(seed: u64): Rand64 {
        const lo_rng = Rand32.newInc(seed, OOR_DEFAULT_INC);
        const hi_rng = Rand32.newInc(seed ^ OOR_HI_MIX, OOR_SECOND_INC);
        return Rand64 {
            lo: lo_rng,
            hi: hi_rng,
        };
    }

    /// Creates a `Rand64` with explicit seeds and increments for both 32-bit streams.
    static fn newInc(seed_lo: u64, seed_hi: u64, inc_lo: u64, inc_hi: u64): Rand64 {
        return Rand64 {
            lo: Rand32.newInc(seed_lo, inc_lo),
            hi: Rand32.newInc(seed_hi, inc_hi),
        };
    }

    /// Restores a `Rand64` from previously saved low/high stream state pairs.
    static fn fromStatePairs(lo_st: u64, lo_inc: u64, hi_st: u64, hi_inc: u64): Rand64 {
        return Rand64 {
            lo: Rand32.fromState(lo_st, lo_inc),
            hi: Rand32.fromState(hi_st, hi_inc),
        };
    }

    /// Produces a random `u64` in the range `[0, u64::MAX]`.
    fn randU64(*_): u64 {
        const lo_v: u64 = _.lo.randU32() as u64;
        const hi_v: u64 = _.hi.randU32() as u64;
        return (hi_v << 32) | lo_v;
    }

    /// Rust-parity alias for `randU64()`.
    fn rand_u64(*_): u64 {
        return _.randU64();
    }

    /// Produces a random `i64` in the range `[i64::MIN, i64::MAX]`.
    fn randI64(*_): i64 {
        return @as(i64, @bitCast(_.randU64()));
    }

    /// Rust-parity alias for `randI64()`.
    fn rand_i64(*_): i64 {
        return _.randI64();
    }

    /// Produces a uniform random `f64` in the range `[0.0, 1.0)`.
    fn randFloat(*_): f64 {
        const total_bits: u32 = 64;
        const bits: u64 = _.randU64() >> (total_bits - F64_MANTISSA_DIGITS);
        return @as(f64, @floatFromInt(bits)) * F64_MANTISSA_SCALE;
    }

    /// Rust-parity alias for `randFloat()`.
    fn rand_float(*_): f64 {
        return _.randFloat();
    }

    /// Produces a uniform random boolean.
    fn randBool(*_): bool {
        return (_.randU64() & 1) != 0;
    }

    /// Produces an unbiased uniform `u64` in `[start, end)` using Lemire's
    /// 128-bit rejection algorithm. Returns `start` if `start >= end`.
    fn randRange(*_, start: u64, end: u64): u64 {
        if (start >= end) {
            return start;
        }
        const s: u64 = end - start;
        let m: u128 = (_.randU64() as u128) *% (s as u128);
        let leftover: u64 = (m & 0xFFFFFFFF_FFFFFFFF) as u64;

        if (leftover < s) {
            const threshold: u64 = ((~s) +% 1) % s;
            while (leftover < threshold) {
                m = (_.randU64() as u128) *% (s as u128);
                leftover = (m & 0xFFFFFFFF_FFFFFFFF) as u64;
            }
        }
        return ((m >> 64) as u64) + start;
    }

    /// Rust-parity alias for `randRange(range.start, range.end)` accepting `RangeU64`.
    fn rand_range(*_, range: RangeU64): u64 {
        return _.randRange(range.start, range.end);
    }

    /// Produces an unbiased uniform `i64` in `[start, end)`. Returns `start` if `start >= end`.
    fn randRangeI64(*_, start: i64, end: i64): i64 {
        if (start >= end) {
            return start;
        }
        const ustart: u64 = @as(u64, @bitCast(start));
        const uend: u64 = @as(u64, @bitCast(end));
        const bound: u64 = uend -% ustart;
        const threshold: u64 = ((~bound) +% 1) % bound;
        while (true) {
            const r = _.randU64();
            if (r >= threshold) {
                return @as(i64, @bitCast(ustart +% (r % bound)));
            }
        }
        return start;
    }

    /// Jumps both underlying PCG32 streams forward by `delta` steps in `O(log(delta))` time.
    fn advance(*_, delta: u64) {
        _.lo.advance(delta);
        _.hi.advance(delta);
    }

    /// Returns the internal state words `[lo.state, hi.state]`.
    fn state(): [2]u64 {
        let out: [2]u64 = [_.lo.state(), _.hi.state()];
        return out;
    }

    /// Returns `true` if both underlying PCG32 streams match `other`.
    fn eq(other: Rand64): bool {
        return _.lo.eq(other.lo) && _.hi.eq(other.hi);
    }
}

/// Native 128-bit state PRNG producing a 64-bit output (`PCG-XSH-RR` 128/64).
///
/// Exact 1:1 port of Rust `oorandom::Rand64`, using 128-bit state and increment
/// words matching the PCG reference C implementation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Pcg64 {
    st: u128,
    inc: u128,

    /// Creates a new 128-bit PCG PRNG with the given `seed` and `RAND64_DEFAULT_INC`.
    static fn new(seed: u128): Pcg64 {
        return Pcg64.newInc(seed, RAND64_DEFAULT_INC);
    }

    /// Creates a new 128-bit PCG PRNG with explicit `seed` and `increment`.
    static fn newInc(seed: u128, increment: u128): Pcg64 {
        let rng = Pcg64 {
            st: 0,
            inc: (increment << 1) | 1,
        };
        * = rng.randU64();
        rng.st = rng.st +% seed;
        * = rng.randU64();
        return rng;
    }

    /// Rust-parity alias for `Pcg64.newInc(seed, increment)`.
    static fn new_inc(seed: u128, increment: u128): Pcg64 {
        return Pcg64.newInc(seed, increment);
    }

    /// Returns the internal `(state, inc)` snapshot of the 128-bit PRNG.
    fn state(): Rand64State {
        return Rand64State { state: _.st, inc: _.inc };
    }

    /// Creates a new `Pcg64` from a saved `Rand64State` snapshot.
    static fn fromState(saved: Rand64State): Pcg64 {
        return Pcg64 {
            st: saved.state,
            inc: saved.inc,
        };
    }

    /// Rust-parity alias for `Pcg64.fromState(saved)`.
    static fn from_state(saved: Rand64State): Pcg64 {
        return Pcg64.fromState(saved);
    }

    /// Produces a random `u64` in the range `[0, u64::MAX]`.
    fn randU64(*_): u64 {
        const oldstate: u128 = _.st;
        _.st = oorStep128(oldstate, _.inc);
        return oorOutput128(oldstate);
    }

    /// Rust-parity alias for `randU64()`.
    fn rand_u64(*_): u64 {
        return _.randU64();
    }

    /// Produces a random `i64` in the range `[i64::MIN, i64::MAX]`.
    fn randI64(*_): i64 {
        return @as(i64, @bitCast(_.randU64()));
    }

    /// Rust-parity alias for `randI64()`.
    fn rand_i64(*_): i64 {
        return _.randI64();
    }

    /// Produces a uniform random `f64` in the range `[0.0, 1.0)`.
    fn randFloat(*_): f64 {
        const total_bits: u32 = 64;
        const bits: u64 = _.randU64() >> (total_bits - F64_MANTISSA_DIGITS);
        return @as(f64, @floatFromInt(bits)) * F64_MANTISSA_SCALE;
    }

    /// Rust-parity alias for `randFloat()`.
    fn rand_float(*_): f64 {
        return _.randFloat();
    }

    /// Produces a uniform random boolean.
    fn randBool(*_): bool {
        return (_.randU64() & 1) != 0;
    }

    /// Produces an unbiased uniform `u64` in `[start, end)` using Lemire's
    /// 128-bit rejection algorithm. Returns `start` if `start >= end`.
    fn randRange(*_, start: u64, end: u64): u64 {
        if (start >= end) {
            return start;
        }
        const s: u64 = end - start;
        let m: u128 = (_.randU64() as u128) *% (s as u128);
        let leftover: u64 = (m & 0xFFFFFFFF_FFFFFFFF) as u64;

        if (leftover < s) {
            const threshold: u64 = ((~s) +% 1) % s;
            while (leftover < threshold) {
                m = (_.randU64() as u128) *% (s as u128);
                leftover = (m & 0xFFFFFFFF_FFFFFFFF) as u64;
            }
        }
        return ((m >> 64) as u64) + start;
    }

    /// Rust-parity alias for `randRange(range.start, range.end)` accepting `RangeU64`.
    fn rand_range(*_, range: RangeU64): u64 {
        return _.randRange(range.start, range.end);
    }

    /// Jumps the 128-bit generator forward by `delta` steps in `O(log(delta))` time.
    fn advance(*_, delta: u128) {
        _.st = oorAdvanceState128(_.st, _.inc, delta);
    }

    /// Returns `true` if `self` and `other` have identical 128-bit state and increment.
    fn eq(other: Pcg64): bool {
        return _.st == other.st && _.inc == other.inc;
    }
}

impl RngCore32 for Rand32 {
    pub fn nextU32(*_): u32 {
        return _.randU32();
    }

    pub fn nextI32(*_): i32 {
        return _.randI32();
    }

    pub fn nextFloat32(*_): f32 {
        return _.randFloat();
    }

    /// Fills `dst` with pseudorandom bytes in little-endian 32-bit chunks.
    pub fn fillBytes(*_, dst: []u8) {
        let i: usize = 0;
        while (i < dst.len) {
            let v: u32 = _.randU32();
            let k: usize = 0;
            while (k < 4 && i < dst.len) {
                dst[i] = (v & 0xFF) as u8;
                v = v >> 8;
                i += 1;
                k += 1;
            }
        }
    }
}

impl RngCore64 for Rand64 {
    pub fn nextU64(*_): u64 {
        return _.randU64();
    }

    pub fn nextI64(*_): i64 {
        return _.randI64();
    }

    pub fn nextFloat64(*_): f64 {
        return _.randFloat();
    }

    /// Fills `dst` with pseudorandom bytes in little-endian 64-bit chunks.
    pub fn fillBytes(*_, dst: []u8) {
        let i: usize = 0;
        while (i < dst.len) {
            let v: u64 = _.randU64();
            let k: usize = 0;
            while (k < 8 && i < dst.len) {
                dst[i] = (v & 0xFF) as u8;
                v = v >> 8;
                i += 1;
                k += 1;
            }
        }
    }
}

impl RngCore64 for Pcg64 {
    pub fn nextU64(*_): u64 {
        return _.randU64();
    }

    pub fn nextI64(*_): i64 {
        return _.randI64();
    }

    pub fn nextFloat64(*_): f64 {
        return _.randFloat();
    }

    /// Fills `dst` with pseudorandom bytes in little-endian 64-bit chunks.
    pub fn fillBytes(*_, dst: []u8) {
        let i: usize = 0;
        while (i < dst.len) {
            let v: u64 = _.randU64();
            let k: usize = 0;
            while (k < 8 && i < dst.len) {
                dst[i] = (v & 0xFF) as u8;
                v = v >> 8;
                i += 1;
                k += 1;
            }
        }
    }
}

impl From<Rand32State> for Rand32 {
    static fn from(val: Rand32State): Rand32 {
        return Rand32.from_state(val);
    }
}

impl From<Rand64State> for Pcg64 {
    static fn from(val: Rand64State): Pcg64 {
        return Pcg64.fromState(val);
    }
}

impl Default for Rand32 {
    static fn default(): Rand32 {
        return Rand32.new(0);
    }
}

impl Default for Rand64 {
    static fn default(): Rand64 {
        return Rand64.new(0);
    }
}

impl Default for Pcg64 {
    static fn default(): Pcg64 {
        return Pcg64.new(0);
    }
}
